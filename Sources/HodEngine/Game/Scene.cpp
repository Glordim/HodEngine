#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/Entity.hpp"
#include "HodEngine/Game/Prefab.hpp"
#include "HodEngine/Game/PrefabResource.hpp"
#include "HodEngine/Game/PrefabUtility.hpp"
#include "HodEngine/Game/Scene.hpp"
#include "HodEngine/Game/SceneSerializer.hpp"
#include "HodEngine/Game/World.hpp"

#include "HodEngine/Game/Component.hpp"
#include "HodEngine/Game/ComponentFactory.hpp"
#include "HodEngine/Game/Components/Node2dComponent.hpp"
#include "HodEngine/Game/Components/NodeComponent.hpp"
#include "HodEngine/Game/WeakComponent.hpp"

#include "HodEngine/Math/Color.hpp"
#include "HodEngine/Core/Assert.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/Reflection/ReflectionHelper.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCustomSerialization.hpp"
#include "HodEngine/Core/Serialization/Serializer.hpp"

#include "HodEngine/GameSystems/Resource/ResourceManager.hpp"
#include "HodEngine/GameSystems/Resource/ResourceRef.hpp"

#include "HodEngine/Core/Vector.hpp"
#include <algorithm>
#include <unordered_map>

namespace hod::inline game
{
	DESCRIBE_REFLECTED_CLASS(Scene)
	{
		HOD_TRAIT(ReflectionTraitCustomSerialization,
			[](const void* instance, DocumentNode& documentNode) { return const_cast<Scene*>(static_cast<const Scene*>(instance))->SerializeInDocument(documentNode); },
			[](void* instance, const DocumentNode& documentNode) { return static_cast<Scene*>(instance)->DeserializeFromDocument(documentNode); });
	}

	/// @brief
	Scene::Scene()
	{
		_world = nullptr; // World::GetInstance(); // TODO MultiWorld support
	}

	Scene::~Scene()
	{
		DestroyEntities();
	}

	namespace
	{
		/// @brief The roots among the entities of entitiesNode (written by SceneSerializer::SerializeEntity), in the document's order:
		/// the deserialized entities come unordered, the roots are found back in the document by their local id
		Vector<Entity*> OrderRootsLikeDocument(const DocumentNode& entitiesNode, const Vector<Entity*>& unorderedRoots)
		{
			Vector<Entity*> roots;
			for (const DocumentNode* entityNode = entitiesNode.GetFirstChild(); entityNode != nullptr; entityNode = entityNode->GetNextSibling())
			{
				const DocumentNode* localIdNode = entityNode->GetChild("_localId");
				if (localIdNode == nullptr)
				{
					continue;
				}
				uint64_t localId = localIdNode->GetUInt64();
				for (Entity* root : unorderedRoots)
				{
					if (root->GetLocalId() == localId && std::find(roots.Begin(), roots.End(), root) == roots.End())
					{
						roots.push_back(root);
						break;
					}
				}
			}
			for (Entity* root : unorderedRoots)
			{
				if (std::find(roots.Begin(), roots.End(), root) == roots.End())
				{
					roots.push_back(root);
				}
			}
			return roots;
		}
	}

	/// @brief
	void Scene::DestroyEntities()
	{
		if (_world != nullptr)
		{
			DestructEntities(); // Out of a world nothing is constructed (see World::RemoveScene), the references may be invalidated already
		}

		_rootEntities.Clear(); // Not kept up to date while deleted (their parents may be deleted first)
		for (const auto& entityPair : _entities)
		{
			DefaultAllocator::GetInstance().Delete(entityPair.second);
		}
		_entities.clear();
	}

	/// @brief
	void Scene::InvalidateWeakReferences()
	{
		Assert(_world == nullptr);
		for (const std::pair<const uint64_t, Entity*>& entityPair : _entities)
		{
			for (Component* component : entityPair.second->GetComponents())
			{
				component->InvalidateWeakReferences();
			}
			entityPair.second->InvalidateWeakReferences();
		}
	}

