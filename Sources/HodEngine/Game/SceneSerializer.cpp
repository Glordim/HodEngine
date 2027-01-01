#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/SceneSerializer.hpp"

#include "HodEngine/Game/Component.hpp"
#include "HodEngine/Game/ComponentFactory.hpp"
#include "HodEngine/Game/Entity.hpp"
#include "HodEngine/Game/Prefab.hpp"
#include "HodEngine/Game/PrefabResource.hpp"
#include "HodEngine/Game/PrefabUtility.hpp"
#include "HodEngine/Game/WeakComponent.hpp"
#include "HodEngine/Game/WeakEntity.hpp"
#include "HodEngine/Game/Components/MissingComponent.hpp"

#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitNoSerialization.hpp"
#include "HodEngine/Core/Serialization/Serializer.hpp"

#include <HodEngine/GameSystems/Resource/ResourceManager.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>

#include <cstring>

namespace hod::inline game
{
	/// @brief
	/// @param entity
	/// @param withChildren
	/// @param entityNode
	/// @param nextLocalId
	/// @return
	bool SceneSerializer::SerializeEntity(Entity* entity, bool withChildren, DocumentNode& entitiesNode, uint64_t& nextLocalId)
	{
		(void)withChildren; // TODO

		if (entity->GetPrefabResource() != nullptr)
		{
			return SerializeEntityPrefab(entity, entitiesNode, nextLocalId);
		}
		else
		{
			return SerializeEntityRaw(entity, entitiesNode, nextLocalId);
		}
	}

	/// @brief
	/// @param entityNode
	/// @param entityNode
	/// @param nextLocalId
	/// @return
	bool SceneSerializer::SerializeEntityRaw(Entity* entity, DocumentNode& entitiesNode, uint64_t& nextLocalId)
	{
		DocumentNode& entityNode = entitiesNode.AddChild("");

		if (entity->GetLocalId() == 0)
		{
			entity->SetLocalId(nextLocalId);
			++nextLocalId;
		}
		for (Entity* childEntity : entity->GetChildren()) // TODO TMP !! Must be move in CustomEntitySerializationCallback (related to WeakEntity -> WeakPtr<Entity>)
		{
			if (childEntity && childEntity->GetLocalId() == 0)
			{
				childEntity->SetLocalId(nextLocalId);
				++nextLocalId;
			}
		}

		Serializer::Serialize(entity, entityNode);

		DocumentNode& componentsNode = entityNode.AddChild("Components");

		for (Component* component : entity->GetComponents())
		{
			DocumentNode& componentNode = componentsNode.AddChild("");
			if (component->GetLocalId() == 0)
			{
				component->SetLocalId(nextLocalId);
				++nextLocalId;
			}

			// Written back as it was loaded, its type and all (only its ids may have changed)
			if (component->GetReflectionDescriptorV().GetType() == MissingComponent::GetReflectionDescriptor().GetType())
			{
				componentNode.Copy(static_cast<MissingComponent*>(component)->GetData());
				componentNode.GetOrAddChild("_localId").SetInteger(component->GetLocalId());
				componentNode.GetOrAddChild("_enabled").SetBool(component->GetEnabled());
				continue;
			}

			componentNode.AddChild("MetaType").SetInteger(component->GetReflectionDescriptorV().GetType());
			if (Serializer::Serialize(
					component, componentNode,
					std::bind(&SceneSerializer::CustomComponentSerializationCallback, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3)) == false)
			{
				return false;
			}
		}

		for (Entity* child : entity->GetChildren())
		{
			if (SceneSerializer::SerializeEntity(child, true, entitiesNode, nextLocalId) == false)
			{
				return false;
			}
		}

		return true;
	}

