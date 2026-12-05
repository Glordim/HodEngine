#pragma once
#include "HodEngine/Physics2dComponents/Export.hpp"

#include "HodEngine/Math/Vector2.hpp"

namespace hod::inline physics2d
{
	class Collider2dComponent;

	/// @brief A contact between two colliders, seen from one of them: emitted by it (Collider2dComponent) and by its Rigidbody2d if it has one
	struct CollisionEvent
	{
		Collider2dComponent* _collider; // The one it is emitted for (or one of its Rigidbody2d's)
		Collider2dComponent* _other;    // The other one: its Rigidbody2d through GetRigidbody(), nullptr without one
		Vector2              _normal;   // From _collider towards _other
	};

	/// @brief A collider overlapping a trigger, seen from one of them: emitted by it (Collider2dComponent) and by its Rigidbody2d if it has one
	struct TriggerEvent
	{
		Collider2dComponent* _collider; // The one it is emitted for (or one of its Rigidbody2d's)
		Collider2dComponent* _other;    // The other one: its Rigidbody2d through GetRigidbody(), nullptr without one
	};
}
