#include "HodEngine/Physics2dComponents/Pch.hpp"
#include "HodEngine/Physics2dComponents/Components/EdgeCollider2dComponent.hpp"

#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/Core/Math.hpp>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

#include <cmath>

namespace hod::inline physics2d
{
	DESCRIBE_REFLECTED_CLASS(EdgeCollider2dComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_VECTOR_LINE);
		HOD_TRAIT(ReflectionTraitCategory, "Physics 2D/Colliders");
		HOD_TRAIT(ReflectionTraitDescription, "2D collision segment between two points");

		HOD_PROPERTY(_start, &EdgeCollider2dComponent::SetStart);
		HOD_PROPERTY(_end, &EdgeCollider2dComponent::SetEnd);
	}

	/// @brief
	void EdgeCollider2dComponent::GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const
	{
		geometry._edges.PushBack({transform.Apply(_start), transform.Apply(_end)});
	}

	/// @brief
	void EdgeCollider2dComponent::SetStart(const Vector2& start)
	{
		_start = start;
		SetShapesDirty();
	}

	/// @brief 
	/// @return 
	const Vector2& EdgeCollider2dComponent::GetStart() const
	{
		return _start;
	}

	/// @brief
	void EdgeCollider2dComponent::SetEnd(const Vector2& end)
	{
		_end = end;
		SetShapesDirty();
	}

	/// @brief 
	/// @return 
	const Vector2& EdgeCollider2dComponent::GetEnd() const
	{
		return _end;
	}
}
