#pragma once
#include "HodEngine/Physics/Export.hpp"

#include "HodEngine/Core/Vector.hpp"
#include "HodEngine/Math/Vector2.hpp"

namespace hod::inline physics
{
	class Body;

	/// @brief 
	class HOD_PHYSICS_API Collider
	{
	public:
							Collider(Body* body);
		virtual				~Collider() = default;

	public:

		void				SetUserData(void* userData);
		void*				GetUserData() const;

		virtual void		SetAsEdge(const Vector2& startPosition, const Vector2& endPosition) = 0;
		virtual void		SetAsCircleShape(const Vector2& position, float radius) = 0;
		virtual void		SetAsCapsuleShape(const Vector2& position, float height, float radius, float angle) = 0;
		virtual void		SetAsBoxShape(const Vector2& position, const Vector2& size, float angle) = 0;
		virtual void		SetAsConvexShape(const Vector<Vector2>& vertices) = 0;

		virtual void		SetBounciness(float bounciness) = 0;
		virtual void		SetFriction(float friction) = 0;
		/// @brief Its body's mass computed again
		virtual void		SetDensity(float density) = 0;

		Body*				GetBody() const;

	private:

		Body*				_body = nullptr;
		void*				_userData = nullptr;
	};
}
