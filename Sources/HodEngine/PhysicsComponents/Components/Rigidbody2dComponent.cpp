#include "HodEngine/PhysicsComponents/Pch.hpp"
#include "HodEngine/Game/Components/Node2dComponent.hpp"
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitEnabledIf.hpp>
#include "HodEngine/PhysicsComponents/Components/Collider2dComponent.hpp"
#include "HodEngine/PhysicsComponents/Components/Rigidbody2dComponent.hpp"
#include "HodEngine/Game/World.hpp"

#include <HodEngine/Core/Reflection/EnumTrait.hpp>
#include <HodEngine/Math/Math.hpp>
#include <HodEngine/Math/Vector4.hpp>
#include <HodEngine/Physics/Body.hpp>
#include <HodEngine/Physics/Collider.hpp>
#include <HodEngine/Physics/World.hpp>
#include <HodEngine/PhysicsComponents/PhysicsWorldSystem.hpp>

#include "HodEngine/Game/Scene.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

namespace hod::inline physics
{
	DESCRIBE_REFLECTED_ENUM(Rigidbody2dComponent::Mode)
	{
		HOD_ENUM_VALUE(Static);
		HOD_ENUM_VALUE(Kinematic);
		HOD_ENUM_VALUE(Dynamic);
	}

	DESCRIBE_REFLECTED_CLASS(Rigidbody2dComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_WEIGHT);
		HOD_TRAIT(ReflectionTraitCategory, "Physics");
		HOD_TRAIT(ReflectionTraitDescription, "Moves the entity and its colliders with the 2D physics: static, kinematic or dynamic");

		HOD_REQUIRED_COMPONENT(_node2d);

