#pragma once
#include "HodEngine/Physics/Export.hpp"
#include "HodEngine/Physics/Collider.hpp"

#include "HodEngine/Core/Vector.hpp"
#include "HodEngine/Math/Vector2.hpp"

#include <box2d/id.h>

namespace hod::inline physics
{
	class Body;

	/// @brief 
	class HOD_PHYSICS_API Box2dCollider : public Collider
	{
	public:
				Box2dCollider(Body* body, bool isTrigger);
				~Box2dCollider() override;

	public:

		void	SetAsEdge(const Vector2& startPosition, const Vector2& endPosition) override;
		void	SetAsCircleShape(const Vector2& position, float radius) override;
		void	SetAsCapsuleShape(const Vector2& position, float height, float radius, float angle) override;
		void	SetAsBoxShape(const Vector2& position, const Vector2& size, float angle) override;
		void	SetAsConvexShape(const Vector<Vector2>& vertices) override;

		void	SetBounciness(float bounciness) override;
		void	SetFriction(float friction) override;
		void	SetDensity(float density) override;

		b2ShapeId	GetShapeId() const;

	private:

		b2ShapeId	_shape = b2_nullShapeId;
	};
}
