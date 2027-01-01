#include <gtest/gtest.h>

#include "BlockedLoadingThreads.hpp"
#include "CookedResources.hpp"

#include <HodEngine/Game/Component.hpp>
#include <HodEngine/Game/ComponentFactory.hpp>
#include <HodEngine/Game/Components/Node2dComponent.hpp>
#include <HodEngine/Game/DataStruct/DataItemRef.hpp>
#include <HodEngine/Game/DataStruct/DataItemResource.hpp>
#include <HodEngine/Game/DataStruct/DataStruct.hpp>
#include <HodEngine/Game/DataStruct/DataStructFactory.hpp>
#include <HodEngine/Game/DataStruct/DataTableResource.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/PrefabResource.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/SceneResource.hpp>
#include <HodEngine/Game/SceneSerializer.hpp>
#include <HodEngine/Game/World.hpp>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>
#include <HodEngine/Core/Hash.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/Stream/MemoryStream.hpp>
#include <HodEngine/Core/Thread/Thread.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>

#include <atomic>

namespace hod::reference_loading_tests
{
	// A ResourceRef<SceneResource> doesn't compile: a level would load the next one, which would load the one after...
	static_assert(SceneResource::SoftReferenceOnly);
	static_assert(PrefabResource::SoftReferenceOnly == false);

	/// @brief Stands for a texture, a sound...
	class ReferencedResource : public Resource
	{
		REFLECTED_CLASS(ReferencedResource, Resource)

	public:
		~ReferencedResource() override
		{
			--_aliveCount;
		}

		bool Initialize(const ResourceContainer& /*resourceContainer*/) override
		{
			++_aliveCount;
			++_loadedCount;
			return true;
		}

		static inline std::atomic<int> _aliveCount = 0;
		static inline std::atomic<int> _loadedCount = 0;
	};

	DESCRIBE_REFLECTED_CLASS(ReferencedResource) {}

	class ReferencingComponent : public Component
	{
		REFLECTED_CLASS(ReferencingComponent, Component)

	public:
		void OnConstruct() override
		{
			_loadedWhenConstructed = _mandatory.IsLoaded();
			_softLoadedWhenConstructed = _soft.IsLoaded();
		}

		ResourceRef<ReferencedResource>     _mandatory;
		SoftResourceRef<ReferencedResource> _soft;
		ResourceRef<PrefabResource>         _mandatoryPrefab;

		bool _loadedWhenConstructed = false;
		bool _softLoadedWhenConstructed = false;
	};

	DESCRIBE_REFLECTED_CLASS(ReferencingComponent)
	{
		HOD_PROPERTY(_mandatory);
		HOD_PROPERTY(_soft);
		HOD_PROPERTY(_mandatoryPrefab);
	}

	class ReferencingData : public DataStruct
	{
		REFLECTED_CLASS(ReferencingData, DataStruct)

	public:
		ResourceRef<ReferencedResource>     _mandatory;
		SoftResourceRef<ReferencedResource> _soft;
	};

	DESCRIBE_REFLECTED_CLASS(ReferencingData)
	{
		HOD_PROPERTY(_mandatory);
		HOD_PROPERTY(_soft);
	}

