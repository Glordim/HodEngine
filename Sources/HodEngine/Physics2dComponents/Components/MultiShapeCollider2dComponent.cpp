#include "HodEngine/Physics2dComponents/Pch.hpp"
#include "HodEngine/Physics2dComponents/Components/MultiShapeCollider2dComponent.hpp"

#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/Core/Math.hpp>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

#include <cmath>

namespace hod::inline physics2d
{
	DESCRIBE_REFLECTED_CLASS(MultiShapeCollider2dComponent::CircleShape)
	{
		HOD_PROPERTY(_origin);
		HOD_PROPERTY(_radius);
	}

	DESCRIBE_REFLECTED_CLASS(MultiShapeCollider2dComponent::BoxShape)
	{
		HOD_PROPERTY(_origin);
		HOD_PROPERTY(_size);
		HOD_PROPERTY(_angle);
	}

	DESCRIBE_REFLECTED_CLASS(MultiShapeCollider2dComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_SHAPE_PLUS_OUTLINE);
		HOD_TRAIT(ReflectionTraitCategory, "Physics 2D/Colliders");
		HOD_TRAIT(ReflectionTraitDescription, "2D collision shape made of several circles and boxes");

		HOD_PROPERTY(_circles);
		HOD_PROPERTY(_boxes);
	}

	/// @brief
	void MultiShapeCollider2dComponent::GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const
	{
		float circleScale = Max(std::abs(transform._scale.GetX()), std::abs(transform._scale.GetY()));
		for (const CircleShape& circle : _circles)
		{
			geometry._circles.PushBack({transform.Apply(circle._origin), circle._radius * circleScale});
		}
		for (const BoxShape& boxShape : _boxes)
		{
			ColliderGeometry::Box box;
			box._center = transform.Apply(boxShape._origin);
			transform.ApplyToBox(boxShape._size, boxShape._angle, box._size, box._rotation);
			geometry._boxes.PushBack(box);
		}
	}

	/// @brief
	void MultiShapeCollider2dComponent::ClearAllShapes()
	{
		_circles.Clear();
		_boxes.Clear();
		SetShapesDirty();
	}

	/// @brief
	/// @param circleShape
	void MultiShapeCollider2dComponent::AddCircleShape(const CircleShape& circleShape)
	{
		_circles.PushBack(circleShape);
		SetShapesDirty();
	}

	/// @brief
	/// @return
	const Vector<MultiShapeCollider2dComponent::CircleShape>& MultiShapeCollider2dComponent::GetCircleShapes() const
	{
		return _circles;
	}

	/// @brief
	/// @param boxshape
	void MultiShapeCollider2dComponent::AddBoxShape(const BoxShape& boxshape)
	{
		_boxes.PushBack(boxshape);
		SetShapesDirty();
	}

	/// @brief
	/// @return
	const Vector<MultiShapeCollider2dComponent::BoxShape>& MultiShapeCollider2dComponent::GetBoxShapes() const
	{
		return _boxes;
	}
}