	/// @brief
	/// @return
	Vector<Entity*> Scene::GetRootEntities() const
	{
		return _rootEntities;
	}

	/// @brief
	/// @param entity
	void Scene::AddRoot(Entity* entity)
	{
		if (std::find(_rootEntities.Begin(), _rootEntities.End(), entity) == _rootEntities.End())
		{
			_rootEntities.PushBack(entity);
		}
	}

	/// @brief
	/// @param entity
	void Scene::RemoveRoot(Entity* entity)
	{
		auto it = std::find(_rootEntities.Begin(), _rootEntities.End(), entity);
		if (it != _rootEntities.End())
		{
			_rootEntities.Erase(it);
		}
	}

	/// @brief
	/// @param entity
	/// @return
	uint32_t Scene::GetRootIndex(const Entity* entity) const
	{
		for (uint32_t index = 0; index < _rootEntities.Size(); ++index)
		{
			if (_rootEntities[index] == entity)
			{
				return index;
			}
		}
		return 0;
	}

	/// @brief Same as Entity::SetSiblingIndex, among the roots
	/// @param entity
	/// @param index
	void Scene::SetRootIndex(Entity* entity, uint32_t index)
	{
		auto it = std::find(_rootEntities.Begin(), _rootEntities.End(), entity);
		if (it == _rootEntities.End())
		{
			return;
		}
		_rootEntities.Erase(it);
		index = Min(index, static_cast<uint32_t>(_rootEntities.Size()));
		_rootEntities.Insert(_rootEntities.Begin() + index, entity);
	}

	/// @brief
	/// @param roots
	void Scene::MoveRootsToEnd(const Vector<Entity*>& roots)
	{
		for (Entity* root : roots)
		{
			RemoveRoot(root);
		}
		for (Entity* root : roots)
		{
			_rootEntities.PushBack(root);
		}
	}

	/// @brief
	/// @param name
	void Scene::SetName(const std::string_view& name)
	{
		_name = name;
	}

	/// @brief
	/// @return
	const String& Scene::GetName() const
	{
		return _name;
	}

	/// @brief
	/// @param documentNode
	bool Scene::SerializeInDocument(DocumentNode& documentNode)
	{
		documentNode.AddChild("Name").SetString(_name);
		DocumentNode& entitiesNode = documentNode.AddChild("Entities");

		// The same state written the same way (the editor's undo compares them): the roots in their order, given their ids first
		Vector<Entity*> roots = GetRootEntities();
		for (Entity* root : roots)
		{
			if (root->GetLocalId() == 0)
			{
				root->SetLocalId(_nextLocalId++);
			}
		}

		for (Entity* root : roots)
		{
			SceneSerializer sceneSerializer;
			if (sceneSerializer.SerializeEntity(root, true, entitiesNode, _nextLocalId) == false)
			{
				return false;
			}
		}

		documentNode.AddChild("NextLocalId").SetInteger(_nextLocalId);

		return true;
	}

	/// @brief
	/// @param documentNode
	bool Scene::DeserializeFromDocument(const DocumentNode& documentNode)
	{
		return Deserialize(documentNode, nullptr);
	}

	/// @brief
	/// @param documentNode
	/// @param mandatoryReferences
	/// @return
	bool Scene::DeserializeFromDocument(const DocumentNode& documentNode, Vector<const ResourceRefBase*>& mandatoryReferences)
	{
		Assert(_world == nullptr); // Its components would be constructed before their references are loaded
		return Deserialize(documentNode, &mandatoryReferences);
	}

