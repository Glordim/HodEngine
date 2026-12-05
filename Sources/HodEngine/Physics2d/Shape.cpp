#include "HodEngine/Physics2d/Pch.hpp"
#include "HodEngine/Physics2d/Shape.hpp"
#include "HodEngine/Physics2d/Body.hpp"
#include "HodEngine/Physics2d/Box2dIds.hpp"
#include "HodEngine/Physics2d/World.hpp"

#include <box2d/box2d.h>

namespace hod::inline physics2d
{
	/// @brief
	/// @param id
	Shape::Shape(uint64_t id)
	: _id(id)
	{
	}

	/// @brief
	/// @return
	bool Shape::IsValid() const
	{
		return b2Shape_IsValid(ToB2Shape(_id));
	}

	/// @brief
	void Shape::Destroy()
	{
		b2ShapeId shapeId = ToB2Shape(_id);
		if (b2Shape_IsValid(shapeId) == false)
		{
			return;
		}

		World* world = static_cast<World*>(b2World_GetUserData(b2Shape_GetWorld(shapeId)));
		world->EndTouchesOf(*this);
		if (b2Shape_IsValid(shapeId)) // A listener may have destroyed it
		{
			if (b2Shape_IsSensor(shapeId))
			{
				world->RemoveTrigger(*this);
			}
			b2DestroyShape(shapeId, true);
		}
	}

	/// @brief
	/// @param userData
	void Shape::SetUserData(void* userData)
	{
		if (IsValid())
		{
			b2Shape_SetUserData(ToB2Shape(_id), userData);
		}
	}

	/// @brief
	/// @return
	void* Shape::GetUserData() const
	{
		return IsValid() ? b2Shape_GetUserData(ToB2Shape(_id)) : nullptr;
	}

	/// @brief
	/// @return
	Body Shape::GetBody() const
	{
		return IsValid() ? Body(FromB2(b2Shape_GetBody(ToB2Shape(_id)))) : Body();
	}

	/// @brief
	/// @return
	bool Shape::IsTrigger() const
	{
		return IsValid() && b2Shape_IsSensor(ToB2Shape(_id));
	}

	/// @brief
	/// @param friction
	void Shape::SetFriction(float friction)
	{
		if (IsValid())
		{
			b2Shape_SetFriction(ToB2Shape(_id), friction);
		}
	}

	/// @brief
	/// @param density
	void Shape::SetDensity(float density)
	{
		if (IsValid())
		{
			b2Shape_SetDensity(ToB2Shape(_id), density, true);
		}
	}

	/// @brief
	/// @param bounciness
	void Shape::SetBounciness(float bounciness)
	{
		if (IsValid())
		{
			b2Shape_SetRestitution(ToB2Shape(_id), bounciness);
		}
	}
}