	/// @brief
	/// @param entity
	/// @param entityNode
	/// @param nextLocalId
	/// @return
	bool SceneSerializer::SerializeEntityPrefab(Entity* entity, DocumentNode& entitiesNode, uint64_t& nextLocalId)
	{
		DocumentNode& entityNode = entitiesNode.AddChild("");

		if (entity->GetLocalId() == 0)
		{
			entity->SetLocalId(nextLocalId);
			++nextLocalId;
		}

		Serializer::SerializeVariable(entity->GetReflectionDescriptorV().FindProperty<ReflectionPropertyVariable>("_localId"), entity, entityNode);
		Serializer::SerializeObject(entity->GetReflectionDescriptorV().FindProperty<ReflectionPropertyObject>("_parent"), entity, entityNode, nullptr);

		DocumentNode& prefabInstance = entityNode.AddChild("PrefabInstance");
		UID             uid = entity->GetPrefabResource()->GetUid(); // TODO fix Serializa template lvalue
		Serializer::Serialize(uid, prefabInstance.AddChild("UID"));
		DocumentNode& overridesNode = prefabInstance.AddChild("Overrides");

		Vector<PrefabUtility::PrefabOverride> prefabOverrides;
		PrefabUtility::CollectPrefabOverride(entity, prefabOverrides);

		for (const PrefabUtility::PrefabOverride& override : prefabOverrides)
		{
			if (override._reflectionProperty->FindTrait<ReflectionTraitNoSerialization>() != nullptr)
			{
				continue;
			}

			if (override._type == PrefabUtility::PrefabOverride::Type::Entity && std::strcmp(override._reflectionProperty->GetName(), "_localId") == 0) // toto better way
			{
				continue;
			}

			DocumentNode& overrideNode = overridesNode.AddChild("");
			DocumentNode& overrideTargetNode = overrideNode.AddChild("Target");
			if (override._type == PrefabUtility::PrefabOverride::Type::Entity)
			{
				overrideTargetNode.AddChild("Type").SetInteger(static_cast<int64_t>(PrefabUtility::PrefabOverride::Type::Entity));
			}
			else // Component
			{
				overrideTargetNode.AddChild("Type").SetInteger(static_cast<int64_t>(PrefabUtility::PrefabOverride::Type::Component));
			}

			overrideTargetNode.AddChild("LocalIds").SetValues(ArrayView(override._target));

			// TODO can be an array of modifcations to mutalize target description
			DocumentNode& overrideModificationNode = overrideNode.AddChild("Modification");
			Serializer::SerializeVariable((ReflectionPropertyVariable*) override._reflectionProperty, override._effectiveInstanceAddr, overrideModificationNode, override._path);
		}

		return true;
	}

	/// @brief
	/// @param entitiesNode
	/// @return
	bool SceneSerializer::Deserialize(const DocumentNode& entitiesNode)
	{
		RequestPrefabs(entitiesNode);

		const DocumentNode* entityNode = entitiesNode.GetFirstChild();
		while (entityNode != nullptr)
		{
			if (DeserializeEntity(*entityNode) == false)
			{
				return false;
			}
			entityNode = entityNode->GetNextSibling();
		}

		for (auto& entityPair : _contextualEntityMap)
		{
			for (WeakEntity& child : entityPair.second->_children)
			{
				auto it = _contextualEntityMap.find(child.GetInstanceId());
				if (it != _contextualEntityMap.end())
				{
					child.SetPointer(it->second);
				}
			}
		}

		for (auto& entityPair : _contextualEntityMap)
		{
			uint64_t parentId = entityPair.second->_parent.GetInstanceId(); // Its id as read, not resolved yet
			if (parentId != 0)
			{
				auto it = _contextualEntityMap.find(parentId);
				if (it != _contextualEntityMap.end())
				{
					entityPair.second->SetParent(it->second);
				}
			}

			_totalEntities.push_back(entityPair.second);
		}
		for (auto& componentPair : _contextualComponentMap)
		{
			Vector<WeakEntity*> weakEntities;
			componentPair.second->GetReflectionDescriptorV().CollectObjectProperties(weakEntities, componentPair.second);
			for (WeakEntity* weakEntity : weakEntities)
			{
				uint64_t entityId = weakEntity->GetInstanceId();
				if (entityId != 0)
				{
					auto it = _contextualEntityMap.find(entityId);
					if (it != _contextualEntityMap.end())
					{
						weakEntity->SetPointer(it->second);
					}
				}
			}

			for (const std::pair<WeakComponentBase*, Vector<EntityComponentRoute>>& weakComponentToResolve : _weakComponentsToResolve)
			{
				const Vector<EntityComponentRoute>& routes = weakComponentToResolve.second;
				Entity*                             entity = nullptr;
				SceneSerializer*                    sceneSerializer = this;
				for (uint32_t i = 0; i < routes.Size(); ++i)
				{
					auto it = sceneSerializer->_contextualEntityMap.find(routes[i]._entityId);
					if (it != sceneSerializer->_contextualEntityMap.end())
					{
						entity = it->second;
						ResourceHandle<PrefabResource> prefabResource = entity->GetPrefabResource();
						if (prefabResource != nullptr)
						{
							sceneSerializer = nullptr;
						}
						else
						{
							// todo error ?
						}
					}
					else
					{
						// todo output error or better ? missing target can interest users
					}
				}

				if (entity != nullptr)
				{
					uint64_t componentId = routes.Back()._componentId;
					for (Component* component : entity->GetComponents())
					{
						if (component->GetLocalId() == componentId)
						{
							weakComponentToResolve.first->SetPointer(component);
							break;
						}
					}
				}
			}

			_totalComponent.push_back(componentPair.second);
		}

		return true;
	}

