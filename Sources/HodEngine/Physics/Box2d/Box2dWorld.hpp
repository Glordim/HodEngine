#pragma once
#include "HodEngine/Physics/Export.hpp"
#include "HodEngine/Physics/World.hpp"

#include "HodEngine/Core/Vector.hpp"
#include "HodEngine/Math/Vector2.hpp"

#include <box2d/id.h>

namespace hod::inline physics
{
	class Box2dCollider;
	
	/// @brief 
	class HOD_PHYSICS_API Box2dWorld : public World
	{
	public:
				Box2dWorld();
				~Box2dWorld() override;

	public:

		Body*				CreateBody(Body::Type type, const Vector2& position, float rotation) override;
		void				DeleteBody(Body* body) override;

		void				Update(float dt) override;

		bool				Raycast(const Vector2& origin, const Vector2& dir, float distance, RaycastResult& result) override;

		Box2dCollider*		FindColliderByB2ShapeId(b2ShapeId shapeId) const;

		b2WorldId			GetWorldId() const;

		/// @brief The contacts and the trigger overlaps of a shape about to be destroyed ended, their exit events sent now, while the
		/// colliders of both sides are still there (Box2D's own end event for it, after the next step, can't be read: its shape gone)
		void				EndTouchesOf(b2ShapeId shape);

	private:

		/// @brief To both bodies (each its own side), unless a shape was destroyed (by a callback before) in the meantime
		static void			DispatchCollision(b2ShapeId shapeA, b2ShapeId shapeB, const Vector2& normal, bool enter);
		static void			DispatchTrigger(b2ShapeId sensor, b2ShapeId visitor, bool enter);

	private:

		b2WorldId			_worldId = {};
		bool				_clearing = false; // Deleted: no event
	};
}
