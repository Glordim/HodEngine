#pragma once
#include "HodEngine/PhysicsComponents/Export.hpp"

#include "HodEngine/PhysicsComponents/Components/Collider2dComponent.hpp"
#include <HodEngine/Math/Vector2.hpp>

#include "HodEngine/Core/Vector.hpp"

namespace hod::inline physics
{
	/// @brief 
	class HOD_PHYSICS_COMPONENTS_API MultiShapeCollider2dComponent : public Collider2dComponent
	{
		REFLECTED_CLASS(MultiShapeCollider2dComponent, Collider2dComponent)

	public:

		struct CircleShape
		{
			REFLECTED_CLASS_NO_VIRTUAL(CircleShape)

			Vector2	_origin = Vector2::Zero;
			float	_radius = 1.0f;
		};

		struct BoxShape
		{
			REFLECTED_CLASS_NO_VIRTUAL(BoxShape)

			Vector2	_origin = Vector2::Zero;
			Vector2	_size = Vector2::One;
			float	_angle = 0.0f; // In degrees
		};

	public:

						MultiShapeCollider2dComponent() = default;
						MultiShapeCollider2dComponent(const MultiShapeCollider2dComponent&) = delete;
						MultiShapeCollider2dComponent(MultiShapeCollider2dComponent&&) = delete;
						~MultiShapeCollider2dComponent() override = default;

		void			operator=(const MultiShapeCollider2dComponent&) = delete;
		void			operator=(MultiShapeCollider2dComponent&&) = delete;

	public:

		void			OnStart() override;

		void			GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const override;

		void			ClearAllShapes();

		void			AddCircleShape(const CircleShape& circleShape);
		const Vector<CircleShape>&	GetCircleShapes() const;

		void			AddBoxShape(const BoxShape& boxshape);
		const Vector<BoxShape>&	GetBoxShapes() const;

	private:

		Vector<CircleShape>	_circles;
		Vector<BoxShape>		_boxes;
	};
}
