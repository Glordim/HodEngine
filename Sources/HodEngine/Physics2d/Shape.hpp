#pragma once
#include "HodEngine/Physics2d/Export.hpp"

#include <cstdint>

namespace hod::inline physics2d
{
	class Body;
	class World;

	/// @brief A shape of a Body (Body::Add...Shape): a handle, copied freely, invalid once it is destroyed (IsValid; its methods do nothing
	/// then)
	class HOD_PHYSICS2D_API Shape
	{
	public:
		Shape() = default;

		bool operator==(const Shape& other) const = default;

		bool IsValid() const;
		/// @brief The exits of what it touches sent first (WorldListener), both sides still there, then it is destroyed
		void Destroy();

		/// @brief What it stands for (its Collider2d...): given back with it in the events
		void  SetUserData(void* userData);
		void* GetUserData() const;

		Body GetBody() const;
		/// @brief A trigger (a sensor): overlap events, no collision response
		bool IsTrigger() const;

		void SetFriction(float friction);
		/// @brief Its body's mass computed again
		void SetDensity(float density);
		void SetBounciness(float bounciness);

	private:
		friend class Body;
		friend class World;

		explicit Shape(uint64_t id);

	private:
		uint64_t _id = 0; // Its Box2D id (Physics2d' internals only)
	};
}
