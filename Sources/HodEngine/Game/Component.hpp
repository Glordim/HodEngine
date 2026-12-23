#pragma once
#include "HodEngine/Game/Export.hpp"

#include <HodEngine/Core/Weakable/Weakable.hpp>
#include <HodEngine/Core/Weakable/WeakPtr.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include "HodEngine/Game/Entity.hpp"
#include <memory>
#include <atomic>

namespace hod::inline game
{
	class Entity;
	class Scene;
	class World;

	///@brief 
	class HOD_GAME_API Component : public Weakable
	{
		REFLECTED_CLASS_NO_PARENT(Component)

		friend class Scene;
		friend class Entity;
		friend class hod::Allocator;

	public:

		Entity*					GetOwner() const;
		/// @return nullptr without an owner or a scene
		Scene*					GetScene() const;
		/// @return nullptr without an owner, a scene or a world (see World::AddScene)
		World*					GetWorld() const;

		// The components of its entity (see Entity): null without an owner
		template<typename _Component_>
		_Component_*			GetComponent() const;
		Component*				GetComponent(const ReflectionDescriptor& descriptor) const;

		// Its entity's first, then up the hierarchy
		template<typename _Component_>
		_Component_*			GetComponentInParent() const;
		Component*				GetComponentInParent(const ReflectionDescriptor& descriptor) const;

		/// @brief Its entity's first, then down its descendants (see Entity::GetComponentInChildren)
		/// @warning Avoid it: it walks the whole subtree on each call (slow, the more so the bigger the hierarchy) and the one found depends
		/// on the hierarchy's order (a child added or moved, by a designer or at runtime, silently changes it). Never in an update. Prefer a
		/// reference set in the editor (a WeakComponent<T> property), or, at least, find it once (OnAwake) and keep it
		template<typename _Component_>
		_Component_*			GetComponentInChildren() const;
		Component*				GetComponentInChildren(const ReflectionDescriptor& descriptor) const;

		void					SetEnabled(bool enabled);
		bool					GetEnabled() const;
		/// @brief In effect: enabled and its entity active in hierarchy, in the editor too
		bool					IsEnabledInHierarchy() const;
		/// @brief The tick of its world (World::GetChangeTick) when it last started or stopped being in effect, 0 if it never was: a
		/// consumer has it to synchronize (IsEnabledInHierarchy) when it is greater than the tick of its last synchronization. Stopped
		/// then started again in between is seen too
		uint64_t				GetActivationTick() const;

		// Lifecycle, two kinds of hooks:
		// - the engine's, in the editor and in play: OnConstruct/OnDestruct once (its own resources, created in its world's services);
		// - the gameplay's, in play only, never in the editor: OnAwake, OnEnable/OnDisable, OnStart, OnUpdate, OnFixedUpdate.
		// Being in effect or not (IsEnabledInHierarchy) has no engine hook: it's a state, that its services synchronize (GetActivationTick).
		// A batch (a scene loaded, an entity instantiated with its descendants) goes through each step for all of it before the next:
		// OnConstruct, in effect, then in play OnAwake, OnEnable, OnStart. Out of effect: OnDisable, then not in effect anymore.
		// Destroyed: the same, then OnDestruct.

		// Before OnConstruct, a component is only data, read by a loading thread maybe (its prefab preloaded): its constructor, its destructor and the set
		// methods of its properties (see IsConstructed) only touch itself then, nothing of the game, of a service or of a resource: left to OnConstruct.
		// Its destructor may be run by another thread too, after its OnDestruct (its scene destroyed, deleted in the background: World::DestroyScene),
		// the references to its entity and its components null already (GetOwner() too): it only touches itself.

