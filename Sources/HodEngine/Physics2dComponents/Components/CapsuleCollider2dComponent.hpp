#pragma once
#include "HodEngine/Physics2dComponents/Export.hpp"

#include "HodEngine/Physics2dComponents/Components/Collider2dComponent.hpp"

#include "HodEngine/Core/Vector.hpp"

namespace hod::inline physics2d
{
	/// @brief 
	class HOD_PHYSICS2D_COMPONENTS_API CapsuleCollider2dComponent : public Collider2dComponent
	{
		REFLECTED_CLASS(CapsuleCollider2dComponent, Collider2dComponent)

	public:

						CapsuleCollider2dComponent() = default;
						CapsuleCollider2dComponent(const CapsuleCollider2dComponent&) = delete;
						CapsuleCollider2dComponent(CapsuleCollider2dComponent&&) = delete;
						~CapsuleCollider2dComponent() override = default;

		void			operator=(const CapsuleCollider2dComponent&) = delete;
		void			operator=(CapsuleCollider2dComponent&&) = delete;

	public:

		void			SetOffset(const Vector2& offset);
		const Vector2&	GetOffset() const;
		
		void			SetHeight(float height);
		float			GetHeight() const;

		void			SetRadius(float radius);
		float			GetRadius() const;

		void			SetRotation(float rotation);
		float			GetRotation() const;

		void			GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const override;

	private:

		Vector2			_offset = Vector2::Zero;
		float			_height = 1.0f;
		float			_radius = 0.20f;
		float			_rotation = 0.0f;
	};
}
