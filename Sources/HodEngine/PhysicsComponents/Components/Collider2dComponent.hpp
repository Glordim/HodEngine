#pragma once
#include "HodEngine/PhysicsComponents/Export.hpp"

#include "HodEngine/Game/Component.hpp"
#include "HodEngine/Game/RequiredComponent.hpp"
#include "HodEngine/PhysicsComponents/Components/CollisionEvent.hpp"
#include "HodEngine/Core/Event.hpp"
#include "HodEngine/Math/Vector2.hpp"

#include "HodEngine/Core/Vector.hpp"

namespace hod::inline physics
{
	class Body;
	class Collider;
	struct Collision;
}

namespace hod::inline game
{
	class Node2dComponent;
}

namespace hod::inline math
{
	class Matrix4;
}

namespace hod::inline physics
{
	class Rigidbody2dComponent;

	/// @brief From a collider's node's space to another (its body's, the world's): its offset, rotation and scale there
	struct HOD_PHYSICS_COMPONENTS_API ShapeTransform
	{
		Vector2 _position = Vector2::Zero;
		float   _rotation = 0.0f; // In degrees
		Vector2 _scale = Vector2::One;

		/// @brief The one of a matrix (a node's space to another): no skew, a mirror on its y axis
		static ShapeTransform FromMatrix(const Matrix4& matrix);

		/// @brief A point of its node's space in its body's
		Vector2 Apply(const Vector2& point) const;
		/// @brief A box of its node's space (centered, turned by rotation in degrees) in its body's: its scale applied after its rotation
		/// (a box turned in a node stretched along one axis), what isn't a box anymore (a non-uniform scale and a rotation other than a
		/// quarter turn) approximated
		void    ApplyToBox(const Vector2& size, float rotation, Vector2& bodySize, float& bodyRotation) const;

		bool IsNear(const ShapeTransform& other) const;
	};

	/// @brief The shapes of a collider in a space (see Collider2dComponent::GetGeometry), angles in degrees
	struct HOD_PHYSICS_COMPONENTS_API ColliderGeometry
	{
		struct Box
		{
			Vector2 _center;
			Vector2 _size;
			float   _rotation = 0.0f;
		};

		struct Circle
		{
			Vector2 _center;
			float   _radius = 0.0f;
		};

		/// @brief Its height along its y axis before its rotation, its round ends included
		struct Capsule
		{
			Vector2 _center;
			float   _height = 0.0f;
			float   _radius = 0.0f;
			float   _rotation = 0.0f;
		};

		struct Edge
		{
			Vector2 _start;
			Vector2 _end;
		};

		Vector<Box>     _boxes;
		Vector<Circle>  _circles;
		Vector<Capsule> _capsules;
		Vector<Edge>    _edges;
	};

	/// @brief The base of the colliders: its shapes are its data (its properties), put on the body of the closest Rigidbody2d (its entity's,
	/// otherwise above), without one on a static body of its entity's (implicit, made by the PhysicsWorldSystem, shared by the entity's
	/// colliders without a Rigidbody2d, following its node), by the PhysicsWorldSystem, in the editor as in play, from its world's log:
	/// while it is in effect, built again when a property changes (its setters, RecordPropertiesChange) or when its node moves in its
	/// body's space (an offset, a scale, another parent: not when its body moves with it). Never built by itself. A Rigidbody2d added
	/// above it later takes it, removed it gives it back to the next one above or to its entity's static body
	/// Its collisions and triggers are its events, with or without a Rigidbody2d (also emitted by its Rigidbody2d for all its colliders)
	class HOD_PHYSICS_COMPONENTS_API Collider2dComponent : public Component
	{
		REFLECTED_CLASS(Collider2dComponent, Component)

	public:

						Collider2dComponent() = default;
						Collider2dComponent(const Collider2dComponent&) = delete;
						Collider2dComponent(Collider2dComponent&&) = delete;
						~Collider2dComponent() override = default;

		void			operator=(const Collider2dComponent&) = delete;
		void			operator=(Collider2dComponent&&) = delete;

	public:

		void			OnDestruct() override;

		void			SetTrigger(bool isTrigger);
		bool			IsTrigger() const;

		void			SetFriction(float friction);
		float			GetFriction() const;

		void			SetDensity(float density);
		float			GetDensity() const;

		/// @return The one its shapes are on, nullptr if they are on none (not in effect) or on its entity's static body (no Rigidbody2d)
		Rigidbody2dComponent*		GetRigidbody() const;
		/// @return Its shapes are on its entity's static body: no Rigidbody2d on it or above
		bool						IsOnImplicitBody() const;
		/// @return Its shapes in its body, empty if they are on none
		const Vector<Collider*>&	GetInternalShapes() const;

		/// @brief Its shapes from its properties, through transform: what its body gets (its node's space to its body's, see
		/// SynchronizeShapes), what its gizmo draws (to the world), the same
		virtual void				GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const;

		Event<const CollisionEvent&>&	GetOnCollisionEnterEvent();
		Event<const CollisionEvent&>&	GetOnCollisionExitEvent();

		Event<const TriggerEvent&>&		GetOnTriggerEnterEvent();
		Event<const TriggerEvent&>&		GetOnTriggerExitEvent();

	protected:

		/// @brief Its shapes to build again: by its setters
		void			SetShapesDirty();

		/// @brief Of each of its shapes
		virtual float	GetBounciness() const;

	private:

		friend class PhysicsWorldSystem;
		friend class Rigidbody2dComponent;

		/// @brief Its shapes on the body they should be on now, built again if they changed. Called by the PhysicsWorldSystem
		void			SynchronizeShapes();
		/// @brief Its geometry put on its body
		/// @param toBody Its node's space to its body's
		void			BuildShapes(Body& body, const ShapeTransform& toBody);
		/// @brief One of its shapes, created on its body by BuildShapes: its own from now on (removed with the others), its material set
		void			AddShape(Collider* shape);
		/// @brief Its shapes removed from its body
		void			RemoveShapes();
		/// @brief Its body deleted with its shapes (its Rigidbody2d destructed): on none now, put on another one at the next synchronization
		void			ForgetShapes();

		/// @brief A contact of a body (a Rigidbody2d's, an implicit one), its event emitted by its collider there then by bodyEvent (its
		/// Rigidbody2d's, nullptr for an implicit body)
		static void		EmitCollision(const Body& body, const Collision& collision, bool enter, Event<const CollisionEvent&>* bodyEvent);
		/// @param collider On the body the event is for
		static void		EmitTrigger(const Collider& collider, const Collider& other, bool enter, Event<const TriggerEvent&>* bodyEvent);

	protected:

		bool			_isTrigger = false;
		float			_friction = 0.5f;
		float			_density = 1.0f;

		RequiredComponent<Node2dComponent>	_node2d;

	private:

		Vector<Collider*>				_shapes;
		WeakPtr<Rigidbody2dComponent>	_rigidbody;
		ShapeTransform					_toBody;
		bool							_shapesDirty = true;
		bool							_shapesPending = false; // In the PhysicsWorldSystem's list for its synchronization
		bool							_onImplicitBody = false;

		Event<const CollisionEvent&>	_onCollisionEnterEvent;
		Event<const CollisionEvent&>	_onCollisionExitEvent;

		Event<const TriggerEvent&>		_onTriggerEnterEvent;
		Event<const TriggerEvent&>		_onTriggerExitEvent;
	};
}