	/// @brief
	/// @param documentNode
	/// @param mandatoryReferences
	/// @return
	bool Scene::Deserialize(const DocumentNode& documentNode, Vector<const ResourceRefBase*>* mandatoryReferences)
	{
		const DocumentNode* nameNode = documentNode.GetChild("Name");
		if (nameNode != nullptr)
		{
			_name = nameNode->GetString();
		}

		const DocumentNode* nextLocalIdNode = documentNode.GetChild("NextLocalId");
		if (nextLocalIdNode != nullptr)
		{
			_nextLocalId = nextLocalIdNode->GetUInt64();
		}

		const DocumentNode* entitiesNode = documentNode.GetChild("Entities");
		SceneSerializer       sceneSerializer;
		if (sceneSerializer.Deserialize(*entitiesNode) == false)
		{
			return false;
		}
		if (mandatoryReferences != nullptr)
		{
			sceneSerializer.CollectReferences(*mandatoryReferences, ReferenceFilter::Mandatory);
		}
		else
		{
			sceneSerializer.LoadMandatoryReferences();
		}

		Vector<Entity*> unorderedRoots;
		for (Entity* entity : sceneSerializer.GetEntities())
		{
			_entities.emplace(entity->GetInstanceId(), entity);
			entity->SetScene(this);
			if (entity->GetParent() == nullptr)
			{
				unorderedRoots.PushBack(entity);
			}
		}
		MoveRootsToEnd(OrderRootsLikeDocument(*entitiesNode, unorderedRoots));

		ProcessActivation(); // In a world: loaded as one batch

		return true;
	}

	/// @brief
	/// @return
	const std::unordered_map<uint64_t, Entity*>& Scene::GetEntities() const
	{
		return _entities;
	}

	/// @brief
	/// @param name
	/// @return
	Entity* Scene::CreateEntity(const std::string_view& name)
	{
		Entity* entity = DefaultAllocator::GetInstance().New<Entity>(name);
		_entities.emplace(entity->GetInstanceId(), entity);

		entity->SetScene(this);

		entity->ProcessActivation();

		return entity;
	}

	/// @brief
	/// @param entity
	void Scene::DestroyEntity(Entity* entity)
	{
		if (_entities.find(entity->GetInstanceId()) == _entities.end())
		{
			return;
		}

		entity->Destruct(); // Its subtree, out of effect first

		Vector<Entity*> subtree;
		subtree.PushBack(entity);
		for (uint32_t index = 0; index < subtree.Size(); ++index)
		{
			for (Entity* child : subtree[index]->GetChildren())
			{
				subtree.PushBack(child);
			}
		}

		entity->SetParent(WeakEntity(nullptr)); // Out of its parent's children
		for (Entity* destroyed : subtree)
		{
			_entities.erase(destroyed->GetInstanceId());
		}
		for (uint32_t index = subtree.Size(); index > 0; --index)
		{
			DefaultAllocator::GetInstance().Delete(subtree[index - 1]); // Its children first: they still have their parent
		}
	}

	/// @brief
	/// @param entityId
	/// @return
	Entity* Scene::FindEntity(uint64_t entityId)
	{
		auto it = _entities.find(entityId);
		if (it != _entities.end())
		{
			return it->second;
		}
		return nullptr;
	}

	/// @brief
	void Scene::ProcessActivation()
	{
		if (_world == nullptr)
		{
			return;
		}

		for (const auto& entityPair : _entities)
		{
			Entity* entity = entityPair.second;
			if (entity->GetParent() == nullptr)
			{
				entity->Construct();
			}
		}

		for (const auto& entityPair : _entities)
		{
			Entity* entity = entityPair.second;
			if (entity->GetParent() == nullptr)
			{
				if (entity->GetActive())
				{
					entity->Activate();
				}
				else
				{
					entity->Disable();
					entity->Deactivate();
				}
			}
		}

		if (GetWorld()->IsPlaying() == false)
		{
			return;
		}

		// Play: each step for all the roots before the next
		ProcessPlayStep(PlayStep::Awake);
		ProcessPlayStep(PlayStep::Enable);
		ProcessPlayStep(PlayStep::Start);
	}

