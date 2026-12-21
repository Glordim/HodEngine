#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/Component.hpp"
#include "HodEngine/Game/Entity.hpp"
#include "HodEngine/Game/Scene.hpp"
#include "HodEngine/Game/World.hpp"
#include "HodEngine/Game/Traits/ReflectionTraitRequireComponent.hpp"

#include <HodEngine/Core/Reflection/Traits/ReflectionTraitHide.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitNoSerialization.hpp>

namespace hod::inline game
{
	// From 1: 0 is "none", as for the entities
	std::atomic<uint64_t> Component::_nextInstanceId = 1;

	DESCRIBE_REFLECTED_CLASS(Component)
	{
		ReflectionProperty* instanceIdProperty = HOD_PROPERTY(_instanceId);
		instanceIdProperty->AddTrait<ReflectionTraitNoSerialization>();
		instanceIdProperty->AddTrait<ReflectionTraitHide>();

		HOD_PROPERTY(_localId)->AddTrait<ReflectionTraitHide>();
		HOD_PROPERTY(_enabled)->AddTrait<ReflectionTraitHide>();
	}

	/// @brief 
	Component::Component()
	{
		_instanceId = _nextInstanceId.fetch_add(1);
	}

	/// @brief 
	/// @return 
	uint64_t Component::GetInstanceId() const
	{
		return _instanceId;
	}

	/// @brief 
	/// @return 
	uint64_t Component::GetLocalId() const
	{
		return _localId;
	}

	/// @brief 
	/// @param localId 
	void Component::SetLocalId(uint64_t localId)
	{
		_localId = localId;
	}

	/// @brief 
	/// @return 
	Entity* Component::GetOwner() const
	{
		return _owner.Get();
	}

	/// @brief
	/// @param descriptor
	/// @return
	Component* Component::GetComponent(const ReflectionDescriptor& descriptor) const
	{
		Entity* owner = GetOwner();
		return (owner != nullptr) ? owner->GetComponent(descriptor) : nullptr;
	}

	/// @brief
	/// @param descriptor
	/// @return
	Component* Component::GetComponentInParent(const ReflectionDescriptor& descriptor) const
	{
		Entity* owner = GetOwner();
		return (owner != nullptr) ? owner->GetComponentInParent(descriptor) : nullptr;
	}

	/// @brief
	/// @param descriptor
	/// @return
	Component* Component::GetComponentInChildren(const ReflectionDescriptor& descriptor) const
	{
		Entity* owner = GetOwner();
		return (owner != nullptr) ? owner->GetComponentInChildren(descriptor) : nullptr;
	}

	/// @brief 
	/// @return 
	Scene* Component::GetScene() const
	{
		Entity* owner = GetOwner();
		return owner != nullptr ? owner->GetScene() : nullptr;
	}

	/// @brief 
	/// @return 
	World* Component::GetWorld() const
	{
		Scene* scene = GetScene();
		return scene != nullptr ? scene->GetWorld() : nullptr;
	}

	/// @brief 
	/// @param owner 
	void Component::AttachTo(Entity* owner)
	{
		_owner = owner;
		OnAttached();
	}

	/// @brief 
	/// @param enable 
	void Component::SetEnabled(bool enabled)
	{
		if (_enabled == enabled)
		{
			return;
		}
		_enabled = enabled;

		// Not constructed yet or its entity inactive: applied by its entity's activation
		Entity* owner = GetOwner();
		if (_internalState == InternalState::None || _internalState == InternalState::Destructed || owner == nullptr || owner->IsActiveInHierarchy() == false)
		{
			return;
		}

		if (_enabled)
		{
			Activate();
			Enable(); // Play only (awaked)
		}
		else
		{
			Disable();
			Deactivate();
		}
	}

	/// @brief 
	/// @return 
	bool Component::GetEnabled() const
	{
		return _enabled;
	}

	/// @brief 
	/// @return 
	bool Component::IsEnabledInHierarchy() const
	{
		return _enabledInHierarchy;
	}

