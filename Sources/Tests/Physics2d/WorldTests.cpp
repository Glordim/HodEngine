#include <gtest/gtest.h>

#include <HodEngine/Physics2d/World.hpp>

#include <algorithm>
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

	// A dynamic body with a 1x1 box, enabled, at position
	static Body NewDynamicBox(physics2d::World& world, const Vector2& position)
	{
		Body body = world.CreateBody(Body::Type::Dynamic, position, 0.0f);
		body.AddBoxShape(false, Vector2::Zero, Vector2::One, 0.0f);
		body.SetEnabled(true);
		return body;
	}

	// Held where it was taken, then pulled to its target against the gravity, held there
	TEST(World, MouseJointPullsItsBodyToItsTarget)
	{
		physics2d::World world;
		Body             box = NewDynamicBox(world, Vector2::Zero);
		ASSERT_GT(box.GetMass(), 0.0f);

		MouseJoint joint = world.CreateMouseJoint(box, Vector2(0.25f, 0.25f), 1000.0f * box.GetMass() * 9.8f);
		ASSERT_TRUE(joint.IsValid());
		EXPECT_EQ(joint.GetBody(), box);
		EXPECT_NEAR(joint.GetAnchor().GetX(), 0.25f, 0.001f);
		EXPECT_NEAR(joint.GetAnchor().GetY(), 0.25f, 0.001f);
		EXPECT_NEAR(joint.GetTarget().GetX(), 0.25f, 0.001f);

		joint.SetTarget(Vector2(3.0f, 2.0f));
		for (int step = 0; step < 180; ++step)
		{
			world.Step(1.0f / 60.0f);
		}
		EXPECT_NEAR(joint.GetAnchor().GetX(), 3.0f, 0.05f);
		EXPECT_NEAR(joint.GetAnchor().GetY(), 2.0f, 0.05f);
	}

	// Let go: the body falls again. Its body destroyed: invalid, doing nothing
	TEST(World, MouseJointDestroyed)
	{
		physics2d::World world;
		Body             box = NewDynamicBox(world, Vector2::Zero);
		MouseJoint       joint = world.CreateMouseJoint(box, Vector2::Zero, 1000.0f * box.GetMass() * 9.8f);
		for (int step = 0; step < 30; ++step)
		{
			world.Step(1.0f / 60.0f);
		}
		EXPECT_NEAR(box.GetPosition().GetY(), 0.0f, 0.05f); // Held

		joint.Destroy();
		EXPECT_FALSE(joint.IsValid());
		joint.Destroy(); // Nothing
		for (int step = 0; step < 30; ++step)
		{
			world.Step(1.0f / 60.0f);
		}
		EXPECT_LT(box.GetPosition().GetY(), -0.5f);

		MouseJoint other = world.CreateMouseJoint(box, box.GetPosition(), 1.0f);
		ASSERT_TRUE(other.IsValid());
		box.Destroy();
		EXPECT_FALSE(other.IsValid());
		other.SetTarget(Vector2::One); // Nothing: invalid
		EXPECT_FALSE(other.GetBody().IsValid());

		EXPECT_FALSE(world.CreateMouseJoint(box, Vector2::Zero, 1.0f).IsValid());
	}

	TEST(World, AngularVelocity)
	{
		physics2d::World world;
		Body             box = NewDynamicBox(world, Vector2::Zero);
		box.SetAngularVelocity(90.0f);
		EXPECT_NEAR(box.GetAngularVelocity(), 90.0f, 0.01f);
		world.Step(1.0f / 60.0f);
		EXPECT_NEAR(box.GetRotation(), 1.5f, 0.05f); // In degrees

		box.Destroy();
		box.SetAngularVelocity(1.0f); // Nothing: invalid
		EXPECT_EQ(box.GetAngularVelocity(), 0.0f);
	}

	// As a gizmo holds it (Rigidbody2dGizmo): neither the gravity nor what hits it off its center moves or turns it, teleported included;
	// free again, it falls
	TEST(World, LockedBodyHeld)
	{
		physics2d::World world;
		Body             box = NewDynamicBox(world, Vector2::Zero);
		Body             hitting = NewDynamicBox(world, Vector2(0.6f, 3.0f));
		box.SetFreezePosition(true, true);
		box.SetFixedRotation(true);
		hitting.SetVelocity(Vector2(0.0f, -20.0f));
		for (int step = 0; step < 60; ++step)
		{
			world.Step(1.0f / 60.0f);
		}
		EXPECT_LT(hitting.GetPosition().GetY(), 2.0f); // It came
		EXPECT_NEAR(box.GetPosition().GetX(), 0.0f, 0.02f);
		EXPECT_NEAR(box.GetPosition().GetY(), 0.0f, 0.02f);
		EXPECT_NEAR(box.GetRotation(), 0.0f, 0.01f);

		box.SetTransform(Vector2(10.0f, 0.0f), 0.0f);
		for (int step = 0; step < 30; ++step)
		{
			world.Step(1.0f / 60.0f);
		}
		EXPECT_NEAR(box.GetPosition().GetX(), 10.0f, 0.02f);
		EXPECT_NEAR(box.GetPosition().GetY(), 0.0f, 0.02f);

		box.SetFreezePosition(false, false);
		box.SetFixedRotation(false);
		for (int step = 0; step < 30; ++step)
		{
			world.Step(1.0f / 60.0f);
		}
		EXPECT_LT(box.GetPosition().GetY(), -0.5f);
	}

	// The shapes under a point: exactly, of the enabled bodies, the triggers too
	TEST(World, QueryPoint)
	{
		physics2d::World world;
		Body             box = NewDynamicBox(world, Vector2::Zero);
		Body             circle = world.CreateBody(Body::Type::Static, Vector2(0.5f, 0.0f), 0.0f);
		Shape            circleShape = circle.AddCircleShape(false, Vector2::Zero, 0.5f);
		circle.SetEnabled(true);
		Body  zone = world.CreateBody(Body::Type::Static, Vector2::Zero, 0.0f);
		Shape zoneShape = zone.AddBoxShape(true, Vector2::Zero, Vector2(4.0f, 4.0f), 0.0f);
		zone.SetEnabled(true);
		Body disabled = NewDynamicBox(world, Vector2::Zero);
		disabled.SetEnabled(false);

		Vector<Shape> shapes;
		world.QueryPoint(Vector2(0.3f, 0.0f), shapes); // The box, the circle, the zone
		EXPECT_EQ(shapes.Size(), 3u);
		EXPECT_NE(std::find(shapes.Begin(), shapes.End(), circleShape), shapes.End());
		EXPECT_NE(std::find(shapes.Begin(), shapes.End(), zoneShape), shapes.End());
		EXPECT_NE(std::find_if(shapes.Begin(), shapes.End(), [&box](Shape shape) { return shape.GetBody() == box; }), shapes.End());

		world.QueryPoint(Vector2(-0.45f, 0.45f), shapes); // The box and the zone only: out of the circle
		EXPECT_EQ(shapes.Size(), 2u);
		for (Shape shape : shapes)
		{
			EXPECT_NE(shape, circleShape);
		}

		world.QueryPoint(Vector2(0.9f, 0.4f), shapes); // The zone only: in the circle's bounds, not in the circle
		EXPECT_EQ(shapes.Size(), 1u);

		world.QueryPoint(Vector2(10.0f, 10.0f), shapes);
		EXPECT_TRUE(shapes.Empty());
	}
}
