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
		return _owner->GetScene();
	}

	/// @brief 
	/// @return 
	World* Component::GetWorld() const
	{
		return _owner->GetScene()->GetWorld();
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
		if (_enabled != enabled)
		{
			_enabled = enabled;
			if ((_internalState == InternalState::Awaked || _internalState == InternalState::Started) && _enabled != _enabledInHierarchy && GetOwner()->IsActiveInHierarchy())
			{
				if (_enabled)
				{
					Enable();
				}
				else
				{
					Disable();
				}
			}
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

	/// @brief 
	/// @return 
	Component::InternalState Component::GetInternalState() const
	{
		return _internalState;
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
	void Component::Enable()
	{
		assert(_enabled == true && (_internalState == InternalState::Constructed || _internalState == InternalState::Awaked || _internalState == InternalState::Started)); // todo accept construct only in edit mode
		_enabledInHierarchy = true;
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
		assert(_internalState == InternalState::Constructed || _internalState == InternalState::Started); // todo accept construct only in edit mode
		_enabledInHierarchy = false;
		OnDisable();
	}

	/// @brief 
	void Component::Destruct()
	{
		assert(_internalState == InternalState::Constructed || _internalState == InternalState::Started);
		_internalState = InternalState::Destructed;
		OnDestruct();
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
	void Component::OnFixedUpdate()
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
