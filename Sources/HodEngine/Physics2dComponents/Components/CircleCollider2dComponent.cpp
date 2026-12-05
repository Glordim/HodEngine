#include "HodEngine/Physics2dComponents/Pch.hpp"
#include "HodEngine/Physics2dComponents/Components/CircleCollider2dComponent.hpp"

#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/Core/Math.hpp>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

#include <cmath>

namespace hod::inline physics2d
{
	DESCRIBE_REFLECTED_CLASS(CircleCollider2dComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_CIRCLE_OUTLINE);
		HOD_TRAIT(ReflectionTraitCategory, "Physics 2D/Colliders");
		HOD_TRAIT(ReflectionTraitDescription, "Circular 2D collision shape");

		HOD_PROPERTY(_offset, &CircleCollider2dComponent::SetOffset);
		HOD_PROPERTY(_radius, &CircleCollider2dComponent::SetRadius);

		HOD_PROPERTY(_bounciness); // tmp
	}

	/// @brief
	void CircleCollider2dComponent::GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const
	{
		ColliderGeometry::Circle circle;
		circle._center = transform.Apply(_offset);
		circle._radius = _radius * Max(std::abs(transform._scale.GetX()), std::abs(transform._scale.GetY()));
		geometry._circles.PushBack(circle);
	}

	/// @brief
	/// @return
	float CircleCollider2dComponent::GetBounciness() const
	{
		return _bounciness;
	}

	/// @brief
	void CircleCollider2dComponent::SetOffset(const Vector2& offset)
	{
		_offset = offset;
		SetShapesDirty();
	}

	/// @brief 
	/// @return 
	const Vector2& CircleCollider2dComponent::GetOffset() const
	{
		return _offset;
	}

	/// @brief
	void CircleCollider2dComponent::SetRadius(float radius)
	{
		_radius = radius;
		SetShapesDirty();
	}

	/// @brief 
	/// @return 
	float CircleCollider2dComponent::GetRadius() const
	{
		return _radius;
	}
}