		/// @brief Once, first, in the editor and in play, only in a world (its scene added to one): its properties loaded, its
		/// RequiredComponent members filled. Creates its own resources. The other components of the batch may not be constructed yet
		virtual void			OnConstruct();
		/// @brief Play only, once, at its entity's first activation: the whole batch constructed and in effect. Finds and keeps its references
		virtual void			OnAwake();
		/// @brief Play only, each time it starts being in effect, its OnAwake called before
		virtual void			OnEnable();
		/// @brief Play only, once, after the OnAwake and OnEnable of the whole batch: the other components are ready
		virtual void			OnStart();
		/// @brief Play only, each frame while in effect, deltaTime scaled (0 while the time scale is: see World::GetTime)
		virtual void			OnUpdate(float deltaTime);
		/// @brief Play only, each fixed step while in effect, none while the time scale is 0. fixedDeltaTime: the step's duration
		/// (WorldTime::GetFixedTimestep), a setting of the project (TimeSettings): what is done by step is to scale by it
		virtual void			OnFixedUpdate(float fixedDeltaTime);
		/// @brief Play only, when it stops being in effect (its OnEnable called), still in effect
		virtual void			OnDisable();
		/// @brief Once, last, in the editor and in play: after OnDisable, not in effect anymore. Releases its own resources, leaving it as
		/// before its OnConstruct: its scene removed from its world then added to one again, it is constructed again
		virtual void			OnDestruct();

		/// @brief Added to its entity (GetOwner set), before its construction, in the editor and in play
		virtual void			OnAttached();
		/// @brief Its entity or one of its ancestors changed parent: called on the components of the whole subtree moved, in the editor
		/// and in play
		virtual void			OnParentChanged();

		uint64_t				GetInstanceId() const;
		uint64_t				GetLocalId() const;
		void					SetLocalId(uint64_t localId); // TODO move in private ?

		enum class InternalState : uint8_t
		{
			None,
			Constructed,
			Awaked,
			Started,
			Destructed,
		};

		InternalState			GetInternalState() const;
		/// @brief From its OnConstruct to its OnDestruct
		bool					IsConstructed() const;

	protected:

								Component();
								Component(const Component&) = delete;
								Component(Component&&) = delete;
		virtual					~Component() = default;

		void					operator=(const Component&) = delete;
		void					operator=(Component&&) = delete;

		/// @brief Its world's current tick (World::GetChangeTick), 0 out of a world
		uint64_t				GetCurrentTick() const;

		/// @brief Its own data mirrored by a service changed (a collider's shape, by its setters): in its world's log
		/// (World::RecordChange, ChangeKind::Properties), applied at the service's next synchronization; nothing out of a world
		void					RecordPropertiesChange();

	private:

		void					AttachTo(Entity* owner);

		void					Construct();
		void					Activate();
		void					Awake();
		void					Enable();
		void					Start();
		void					Disable();
		void					Deactivate();
		void					Destruct();
		/// @brief Destructed, back to not constructed: constructed again in a world (its scene removed then added again)
		void					ResetLifecycle();
		/// @brief Dated (GetActivationTick), in its world's log (World::RecordChange)
		void					RecordActivationChange();

	private:

		WeakPtr<Entity>			_owner;

		InternalState			_internalState = InternalState::None;

		bool					_enabled = true;
		bool					_enabledInHierarchy = false;
		bool					_onEnableCalled = false; // OnDisable not called since
		uint64_t				_activationTick = 0;

		uint64_t				_instanceId = 0;
		uint64_t				_localId = 0;

	private:

		static std::atomic<uint64_t> _nextInstanceId;
	};

	/// @brief
	/// @tparam _Component_
	/// @return
	template<typename _Component_>
	_Component_* Component::GetComponent() const
	{
		static_assert(std::is_base_of<Component, _Component_>::value, "_Component_ must derive from Component to use GetComponent()");
		Entity* owner = GetOwner();
		return (owner != nullptr) ? owner->GetComponent<_Component_>() : nullptr;
	}

	/// @brief
	/// @tparam _Component_
	/// @return
	template<typename _Component_>
	_Component_* Component::GetComponentInParent() const
	{
		static_assert(std::is_base_of<Component, _Component_>::value, "_Component_ must derive from Component to use GetComponentInParent()");
		Entity* owner = GetOwner();
		return (owner != nullptr) ? owner->GetComponentInParent<_Component_>() : nullptr;
	}

	/// @brief
	/// @tparam _Component_
	/// @return
	template<typename _Component_>
	_Component_* Component::GetComponentInChildren() const
	{
		static_assert(std::is_base_of<Component, _Component_>::value, "_Component_ must derive from Component to use GetComponentInChildren()");
		Entity* owner = GetOwner();
		return (owner != nullptr) ? owner->GetComponentInChildren<_Component_>() : nullptr;
	}
}
