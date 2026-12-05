#include "HodEngine/Physics2dComponents/Pch.hpp"
#include "HodEngine/Physics2dComponents/Components/CapsuleCollider2dComponent.hpp"

#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/Core/Math.hpp>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

#include <cmath>

namespace hod::inline physics2d
{
	DESCRIBE_REFLECTED_CLASS(CapsuleCollider2dComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_PILL);
		HOD_TRAIT(ReflectionTraitCategory, "Physics 2D/Colliders");
		HOD_TRAIT(ReflectionTraitDescription, "Capsule-shaped 2D collision shape");

		HOD_PROPERTY(_offset, &CapsuleCollider2dComponent::SetOffset);
		HOD_PROPERTY(_height, &CapsuleCollider2dComponent::SetHeight);
		HOD_PROPERTY(_radius, &CapsuleCollider2dComponent::SetRadius);
		HOD_PROPERTY(_rotation, &CapsuleCollider2dComponent::SetRotation);
	}

	/// @brief
	void CapsuleCollider2dComponent::GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const
	{
		// The box around it: its width its diameter
		Vector2                   size;
		ColliderGeometry::Capsule capsule;
		capsule._center = transform.Apply(_offset);
		transform.ApplyToBox(Vector2(_radius * 2.0f, _height), _rotation, size, capsule._rotation);
		capsule._height = size.GetY();
		capsule._radius = size.GetX() * 0.5f;
		geometry._capsules.PushBack(capsule);
	}

	/// @brief
	void CapsuleCollider2dComponent::SetOffset(const Vector2& offset)
	{
		_offset = offset;
		SetShapesDirty();
	}

	/// @brief 
	/// @return 
	const Vector2& CapsuleCollider2dComponent::GetOffset() const
	{
		return _offset;
	}

	/// @brief
	void CapsuleCollider2dComponent::SetHeight(float height)
	{
		_height = height;
		SetShapesDirty();
	}

	/// @brief 
	/// @return 
	float CapsuleCollider2dComponent::GetHeight() const
	{
		return _height;
	}

	/// @brief
	void CapsuleCollider2dComponent::SetRadius(float radius)
	{
		_radius = radius;
		SetShapesDirty();
	}

	/// @brief 
	/// @return 
	float CapsuleCollider2dComponent::GetRadius() const
	{
		return _radius;
	}

	/// @brief
	void CapsuleCollider2dComponent::SetRotation(float rotation)
	{
		_rotation = rotation;
		SetShapesDirty();
	}

	/// @brief 
	/// @return 
	float CapsuleCollider2dComponent::GetRotation() const
	{
		return _rotation;
	}
}
