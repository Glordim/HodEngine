#pragma once
#include "HodEngine/Physics2dComponents/Export.hpp"

#include "HodEngine/Physics2dComponents/Components/Collider2dComponent.hpp"

#include "HodEngine/Core/Vector.hpp"

namespace hod::inline physics2d
{
	/// @brief 
	class HOD_PHYSICS2D_COMPONENTS_API CircleCollider2dComponent : public Collider2dComponent
	{
		REFLECTED_CLASS(CircleCollider2dComponent, Collider2dComponent)

	public:

						CircleCollider2dComponent() = default;
						CircleCollider2dComponent(const CircleCollider2dComponent&) = delete;
						CircleCollider2dComponent(CircleCollider2dComponent&&) = delete;
						~CircleCollider2dComponent() override = default;

		void			operator=(const CircleCollider2dComponent&) = delete;
		void			operator=(CircleCollider2dComponent&&) = delete;

	public:

		void			SetOffset(const Vector2& offset);
		const Vector2&	GetOffset() const;

		void			SetRadius(float radius);
		float			GetRadius() const;

		void			GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const override;

	protected:

		float			GetBounciness() const override;

	private:

		Vector2			_offset = Vector2::Zero;
		float			_radius = 0.5f;

		float			_bounciness = 0.0f; // tmp
	};
}
