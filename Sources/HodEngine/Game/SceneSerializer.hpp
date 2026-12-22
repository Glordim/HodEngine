#pragma once
#include "HodEngine/Game/Export.hpp"

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRequest.hpp>

#include "HodEngine/Core/Vector.hpp"
#include <map>
#include <memory>

namespace hod::inline gamesystems
{
	class ResourceRefBase;
}

namespace hod::inline game
{
	class Entity;
	class Component;
	class WeakComponentBase;

	class HOD_GAME_API SceneSerializer
	{
	public:
		bool	SerializeEntity(Entity* entity, bool withChildren, DocumentNode& entityNode, uint64_t& nextLocalId);

		bool	Deserialize(const DocumentNode& entitiesNode);
		/// @brief Loads the mandatory references (ResourceRef) of the components deserialized, all together, what is inactive included: before they live,
		/// nothing left to load when they are used
		void	LoadMandatoryReferences();
		/// @brief The same references, loaded by the caller (ResourceRefBase::LoadMandatory) before they live: a scene prepared ahead (ScenePreload)
		void	CollectMandatoryReferences(Vector<const ResourceRefBase*>& references) const;

		const Vector<Entity*>&		GetEntities() const;
		const Vector<Component*>&	GetComponents() const;

	private:

		struct HOD_GAME_API EntityComponentRoute final
		{
			uint64_t _entityId;
			uint64_t _componentId;
		};

	private:

		bool	SerializeEntityRaw(Entity* entity, DocumentNode& entityNode, uint64_t& nextLocalId);
		bool	SerializeEntityPrefab(Entity* entity, DocumentNode& entityNode, uint64_t& nextLocalId);

		/// @brief The prefabs of the instances: asked for before they are read, one after the other
		void	RequestPrefabs(const DocumentNode& entitiesNode);
		bool	DeserializeEntity(const DocumentNode& entityNode);
		bool	DeserializeEntityRaw(const DocumentNode& entityNode);
		bool	DeserializeEntityPrefab(const DocumentNode& entityNode);

		bool	CustomComponentSerializationCallback(const void* instance, const ReflectionDescriptor& reflectionDescriptor, DocumentNode& documentNode);
		bool	CustomComponentDeserializationCallback(void* instance, const ReflectionDescriptor& reflectionDescriptor, const DocumentNode& documentNode);

	private:

		Vector<Entity*>	_totalEntities;
		Vector<Component*>	_totalComponent;
		Vector<std::pair<WeakComponentBase*, Vector<EntityComponentRoute>>> _weakComponentsToResolve;
		std::map<UID, ResourceRequest>	_prefabRequests;

		std::unordered_map<uint64_t, Entity*>		_contextualEntityMap;
		std::unordered_map<uint64_t, Component*>	_contextualComponentMap;
	};
}
