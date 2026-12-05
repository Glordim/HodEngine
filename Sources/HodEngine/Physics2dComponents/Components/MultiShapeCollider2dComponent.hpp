#pragma once
#include "HodEngine/Physics2dComponents/Export.hpp"

#include "HodEngine/Physics2dComponents/Components/Collider2dComponent.hpp"
#include <HodEngine/Math/Vector2.hpp>

#include "HodEngine/Core/Vector.hpp"

namespace hod::inline physics2d
{
	/// @brief 
	class HOD_PHYSICS2D_COMPONENTS_API MultiShapeCollider2dComponent : public Collider2dComponent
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

		void			ClearAllShapes();

		void			AddCircleShape(const CircleShape& circleShape);
		const Vector<CircleShape>&	GetCircleShapes() const;

		void			AddBoxShape(const BoxShape& boxshape);
		const Vector<BoxShape>&	GetBoxShapes() const;

		void			GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const override;

	private:

		Vector<CircleShape>	_circles;
		Vector<BoxShape>		_boxes;
	};
}
