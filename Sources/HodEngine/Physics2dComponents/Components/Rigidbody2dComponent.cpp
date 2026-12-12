#include "HodEngine/Physics2dComponents/Pch.hpp"
#include "HodEngine/Game/Components/Node2dComponent.hpp"
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitEnabledIf.hpp>
#include "HodEngine/Physics2dComponents/Components/Collider2dComponent.hpp"
#include "HodEngine/Physics2dComponents/Components/Rigidbody2dComponent.hpp"
#include "HodEngine/Game/World.hpp"

#include <HodEngine/Core/Reflection/EnumTrait.hpp>
#include <HodEngine/Math/Math.hpp>
#include <HodEngine/Math/Vector4.hpp>
#include <HodEngine/Physics2d/Body.hpp>
#include <HodEngine/Physics2d/World.hpp>
#include <HodEngine/Physics2dComponents/Physics2dWorldSystem.hpp>

#include "HodEngine/Game/Scene.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

namespace hod::inline physics2d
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
		HOD_TRAIT(ReflectionTraitCategory, "Physics 2D");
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
		// Its body deleted with their shapes: the exits of what they touch sent first, its colliders still on it
		_body.Destroy();
		_body = Body();
		Vector<WeakPtr<Collider2dComponent>> colliders = std::move(_colliders);
		_colliders.Clear();
		for (const WeakPtr<Collider2dComponent>& collider : colliders)
		{
			if (collider.Get() != nullptr)
			{
				collider.Get()->ForgetShapes();
			}
		}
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

		// Its events and its moves given by the Physics2dWorldSystem (its user data)
		_body = Physics2dWorldSystem::GetPhysicsWorld(*GetWorld())->CreateBody(modeToTypeMapping[std::to_underlying(_mode)], Vector2::Zero, 0.0f);
		_body.SetUserData(this);

		SetMode(GetMode());
		SetGravityScale(GetGravityScale());
		SetFixedRotation(GetFixedRotation());
		SetContinuousCollision(GetContinuousCollision());
		_body.SetFreezePosition(_freezePositionX, _freezePositionY);
	}

	/// @brief
	void Rigidbody2dComponent::OnAwake() {}

	/// @brief
	void Rigidbody2dComponent::OnStart()
	{
		_body.SetType(_body.GetType());
	}

	void Rigidbody2dComponent::SynchronizeActivation(uint64_t tick)
	{
		if (GetActivationTick() > _activationSyncTick)
		{
			// Disabled first in any case: stopped then started again since, it starts over (no velocity, its contacts ended)
			_body.SetEnabled(false);
			if (IsEnabledInHierarchy())
			{
				PlaceOnNode();
				_body.SetEnabled(true);
			}
		}
		_activationSyncTick = tick;
	}

	void Rigidbody2dComponent::SynchronizePendingActivation()
	{
		if (_body.IsValid() && GetActivationTick() > _activationSyncTick)
		{
			SynchronizeActivation(GetWorld()->AdvanceChangeTick());
		}
	}

	bool Rigidbody2dComponent::SynchronizeTransform(bool simulating, float timeStep)
	{
		if (_body.IsValid() == false || IsEnabledInHierarchy() == false)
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
			_body.MoveTo(position, rotation, timeStep);
			return true;
		}

		// Dynamic: not its own write back, what moved its node since
		Vector2 position;
		float   rotation = 0.0f;
		GetNodeTransform(position, rotation);
		if (position != _syncedPosition || rotation != _syncedRotation)
		{
			PlaceOnNode();
		}
		return false;
	}

	void Rigidbody2dComponent::StopKinematic(float timeStep)
	{
		if (_body.IsValid() && _mode == Mode::Kinematic && IsEnabledInHierarchy())
		{
			Vector2 position;
			float   rotation = 0.0f;
			GetNodeTransform(position, rotation);
			_body.MoveTo(position, rotation, timeStep);
		}
	}

	void Rigidbody2dComponent::WriteBackToNode()
	{
		if (_mode != Mode::Dynamic || _body.IsValid() == false || IsEnabledInHierarchy() == false)
		{
			return; // A kinematic body follows its node, a static one doesn't move
		}
		Vector2 position = _body.GetPosition();
		float   rotation = _body.GetRotation();

		// The body's transform is in the world, the node's in its parent's space
		Matrix4 parentWorld = _node2d->GetWorldMatrix() * Matrix4::Inverse(_node2d->GetLocalMatrix());
		Vector4 localPosition = Matrix4::Inverse(parentWorld) * Vector4(position.GetX(), position.GetY(), 0.0f, 1.0f);
		float   parentRotation = RadianToDegree(parentWorld.GetRotation().GetAngleZ());
		_node2d->SetPosition(Vector2(localPosition.GetX(), localPosition.GetY()));
		_node2d->SetRotation(rotation - parentRotation);
		GetNodeTransform(_syncedPosition, _syncedRotation); // As it will be read: exactly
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
		if (_body.IsValid())
		{
			GetNodeTransform(position, rotation);
			_body.SetTransform(position, rotation);
			_syncedPosition = position;
			_syncedRotation = rotation;
			if (_mode == Mode::Kinematic)
			{
				// Its velocity was only to reach its node (see SynchronizeTransform): there already, it stops
				_body.MoveTo(position, rotation, GetWorld()->GetTime().GetFixedTimestep());
			}
		}
	}

	/// @brief
	/// @return
	Body Rigidbody2dComponent::GetInternalBody() const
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
		if (_body.IsValid())
		{
			static Body::Type modeToTypeMapping[static_cast<uint32_t>(Mode::Count)] = {
				Body::Type::Static,
				Body::Type::Kinematic,
				Body::Type::Dynamic,
			};

			_body.SetType(modeToTypeMapping[std::to_underlying(_mode)]);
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
		if (_body.IsValid())
		{
			_body.SetGravityScale(_gravityScale);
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
		if (_body.IsValid())
		{
			_body.SetFixedRotation(_fixedRotation);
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
		if (_body.IsValid())
		{
			_body.SetContinuousCollision(_continuousCollision);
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
		if (_body.IsValid())
		{
			_body.SetFreezePosition(_freezePositionX, _freezePositionY);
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
		if (_body.IsValid())
		{
			_body.SetFreezePosition(_freezePositionX, _freezePositionY);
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
		if (_body.IsValid())
		{
			SynchronizePendingActivation();
			_body.SetVelocity(velocity);
		}
	}

	/// @brief
	/// @return
	Vector2 Rigidbody2dComponent::GetVelocity()
	{
		if (_body.IsValid())
		{
			SynchronizePendingActivation();
			return _body.GetVelocity();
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
		if (_body.IsValid())
		{
			SynchronizePendingActivation();
			_body.AddForce(force);
		}
	}

	/// @brief
	/// @param impulse
	void Rigidbody2dComponent::AddImpulse(const Vector2& impulse)
	{
		if (_body.IsValid())
		{
			SynchronizePendingActivation();
			_body.AddImpulse(impulse);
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

	/// @brief
	/// @param event
	/// @param enter
	void Rigidbody2dComponent::EmitCollision(const CollisionEvent& event, bool enter)
	{
		(enter ? _onCollisionEnterEvent : _onCollisionExitEvent).Emit(event);
	}

	/// @brief
	/// @param event
	/// @param enter
	void Rigidbody2dComponent::EmitTrigger(const TriggerEvent& event, bool enter)
	{
		(enter ? _onTriggerEnterEvent : _onTriggerExitEvent).Emit(event);
	}
}
