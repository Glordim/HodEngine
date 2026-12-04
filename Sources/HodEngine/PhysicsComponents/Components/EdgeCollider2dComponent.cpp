#include "HodEngine/PhysicsComponents/Pch.hpp"
#include "HodEngine/PhysicsComponents/Components/EdgeCollider2dComponent.hpp"
#include "HodEngine/PhysicsComponents/Components/Rigidbody2dComponent.hpp"

#include "HodEngine/Physics/Body.hpp"
#include "HodEngine/Physics/Collider.hpp"

#include "HodEngine/Game/Scene.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/Core/Math.hpp>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

#include <cmath>

namespace hod::inline physics
{
	DESCRIBE_REFLECTED_CLASS(EdgeCollider2dComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_VECTOR_LINE);
		HOD_TRAIT(ReflectionTraitCategory, "Physics/Colliders");
		HOD_TRAIT(ReflectionTraitDescription, "2D collision segment between two points");

		HOD_PROPERTY(_start, &EdgeCollider2dComponent::SetStart);
		HOD_PROPERTY(_end, &EdgeCollider2dComponent::SetEnd);
	}

	/// @brief 
	void EdgeCollider2dComponent::OnStart()
	{
		Collider2dComponent::OnStart();

		Rigidbody2dComponent* rigidbody = GetRigidbody();
		if (rigidbody == nullptr)
		{
			return;
		}
		Vector2 parentOffset = rigidbody->GetParentOffset(this);

		Vector2 scale = GetScale();
		_collider = rigidbody->GetInternalBody()->AddEdgeShape(_isTrigger, parentOffset + _start * scale, parentOffset + _end * scale);
		_collider->SetUserData(this);
	}

	/// @brief 
	/// @param start 
	void EdgeCollider2dComponent::SetStart(const Vector2& start)
	{
		_start = start;
		if (_collider != nullptr)
		{
			Rigidbody2dComponent* rigidbody = GetRigidbody();
			Vector2 parentOffset = rigidbody->GetParentOffset(this);

			Vector2 scale = GetScale();
			_collider->SetAsEdge(parentOffset + _start * scale, parentOffset + _end * scale);
		}
	}

	/// @brief 
	/// @return 
	const Vector2& EdgeCollider2dComponent::GetStart() const
	{
		return _start;
	}

	/// @brief 
	/// @param end 
	void EdgeCollider2dComponent::SetEnd(const Vector2& end)
	{
		_end = end;
		if (_collider != nullptr)
		{
			Rigidbody2dComponent* rigidbody = GetRigidbody();
			Vector2 parentOffset = rigidbody->GetParentOffset(this);

			Vector2 scale = GetScale();
			_collider->SetAsEdge(parentOffset + _start * scale, parentOffset + _end * scale);
		}
	}

	/// @brief 
	/// @return 
	const Vector2& EdgeCollider2dComponent::GetEnd() const
	{
		return _end;
	}

	/// @brief
	void EdgeCollider2dComponent::GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const
	{
		geometry._edges.PushBack({transform.Apply(_start), transform.Apply(_end)});
	}
}
