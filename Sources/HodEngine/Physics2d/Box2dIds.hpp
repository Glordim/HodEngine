#pragma once
// Physics2d' internals only (its .cpp): the handles' Box2D ids. Never included by a header of Physics2d: Box2D isn't seen outside

#include <box2d/id.h>

#include <bit>
#include <cstdint>

namespace hod::inline physics2d
{
	static_assert(sizeof(b2BodyId) == sizeof(uint64_t));
	static_assert(sizeof(b2ShapeId) == sizeof(uint64_t));
	static_assert(sizeof(b2WorldId) == sizeof(uint32_t));
	static_assert(sizeof(b2JointId) == sizeof(uint64_t));

	// Box2D's null ids are all zeros, as the handles' default
	inline b2BodyId ToB2Body(uint64_t id)
	{
		return std::bit_cast<b2BodyId>(id);
	}

	inline b2ShapeId ToB2Shape(uint64_t id)
	{
		return std::bit_cast<b2ShapeId>(id);
	}

	inline b2WorldId ToB2World(uint32_t id)
	{
		return std::bit_cast<b2WorldId>(id);
	}

	inline b2JointId ToB2Joint(uint64_t id)
	{
		return std::bit_cast<b2JointId>(id);
	}

	inline uint64_t FromB2(b2JointId id)
	{
		return std::bit_cast<uint64_t>(id);
	}

	inline uint64_t FromB2(b2BodyId id)
	{
		return std::bit_cast<uint64_t>(id);
	}

	inline uint64_t FromB2(b2ShapeId id)
	{
		return std::bit_cast<uint64_t>(id);
	}

	inline uint32_t FromB2(b2WorldId id)
	{
		return std::bit_cast<uint32_t>(id);
	}
}