	/// @brief Not by Deserialize: once the overrides of the prefab instances are read too
	void SceneSerializer::LoadMandatoryReferences()
	{
		Vector<const ResourceRefBase*> references;
		CollectReferences(references, ReferenceFilter::Mandatory);
		ResourceRefBase::LoadMandatory(references);
	}

	/// @brief
	/// @param references
	/// @param filter
	void SceneSerializer::CollectReferences(Vector<const ResourceRefBase*>& references, ReferenceFilter filter) const
	{
		for (Component* component : _totalComponent)
		{
			ResourceRefBase::CollectReferences(component->GetReflectionDescriptorV(), component, references, filter);
		}
	}

	/// @brief
	/// @param entitiesNode
	void SceneSerializer::RequestPrefabs(const DocumentNode& entitiesNode)
	{
		Vector<UID> prefabs;
		CollectPrefabs(entitiesNode, prefabs);
		for (const UID& uid : prefabs)
		{
			if (_prefabRequests.find(uid) == _prefabRequests.end())
			{
				_prefabRequests.emplace(uid, ResourceManager::GetInstance()->Request(PrefabResource::GetReflectionDescriptor(), uid, ResourceRequest::Priority::Needed));
			}
		}
	}

	/// @brief
	/// @param entitiesNode
	/// @param prefabs
	void SceneSerializer::CollectPrefabs(const DocumentNode& entitiesNode, Vector<UID>& prefabs)
	{
		for (const DocumentNode* entityNode = entitiesNode.GetFirstChild(); entityNode != nullptr; entityNode = entityNode->GetNextSibling())
		{
			const DocumentNode* prefabInstanceNode = entityNode->GetChild("PrefabInstance");
			const DocumentNode* uidNode = (prefabInstanceNode != nullptr) ? prefabInstanceNode->GetChild("UID") : nullptr;
			if (uidNode == nullptr)
			{
				continue;
			}

			UID uid;
			Serializer::Deserialize(uid, *uidNode);
			bool known = false;
			for (const UID& prefab : prefabs)
			{
				known |= (prefab == uid);
			}
			if (known == false)
			{
				prefabs.PushBack(uid);
			}
		}
	}

	/// @brief
	/// @param entityNode
	/// @return
	bool SceneSerializer::DeserializeEntity(const DocumentNode& entityNode)
	{
		const DocumentNode* prefabInstanceNode = entityNode.GetChild("PrefabInstance");
		if (prefabInstanceNode != nullptr)
		{
			return DeserializeEntityPrefab(entityNode);
		}
		else
		{
			return DeserializeEntityRaw(entityNode);
		}
	}

