#include <gtest/gtest.h>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>
#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Editor/Build/ApplicationBuild.hpp>
#include <HodEngine/Editor/Build/DependencyWalk.hpp>
#include <HodEngine/Game/SceneResource.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>
#include <HodEngine/Renderer/Resource/TextureResource.hpp>

#include <map>
#include <string>

namespace hod::dependency_walk_tests
{
	/// @brief A graph given by hand: the dependencies of each UID, the ones missing not visitable
	class Graph
	{
	public:
		UID Add()
		{
			const UID uid = UID::GenerateUID();
			_dependencies[uid];
			_names[uid] = "Asset" + std::to_string(_names.size());
			return uid;
		}

		void Link(const UID& from, const UID& to)
		{
			_dependencies[from].PushBack(to);
		}

		/// @brief Walked from roots: the order of the visits, the referrer given with each
		uint32_t Walk(const Vector<UID>& roots)
		{
			Vector<DependencyLink> links;
			for (const UID& root : roots)
			{
				links.PushBack({root, "Settings"});
			}
			return WalkDependencies(links,
			                        [this](const DependencyLink& link, Vector<DependencyLink>& dependencies)
			                        {
										_visits.PushBack(link._uid);
										_referrers[link._uid] = std::string(link._referrer.CStr());
										auto found = _dependencies.find(link._uid);
										if (found == _dependencies.end())
										{
											return false; // Missing
										}
										for (const UID& dependency : found->second)
										{
											dependencies.PushBack({dependency, String(_names[link._uid].c_str())});
										}
										return true;
									});
		}

		std::map<UID, Vector<UID>>  _dependencies;
		std::map<UID, std::string>  _names;
		Vector<UID>                 _visits;
		std::map<UID, std::string>  _referrers;
	};

	// Breadth first in the roots' order, once each (a diamond, two roots naming the same one), the first link to each one given to it
	TEST(DependencyWalk, OnceEachBreadthFirst)
	{
		Graph     graph;
		const UID scene = graph.Add();
		const UID left = graph.Add();
		const UID right = graph.Add();
		const UID shared = graph.Add();
		const UID other = graph.Add();
		graph.Link(scene, left);
		graph.Link(scene, right);
		graph.Link(left, shared);
		graph.Link(right, shared);

		EXPECT_EQ(graph.Walk({scene, other, scene}), 5u);
		ASSERT_EQ(graph._visits.Size(), 5u);
		EXPECT_EQ(graph._visits[0], scene);
		EXPECT_EQ(graph._visits[1], other);
		EXPECT_EQ(graph._visits[2], left);
		EXPECT_EQ(graph._visits[3], right);
		EXPECT_EQ(graph._visits[4], shared);
		EXPECT_EQ(graph._referrers[scene], "Settings");
		EXPECT_EQ(graph._referrers[shared], graph._names[left]); // Reached from left first
	}

	// A cycle visited once each; what can't be visited isn't followed, the rest is; an invalid UID left out
	TEST(DependencyWalk, CyclesAndMissing)
	{
		Graph     graph;
		const UID prefab = graph.Add();
		const UID itself = graph.Add();
		const UID missing = UID::GenerateUID(); // Not in the graph
		const UID afterMissing = graph.Add();
		graph.Link(prefab, itself);
		graph.Link(itself, prefab);
		graph.Link(prefab, missing);
		graph.Link(prefab, UID::INVALID_UID);
		graph.Link(prefab, afterMissing);

		EXPECT_EQ(graph.Walk({prefab}), 4u);
		ASSERT_EQ(graph._visits.Size(), 4u);
		EXPECT_EQ(graph._visits[0], prefab);
		EXPECT_EQ(graph._visits[1], itself);
		EXPECT_EQ(graph._visits[2], missing); // Visited, not visitable
		EXPECT_EQ(graph._visits[3], afterMissing);
		EXPECT_EQ(graph._referrers[missing], graph._names[prefab]);
	}

	/// @brief A project setting naming assets each way a setting may
	struct ReferencingSettings
	{
		REFLECTED_CLASS_NO_VIRTUAL(ReferencingSettings)

	public:
		ResourceRef<TextureResource>   _mandatory; // Shouldn't, but covered
		SoftResourceRef<SceneResource> _soft;
		UID                            _uid;
	};

	DESCRIBE_REFLECTED_CLASS(ReferencingSettings)
	{
		HOD_PROPERTY(_mandatory);
		HOD_PROPERTY(_soft);
		HOD_PROPERTY(_uid);
	}

	// The roots of an application build: each UID of each settings file, by a ResourceRef, a SoftResourceRef or a UID, the file its referrer, the
	// files in the order of their names
	TEST(ApplicationBuild, SettingsReferences)
	{
		const bool ownsFileSystem = FileSystem::GetInstance() == nullptr;
		if (ownsFileSystem)
		{
			ASSERT_TRUE(FileSystem::CreateInstance()->Init());
		}
		const Path directory = FileSystem::GetTemporaryPath() / ("HodSettings_" + UID::GenerateUID().ToString());
		ASSERT_TRUE(FileSystem::GetInstance()->CreateDirectories(directory));

		ReferencingSettings settings;
		const UID           mandatory = UID::GenerateUID();
		const UID           soft = UID::GenerateUID();
		const UID           uid = UID::GenerateUID();
		settings._mandatory.SetUid(mandatory);
		settings._soft.SetUid(soft);
		settings._uid = uid;
		Document document;
		ASSERT_TRUE(Serializer::Serialize(settings, document.GetRootNode()));
		DocumentWriterJson writer;
		ASSERT_TRUE(writer.Write(document, directory / "B.json"));

		Document  first;
		UID       startupScene = UID::GenerateUID();
		ASSERT_TRUE(Serializer::Serialize(startupScene, first.GetRootNode().AddChild("_scene").AddChild("_uid")));
		ASSERT_TRUE(writer.Write(first, directory / "A.json"));
		ASSERT_TRUE(writer.Write(first, directory / "A.user.json")); // Local options: not delivered, left out

		Vector<DependencyLink> roots;
		EXPECT_TRUE(ApplicationBuild::CollectSettingsReferences(directory, roots));
		ASSERT_EQ(roots.Size(), 4u);
		EXPECT_EQ(roots[0]._uid, startupScene); // A.json first
		EXPECT_EQ(roots[1]._uid, mandatory);
		EXPECT_EQ(roots[2]._uid, soft);
		EXPECT_EQ(roots[3]._uid, uid);
		EXPECT_NE(std::string(roots[0]._referrer.CStr()).find("A.json"), std::string::npos);
		EXPECT_NE(std::string(roots[3]._referrer.CStr()).find("B.json"), std::string::npos);

		Vector<DependencyLink> none;
		EXPECT_TRUE(ApplicationBuild::CollectSettingsReferences(directory / "Missing", none)); // Every setting with its default value
		EXPECT_TRUE(none.Empty());

		FileSystem::GetInstance()->RemoveAll(directory);
		if (ownsFileSystem)
		{
			FileSystem::DestroyInstance();
		}
	}
}
