#pragma once
#include "HodEngine/Physics2d/Export.hpp"

#include "HodEngine/Physics2d/Body.hpp"

#include "HodEngine/Math/Vector2.hpp"

#include <cstdint>

namespace hod::inline physics2d
{
	class World;

	/// @brief A point of a body pulled towards a target by a spring (World::CreateMouseJoint): dragging it with the mouse or a finger,
	/// through the simulation (what it meets pushes back). A handle, copied freely, invalid once it or its body is destroyed (IsValid;
	/// its methods do nothing then). Positions in the world
	class HOD_PHYSICS2D_API MouseJoint
	{
	public:
		MouseJoint() = default;

		bool operator==(const MouseJoint& other) const = default;

		bool IsValid() const;
		void Destroy();

		/// @brief Where its point is pulled to, its body woken
		void    SetTarget(const Vector2& target);
		Vector2 GetTarget() const;

		/// @brief The body pulled
		Body GetBody() const;

		/// @brief Its point on its body, in the world: where the body was held, following it
		Vector2 GetAnchor() const;

		/// @brief The most it pulls with: how heavy what it can lift is (a multiple of its body's weight, Body::GetMass)
		void  SetMaxForce(float maxForce);
		float GetMaxForce() const;

	private:
		friend class World;

		explicit MouseJoint(uint64_t id);

	private:
		uint64_t _id = 0; // Its Box2D id (Physics2d' internals only)
	};
}