	/// @brief
	/// @param entityNode
	/// @return
	bool SceneSerializer::DeserializeEntityRaw(const DocumentNode& entityNode)
	{
		Entity*           entity = DefaultAllocator::GetInstance().New<Entity>("");
		ComponentFactory* componentFactory = ComponentFactory::GetInstance();

		Serializer::Deserialize(*entity, entityNode);

		const DocumentNode* componentsNode = entityNode.GetChild("Components");
		const DocumentNode* componentNode = componentsNode->GetFirstChild();
		while (componentNode != nullptr)
		{
			RttiType RttiType = componentNode->GetChild("MetaType")->GetUInt64();

			auto it = componentFactory->GetAllDescriptors().find(RttiType);
			if (it != componentFactory->GetAllDescriptors().end())
			{
				const ReflectionDescriptor& componentDescriptor = *it->second;
				Component*                  component = entity->AddComponentWithoutRequirements(componentDescriptor); // as written
				if (Serializer::Deserialize(componentDescriptor, component, *componentNode,
				                            std::bind(&SceneSerializer::CustomComponentDeserializationCallback, this, std::placeholders::_1, std::placeholders::_2,
				                                      std::placeholders::_3)) == false) // todo lvalue...
				{
					return false;
				}

				if (_contextualComponentMap.try_emplace(component->GetLocalId(), component).second == false)
				{
					OUTPUT_ERROR("SceneSerializer::DeserializeEntityRaw: LocalId already exist !");
					return false;
				}
			}
			else
			{
				// Its module is disabled or gone: kept as it is (see MissingComponent)
				OUTPUT_WARNING("SceneSerializer: unknown component type {} on the entity '{}', kept as a MissingComponent (is its module disabled?)", RttiType,
				               entity->GetName());
				MissingComponent* component = static_cast<MissingComponent*>(entity->AddComponentWithoutRequirements(MissingComponent::GetReflectionDescriptor()));
				Serializer::Deserialize(MissingComponent::GetReflectionDescriptor(), component, *componentNode); // Its ids
				component->SetData(*componentNode);

				if (_contextualComponentMap.try_emplace(component->GetLocalId(), component).second == false)
				{
					OUTPUT_ERROR("SceneSerializer::DeserializeEntityRaw: LocalId already exist !");
					return false;
				}
			}

			componentNode = componentNode->GetNextSibling();
		}
		entity->AddMissingRequiredComponents();

		if (_contextualEntityMap.try_emplace(entity->GetLocalId(), entity).second == false)
		{
			OUTPUT_ERROR("SceneSerializer::DeserializeEntityRaw: LocalId already exist !");
			return false;
		}

		return true;
	}

	/// @brief
	/// @param entityNode
	/// @return
	bool SceneSerializer::DeserializeEntityPrefab(const DocumentNode& entityNode)
	{
		const DocumentNode* prefabInstanceNode = entityNode.GetChild("PrefabInstance");
		if (prefabInstanceNode == nullptr)
		{
			assert(false);
			return false;
		}

		UID uid;
		Serializer::Deserialize(uid, *prefabInstanceNode->GetChild("UID"));

		ResourceHandle<PrefabResource> prefabResource = ResourceHandle<PrefabResource>::StaticCast(_prefabRequests[uid].Wait()); // See RequestPrefabs
		if (prefabResource == nullptr)
		{
			OUTPUT_ERROR("SceneSerializer: the prefab {} of an instance can't be loaded", uid.ToString());
			return false;
		}
		const DocumentNode* prefabEntitiesNode = prefabResource->GetDocument().GetRootNode().GetChild("Entities");

		SceneSerializer sceneSerializer;
		if (sceneSerializer.Deserialize(*prefabEntitiesNode) == false)
		{
			return false;
		}

		const DocumentNode* overridesNode = prefabInstanceNode->GetChild("Overrides");
		const DocumentNode* overrideNode = overridesNode->GetFirstChild();
		while (overrideNode != nullptr)
		{
			const DocumentNode* targetNode = overrideNode->GetChild("Target");
			const DocumentNode* modificationsNode = overrideNode->GetChild("Modification");
			if (targetNode != nullptr && modificationsNode != nullptr)
			{
				const DocumentNode* typeNode = targetNode->GetChild("Type");
				const DocumentNode* localIdsNode = targetNode->GetChild("LocalIds");
				if (typeNode != nullptr && localIdsNode != nullptr)
				{
					PrefabUtility::PrefabOverride::Type type = static_cast<PrefabUtility::PrefabOverride::Type>(typeNode->GetInt64());

					const DocumentNode* localIdNode = localIdsNode->GetFirstChild();
					uint64_t              localId = localIdNode->GetUInt64();

					if (type == PrefabUtility::PrefabOverride::Type::Entity)
					{
						auto it = sceneSerializer._contextualEntityMap.find(localId);
						if (it != sceneSerializer._contextualEntityMap.end())
						{
							Entity* entity = it->second;
							Serializer::Deserialize(*entity, *modificationsNode);
						}
					}
					else // Components
					{
						auto it = sceneSerializer._contextualComponentMap.find(localId);
						if (it != sceneSerializer._contextualComponentMap.end())
						{
							Component*            component = it->second;
							const DocumentNode* modificationNode = modificationsNode->GetFirstChild();
							while (modificationNode != nullptr)
							{
								Serializer::DeserializeWithPath(modificationNode->GetName(), *component, *modificationsNode);
								modificationNode = modificationNode->GetNextSibling();
							}
							// Serializer::Deserialize(*component.get(), *modificationsNode);
						}
					}
				}
			}

			// todo move in Instiate, here entity/component search has a heavy cost, searching during instiate will be better

			overrideNode = overrideNode->GetNextSibling();
		}

		Entity* rootEntity = nullptr;

		for (Entity* entity : sceneSerializer._totalEntities)
		{
			if (rootEntity == nullptr && entity->GetParent() == nullptr)
			{
				rootEntity = entity;
			}
			else
			{
				_totalEntities.push_back(entity);
			}
		}

		for (Component* component : sceneSerializer._totalComponent)
		{
			_totalComponent.push_back(component);
		}

		rootEntity->SetPrefabResource(prefabResource);
		Serializer::DeserializeVariable(rootEntity->GetReflectionDescriptorV().FindProperty<ReflectionPropertyVariable>("_localId"), rootEntity, entityNode);
		Serializer::DeserializeObject(rootEntity->GetReflectionDescriptorV().FindProperty<ReflectionPropertyObject>("_parent"), rootEntity, entityNode, nullptr);
		if (_contextualEntityMap.try_emplace(rootEntity->GetLocalId(), rootEntity).second == false)
		{
			OUTPUT_ERROR("SceneSerializer::DeserializeEntityPrefab: LocalId already exist !");
			return false;
		}

		return true;
	}