	void Component::RecordActivationChange()
	{
		World* world = GetWorld();
		if (world != nullptr)
		{
			_activationTick = world->GetChangeTick();
			world->RecordChange(*this, ChangeKind::Activation);
		}
	}

	void Component::RecordPropertiesChange()
	{
		World* world = GetWorld();
		if (world != nullptr && IsConstructed())
		{
			world->RecordChange(*this, ChangeKind::Properties);
		}
	}

	uint64_t Component::GetActivationTick() const
	{
		return _activationTick;
	}

	uint64_t Component::GetCurrentTick() const
	{
		World* world = GetWorld();
		return world != nullptr ? world->GetChangeTick() : 0;
	}

	/// @brief
	/// @return
	Component::InternalState Component::GetInternalState() const
	{
		return _internalState;
	}

	/// @brief
	/// @return
	bool Component::IsConstructed() const
	{
		return _internalState != InternalState::None && _internalState != InternalState::Destructed;
	}

	/// @brief 
	void Component::Construct()
	{
		if (_internalState == InternalState::None)
		{
			_internalState = InternalState::Constructed;
			ReflectionTraitRequireComponent::AssignRequiredComponents(*this); // Its RequiredComponent members, usable in OnConstruct
			OnConstruct();
		}
	}

	/// @brief 
	void Component::Awake()
	{
		if (_internalState == InternalState::Constructed)
		{
			_internalState = InternalState::Awaked;
			OnAwake();
		}
	}

	/// @brief 
	void Component::Activate()
	{
		if (_enabledInHierarchy == true || _enabled == false || _internalState == InternalState::None || _internalState == InternalState::Destructed)
		{
			return;
		}
		_enabledInHierarchy = true;
		RecordActivationChange();
	}

	/// @brief Play only: once in effect and awaked (never in the editor, where nothing is awaked), once until Disable
	void Component::Enable()
	{
		if (_enabledInHierarchy == false || _onEnableCalled == true || (_internalState != InternalState::Awaked && _internalState != InternalState::Started))
		{
			return;
		}
		_onEnableCalled = true;
		OnEnable();
	}

	/// @brief 
	void Component::Start()
	{
		if (_internalState == InternalState::Awaked)
		{
			_internalState = InternalState::Started;
			OnStart();
		}
	}

	/// @brief 
	void Component::Disable()
	{
		if (_onEnableCalled == false)
		{
			return;
		}
		_onEnableCalled = false;
		OnDisable();
	}

	/// @brief
	void Component::Deactivate()
	{
		if (_enabledInHierarchy == false)
		{
			return;
		}
		Disable(); // The gameplay first: its OnDisable sees its services still ready
		_enabledInHierarchy = false;
		RecordActivationChange();
	}

	/// @brief Whatever its state (awaked, started): out of effect first
	void Component::Destruct()
	{
		if (_internalState == InternalState::None || _internalState == InternalState::Destructed)
		{
			return;
		}
		Deactivate();
		_internalState = InternalState::Destructed;
		OnDestruct();
	}

	void Component::ResetLifecycle()
	{
		assert(_internalState == InternalState::None || _internalState == InternalState::Destructed);
		_internalState = InternalState::None;
		_onEnableCalled = false;
	}

	/// @brief 
	void Component::OnConstruct()
	{

	}

	/// @brief
	void Component::OnAwake()
	{

	}

	/// @brief 
	void Component::OnEnable()
	{

	}

	/// @brief 
	void Component::OnStart()
	{

	}

	/// @brief 
	void Component::OnUpdate(float /*deltaTime*/)
	{
	}

	/// @brief 
	void Component::OnFixedUpdate(float /*fixedDeltaTime*/)
	{
	}

	/// @brief 
	void Component::OnDisable()
	{

	}

	/// @brief 
	void Component::OnDestruct()
	{

	}

	void Component::OnAttached() {}

	void Component::OnParentChanged() {}
}