	class ReferenceLoadingTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			ComponentFactory::CreateInstance();
			ComponentFactory::GetInstance()->Register<Node2dComponent>();
			ComponentFactory::GetInstance()->Register<ReferencingComponent>();
			_ownsDataStructFactory = DataStructFactory::GetInstance() == nullptr;
			if (_ownsDataStructFactory)
			{
				DataStructFactory::CreateInstance();
			}
			DataStructFactory::GetInstance()->Register<ReferencingData>();
			ReferencedResource::_aliveCount = 0;
			ReferencedResource::_loadedCount = 0;
		}

		void TearDown() override
		{
			DataStructFactory::GetInstance()->Unregister<ReferencingData>();
			if (_ownsDataStructFactory)
			{
				DataStructFactory::DestroyInstance();
			}
			ComponentFactory::DestroyInstance();
		}

		UID Cook()
		{
			ResourceContainer container;
			return _resources.Save(container);
		}

		/// @brief This document in this data block
		UID Cook(const char* dataBlock, Document& document, const UID& uid = UID::GenerateUID())
		{
			MemoryStream       stream;
			DocumentWriterJson writer;
			writer.Write(document, stream);
			stream.Seek(0, Stream::SeekOrigin::Begin);
			ResourceContainer container;
			container.SetDataBlock(dataBlock, stream, false);
			_resources.Save(container, uid);
			return uid;
		}

		/// @brief The document of a scene or a prefab of one entity, whose component has these references
		/// @param mandatoryPrefab May not be cooked yet: written without loading it
		void WriteEntity(Document& document, const UID& mandatory, const UID& soft, const UID& mandatoryPrefab = UID::INVALID_UID)
		{
			Entity* entity = DefaultAllocator::GetInstance().New<Entity>("Entity");
			entity->AddComponent<Node2dComponent>();
			ReferencingComponent* component = entity->AddComponent<ReferencingComponent>();
			component->_mandatory.SetUid(mandatory);
			component->_soft.SetUid(soft);

			uint64_t        nextLocalId = 1;
			SceneSerializer serializer;
			document.GetRootNode().AddChild("Name").SetString("Entity");
			DocumentNode& entitiesNode = document.GetRootNode().AddChild("Entities");
			ASSERT_TRUE(serializer.SerializeEntity(entity, true, entitiesNode, nextLocalId));
			document.GetRootNode().AddChild("NextLocalId").SetInteger(nextLocalId);
			DefaultAllocator::GetInstance().Delete(entity);

			DocumentNode& componentsNode = entitiesNode.GetFirstChild()->GetOrAddChild("Components");
			bool          written = false;
			for (DocumentNode* componentNode = componentsNode.GetFirstChild(); componentNode != nullptr; componentNode = componentNode->GetNextSibling())
			{
				if (componentNode->GetChild("_mandatoryPrefab") != nullptr)
				{
					SoftResourceRef<PrefabResource> reference;
					reference.SetUid(mandatoryPrefab);
					written = Serializer::Serialize(reference, componentNode->GetOrAddChild("_mandatoryPrefab"));
				}
			}
			ASSERT_TRUE(written);

			ASSERT_EQ(ReferencedResource::_aliveCount, 0);
			ReferencedResource::_loadedCount = 0; // To write it
		}

		/// @brief The component of a scene of one entity
		static ReferencingComponent* GetComponent(Scene& scene)
		{
			return scene.GetEntities().begin()->second->GetComponent<ReferencingComponent>();
		}

		CookedResources _resources; // Before what references them
		bool            _ownsDataStructFactory = false;
	};

	// Loaded with the scene, in no world yet, kept as long as it is there
	TEST_F(ReferenceLoadingTest, WithTheirScene)
	{
		Document document;
		WriteEntity(document, Cook(), Cook());

		Scene* scene = DefaultAllocator::GetInstance().New<Scene>();
		ASSERT_TRUE(scene->DeserializeFromDocument(document.GetRootNode()));
		EXPECT_TRUE(GetComponent(*scene)->_mandatory.IsLoaded());
		EXPECT_FALSE(GetComponent(*scene)->_soft.IsLoaded());
		EXPECT_EQ(ReferencedResource::_aliveCount, 1);

		World* world = DefaultAllocator::GetInstance().New<World>();
		world->AddScene(scene);
		EXPECT_TRUE(GetComponent(*scene)->_loadedWhenConstructed);
		EXPECT_FALSE(GetComponent(*scene)->_softLoadedWhenConstructed);
		EXPECT_EQ(ReferencedResource::_loadedCount, 1);

		world->RemoveScene(scene);
		EXPECT_EQ(ReferencedResource::_aliveCount, 1);
		DefaultAllocator::GetInstance().Delete(scene);
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);
		DefaultAllocator::GetInstance().Delete(world);
	}

	// The references of the components read, nothing loaded: the mandatory ones (loaded by who reads them), the soft ones too with All
	TEST_F(ReferenceLoadingTest, CollectedFromTheComponentsRead)
	{
		const UID mandatory = Cook();
		const UID soft = Cook();
		Document  document;
		WriteEntity(document, mandatory, soft);

		SceneSerializer serializer;
		ASSERT_TRUE(serializer.Deserialize(*document.GetRootNode().GetChild("Entities")));

		// The component's _mandatory and _mandatoryPrefab (written without a UID: a reference still), then its _soft
		auto findUid = [](const Vector<const ResourceRefBase*>& references, const UID& uid)
		{
			for (const ResourceRefBase* reference : references)
			{
				if (reference->GetUid() == uid)
				{
					return reference;
				}
			}
			return static_cast<const ResourceRefBase*>(nullptr);
		};

		Vector<const ResourceRefBase*> mandatoryOnes;
		serializer.CollectReferences(mandatoryOnes, ReferenceFilter::Mandatory);
		EXPECT_EQ(mandatoryOnes.Size(), 2u);
		EXPECT_NE(findUid(mandatoryOnes, mandatory), nullptr);
		EXPECT_EQ(findUid(mandatoryOnes, soft), nullptr);

		Vector<const ResourceRefBase*> all;
		serializer.CollectReferences(all, ReferenceFilter::All);
		EXPECT_EQ(all.Size(), 3u);
		ASSERT_NE(findUid(all, mandatory), nullptr);
		ASSERT_NE(findUid(all, soft), nullptr);
		EXPECT_TRUE(findUid(all, mandatory)->IsMandatory());
		EXPECT_FALSE(findUid(all, soft)->IsMandatory());

		EXPECT_EQ(ReferencedResource::_aliveCount, 0);

		for (Entity* entity : serializer.GetEntities()) // The caller's, as a Prefab takes them
		{
			DefaultAllocator::GetInstance().Delete(entity);
		}
	}

	// The prefabs its instances need, from the document, nothing loaded: once each, in their order, not the entities of their own
	TEST(SceneSerializer, CollectPrefabs)
	{
		UID       first = UID::GenerateUID();
		UID       second = UID::GenerateUID();
		Document  document;
		DocumentNode& entitiesNode = document.GetRootNode().AddChild("Entities");
		auto      addInstance = [&entitiesNode](UID& prefab)
		{
			ASSERT_TRUE(Serializer::Serialize(prefab, entitiesNode.AddChild("").AddChild("PrefabInstance").AddChild("UID")));
		};
		addInstance(first);
		entitiesNode.AddChild("").AddChild("_localId").SetInteger(3);
		addInstance(second);
		addInstance(first);

		Vector<UID> prefabs;
		SceneSerializer::CollectPrefabs(entitiesNode, prefabs);
		ASSERT_EQ(prefabs.Size(), 2u);
		EXPECT_EQ(prefabs[0], first);
		EXPECT_EQ(prefabs[1], second);
	}

	// Read in a scene of a world: before its components are constructed
	TEST_F(ReferenceLoadingTest, BeforeTheComponentsAreConstructed)
	{
		Document document;
		WriteEntity(document, Cook(), Cook());

		World  world;
		Scene* scene = DefaultAllocator::GetInstance().New<Scene>();
		world.AddScene(scene);
		ASSERT_TRUE(scene->DeserializeFromDocument(document.GetRootNode()));
		EXPECT_TRUE(GetComponent(*scene)->_loadedWhenConstructed);

		// Pasted in it (the editor)
		Vector<Entity*> roots = scene->Instantiate(*document.GetRootNode().GetChild("Entities"));
		ASSERT_EQ(roots.Size(), 1u);
		EXPECT_TRUE(roots[0]->GetComponent<ReferencingComponent>()->_loadedWhenConstructed);
	}

	// A prefab brings what it references, the prefabs it references with theirs; its instances have nothing left to load
	TEST_F(ReferenceLoadingTest, WithTheirPrefab)
	{
		Document spawnedDocument;
		WriteEntity(spawnedDocument, Cook(), Cook());
		const UID spawned = Cook("Entities", spawnedDocument);
		Document  document;
		WriteEntity(document, Cook(), Cook(), spawned);

		ResourceHandle<PrefabResource> prefab = ResourceManager::GetInstance()->GetResource<PrefabResource>(Cook("Entities", document));
		ASSERT_NE(prefab, nullptr);
		EXPECT_EQ(ReferencedResource::_aliveCount, 2); // Its own and the one of the prefab it references
		EXPECT_EQ(ReferencedResource::_loadedCount, 2);

		World  world;
		Scene* scene = DefaultAllocator::GetInstance().New<Scene>();
		world.AddScene(scene);
		Entity* instance = scene->Instantiate(prefab);
		ASSERT_NE(instance, nullptr);
		ReferencingComponent* component = instance->GetComponent<ReferencingComponent>();
		EXPECT_TRUE(component->_loadedWhenConstructed);
		EXPECT_FALSE(component->_softLoadedWhenConstructed);
		EXPECT_TRUE(component->_mandatoryPrefab.IsLoaded());
		EXPECT_NE(scene->Instantiate(component->_mandatoryPrefab), nullptr);
		EXPECT_EQ(ReferencedResource::_loadedCount, 2);
	}

	// Loaded when instantiated, then kept by the reference
	TEST_F(ReferenceLoadingTest, InstantiateFromASoftReference)
	{
		Document document;
		WriteEntity(document, Cook(), Cook());

		World  world;
		Scene* scene = DefaultAllocator::GetInstance().New<Scene>();
		world.AddScene(scene);
		Entity* parent = scene->CreateEntity("Parent");

		SoftResourceRef<PrefabResource> prefab;
		EXPECT_EQ(scene->Instantiate(prefab), nullptr); // Not set: an error
		prefab.SetUid(Cook("Entities", document));
		EXPECT_FALSE(prefab.IsLoaded());
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);

		Entity* instance = scene->Instantiate(prefab, parent);
		ASSERT_NE(instance, nullptr);
		EXPECT_EQ(instance->GetParent(), parent);
		EXPECT_TRUE(prefab.IsLoaded());
		EXPECT_TRUE(instance->GetComponent<ReferencingComponent>()->_loadedWhenConstructed);

		Entity* placed = scene->Instantiate(prefab, Vector2(5.0f, 6.0f));
		ASSERT_NE(placed, nullptr);
		EXPECT_EQ(placed->GetComponent<Node2dComponent>()->GetPosition(), Vector2(5.0f, 6.0f));
		EXPECT_EQ(ReferencedResource::_loadedCount, 1);
	}

	// A prefab spawning itself: an error (a SoftResourceRef is needed), but it is loaded, its instances have it, and it doesn't keep itself
	TEST_F(ReferenceLoadingTest, PrefabReferencingItself)
	{
		const UID uid = UID::GenerateUID();
		Document  document;
		WriteEntity(document, Cook(), Cook(), uid);
		Cook("Entities", document, uid);

		ResourceHandle<PrefabResource> prefab = ResourceManager::GetInstance()->GetResource<PrefabResource>(uid);
		ASSERT_NE(prefab, nullptr);
		{
			World  world;
			Scene* scene = DefaultAllocator::GetInstance().New<Scene>();
			world.AddScene(scene);
			Entity* instance = scene->Instantiate(prefab);
			ASSERT_NE(instance, nullptr);
			EXPECT_TRUE(instance->GetComponent<ReferencingComponent>()->_mandatoryPrefab.IsLoaded());
		}
		EXPECT_EQ(ReferencedResource::_aliveCount, 1);
		prefab.Reset();
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);
	}

	// An instance of a prefab that can't be loaded: an error, the scene isn't loaded
	TEST_F(ReferenceLoadingTest, InstanceOfAMissingPrefab)
	{
		Document      document;
		DocumentNode& entityNode = document.GetRootNode().AddChild("Entities").AddChild("");
		entityNode.AddChild("_localId").SetInteger(1);
		DocumentNode& instanceNode = entityNode.AddChild("PrefabInstance");
		UID           missing = UID::GenerateUID();
		Serializer::Serialize(missing, instanceNode.AddChild("UID"));
		instanceNode.AddChild("Overrides").SetType(DocumentNode::Type::Array);

		Scene scene;
		EXPECT_FALSE(scene.DeserializeFromDocument(document.GetRootNode()));
	}

	// In a prefab: it isn't loaded either
	TEST_F(ReferenceLoadingTest, InstanceOfAMissingPrefabInAPrefab)
	{
		Document      document;
		DocumentNode& entityNode = document.GetRootNode().AddChild("Entities").AddChild("");
		entityNode.AddChild("_localId").SetInteger(1);
		DocumentNode& instanceNode = entityNode.AddChild("PrefabInstance");
		UID           missing = UID::GenerateUID();
		Serializer::Serialize(missing, instanceNode.AddChild("UID"));
		instanceNode.AddChild("Overrides").SetType(DocumentNode::Type::Array);

		EXPECT_EQ(ResourceManager::GetInstance()->GetResource<PrefabResource>(Cook("Entities", document)), nullptr);
	}

	// The game goes on while the prefab is loaded, with what it references: nothing left to load when it is instantiated
	TEST_F(ReferenceLoadingTest, PreloadedWithTheirPrefab)
	{
		Document spawnedDocument;
		WriteEntity(spawnedDocument, Cook(), Cook());
		const UID spawned = Cook("Entities", spawnedDocument);
		Document  document;
		WriteEntity(document, Cook(), Cook(), spawned);
		SoftResourceRef<PrefabResource> prefab;
		prefab.SetUid(Cook("Entities", document));

		World  world;
		Scene* scene = DefaultAllocator::GetInstance().New<Scene>();
		world.AddScene(scene);
		prefab.Preload();
		ASSERT_TRUE(RunFramesUntil([&prefab]() { return prefab.IsLoading() == false; }));
		ASSERT_TRUE(prefab.IsLoaded());
		EXPECT_EQ(ReferencedResource::_loadedCount, 2);

		Entity* instance = scene->Instantiate(prefab);
		ASSERT_NE(instance, nullptr);
		ReferencingComponent* component = instance->GetComponent<ReferencingComponent>();
		EXPECT_TRUE(component->_loadedWhenConstructed);
		EXPECT_FALSE(component->_softLoadedWhenConstructed);
		EXPECT_TRUE(component->_mandatoryPrefab.IsLoaded());
		EXPECT_EQ(ReferencedResource::_loadedCount, 2);

		// Its instance keeps it
		prefab.Release();
		EXPECT_FALSE(prefab.IsLoaded());
		ResourceManager::GetInstance()->DestroyReleasedResources();
		EXPECT_EQ(ReferencedResource::_aliveCount, 2);
		scene->DestroyEntity(instance);
		ResourceManager::GetInstance()->DestroyReleasedResources();
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);
	}

	// Nothing left to load once it is activated
	TEST_F(ReferenceLoadingTest, ThoseOfWhatIsInactiveToo)
	{
		Document document;
		{
			Scene scene;
			auto  create = [&scene](const UID& uid)
			{
				Entity* entity = scene.CreateEntity("Entity");
				entity->AddComponent<ReferencingComponent>()->_mandatory.SetUid(uid);
				return entity;
			};
			Entity* inactive = create(Cook());
			inactive->SetActive(false);
			create(Cook())->SetParent(inactive);
			create(Cook())->GetComponent<ReferencingComponent>()->SetEnabled(false);
			ASSERT_TRUE(scene.SerializeInDocument(document.GetRootNode()));
		}
		ASSERT_EQ(ReferencedResource::_aliveCount, 0);

		Scene scene;
		ASSERT_TRUE(scene.DeserializeFromDocument(document.GetRootNode()));
		EXPECT_EQ(ReferencedResource::_aliveCount, 3);
	}

	TEST_F(ReferenceLoadingTest, WithTheirDataItem)
	{
		Document document;
		{
			ReferencingData data;
			data._mandatory.SetUid(Cook());
			data._soft.SetUid(Cook());
			ASSERT_TRUE(Serializer::SerializeWithType(data, document.GetRootNode()));
		}
		ASSERT_EQ(ReferencedResource::_aliveCount, 0);

		DataItemRef<ReferencingData> item;
		item.SetUid(Cook("Settings", document));
		EXPECT_EQ(ReferencedResource::_aliveCount, 1);
		ASSERT_NE(item.Get(), nullptr);
		EXPECT_TRUE(item.Get()->_mandatory.IsLoaded());
		EXPECT_FALSE(item.Get()->_soft.IsLoaded());
	}

	TEST_F(ReferenceLoadingTest, WithTheirDataTable)
	{
		// As DataTableCooker writes it
		const RttiType rowType = ReferencingData::GetReflectionDescriptor().GetType();
		const uint32_t rowCount = 1;
		const uint64_t keyHash = Hash::ComputeXxh3_64(std::string_view("Key"));
		const uint32_t rowIndex = 0;
		MemoryStream   stream;
		stream.Write(&rowType, sizeof(rowType));
		stream.Write(&rowCount, sizeof(rowCount));
		stream.Write(&keyHash, sizeof(keyHash));
		stream.Write(&rowIndex, sizeof(rowIndex));
		{
			ReferencingData row;
			row._mandatory.SetUid(Cook());
			row._soft.SetUid(Cook());
			Document document;
			ASSERT_TRUE(Serializer::Serialize(row, document.GetRootNode().AddChild("Rows").AddChild("")));
			DocumentWriterJson writer;
			writer.Write(document, stream);
		}
		ASSERT_EQ(ReferencedResource::_aliveCount, 0);
		stream.Seek(0, Stream::SeekOrigin::Begin);
		ResourceContainer container;
		container.SetDataBlock("Settings", stream, false);

		ResourceHandle<DataTableResource> table = _resources.Load<DataTableResource>(container);
		ASSERT_NE(table, nullptr);
		EXPECT_EQ(ReferencedResource::_aliveCount, 1);
		const ReferencingData* rows = table->GetRows<ReferencingData>();
		EXPECT_TRUE(rows[0]._mandatory.IsLoaded());
		EXPECT_FALSE(rows[0]._soft.IsLoaded());
		table.Reset();
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);
	}
}
