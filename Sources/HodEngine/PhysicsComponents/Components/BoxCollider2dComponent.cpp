#include "HodEngine/PhysicsComponents/Pch.hpp"
#include "HodEngine/PhysicsComponents/Components/BoxCollider2dComponent.hpp"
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
	DESCRIBE_REFLECTED_CLASS(BoxCollider2dComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_SQUARE_OUTLINE);
		HOD_TRAIT(ReflectionTraitCategory, "Physics/Colliders");
		HOD_TRAIT(ReflectionTraitDescription, "Rectangular 2D collision shape");

		HOD_PROPERTY(_offset, &BoxCollider2dComponent::SetOffset);
		HOD_PROPERTY(_size, &BoxCollider2dComponent::SetSize);
		HOD_PROPERTY(_rotation, &BoxCollider2dComponent::SetRotation);
	}

	/// @brief
	void BoxCollider2dComponent::OnStart()
	{
		Collider2dComponent::OnStart();

		Rigidbody2dComponent* rigidbody = GetRigidbody();
		if (rigidbody == nullptr)
		{
			return;
		}
		Vector2               parentOffset = rigidbody->GetParentOffset(this);

		Vector2 scale = GetScale();
		_collider = rigidbody->GetInternalBody()->AddBoxShape(_isTrigger, parentOffset + _offset * scale, _size * scale, _rotation);
		_collider->SetUserData(this);
	}

	/// @brief
	void BoxCollider2dComponent::SetOffset(const Vector2& offset)
	{
		_offset = offset;
		if (_collider != nullptr)
		{
			Rigidbody2dComponent* rigidbody = GetRigidbody();
			Vector2               parentOffset = rigidbody->GetParentOffset(this);

			Vector2 scale = GetScale();
			_collider->SetAsBoxShape(parentOffset + _offset * scale, _size * scale, _rotation);
		}
	}

	/// @brief
	/// @return
	const Vector2& BoxCollider2dComponent::GetOffset() const
	{
		return _offset;
	}

	/// @brief
	void BoxCollider2dComponent::SetSize(const Vector2& Size)
	{
		_size = Size;
		if (_collider != nullptr)
		{
			Rigidbody2dComponent* rigidbody = GetRigidbody();
			Vector2               parentOffset = rigidbody->GetParentOffset(this);

			Vector2 scale = GetScale();
			_collider->SetAsBoxShape(parentOffset + _offset * scale, _size * scale, _rotation);
		}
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
		if (_collider != nullptr)
		{
			Rigidbody2dComponent* rigidbody = GetRigidbody();
			Vector2               parentOffset = rigidbody->GetParentOffset(this);

			Vector2 scale = GetScale();
			_collider->SetAsBoxShape(parentOffset + _offset * scale, _size * scale, _rotation);
		}
	}

	/// @brief
	/// @return
	float BoxCollider2dComponent::GetRotation() const
	{
		return _rotation;
	}

	/// @brief
	void BoxCollider2dComponent::GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const
	{
		ColliderGeometry::Box box;
		box._center = transform.Apply(_offset);
		transform.ApplyToBox(_size, _rotation, box._size, box._rotation);
		geometry._boxes.PushBack(box);
	}
}
