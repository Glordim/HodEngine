#include <gtest/gtest.h>

#include <HodEngine/Physics2d/World.hpp>

#include <vector>

namespace hod
{
	/// @brief What a physics2d::World tells, counted
	class CountingListener : public physics2d::WorldListener
	{
	public:
		void OnBodyMoved(Body, const Vector2&, float) override
		{
			++_moves;
		}

		void OnContactBegin(const Contact&) override
		{
			++_contactBegins;
		}

		void OnContactEnd(const Contact& contact) override
		{
			++_contactEnds;
			_endsValid = _endsValid && contact._shapeA.IsValid() && contact._shapeB.IsValid();
		}

		void OnTriggerBegin(const TriggerOverlap&) override
		{
			++_triggerBegins;
		}

		void OnTriggerEnd(const TriggerOverlap&) override
		{
			++_triggerEnds;
		}

		int  _moves = 0;
		int  _contactBegins = 0;
		int  _contactEnds = 0;
		int  _triggerBegins = 0;
		int  _triggerEnds = 0;
		bool _endsValid = true;
	};

	// Physics2d alone, without Game: a world, its bodies, its events
	TEST(World, ContactBeginThenEndWhenAShapeIsDestroyed)
	{
		physics2d::World   world;
		CountingListener listener;
		world.SetListener(&listener);

		Body ground = world.CreateBody(Body::Type::Static, Vector2(0.0f, -1.0f), 0.0f);
		ground.AddBoxShape(false, Vector2::Zero, Vector2(10.0f, 1.0f), 0.0f);
		ground.SetEnabled(true);
		Body box = world.CreateBody(Body::Type::Dynamic, Vector2(0.0f, 0.5f), 0.0f);
		Shape boxShape = box.AddBoxShape(false, Vector2::Zero, Vector2::One, 0.0f);
		box.SetEnabled(true);

		for (int step = 0; step < 60 && listener._contactBegins == 0; ++step)
		{
			world.Step(1.0f / 60.0f);
		}
		EXPECT_EQ(listener._contactBegins, 1);
		EXPECT_GT(listener._moves, 0);

		boxShape.Destroy();
		EXPECT_FALSE(boxShape.IsValid());
		EXPECT_EQ(listener._contactEnds, 1); // At once, both sides there
		EXPECT_TRUE(listener._endsValid);
		world.Step(1.0f / 60.0f);
		EXPECT_EQ(listener._contactEnds, 1); // Box2D's own, its shape gone, not given

		box.Destroy();
		EXPECT_FALSE(box.IsValid());
		box.SetVelocity(Vector2::One); // Nothing: invalid
		EXPECT_EQ(box.GetShapeCount(), 0u);
	}

	// The convex hull of points: a shape if they make one
	TEST(World, ConvexShape)
	{
		physics2d::World world;
		Body         body = world.CreateBody(Body::Type::Static, Vector2::Zero, 0.0f);

		Vector<Vector2> triangle = {Vector2(0.0f, 0.0f), Vector2(1.0f, 0.0f), Vector2(0.0f, 1.0f)};
		Shape           shape = body.AddConvexShape(false, triangle);
		EXPECT_TRUE(shape.IsValid());
		EXPECT_EQ(shape.GetBody(), body);

		Vector<Vector2> aligned = {Vector2(0.0f, 0.0f), Vector2(1.0f, 0.0f), Vector2(2.0f, 0.0f)};
		EXPECT_FALSE(body.AddConvexShape(false, aligned).IsValid());
		EXPECT_EQ(body.GetShapeCount(), 1u);
	}

	// A trigger destroyed with a shape in it: its exit at once
	TEST(World, TriggerEndWhenTheVisitorIsDestroyed)
	{
		physics2d::World   world;
		CountingListener listener;
		world.SetListener(&listener);

		Body zone = world.CreateBody(Body::Type::Static, Vector2::Zero, 0.0f);
		zone.AddBoxShape(true, Vector2::Zero, Vector2(4.0f, 4.0f), 0.0f);
		zone.SetEnabled(true);
		Body visitor = world.CreateBody(Body::Type::Dynamic, Vector2::Zero, 0.0f);
		visitor.SetGravityScale(0.0f);
		visitor.AddCircleShape(false, Vector2::Zero, 0.5f);
		visitor.SetEnabled(true);

		world.Step(1.0f / 60.0f);
		world.Step(1.0f / 60.0f);
		ASSERT_EQ(listener._triggerBegins, 1);

		visitor.Destroy();
		EXPECT_EQ(listener._triggerEnds, 1);
		world.Step(1.0f / 60.0f);
		EXPECT_EQ(listener._triggerEnds, 1);
	}
}
