#include "HodEngine/PhysicsComponents/Pch.hpp"
#include "HodEngine/PhysicsComponents/Components/Collider2dComponent.hpp"
#include "HodEngine/PhysicsComponents/Components/Rigidbody2dComponent.hpp"
#include "HodEngine/PhysicsComponents/PhysicsWorldSystem.hpp"
#include "HodEngine/Game/Components/Node2dComponent.hpp"
#include "HodEngine/Game/Entity.hpp"

#include <HodEngine/Physics/Body.hpp>
#include <HodEngine/Physics/Collider.hpp>
#include <HodEngine/Physics/Collision.hpp>

#include "HodEngine/Core/Reflection/Traits/ReflectionTraitHide.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>
#include <HodEngine/Math/Math.hpp>
#include <HodEngine/Math/Matrix4.hpp>

#include <algorithm>
#include <cmath>

namespace hod::inline physics
{
	DESCRIBE_REFLECTED_CLASS(Collider2dComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_SHAPE_OUTLINE);
		// The base of the colliders, without a shape: not offered in the editor
		HOD_TRAIT(ReflectionTraitHide);

		// Not a Rigidbody2d: without one, on its entity's static body
		HOD_REQUIRED_COMPONENT(_node2d);

		HOD_PROPERTY(_isTrigger, &Collider2dComponent::SetTrigger);
		HOD_PROPERTY(_friction, &Collider2dComponent::SetFriction);
		HOD_PROPERTY(_density, &Collider2dComponent::SetDensity);
	}

	/// @brief
	/// @param matrix
	/// @return
	ShapeTransform ShapeTransform::FromMatrix(const Matrix4& matrix)
	{
		ShapeTransform transform;
		transform._position = matrix.GetTranslation();
		transform._rotation = RadianToDegree(std::atan2(matrix[1][0], matrix[0][0]));
		float scaleX = std::sqrt(matrix[0][0] * matrix[0][0] + matrix[1][0] * matrix[1][0]);
		float scaleY = std::sqrt(matrix[0][1] * matrix[0][1] + matrix[1][1] * matrix[1][1]);
		if (matrix[0][0] * matrix[1][1] - matrix[0][1] * matrix[1][0] < 0.0f)
		{
			scaleY = -scaleY; // Mirrored
		}
		transform._scale = Vector2(scaleX, scaleY);
		return transform;
	}

	/// @brief
	/// @param point
	/// @return
	Vector2 ShapeTransform::Apply(const Vector2& point) const
	{
		float radians = DegreeToRadian(_rotation);
		float cos = std::cos(radians);
		float sin = std::sin(radians);
		float x = point.GetX() * _scale.GetX();
		float y = point.GetY() * _scale.GetY();
		return Vector2(_position.GetX() + x * cos - y * sin, _position.GetY() + x * sin + y * cos);
	}

	/// @brief
	/// @param size
	/// @param rotation
	/// @param bodySize
	/// @param bodyRotation
	void ShapeTransform::ApplyToBox(const Vector2& size, float rotation, Vector2& bodySize, float& bodyRotation) const
	{
		// Its axes turned then scaled
		float   radians = DegreeToRadian(rotation);
		float   cos = std::cos(radians);
		float   sin = std::sin(radians);
		Vector2 xAxis(cos * size.GetX() * _scale.GetX(), sin * size.GetX() * _scale.GetY());
		Vector2 yAxis(-sin * size.GetY() * _scale.GetX(), cos * size.GetY() * _scale.GetY());
		bodySize = Vector2(std::sqrt(xAxis.GetX() * xAxis.GetX() + xAxis.GetY() * xAxis.GetY()), std::sqrt(yAxis.GetX() * yAxis.GetX() + yAxis.GetY() * yAxis.GetY()));
		bodyRotation = _rotation + RadianToDegree(std::atan2(xAxis.GetY(), xAxis.GetX()));
		if (bodySize.GetX() == 0.0f)
		{
			bodyRotation = _rotation + RadianToDegree(std::atan2(yAxis.GetY(), yAxis.GetX())) - 90.0f;
		}
	}

	/// @brief
	/// @param other
	/// @return
	bool ShapeTransform::IsNear(const ShapeTransform& other) const
	{
		// Computed again from the world matrices each time its body moves: what differs by their rounding only is the same
		constexpr float tolerance = 1e-4f;
		return std::abs(_position.GetX() - other._position.GetX()) < tolerance && std::abs(_position.GetY() - other._position.GetY()) < tolerance &&
		       std::abs(std::remainder(_rotation - other._rotation, 360.0f)) < 0.01f && std::abs(_scale.GetX() - other._scale.GetX()) < tolerance &&
		       std::abs(_scale.GetY() - other._scale.GetY()) < tolerance;
	}

	/// @brief
	void Collider2dComponent::OnDestruct()
	{
		RemoveShapes();
		// As before its construction: built again if it is constructed again
		_shapesDirty = true;
	}

	/// @brief
	/// @param isTrigger
	void Collider2dComponent::SetTrigger(bool isTrigger)
	{
		_isTrigger = isTrigger;
		SetShapesDirty();
	}

	/// @brief
	/// @return
	bool Collider2dComponent::IsTrigger() const
	{
		return _isTrigger;
	}

	/// @brief
	/// @param friction
	void Collider2dComponent::SetFriction(float friction)
	{
		_friction = friction;
		SetShapesDirty();
	}

	/// @brief
	/// @return
	float Collider2dComponent::GetFriction() const
	{
		return _friction;
	}

	/// @brief
	/// @param density
	void Collider2dComponent::SetDensity(float density)
	{
		_density = density;
		SetShapesDirty();
	}

	/// @brief
	/// @return
	float Collider2dComponent::GetDensity() const
	{
		return _density;
	}

	/// @brief
	/// @return
	Rigidbody2dComponent* Collider2dComponent::GetRigidbody() const
	{
		return _rigidbody.Get();
	}

	/// @brief
	/// @return
	bool Collider2dComponent::IsOnImplicitBody() const
	{
		return _onImplicitBody;
	}

	/// @brief
	/// @return
	const Vector<Collider*>& Collider2dComponent::GetInternalShapes() const
	{
		return _shapes;
	}

	/// @brief
	void Collider2dComponent::SetShapesDirty()
	{
		_shapesDirty = true;
		RecordPropertiesChange();
	}

	/// @brief
	/// @param transform
	/// @param geometry
	void Collider2dComponent::GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const
	{
		(void)transform;
		(void)geometry;
	}

	/// @brief
	/// @return
	float Collider2dComponent::GetBounciness() const
	{
		return 0.0f;
	}

	/// @brief
	/// @param body
	/// @param toBody
	void Collider2dComponent::BuildShapes(Body& body, const ShapeTransform& toBody)
	{
		ColliderGeometry geometry;
		GetGeometry(toBody, geometry);
		for (const ColliderGeometry::Box& box : geometry._boxes)
		{
			AddShape(body.AddBoxShape(_isTrigger, box._center, box._size, box._rotation));
		}
		for (const ColliderGeometry::Circle& circle : geometry._circles)
		{
			AddShape(body.AddCircleShape(_isTrigger, circle._center, circle._radius));
		}
		for (const ColliderGeometry::Capsule& capsule : geometry._capsules)
		{
			AddShape(body.AddCapsuleShape(_isTrigger, capsule._center, capsule._height, capsule._radius, capsule._rotation));
		}
		for (const ColliderGeometry::Edge& edge : geometry._edges)
		{
			AddShape(body.AddEdgeShape(_isTrigger, edge._start, edge._end));
		}
	}

	/// @brief
	/// @param shape
	void Collider2dComponent::AddShape(Collider* shape)
	{
		shape->SetUserData(this);
		shape->SetFriction(_friction);
		shape->SetDensity(_density);
		shape->SetBounciness(GetBounciness());
		_shapes.PushBack(shape);
	}

	/// @brief
	void Collider2dComponent::SynchronizeShapes()
	{
		_shapesPending = false;
		if (GetWorld() == nullptr)
		{
			return; // Its scene removed from its world since the change
		}

		// Where they go: on the closest Rigidbody2d constructed, otherwise on its entity's static body
		Rigidbody2dComponent* rigidbody = nullptr;
		bool                  onImplicitBody = false;
		ShapeTransform        toBody;
		if (IsEnabledInHierarchy())
		{
			rigidbody = GetComponentInParent<Rigidbody2dComponent>();
			if (rigidbody != nullptr && rigidbody->GetInternalBody() == nullptr)
			{
				rigidbody = nullptr; // Not constructed
			}
			onImplicitBody = (rigidbody == nullptr);
			Matrix4 bodyMatrix = rigidbody != nullptr ? rigidbody->GetBodyMatrix() : PhysicsWorldSystem::GetImplicitBodyMatrix(*_node2d);
			toBody = ShapeTransform::FromMatrix(Matrix4::Inverse(bodyMatrix) * _node2d->GetWorldMatrix());
		}

		bool onABody = (rigidbody != nullptr || onImplicitBody);
		if (rigidbody == _rigidbody.Get() && onImplicitBody == _onImplicitBody && _shapesDirty == false && (onABody == false || toBody.IsNear(_toBody)))
		{
			return; // Its body moved with it, nothing else
		}

		RemoveShapes();
		_shapesDirty = false;
		_toBody = toBody;
		if (rigidbody != nullptr)
		{
			_rigidbody = rigidbody;
			rigidbody->_colliders.PushBack(WeakPtr<Collider2dComponent>(this));
			BuildShapes(*rigidbody->GetInternalBody(), toBody);
		}
		else if (onImplicitBody)
		{
			_onImplicitBody = true;
			BuildShapes(PhysicsWorldSystem::Get(*GetWorld())->AcquireImplicitBody(*GetOwner(), *_node2d), toBody);
		}
	}

	/// @brief
	void Collider2dComponent::RemoveShapes()
	{
		// Its state cleared first: the exit events of its shapes (sent as they are deleted) may come back to it
		Vector<Collider*>     shapes = std::move(_shapes);
		Rigidbody2dComponent* rigidbody = _rigidbody.Get();
		bool                  onImplicitBody = _onImplicitBody;
		_shapes.Clear();
		_rigidbody = nullptr;
		_onImplicitBody = false;

		if (rigidbody != nullptr)
		{
			Vector<WeakPtr<Collider2dComponent>>& colliders = rigidbody->_colliders;
			auto it = std::find_if(colliders.Begin(), colliders.End(), [this](const WeakPtr<Collider2dComponent>& collider) { return collider.Get() == this; });
			if (it != colliders.End())
			{
				colliders.Erase(it);
			}

			Body* body = rigidbody->GetInternalBody();
			for (Collider* shape : shapes)
			{
				body->RemoveShape(shape); // Its body there: deleted, it would have told it (ForgetShapes)
			}
		}
		else if (onImplicitBody)
		{
			// Its world there: its shapes are removed when it goes (OnDestruct)
			PhysicsWorldSystem* system = PhysicsWorldSystem::Get(*GetWorld());
			if (Body* body = system->FindImplicitBody(*GetOwner()))
			{
				for (Collider* shape : shapes)
				{
					body->RemoveShape(shape);
				}
			}
			system->ReleaseImplicitBody(*GetOwner());
		}
	}

	/// @brief
	void Collider2dComponent::ForgetShapes()
	{
		_shapes.Clear();
		_rigidbody = nullptr;
		SetShapesDirty(); // Another one above?
	}

	/// @brief
	/// @param body
	/// @param collision
	/// @param enter
	/// @param bodyEvent
	void Collider2dComponent::EmitCollision(const Body& body, const Collision& collision, bool enter, Event<const CollisionEvent&>* bodyEvent)
	{
		// Box2D's normal goes from A to B
		bool           onA = (collision._colliderA.GetBody() == &body);
		CollisionEvent event;
		event._collider = static_cast<Collider2dComponent*>((onA ? collision._colliderA : collision._colliderB).GetUserData());
		event._other = static_cast<Collider2dComponent*>((onA ? collision._colliderB : collision._colliderA).GetUserData());
		event._normal = onA ? collision._normal : -collision._normal;

		(enter ? event._collider->_onCollisionEnterEvent : event._collider->_onCollisionExitEvent).Emit(event);
		if (bodyEvent != nullptr)
		{
			bodyEvent->Emit(event);
		}
	}

	/// @brief
	/// @param collider
	/// @param other
	/// @param enter
	/// @param bodyEvent
	void Collider2dComponent::EmitTrigger(const Collider& collider, const Collider& other, bool enter, Event<const TriggerEvent&>* bodyEvent)
	{
		TriggerEvent event;
		event._collider = static_cast<Collider2dComponent*>(collider.GetUserData());
		event._other = static_cast<Collider2dComponent*>(other.GetUserData());

		(enter ? event._collider->_onTriggerEnterEvent : event._collider->_onTriggerExitEvent).Emit(event);
		if (bodyEvent != nullptr)
		{
			bodyEvent->Emit(event);
		}
	}

	/// @brief
	/// @return
	Event<const CollisionEvent&>& Collider2dComponent::GetOnCollisionEnterEvent()
	{
		return _onCollisionEnterEvent;
	}

	/// @brief
	/// @return
	Event<const CollisionEvent&>& Collider2dComponent::GetOnCollisionExitEvent()
	{
		return _onCollisionExitEvent;
	}

	/// @brief
	/// @return
	Event<const TriggerEvent&>& Collider2dComponent::GetOnTriggerEnterEvent()
	{
		return _onTriggerEnterEvent;
	}

	/// @brief
	/// @return
	Event<const TriggerEvent&>& Collider2dComponent::GetOnTriggerExitEvent()
	{
		return _onTriggerExitEvent;
	}
}