	void Scene::ProcessPlayStep(PlayStep step)
	{
		Vector<Entity*> roots;
		for (const auto& entityPair : _entities)
		{
			if (entityPair.second->GetParent() == nullptr && entityPair.second->GetActive())
			{
				roots.PushBack(entityPair.second);
			}
		}
		for (Entity* root : roots)
		{
			switch (step)
			{
				case PlayStep::Awake: root->Awake(); break;
				case PlayStep::Enable: root->Enable(); break;
				case PlayStep::Start: root->Start(); break;
			}
		}
	}

	void Scene::DestructEntities()
	{
		Vector<Entity*> roots;
		for (const auto& entityPair : _entities)
		{
			if (entityPair.second->GetParent() == nullptr)
			{
				roots.PushBack(entityPair.second);
			}
		}

		for (Entity* root : roots)
		{
			root->Disable();
		}
		for (Entity* root : roots)
		{
			root->Deactivate();
		}
		for (Entity* root : roots)
		{
			root->Destruct();
		}
	}

	void Scene::ResetEntitiesLifecycle()
	{
		for (const auto& entityPair : _entities)
		{
			if (entityPair.second->GetParent() == nullptr)
			{
				entityPair.second->ResetLifecycle();
			}
		}
	}

	/// @brief
	void Scene::Update(float deltaTime)
	{
		for (auto entityPair : _entities)
		{
			for (Component* component : entityPair.second->GetComponents())
			{
				if (component->IsEnabledInHierarchy())
				{
					component->OnUpdate(deltaTime);
				}
			}
		}
	}

	/// @brief
	/// @param fixedDeltaTime
	void Scene::FixedUpdate(float fixedDeltaTime)
	{
		for (auto entityPair : _entities)
		{
			for (Component* component : entityPair.second->GetComponents())
			{
				if (component->IsEnabledInHierarchy())
				{
					component->OnFixedUpdate(fixedDeltaTime);
				}
			}
		}
	}

	/// @brief
	/// @return
	Scene* Scene::Clone()
	{
		Scene* clone = DefaultAllocator::GetInstance().New<Scene>();

		Document document;
		SerializeInDocument(document.GetRootNode());

		clone->DeserializeFromDocument(document.GetRootNode());
		return clone;
	}

	/// @brief
	/// @param prefab
	/// @param parent
	/// @return
	Entity* Scene::Instantiate(const ResourceRef<PrefabResource>& prefab, Entity* parent)
	{
		return InstantiatePrefab(prefab.GetResource(), nullptr, parent);
	}

	/// @brief
	/// @param prefab
	/// @param parent
	/// @return
	Entity* Scene::Instantiate(const SoftResourceRef<PrefabResource>& prefab, Entity* parent)
	{
		return InstantiatePrefab(prefab.GetResource(), nullptr, parent);
	}

	/// @brief
	/// @param prefabResource
	/// @param parent
	/// @return
	Entity* Scene::Instantiate(ResourceHandle<PrefabResource> prefabResource, Entity* parent)
	{
		return InstantiatePrefab(prefabResource, nullptr, parent);
	}

	/// @brief
	/// @param entity
	/// @param parent
	/// @return
	Entity* Scene::Instantiate(Entity* entity, Entity* parent)
	{
		Entity* instance = CopyEntity(entity);
		if (instance != nullptr)
		{
			PlaceAndActivate(instance, nullptr, parent);
		}
		return instance;
	}

	/// @brief
	/// @param prefab
	/// @param position
	/// @param parent
	/// @return
	Entity* Scene::Instantiate(const ResourceRef<PrefabResource>& prefab, const Vector2& position, Entity* parent)
	{
		return InstantiatePrefab(prefab.GetResource(), &position, parent);
	}

	/// @brief
	/// @param prefab
	/// @param position
	/// @param parent
	/// @return
	Entity* Scene::Instantiate(const SoftResourceRef<PrefabResource>& prefab, const Vector2& position, Entity* parent)
	{
		return InstantiatePrefab(prefab.GetResource(), &position, parent);
	}

	/// @brief
	/// @param prefabResource
	/// @param position
	/// @param parent
	/// @return
	Entity* Scene::Instantiate(ResourceHandle<PrefabResource> prefabResource, const Vector2& position, Entity* parent)
	{
		return InstantiatePrefab(prefabResource, &position, parent);
	}

