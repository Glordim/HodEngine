#include <gtest/gtest.h>

#include <HodEngine/Game/Component.hpp>
#include <HodEngine/Game/ComponentFactory.hpp>
#include <HodEngine/Game/Components/Node2dComponent.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/PrefabResource.hpp>
#include <HodEngine/Game/RequiredComponent.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/SceneSerializer.hpp>
#include <HodEngine/Game/World.hpp>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Stream/MemoryStream.hpp>
#include <HodEngine/GameSystems/Resource/ResourceContainer.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>

#include <memory>

namespace hod::instantiate_tests
{
	/// @brief What its entity is like in its OnAwake
	class SpawnedComponent : public Component
	{
		REFLECTED_CLASS(SpawnedComponent, Component)

	public:
		void OnAwake() override
		{
			++_awakeCount;
			_awakeParent = GetOwner()->GetParent();
			_awakePosition = _node2d->GetPosition();
			_awakeWorldPosition = _node2d->GetWorldMatrix().GetTranslation();
			_awakePrefab = GetOwner()->GetPrefabResource();
		}

		uint32_t                        _awakeCount = 0;
		Entity*                         _awakeParent = nullptr;
		Vector2                         _awakePosition;
		Vector2                         _awakeWorldPosition;
		std::shared_ptr<PrefabResource> _awakePrefab;

	private:
		RequiredComponent<Node2dComponent> _node2d;
	};

	DESCRIBE_REFLECTED_CLASS(SpawnedComponent)
	{
		HOD_REQUIRED_COMPONENT(_node2d);
	}

	class InstantiateTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			ComponentFactory::CreateInstance();
			ComponentFactory::GetInstance()->Register<Node2dComponent>();
			ComponentFactory::GetInstance()->Register<SpawnedComponent>();
			_world.Play();
			_scene = DefaultAllocator::GetInstance().New<Scene>();
			_world.AddScene(_scene);

			_source = DefaultAllocator::GetInstance().New<Entity>("Source");
			_source->AddComponent<Node2dComponent>()->SetPosition(Vector2(1.0f, 2.0f));
			_source->AddComponent<SpawnedComponent>();
		}

		void TearDown() override
		{
			DefaultAllocator::GetInstance().Delete(_source);
			ComponentFactory::DestroyInstance();
		}

		/// @brief A prefab of the source, as cooked
		std::shared_ptr<PrefabResource> MakePrefab()
		{
			Document        document;
			uint64_t        nextLocalId = 1;
			SceneSerializer serializer;
			document.GetRootNode().AddChild("Name").SetString("Source");
			serializer.SerializeEntity(_source, true, document.GetRootNode().AddChild("Entities"), nextLocalId);
			document.GetRootNode().AddChild("NextLocalId").SetUInt64(nextLocalId);

			DocumentWriterJson writer;
			writer.Write(document, _stream);
			_stream.Seek(0, Stream::SeekOrigin::Begin);

			ResourceContainer container;
			container.SetDataBlock("Entities", _stream, false);

			std::shared_ptr<PrefabResource> prefab = std::make_shared<PrefabResource>();
			prefab->SetUid(UID::GenerateUID());
			return prefab->Initialize(container) ? prefab : nullptr;
		}

		World        _world;
		Scene*       _scene = nullptr;
		Entity*      _source = nullptr;
		MemoryStream _stream;
	};

	TEST_F(InstantiateTest, KeepsTheSourcePositionByDefault)
	{
		Entity* instance = _scene->Instantiate(_source);
		ASSERT_NE(instance, nullptr);
		EXPECT_EQ(instance->GetComponent<SpawnedComponent>()->_awakePosition, Vector2(1.0f, 2.0f));
	}

	// At its position, in its parent's space, before its OnAwake
	TEST_F(InstantiateTest, AtAPositionBeforeItsAwake)
	{
		Entity* root = _scene->Instantiate(_source, Vector2(5.0f, 6.0f));
		ASSERT_NE(root, nullptr);
		SpawnedComponent* spawned = root->GetComponent<SpawnedComponent>();
		EXPECT_EQ(spawned->_awakeCount, 1u);
		EXPECT_EQ(spawned->_awakeParent, nullptr);
		EXPECT_EQ(spawned->_awakePosition, Vector2(5.0f, 6.0f));
		EXPECT_EQ(_source->GetComponent<Node2dComponent>()->GetPosition(), Vector2(1.0f, 2.0f));

		Entity* parent = _scene->CreateEntity("Parent");
		parent->AddComponent<Node2dComponent>()->SetPosition(Vector2(10.0f, 0.0f));
		Entity* child = _scene->Instantiate(_source, Vector2(5.0f, 6.0f), parent);
		ASSERT_NE(child, nullptr);
		spawned = child->GetComponent<SpawnedComponent>();
		EXPECT_EQ(spawned->_awakeCount, 1u);
		EXPECT_EQ(spawned->_awakeParent, parent);
		EXPECT_EQ(spawned->_awakePosition, Vector2(5.0f, 6.0f));
		EXPECT_EQ(spawned->_awakeWorldPosition, Vector2(15.0f, 6.0f));
	}

	// Nothing to place: an error, the instance there anyway
	TEST_F(InstantiateTest, AtAPositionWithoutANode)
	{
		Entity* source = DefaultAllocator::GetInstance().New<Entity>("NoNode");
		Entity* instance = _scene->Instantiate(source, Vector2(5.0f, 6.0f));
		ASSERT_NE(instance, nullptr);
		EXPECT_EQ(instance->GetInternalState(), Entity::InternalState::Started);
		DefaultAllocator::GetInstance().Delete(source);
	}

	// The instance knows its prefab from its OnAwake
	TEST_F(InstantiateTest, FromAPrefabReference)
	{
		std::shared_ptr<PrefabResource> prefab = MakePrefab();
		ASSERT_NE(prefab, nullptr);
		ResourceRef<PrefabResource> reference;
		reference.SetUid(prefab->GetUid());
		static_cast<ResourceRefBase&>(reference) = std::weak_ptr<Resource>(prefab); // Resolved, without a ResourceManager

		Entity* parent = _scene->CreateEntity("Parent");
		Entity* instance = _scene->Instantiate(reference, parent);
		ASSERT_NE(instance, nullptr);
		SpawnedComponent* spawned = instance->GetComponent<SpawnedComponent>();
		EXPECT_EQ(spawned->_awakeParent, parent);
		EXPECT_EQ(spawned->_awakePosition, Vector2(1.0f, 2.0f));
		EXPECT_EQ(spawned->_awakePrefab, prefab);
		EXPECT_EQ(instance->GetLocalId(), 0u);

		Entity* placed = _scene->Instantiate(reference, Vector2(5.0f, 6.0f));
		ASSERT_NE(placed, nullptr);
		EXPECT_EQ(placed->GetComponent<SpawnedComponent>()->_awakePosition, Vector2(5.0f, 6.0f));
	}

	// Not set in the editor: an error, nothing instantiated
	TEST_F(InstantiateTest, FromNoPrefab)
	{
		ResourceRef<PrefabResource> reference;
		EXPECT_EQ(_scene->Instantiate(reference), nullptr);
		EXPECT_EQ(_scene->Instantiate(reference, Vector2(5.0f, 6.0f)), nullptr);
		EXPECT_TRUE(_scene->GetEntities().empty());
	}
}
