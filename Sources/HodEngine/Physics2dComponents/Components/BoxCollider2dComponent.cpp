#include "HodEngine/Physics2dComponents/Pch.hpp"
#include "HodEngine/Physics2dComponents/Components/BoxCollider2dComponent.hpp"

#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/Core/Math.hpp>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

#include <cmath>

namespace hod::inline physics2d
{
	DESCRIBE_REFLECTED_CLASS(BoxCollider2dComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_SQUARE_OUTLINE);
		HOD_TRAIT(ReflectionTraitCategory, "Physics 2D/Colliders");
		HOD_TRAIT(ReflectionTraitDescription, "Rectangular 2D collision shape");

		HOD_PROPERTY(_offset, &BoxCollider2dComponent::SetOffset);
		HOD_PROPERTY(_size, &BoxCollider2dComponent::SetSize);
		HOD_PROPERTY(_rotation, &BoxCollider2dComponent::SetRotation);
	}

	/// @brief
	void BoxCollider2dComponent::GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const
	{
		ColliderGeometry::Box box;
		box._center = transform.Apply(_offset);
		transform.ApplyToBox(_size, _rotation, box._size, box._rotation);
		geometry._boxes.PushBack(box);
	}

	/// @brief
	void BoxCollider2dComponent::SetOffset(const Vector2& offset)
	{
		_offset = offset;
		SetShapesDirty();
	}

	/// @brief
	/// @return
	const Vector2& BoxCollider2dComponent::GetOffset() const
	{
		return _offset;
	}

	/// @brief
	void BoxCollider2dComponent::SetSize(const Vector2& size)
	{
		_size = size;
		SetShapesDirty();
	}

	/// @brief
	/// @return
	const Vector2& BoxCollider2dComponent::GetSize() const
	{
		return _size;
	}

	/// @brief
	void BoxCollider2dComponent::SetRotation(float rotation)
	{
		_rotation = rotation;
		SetShapesDirty();
	}

	/// @brief
	/// @return
	float BoxCollider2dComponent::GetRotation() const
	{
		return _rotation;
	}
}
