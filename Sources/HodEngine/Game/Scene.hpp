#pragma once
#include "HodEngine/Game/Export.hpp"

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>
#include <HodEngine/Math/Vector2.hpp>

#include "HodEngine/Game/Entity.hpp"

#include <map>
#include <unordered_map>

namespace hod::inline game
{
	class PrefabResource;
	class Entity;
	class Component;
	class World;

	/// @brief
	class HOD_GAME_API Scene
	{
		REFLECTED_CLASS_NO_PARENT(Scene)

	public:
		Scene();
		Scene(const Scene&) = delete;
		Scene(Scene&&) = delete;
		virtual ~Scene();

		Scene& operator=(const Scene&) = delete;
		Scene& operator=(Scene&&) = delete;

	public:
		void          SetName(const std::string_view& name);
		const String& GetName() const;

		bool SerializeInDocument(DocumentNode& documentNode);
		/// @brief The mandatory references (ResourceRef) of its components loaded, before they are activated (in a world)
		bool DeserializeFromDocument(const DocumentNode& documentNode);
		/// @brief Out of a world: its mandatory references given, not loaded, for the caller to load them before it is added to one (ResourceRefBase::
		/// LoadMandatory, ScenePreload). From any thread, nothing constructed
		bool DeserializeFromDocument(const DocumentNode& documentNode, Vector<const ResourceRefBase*>& mandatoryReferences);

		/// @brief Activated at once in a world, only added to it otherwise (see World::AddScene)
		Entity* CreateEntity(const std::string_view& name = "");
		/// @brief Ends the life of the entity and its descendants, and deletes them
		void    DestroyEntity(Entity* entity);
		Entity* FindEntity(uint64_t entityId);

		/// @brief A copy of its entities, in no world
		Scene* Clone();
		/// @brief Destructs (in a world: nothing is constructed out of one) and deletes all its entities (as its destruction does), the scene left
		/// empty
		void   DestroyEntities();
		/// @brief Its entities and their components dead for the references to them (WeakPtr, WeakEntity, WeakComponent, the world's change
		/// log), before its deletion by another thread (see World::DestroyScene). Out of a world
		void   InvalidateWeakReferences();

		/// @brief A copy of the prefab's entities (an entity and its children) added to the scene and activated
		/// @param parent Its parent from the start, before it is activated: its components see it in their OnAwake, an inactive parent leaves
		/// it inactive. nullptr: a root of the scene
		/// @return nullptr (with an error) without a prefab: a reference not set, its asset not found
		Entity* Instantiate(const ResourceRef<PrefabResource>& prefab, Entity* parent = nullptr);
		/// @brief The same, the prefab loaded here if it isn't yet (SoftResourceRef::IsLoaded)
		Entity* Instantiate(const SoftResourceRef<PrefabResource>& prefab, Entity* parent = nullptr);
		Entity* Instantiate(ResourceHandle<PrefabResource> prefabResource, Entity* parent = nullptr);
		Entity* Instantiate(Entity* entity, Entity* parent = nullptr);
		/// @brief The same, placed before it is activated: its components see its position in their OnAwake and OnEnable
		/// @param position Of its Node2dComponent, in its parent's space (as Node2dComponent::SetPosition), instead of the prefab's. An error
		/// without a Node2dComponent, instantiated anyway
		Entity* Instantiate(const ResourceRef<PrefabResource>& prefab, const Vector2& position, Entity* parent = nullptr);
		Entity* Instantiate(const SoftResourceRef<PrefabResource>& prefab, const Vector2& position, Entity* parent = nullptr);
		Entity* Instantiate(ResourceHandle<PrefabResource> prefabResource, const Vector2& position, Entity* parent = nullptr);
		Entity* Instantiate(Entity* entity, const Vector2& position, Entity* parent = nullptr);
		/// @brief The entities of a document written by SceneSerializer::SerializeEntity (its children), added to the scene and activated.
		/// Their local ids are the document's: cleared by the caller if they may already exist in the scene
		/// @return the roots among them (without parent), in the document's order
		Vector<Entity*> Instantiate(const DocumentNode& entitiesNode);

		const std::unordered_map<uint64_t, Entity*>& GetEntities() const;
		/// @brief The entities without parent, in their order: the document's for the loaded ones, then by arrival (created, parent
		/// removed...), changed by Entity::SetSiblingIndex. What it serializes, in that order (see SerializeInDocument)
		Vector<Entity*> GetRootEntities() const;

		void Update(float deltaTime);
		void FixedUpdate(float fixedDeltaTime);

		void SetNextLocalId(uint64_t nextLocalId)
		{
			_nextLocalId = nextLocalId;
		}

		uint64_t GetNextLocalId() const
		{
			return _nextLocalId;
		}

		/// @brief The world it is added to (World::AddScene), nullptr otherwise: its entities are constructed only there
		World* GetWorld() const;

	private:
		friend class Entity; // Keeps _rootEntities up to date (SetParent, SetScene, SetSiblingIndex)
		friend class World;  // Adds and removes it (SetWorld, ProcessActivation, EndEntitiesLife)

		void SetWorld(World* world);
		/// @param mandatoryReferences nullptr: loaded
		bool Deserialize(const DocumentNode& documentNode, Vector<const ResourceRefBase*>* mandatoryReferences);
		/// @brief Its entities not constructed yet constructed, then in effect, then in play awaked, enabled, started: each step for all
		/// of them before the next. In a world only
		void ProcessActivation();
		enum class PlayStep : uint8_t
		{
			Awake,
			Enable,
			Start,
		};
		/// @brief One play step for its active roots and their subtrees (see ProcessActivation)
		void ProcessPlayStep(Scene::PlayStep step);
		/// @brief Its entities out of effect then destructed, each step for all of them before the next
		void DestructEntities();
		/// @brief Its entities, destructed, back to not constructed (see Component::ResetLifecycle)
		void ResetEntitiesLifecycle();

		/// @brief What every Instantiate does
		/// @param position nullptr: the prefab's
		Entity* InstantiatePrefab(const ResourceHandle<PrefabResource>& prefabResource, const Vector2* position, Entity* parent);
		/// @brief A copy of entity and its descendants, added to the scene: to set up, then to activate (Entity::ProcessActivation)
		Entity* CopyEntity(Entity* entity);
		/// @brief Its parent and its position set, then activated
		void    PlaceAndActivate(Entity* entity, const Vector2* position, Entity* parent);

		void     AddRoot(Entity* entity);
		void     RemoveRoot(Entity* entity);
		uint32_t GetRootIndex(const Entity* entity) const;
		void     SetRootIndex(Entity* entity, uint32_t index);
		/// @brief Puts roots, in that order, at the end of the roots
		void     MoveRootsToEnd(const Vector<Entity*>& roots);

	private:
		String                                _name;
		std::unordered_map<uint64_t, Entity*> _entities;
		Vector<Entity*>                       _rootEntities;
		uint64_t                              _nextLocalId = 1;
		World*                                _world = nullptr;
	};
}
