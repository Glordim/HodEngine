#pragma once
#include "HodEngine/PhysicsComponents/Export.hpp"

#include "HodEngine/Game/Component.hpp"
#include "HodEngine/Game/RequiredComponent.hpp"
#include "HodEngine/Math/Vector2.hpp"

#include "HodEngine/Core/Vector.hpp"

namespace hod::inline physics
{
	class Collider;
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

		/*
	struct HOD_PHYSICS_COMPONENTS_API EdgeShape : public Shape
	{
		REFLECTED_CLASS(EdgeShape, Shape, HOD_PHYSICS_COMPONENTS_API)
	public:

		~EdgeShape() override = default;

		Vector2 _start;
		Vector2 _end;
	};

	struct HOD_PHYSICS_COMPONENTS_API CircleShape : public Shape
	{
		REFLECTED_CLASS(CircleShape, Shape, HOD_PHYSICS_COMPONENTS_API)
	public:

		~CircleShape() override = default;

		Vector2	_origin;
		float	_radius;
	};

	struct HOD_PHYSICS_COMPONENTS_API BoxShape : public Shape
	{
		REFLECTED_CLASS(BoxShape, Shape, HOD_PHYSICS_COMPONENTS_API)
	public:

		~BoxShape() override = default;

		Vector2	_origin;
		Vector2	_size;
		float	_angle;
	};
		*/

	/// @brief 
	class HOD_PHYSICS_COMPONENTS_API Collider2dComponent : public Component
	{
		REFLECTED_CLASS(Collider2dComponent, Component)

	public:

						Collider2dComponent();
						Collider2dComponent(const Collider2dComponent&) = delete;
						Collider2dComponent(Collider2dComponent&&) = delete;
						~Collider2dComponent() override;

		void			operator=(const Collider2dComponent&) = delete;
		void			operator=(Collider2dComponent&&) = delete;

	public:

		void			OnStart() override;

		Rigidbody2dComponent*		GetRigidbody();
		Vector2						GetScale() const;

		/// @brief Its shapes from its properties, through transform (its node's space to another): what its gizmo draws (to the world)
		virtual void				GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const;

	protected:

		Collider*	_collider = nullptr;

		bool			_isTrigger = false;
		float			_friction = 0.5f;
		float			_density = 1.0f;

		WeakPtr<Rigidbody2dComponent>	_rigidbody;

		RequiredComponent<Node2dComponent>	_node2d;
	};
}