	/// @brief
	/// @param entity
	/// @param position
	/// @param parent
	/// @return
	Entity* Scene::Instantiate(Entity* entity, const Vector2& position, Entity* parent)
	{
		Entity* instance = CopyEntity(entity);
		if (instance != nullptr)
		{
			PlaceAndActivate(instance, &position, parent);
		}
		return instance;
	}

	/// @brief
	/// @param prefabResource
	/// @param position
	/// @param parent
	/// @return
	Entity* Scene::InstantiatePrefab(const ResourceHandle<PrefabResource>& prefabResource, const Vector2* position, Entity* parent)
	{
		if (prefabResource == nullptr)
		{
			OUTPUT_ERROR("Scene '{}': no prefab to instantiate (a reference not set, or its asset not found)", _name);
			return nullptr;
		}

		Entity* instance = CopyEntity(prefabResource->GetPrefab().GetRootEntity());
		if (instance != nullptr)
		{
			instance->SetPrefabResource(prefabResource);
			instance->SetLocalId(0);
			PlaceAndActivate(instance, position, parent);
		}
		return instance;
	}

	/// @brief
	/// @param entity
	/// @return
	Entity* Scene::CopyEntity(Entity* entity)
	{
		if (entity == nullptr)
		{
			return nullptr;
		}

		Document        document;
		SceneSerializer sceneSerializer;
		sceneSerializer.SerializeEntity(entity, true, document.GetRootNode(), _nextLocalId);

		sceneSerializer.Deserialize(document.GetRootNode());
		sceneSerializer.LoadMandatoryReferences();

		Entity* copy = nullptr;

		for (Entity* copiedEntity : sceneSerializer.GetEntities())
		{
			_entities.emplace(copiedEntity->GetInstanceId(), copiedEntity);
			copiedEntity->SetScene(this);

			if (copy == nullptr && copiedEntity->GetParent() == nullptr)
			{
				copy = copiedEntity;
			}
		}

		if (copy != nullptr)
		{
			copy->SetPrefabResource(entity->GetPrefabResource());
		}
		return copy;
	}

	/// @brief
	/// @param entity
	/// @param position
	/// @param parent
	void Scene::PlaceAndActivate(Entity* entity, const Vector2* position, Entity* parent)
	{
		if (parent != nullptr)
		{
			entity->SetParent(parent);
		}
		if (position != nullptr)
		{
			if (Node2dComponent* node2d = entity->GetComponent<Node2dComponent>())
			{
				node2d->SetPosition(*position);
			}
			else
			{
				OUTPUT_ERROR("Scene '{}': '{}' instantiated at a position without a Node2dComponent, not placed", _name, entity->GetName());
			}
		}
		entity->ProcessActivation();
	}

	/// @brief
	/// @param entitiesNode
	/// @return
	Vector<Entity*> Scene::Instantiate(const DocumentNode& entitiesNode)
	{
		Vector<Entity*> roots;

		SceneSerializer sceneSerializer;
		if (sceneSerializer.Deserialize(entitiesNode) == false)
		{
			return roots;
		}
		sceneSerializer.LoadMandatoryReferences();

		Vector<Entity*> unorderedRoots;
		for (Entity* entity : sceneSerializer.GetEntities())
		{
			_entities.emplace(entity->GetInstanceId(), entity);
			entity->SetScene(this);
			if (entity->GetParent() == nullptr)
			{
				unorderedRoots.push_back(entity);
			}
		}

		roots = OrderRootsLikeDocument(entitiesNode, unorderedRoots);
		MoveRootsToEnd(roots);

		for (Entity* root : roots)
		{
			root->ProcessActivation();
		}
		return roots;
	}

	/// @brief
	/// @param world
	void Scene::SetWorld(World* world)
	{
		_world = world;
	}

	/// @brief
	/// @return
	World* Scene::GetWorld() const
	{
		return _world;
	}
}