	/// @brief
	/// @return
	const Vector<Entity*>& SceneSerializer::GetEntities() const
	{
		return _totalEntities;
	}

	/// @brief
	/// @return
	const Vector<Component*>& SceneSerializer::GetComponents() const
	{
		return _totalComponent;
	}

	/// @brief
	/// @param instance
	/// @param reflectionDescriptor
	/// @param documentNode
	bool SceneSerializer::CustomComponentSerializationCallback(const void* instance, const ReflectionDescriptor& reflectionDescriptor, DocumentNode& documentNode)
	{
		if (WeakComponentBase::GetReflectionDescriptor().IsCompatible(reflectionDescriptor))
		{
			const WeakComponentBase* weakComponent = static_cast<const WeakComponentBase*>(instance);
			Component*               component = weakComponent->Get();
			if (component != nullptr)
			{
				Entity* entity = component->GetOwner();

				Vector<EntityComponentRoute> routes;
				EntityComponentRoute         route;
				route._entityId = entity->GetLocalId();
				route._componentId = component->GetLocalId();
				routes.push_back(route);

				while (entity != nullptr)
				{
					ResourceHandle<PrefabResource> prefabResource = entity->GetPrefabResource();
					if (prefabResource != nullptr && entity->GetLocalId() != routes.Back()._entityId)
					{
						EntityComponentRoute route;
						route._entityId = entity->GetLocalId();
						route._componentId = 0;
						routes.push_back(route);
					}
					entity = entity->GetParent();
				}

				for (auto it = routes.RBegin(); it != routes.REnd(); ++it)
				{
					DocumentNode& routeNode = documentNode.AddChild("");
					routeNode.AddChild("Entity").SetInteger(it->_entityId);
					routeNode.AddChild("Component").SetInteger(it->_componentId);
				}
			}
		}

		return true;
	}

	/// @brief
	/// @param instance
	/// @param reflectionDescriptor
	/// @param documentNode
	bool SceneSerializer::CustomComponentDeserializationCallback(void* instance, const ReflectionDescriptor& reflectionDescriptor, const DocumentNode& documentNode)
	{
		if (WeakComponentBase::GetReflectionDescriptor().IsCompatible(reflectionDescriptor))
		{
			WeakComponentBase*           weakComponent = static_cast<WeakComponentBase*>(instance);
			Vector<EntityComponentRoute> routes;
			const DocumentNode*        childNode = documentNode.GetFirstChild();
			while (childNode != nullptr)
			{
				EntityComponentRoute route;

				const DocumentNode* entityNode = childNode->GetChild("Entity");
				if (entityNode)
				{
					route._entityId = entityNode->GetUInt64();
				}
				else
				{
					// todo format error
				}

				const DocumentNode* componentNode = childNode->GetChild("Component");
				if (componentNode)
				{
					route._componentId = componentNode->GetUInt64();
				}
				else
				{
					// todo format error
				}
				routes.push_back(route);
				childNode = childNode->GetNextSibling();
			}
			_weakComponentsToResolve.EmplaceBack(weakComponent, std::move(routes));
		}

		return true;
	}
}
