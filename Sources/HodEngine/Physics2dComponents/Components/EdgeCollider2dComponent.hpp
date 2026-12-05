#pragma once
#include "HodEngine/Physics2dComponents/Export.hpp"

#include "HodEngine/Physics2dComponents/Components/Collider2dComponent.hpp"

#include "HodEngine/Core/Vector.hpp"

namespace hod::inline physics2d
{
	/// @brief 
	class HOD_PHYSICS2D_COMPONENTS_API EdgeCollider2dComponent : public Collider2dComponent
	{
		REFLECTED_CLASS(EdgeCollider2dComponent, Collider2dComponent)

	public:

						EdgeCollider2dComponent() = default;
						EdgeCollider2dComponent(const EdgeCollider2dComponent&) = delete;
						EdgeCollider2dComponent(EdgeCollider2dComponent&&) = delete;
						~EdgeCollider2dComponent() override = default;

		void			operator=(const EdgeCollider2dComponent&) = delete;
		void			operator=(EdgeCollider2dComponent&&) = delete;

	public:

		void			SetStart(const Vector2& start);
		const Vector2&	GetStart() const;

		void			SetEnd(const Vector2& end);
		const Vector2&	GetEnd() const;

		void			GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const override;

	private:

		Vector2			_start = Vector2(-0.5f, 0.0f);
		Vector2			_end = Vector2(0.5f, 0.0f);
	};
}