		HOD_PROPERTY(_mode, &Rigidbody2dComponent::SetMode);
		HOD_PROPERTY(_gravityScale, &Rigidbody2dComponent::SetGravityScale)->AddTrait<ReflectionTraitEnabledIf>(&Rigidbody2dComponent::IsDynamic, "Unused: only a Dynamic body is moved by the physics", "_mode");
		HOD_PROPERTY(_fixedRotation, &Rigidbody2dComponent::SetFixedRotation)->AddTrait<ReflectionTraitEnabledIf>(&Rigidbody2dComponent::IsDynamic, "Unused: only a Dynamic body is moved by the physics", "_mode");
		HOD_PROPERTY(_continuousCollision, &Rigidbody2dComponent::SetContinuousCollision)->AddTrait<ReflectionTraitEnabledIf>(&Rigidbody2dComponent::IsDynamic, "Unused: only a Dynamic body is moved by the physics", "_mode");
		HOD_PROPERTY(_freezePositionX, &Rigidbody2dComponent::SetFreezePositionX)->AddTrait<ReflectionTraitEnabledIf>(&Rigidbody2dComponent::IsDynamic, "Unused: only a Dynamic body is moved by the physics", "_mode");
		HOD_PROPERTY(_freezePositionY, &Rigidbody2dComponent::SetFreezePositionY)->AddTrait<ReflectionTraitEnabledIf>(&Rigidbody2dComponent::IsDynamic, "Unused: only a Dynamic body is moved by the physics", "_mode");
	}

	/// @brief
	Rigidbody2dComponent::~Rigidbody2dComponent() {}

	/// @brief
	void Rigidbody2dComponent::OnDestruct()
	{
		// Its body deleted with their shapes
		Vector<WeakPtr<Collider2dComponent>> colliders = std::move(_colliders);
		_colliders.Clear();
		for (const WeakPtr<Collider2dComponent>& collider : colliders)
		{
			if (collider.Get() != nullptr)
			{
				collider.Get()->ForgetShapes();
			}
		}

		PhysicsWorldSystem::GetPhysicsWorld(*GetWorld())->DeleteBody(_body);
		_body = nullptr;
		_activationSyncTick = 0; // Constructed again (in another world?): its ticks start over
	}

	/// @brief
	void Rigidbody2dComponent::OnConstruct()
	{
		static Body::Type modeToTypeMapping[static_cast<uint32_t>(Mode::Count)] = {
			Body::Type::Static,
			Body::Type::Kinematic,
			Body::Type::Dynamic,
		};

		Vector2 position = Vector2::Zero;
		float   rotation = 0.0f;

		_body = PhysicsWorldSystem::GetPhysicsWorld(*GetWorld())->CreateBody(modeToTypeMapping[std::to_underlying(_mode)], position, rotation);
		_body->SetUserData(this);
		_body->SetMoveEventCallback(
			[this](const Vector2& position, float rotation)
			{
				WriteBackToNode(position, rotation);
			});
		_body->SetCollisionEnterCallback(
			[this](const Collision& collision)
			{
				CollisionEvent collisionEvent;
				collisionEvent._collider = static_cast<Collider2dComponent*>(collision._colliderA.GetUserData());
				collisionEvent._other = static_cast<Collider2dComponent*>(collision._colliderB.GetUserData());
				collisionEvent._normal = collision._normal;

				_onCollisionEnterEvent.Emit(collisionEvent);
			});
		_body->SetCollisionExitCallback(
			[this](const Collision& collision)
			{
				CollisionEvent collisionEvent;
				collisionEvent._collider = static_cast<Collider2dComponent*>(collision._colliderA.GetUserData());
				collisionEvent._other = static_cast<Collider2dComponent*>(collision._colliderB.GetUserData());
				collisionEvent._normal = collision._normal;

				_onCollisionExitEvent.Emit(collisionEvent);
			});
		_body->SetTriggerEnterCallback(
			[this](const Collider& trigger, const Collider& visitor)
			{
				TriggerEvent triggerEvent;
				triggerEvent._collider = static_cast<Collider2dComponent*>(trigger.GetUserData());
				triggerEvent._other = static_cast<Collider2dComponent*>(visitor.GetUserData());

				_onTriggerEnterEvent.Emit(triggerEvent);
			});
		_body->SetTriggerExitCallback(
			[this](const Collider& trigger, const Collider& visitor)
			{
				TriggerEvent triggerEvent;
				triggerEvent._collider = static_cast<Collider2dComponent*>(trigger.GetUserData());
				triggerEvent._other = static_cast<Collider2dComponent*>(visitor.GetUserData());

				_onTriggerExitEvent.Emit(triggerEvent);
			});

		SetMode(GetMode());
		SetGravityScale(GetGravityScale());
		SetFixedRotation(GetFixedRotation());
		SetContinuousCollision(GetContinuousCollision());
		_body->SetFreezePosition(_freezePositionX, _freezePositionY);
	}

	/// @brief
	void Rigidbody2dComponent::OnAwake() {}

	/// @brief
	void Rigidbody2dComponent::OnStart()
	{
		_body->SetType(_body->GetType());
	}

	void Rigidbody2dComponent::SynchronizeActivation(uint64_t tick)
	{
		if (GetActivationTick() > _activationSyncTick)
		{
			// Disabled first in any case: stopped then started again since, it starts over (no velocity, its contacts ended)
			_body->SetEnabled(false);
			if (IsEnabledInHierarchy())
			{
				PlaceOnNode();
				_body->SetEnabled(true);
			}
		}
		_activationSyncTick = tick;
	}

	void Rigidbody2dComponent::SynchronizePendingActivation()
	{
		if (_body != nullptr && GetActivationTick() > _activationSyncTick)
		{
			SynchronizeActivation(GetWorld()->AdvanceChangeTick());
		}
	}

	bool Rigidbody2dComponent::SynchronizeTransform(bool simulating, float timeStep)
	{
		if (_body == nullptr || IsEnabledInHierarchy() == false)
		{
			return false; // Placed when it comes back in effect (SynchronizeActivation)
		}

		if (simulating == false || _mode == Mode::Static)
		{
			PlaceOnNode();
			return false;
		}
		if (_mode == Mode::Kinematic)
		{
			Vector2 position;
			float   rotation = 0.0f;
			GetNodeTransform(position, rotation);
			_body->MoveTo(position, rotation, timeStep);
			return true;
		}
		return false; // Dynamic: moved by the simulation only (its own write back included)
	}

	void Rigidbody2dComponent::StopKinematic(float timeStep)
	{
		if (_body != nullptr && _mode == Mode::Kinematic && IsEnabledInHierarchy())
		{
			Vector2 position;
			float   rotation = 0.0f;
			GetNodeTransform(position, rotation);
			_body->MoveTo(position, rotation, timeStep);
		}
	}

	void Rigidbody2dComponent::WriteBackToNode(const Vector2& position, float rotation)
	{
		if (_mode != Mode::Dynamic)
		{
			return; // A kinematic body follows its node, a static one doesn't move
		}

		// The body's transform is in the world, the node's in its parent's space
		Matrix4 parentWorld = _node2d->GetWorldMatrix() * Matrix4::Inverse(_node2d->GetLocalMatrix());
		Vector4 localPosition = Matrix4::Inverse(parentWorld) * Vector4(position.GetX(), position.GetY(), 0.0f, 1.0f);
		float   parentRotation = RadianToDegree(parentWorld.GetRotation().GetAngleZ());
		_node2d->SetPosition(Vector2(localPosition.GetX(), localPosition.GetY()));
		_node2d->SetRotation(rotation - parentRotation);
	}

	/// @brief
	void Rigidbody2dComponent::GetNodeTransform(Vector2& position, float& rotation) const
	{
		Matrix4 worldMatrix = _node2d->GetWorldMatrix();
		position = worldMatrix.GetTranslation();
		rotation = RadianToDegree(worldMatrix.GetRotation().GetAngleZ()); // the body's in degrees, as the node's
	}

	/// @brief
	void Rigidbody2dComponent::TeleportToNode()
	{
		SynchronizePendingActivation(); // An order: on its body as it is now
		PlaceOnNode();
	}

	void Rigidbody2dComponent::PlaceOnNode()
	{
		Vector2 position;
		float   rotation = 0.0f;
		if (_body != nullptr)
		{
			GetNodeTransform(position, rotation);
			_body->SetTransform(position, rotation, Vector2::One);
			if (_mode == Mode::Kinematic)
			{
				// Its velocity was only to reach its node (see SynchronizeTransform): there already, it stops
				_body->MoveTo(position, rotation, GetWorld()->GetTime().GetFixedTimestep());
			}
		}
	}

	/// @brief
	/// @return
	Body* Rigidbody2dComponent::GetInternalBody() const
	{
		return _body;
	}

	/// @brief
	/// @return
	Matrix4 Rigidbody2dComponent::GetBodyMatrix() const
	{
		Matrix4 matrix = _node2d->GetWorldMatrix();
		matrix.RemoveScale();
		return matrix;
	}

	/// @brief
	/// @param dynamic
	void Rigidbody2dComponent::SetMode(Mode mode)
	{
		_mode = mode;
		if (_body != nullptr)
		{
			static Body::Type modeToTypeMapping[static_cast<uint32_t>(Mode::Count)] = {
				Body::Type::Static,
				Body::Type::Kinematic,
				Body::Type::Dynamic,
			};

			_body->SetType(modeToTypeMapping[std::to_underlying(_mode)]);
		}
	}

	/// @brief
	/// @return
	Rigidbody2dComponent::Mode Rigidbody2dComponent::GetMode() const
	{
		return _mode;
	}

	/// @brief
	/// @param gravityScale
	void Rigidbody2dComponent::SetGravityScale(float gravityScale)
	{
		_gravityScale = gravityScale;
		if (_body != nullptr)
		{
			_body->SetGravityScale(_gravityScale);
		}
	}

	/// @brief
	/// @return
	float Rigidbody2dComponent::GetGravityScale() const
	{
		return _gravityScale;
	}

	/// @brief
	/// @param fixedRotation
	void Rigidbody2dComponent::SetFixedRotation(bool fixedRotation)
	{
		_fixedRotation = fixedRotation;
		if (_body != nullptr)
		{
			_body->SetFixedRotation(_fixedRotation);
		}
	}

	/// @brief
	/// @return
	bool Rigidbody2dComponent::GetFixedRotation() const
	{
		return _fixedRotation;
	}

	/// @brief
	/// @param continuousCollision
	void Rigidbody2dComponent::SetContinuousCollision(bool continuousCollision)
	{
		_continuousCollision = continuousCollision;
		if (_body != nullptr)
		{
			_body->SetContinuousCollision(_continuousCollision);
		}
	}

	/// @brief
	/// @return
	bool Rigidbody2dComponent::GetContinuousCollision() const
	{
		return _continuousCollision;
	}

	/// @brief
	/// @param freeze
	void Rigidbody2dComponent::SetFreezePositionX(bool freeze)
	{
		_freezePositionX = freeze;
		if (_body != nullptr)
		{
			_body->SetFreezePosition(_freezePositionX, _freezePositionY);
		}
	}

	/// @brief
	/// @return
	bool Rigidbody2dComponent::GetFreezePositionX() const
	{
		return _freezePositionX;
	}

	/// @brief
	/// @param freeze
	void Rigidbody2dComponent::SetFreezePositionY(bool freeze)
	{
		_freezePositionY = freeze;
		if (_body != nullptr)
		{
			_body->SetFreezePosition(_freezePositionX, _freezePositionY);
		}
	}

	/// @brief
	/// @return
	bool Rigidbody2dComponent::GetFreezePositionY() const
	{
		return _freezePositionY;
	}

	/// @brief
	/// @param velocity
	void Rigidbody2dComponent::SetVelocity(const Vector2& velocity)
	{
		if (_body != nullptr)
		{
			SynchronizePendingActivation();
			_body->SetVelocity(velocity);
		}
	}

	/// @brief
	/// @return
	Vector2 Rigidbody2dComponent::GetVelocity()
	{
		if (_body != nullptr)
		{
			SynchronizePendingActivation();
			return _body->GetVelocity();
		}
		else
		{
			return Vector2::Zero;
		}
	}

	/// @brief
	/// @param force
	void Rigidbody2dComponent::AddForce(const Vector2& force)
	{
		if (_body != nullptr)
		{
			SynchronizePendingActivation();
			_body->AddForce(force);
		}
	}

	/// @brief
	/// @param impulse
	void Rigidbody2dComponent::AddImpulse(const Vector2& impulse)
	{
		if (_body != nullptr)
		{
			SynchronizePendingActivation();
			_body->AddImpulse(impulse);
		}
	}

	/// @brief
	/// @return
	Event<const CollisionEvent&>& Rigidbody2dComponent::GetOnCollisionEnterEvent()
	{
		return _onCollisionEnterEvent;
	}

	/// @brief
	/// @return
	Event<const CollisionEvent&>& Rigidbody2dComponent::GetOnCollisionExitEvent()
	{
		return _onCollisionExitEvent;
	}

	/// @brief
	/// @return
	Event<const TriggerEvent&>& Rigidbody2dComponent::GetOnTriggerEnterEvent()
	{
		return _onTriggerEnterEvent;
	}

	/// @brief
	/// @return
	Event<const TriggerEvent&>& Rigidbody2dComponent::GetOnTriggerExitEvent()
	{
		return _onTriggerExitEvent;
	}

	/// @brief
	/// @return
	bool Rigidbody2dComponent::IsDynamic() const
	{
		return _mode == Mode::Dynamic;
	}
}
