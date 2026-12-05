#include "PhysicsWorldTest.hpp"

#include <HodEngine/Physics/Collider.hpp>
#include <HodEngine/Physics/DebugDrawer.hpp>
#include <HodEngine/Physics/World.hpp>
#include <HodEngine/PhysicsComponents/Components/CapsuleCollider2dComponent.hpp>
#include <HodEngine/PhysicsComponents/Components/CircleCollider2dComponent.hpp>
#include <HodEngine/PhysicsComponents/Components/MultiShapeCollider2dComponent.hpp>

#include <HodEngine/Core/Math.hpp>

#include <cmath>
#include <vector>

namespace hod
{
	/// @brief What the physics view shows: the shapes of the bodies in effect, in the world
	class ShapesTarget : public DebugDrawTarget
	{
	public:
		struct Bounds
		{
			float _minX = 0.0f;
			float _minY = 0.0f;
			float _maxX = 0.0f;
			float _maxY = 0.0f;
		};

		struct CapsuleShape
		{
			Vector2 _start;
			Vector2 _end;
			float   _radius = 0.0f;
		};

		void Polygon(const Vector2* points, uint32_t pointCount, const Color&, bool filled) override
		{
			if (filled == false)
			{
				return; // Its outline, drawn over it
			}
			Bounds bounds {points[0].GetX(), points[0].GetY(), points[0].GetX(), points[0].GetY()};
			for (uint32_t index = 1; index < pointCount; ++index)
			{
				bounds._minX = Min(bounds._minX, points[index].GetX());
				bounds._minY = Min(bounds._minY, points[index].GetY());
				bounds._maxX = Max(bounds._maxX, points[index].GetX());
				bounds._maxY = Max(bounds._maxY, points[index].GetY());
			}
			_polygons.push_back(bounds);
		}

		void Circle(const Vector2& center, float radius, const Color&, bool filled) override
		{
			if (filled)
			{
				_circles.emplace_back(center, radius);
			}
		}

		void Capsule(const Vector2& start, const Vector2& end, float radius, const Color&, bool filled) override
		{
			if (filled)
			{
				_capsules.push_back({start, end, radius});
			}
		}

		void Segment(const Vector2&, const Vector2&, const Color&) override {}

		void Point(const Vector2&, float, const Color&) override {}

		std::vector<Bounds>                     _polygons;
		std::vector<std::pair<Vector2, float>>  _circles;
		std::vector<CapsuleShape>               _capsules;
	};

	class PhysicsColliderTest : public PhysicsWorldTest
	{
	protected:
		ShapesTarget Draw()
		{
			physics::World* physicsWorld = PhysicsWorldSystem::GetPhysicsWorld(*_world);
			ShapesTarget target;
			physicsWorld->GetDebugDrawer()->Draw(physicsWorld, target);
			return target;
		}

		static void ExpectBounds(const ShapesTarget::Bounds& bounds, float minX, float minY, float maxX, float maxY)
		{
			EXPECT_NEAR(bounds._minX, minX, 0.001f);
			EXPECT_NEAR(bounds._minY, minY, 0.001f);
			EXPECT_NEAR(bounds._maxX, maxX, 0.001f);
			EXPECT_NEAR(bounds._maxY, maxY, 0.001f);
		}

		static Node2dComponent* GetNode(Component* component)
		{
			return component->GetComponent<Node2dComponent>();
		}

		static BoxCollider2dComponent* GetBox(Rigidbody2dComponent* rigidbody)
		{
			return rigidbody->GetComponent<BoxCollider2dComponent>();
		}

		/// @brief An entity below parent with a node
		Entity* NewChild(Entity* parent, const Vector2& position)
		{
			Entity* child = _scene->CreateEntity("Child");
			child->SetParent(parent);
			child->AddComponent<Node2dComponent>()->SetPosition(position);
			return child;
		}
	};

	// The physics view shows the shapes without play: built in the editor too
	TEST_F(PhysicsColliderTest, ShapesInTheEditor)
	{
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Static);
		GetNode(rigidbody)->SetPosition(Vector2(2.0f, 0.0f));
		_world->Update();

		ShapesTarget drawn = Draw();
		ASSERT_EQ(drawn._polygons.size(), 1u);
		ExpectBounds(drawn._polygons[0], 1.5f, -0.5f, 2.5f, 0.5f);
		EXPECT_EQ(GetBox(rigidbody)->GetRigidbody(), rigidbody);
	}

	// A property changed (the inspector, a gameplay setter): built again at the next synchronization
	TEST_F(PhysicsColliderTest, PropertyChanged)
	{
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Static);
		_world->Update();

		GetBox(rigidbody)->SetSize(Vector2(2.0f, 4.0f));
		GetBox(rigidbody)->SetOffset(Vector2(1.0f, 0.0f));
		_world->Update();
		ShapesTarget drawn = Draw();
		ASSERT_EQ(drawn._polygons.size(), 1u);
		ExpectBounds(drawn._polygons[0], 0.0f, -2.0f, 2.0f, 2.0f);
		EXPECT_EQ(rigidbody->GetInternalBody()->GetShapes().Size(), 1u);
	}

	// Its rotation in degrees, its node's scale applied
	TEST_F(PhysicsColliderTest, RotationAndScale)
	{
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Static);
		GetBox(rigidbody)->SetSize(Vector2(2.0f, 1.0f));
		GetBox(rigidbody)->SetRotation(90.0f);
		GetNode(rigidbody)->SetScale(Vector2(1.0f, 3.0f));
		_world->Update();

		ShapesTarget drawn = Draw();
		ASSERT_EQ(drawn._polygons.size(), 1u);
		ExpectBounds(drawn._polygons[0], -0.5f, -3.0f, 0.5f, 3.0f); // 2x1 turned, then stretched along y
	}

	// On a child entity: on its closest Rigidbody2d's body, where its node is in it
	TEST_F(PhysicsColliderTest, OnAChild)
	{
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Static);
		rigidbody->GetOwner()->RemoveComponent<BoxCollider2dComponent>();
		GetNode(rigidbody)->SetPosition(Vector2(10.0f, 0.0f));
		GetNode(rigidbody)->SetRotation(90.0f);
		Entity* child = NewChild(rigidbody->GetOwner(), Vector2(3.0f, 0.0f)); // At (10, 3) in the world
		child->AddComponent<BoxCollider2dComponent>()->SetSize(Vector2(2.0f, 1.0f));
		_world->Update();

		ShapesTarget drawn = Draw();
		ASSERT_EQ(drawn._polygons.size(), 1u);
		ExpectBounds(drawn._polygons[0], 9.5f, 2.0f, 10.5f, 4.0f);
		EXPECT_EQ(rigidbody->GetInternalBody()->GetShapes().Size(), 1u);

		// Moved in its body's space: built again there
		GetNode(child->GetComponent<BoxCollider2dComponent>())->SetPosition(Vector2(0.0f, 0.0f));
		_world->Update();
		drawn = Draw();
		ASSERT_EQ(drawn._polygons.size(), 1u);
		ExpectBounds(drawn._polygons[0], 9.5f, -1.0f, 10.5f, 1.0f);
	}

	// Its body moving with it (a dynamic body in play, its children with it): its shapes kept, their contacts too
	TEST_F(PhysicsColliderTest, NotBuiltAgainWhenItsBodyMoves)
	{
		_world->SetEditorPlaying(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		Entity*               child = NewChild(rigidbody->GetOwner(), Vector2(0.0f, 3.0f));
		child->AddComponent<CircleCollider2dComponent>();
		Step();
		const Collider* own = GetBox(rigidbody)->GetInternalShapes()[0];
		const Collider* childs = child->GetComponent<CircleCollider2dComponent>()->GetInternalShapes()[0];

		rigidbody->SetVelocity(Vector2(6.0f, 3.0f));
		for (int step = 0; step < 10; ++step)
		{
			Step();
			_world->Update();
		}
		EXPECT_GT(GetNode(rigidbody)->GetPosition().GetX(), 0.5f);
		EXPECT_EQ(GetBox(rigidbody)->GetInternalShapes()[0], own);
		EXPECT_EQ(child->GetComponent<CircleCollider2dComponent>()->GetInternalShapes()[0], childs);
	}

	// Its geometry in the world (what its gizmo draws) is what its body gets: a box turned, on a child turned, stretched, under a turned body
	TEST_F(PhysicsColliderTest, GeometryInTheWorldAsItsBody)
	{
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Static);
		rigidbody->GetOwner()->RemoveComponent<BoxCollider2dComponent>();
		GetNode(rigidbody)->SetPosition(Vector2(10.0f, 0.0f));
		GetNode(rigidbody)->SetRotation(30.0f);
		Entity* child = NewChild(rigidbody->GetOwner(), Vector2(3.0f, 1.0f));
		child->GetComponent<Node2dComponent>()->SetRotation(45.0f);
		child->GetComponent<Node2dComponent>()->SetScale(Vector2(2.0f, 2.0f));
		BoxCollider2dComponent* collider = child->AddComponent<BoxCollider2dComponent>();
		collider->SetSize(Vector2(2.0f, 1.0f));
		collider->SetOffset(Vector2(0.5f, 0.0f));
		collider->SetRotation(15.0f);
		_world->Update();

		ColliderGeometry geometry;
		collider->GetGeometry(ShapeTransform::FromMatrix(GetNode(collider)->GetWorldMatrix()), geometry);
		ASSERT_EQ(geometry._boxes.Size(), 1u);
		const ColliderGeometry::Box& box = geometry._boxes[0];
		EXPECT_NEAR(box._size.GetX(), 4.0f, 0.001f);
		EXPECT_NEAR(box._size.GetY(), 2.0f, 0.001f);
		EXPECT_NEAR(std::remainder(box._rotation, 360.0f), 90.0f, 0.01f); // 30 + 45 + 15

		// Turned a quarter: its bounds its size swapped, around its center (Box2D's rotations approximated: a few thousandths away here)
		ShapesTarget drawn = Draw();
		ASSERT_EQ(drawn._polygons.size(), 1u);
		const ShapesTarget::Bounds& bounds = drawn._polygons[0];
		EXPECT_NEAR(bounds._minX, box._center.GetX() - 1.0f, 0.01f);
		EXPECT_NEAR(bounds._minY, box._center.GetY() - 2.0f, 0.01f);
		EXPECT_NEAR(bounds._maxX, box._center.GetX() + 1.0f, 0.01f);
		EXPECT_NEAR(bounds._maxY, box._center.GetY() + 2.0f, 0.01f);
	}

	// Not in effect: off its body; back in effect: on it again
	TEST_F(PhysicsColliderTest, Activation)
	{
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Static);
		_world->Update();

		GetBox(rigidbody)->SetEnabled(false);
		_world->Update();
		EXPECT_EQ(rigidbody->GetInternalBody()->GetShapes().Size(), 0u);
		EXPECT_EQ(GetBox(rigidbody)->GetRigidbody(), nullptr);

		GetBox(rigidbody)->SetEnabled(true);
		_world->Update();
		EXPECT_EQ(rigidbody->GetInternalBody()->GetShapes().Size(), 1u);
	}

	// A Rigidbody2d added after its colliders takes them; removed, they go to the one above
	TEST_F(PhysicsColliderTest, RigidbodyAddedThenRemoved)
	{
		Rigidbody2dComponent* parent = NewBody(Rigidbody2dComponent::Mode::Static);
		Entity*               child = NewChild(parent->GetOwner(), Vector2(0.0f, 3.0f));
		BoxCollider2dComponent* collider = child->AddComponent<BoxCollider2dComponent>();
		_world->Update();
		EXPECT_EQ(collider->GetRigidbody(), parent);

		Rigidbody2dComponent* own = child->AddComponent<Rigidbody2dComponent>();
		_world->Update();
		EXPECT_EQ(collider->GetRigidbody(), own);
		EXPECT_EQ(own->GetInternalBody()->GetShapes().Size(), 1u);
		EXPECT_EQ(parent->GetInternalBody()->GetShapes().Size(), 1u); // Its own box only

		ASSERT_TRUE(child->RemoveComponent(own));
		EXPECT_EQ(collider->GetRigidbody(), nullptr); // Its body deleted with its shapes
		_world->Update();
		EXPECT_EQ(collider->GetRigidbody(), parent);
		EXPECT_EQ(parent->GetInternalBody()->GetShapes().Size(), 2u);
	}

	// Its scene removed from its world then added again: its shapes built again on the new body
	TEST_F(PhysicsColliderTest, SceneRemovedThenAddedAgain)
	{
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Static);
		_world->Update();

		ASSERT_TRUE(_world->RemoveScene(_scene));
		EXPECT_EQ(GetBox(rigidbody)->GetRigidbody(), nullptr);
		_world->Update();
		EXPECT_TRUE(Draw()._polygons.empty());

		ASSERT_TRUE(_world->AddScene(_scene));
		_world->Update();
		EXPECT_EQ(GetBox(rigidbody)->GetRigidbody(), rigidbody);
		EXPECT_EQ(Draw()._polygons.size(), 1u);
	}

	// Without a Rigidbody2d: on its entity's static body, following its node (its scale in its shapes)
	TEST_F(PhysicsColliderTest, WithoutRigidbody)
	{
		Entity*                 entity = _scene->CreateEntity("Alone");
		BoxCollider2dComponent* collider = entity->AddComponent<BoxCollider2dComponent>();
		_world->Update();
		EXPECT_EQ(collider->GetRigidbody(), nullptr);
		EXPECT_TRUE(collider->IsOnImplicitBody());
		ASSERT_EQ(Draw()._polygons.size(), 1u);
		ExpectBounds(Draw()._polygons[0], -0.5f, -0.5f, 0.5f, 0.5f);

		GetNode(collider)->SetPosition(Vector2(3.0f, 0.0f));
		_world->Update();
		ExpectBounds(Draw()._polygons[0], 2.5f, -0.5f, 3.5f, 0.5f);

		GetNode(collider)->SetScale(Vector2(2.0f, 1.0f));
		_world->Update();
		ExpectBounds(Draw()._polygons[0], 2.0f, -0.5f, 4.0f, 0.5f);

		// In play too
		_world->SetEditorPlaying(true);
		GetNode(collider)->SetPosition(Vector2(0.0f, 0.0f));
		Step();
		ExpectBounds(Draw()._polygons[0], -1.0f, -0.5f, 1.0f, 0.5f);
	}

	// The colliders of an entity without a Rigidbody2d share its static body, deleted with the last one
	TEST_F(PhysicsColliderTest, ImplicitBodyShared)
	{
		Entity*                    entity = _scene->CreateEntity("Alone");
		BoxCollider2dComponent*    box = entity->AddComponent<BoxCollider2dComponent>();
		CircleCollider2dComponent* circle = entity->AddComponent<CircleCollider2dComponent>();
		_world->Update();
		ASSERT_EQ(box->GetInternalShapes().Size(), 1u);
		ASSERT_EQ(circle->GetInternalShapes().Size(), 1u);
		EXPECT_EQ(box->GetInternalShapes()[0]->GetBody(), circle->GetInternalShapes()[0]->GetBody());

		ASSERT_TRUE(entity->RemoveComponent(box));
		_world->Update();
		EXPECT_EQ(Draw()._circles.size(), 1u);
		EXPECT_TRUE(Draw()._polygons.empty());

		circle->SetEnabled(false);
		_world->Update();
		EXPECT_FALSE(circle->IsOnImplicitBody());
		EXPECT_TRUE(Draw()._circles.empty());

		circle->SetEnabled(true);
		_world->Update();
		EXPECT_TRUE(circle->IsOnImplicitBody());
		EXPECT_EQ(Draw()._circles.size(), 1u);
	}

	// A Rigidbody2d added on a parent later takes it from its entity's static body; removed, it goes back there
	TEST_F(PhysicsColliderTest, RigidbodyAddedOnAParent)
	{
		Entity* parent = _scene->CreateEntity("Parent");
		parent->AddComponent<Node2dComponent>()->SetPosition(Vector2(1.0f, 0.0f));
		Entity*                 child = NewChild(parent, Vector2(0.0f, 3.0f));
		BoxCollider2dComponent* collider = child->AddComponent<BoxCollider2dComponent>();
		_world->Update();
		EXPECT_TRUE(collider->IsOnImplicitBody());

		Rigidbody2dComponent* rigidbody = parent->AddComponent<Rigidbody2dComponent>();
		_world->Update();
		EXPECT_FALSE(collider->IsOnImplicitBody());
		EXPECT_EQ(collider->GetRigidbody(), rigidbody);
		ASSERT_EQ(Draw()._polygons.size(), 1u);
		ExpectBounds(Draw()._polygons[0], 0.5f, 2.5f, 1.5f, 3.5f);

		ASSERT_TRUE(parent->RemoveComponent(rigidbody));
		_world->Update();
		EXPECT_TRUE(collider->IsOnImplicitBody());
		ASSERT_EQ(Draw()._polygons.size(), 1u);
		ExpectBounds(Draw()._polygons[0], 0.5f, 2.5f, 1.5f, 3.5f);
	}

	// Its static body follows its node moved by a parent
	TEST_F(PhysicsColliderTest, ImplicitBodyMovedByAParent)
	{
		Entity* parent = _scene->CreateEntity("Parent");
		parent->AddComponent<Node2dComponent>();
		Entity* child = NewChild(parent, Vector2(0.0f, 3.0f));
		child->AddComponent<BoxCollider2dComponent>();
		_world->Update();

		parent->GetComponent<Node2dComponent>()->SetPosition(Vector2(2.0f, 0.0f));
		_world->Update();
		ASSERT_EQ(Draw()._polygons.size(), 1u);
		ExpectBounds(Draw()._polygons[0], 1.5f, 2.5f, 2.5f, 3.5f);
	}

	// A static collider without a Rigidbody2d gets its collisions; each side sees the other, its normal towards it
	TEST_F(PhysicsColliderTest, CollisionEventsWithoutRigidbody)
	{
		_world->SetEditorPlaying(true);
		Entity*                 wallEntity = _scene->CreateEntity("Wall");
		BoxCollider2dComponent* wall = wallEntity->AddComponent<BoxCollider2dComponent>();
		GetNode(wall)->SetPosition(Vector2(1.1f, 0.0f));
		Rigidbody2dComponent* rigidbody = NewBody();

		std::vector<CollisionEvent> wallEvents;
		std::vector<CollisionEvent> colliderEvents;
		std::vector<CollisionEvent> rigidbodyEvents;
		auto wallSlot = wall->GetOnCollisionEnterEvent().Connect([&](const CollisionEvent& event) { wallEvents.push_back(event); });
		auto colliderSlot = GetBox(rigidbody)->GetOnCollisionEnterEvent().Connect([&](const CollisionEvent& event) { colliderEvents.push_back(event); });
		auto rigidbodySlot = rigidbody->GetOnCollisionEnterEvent().Connect([&](const CollisionEvent& event) { rigidbodyEvents.push_back(event); });
		rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		for (int step = 0; step < 20 && wallEvents.empty(); ++step)
		{
			Step();
		}

		ASSERT_EQ(wallEvents.size(), 1u);
		EXPECT_EQ(wallEvents[0]._collider, wall);
		EXPECT_EQ(wallEvents[0]._other, GetBox(rigidbody));
		EXPECT_NEAR(wallEvents[0]._normal.GetX(), -1.0f, 0.001f);
		EXPECT_EQ(wallEvents[0]._other->GetRigidbody(), rigidbody);

		ASSERT_EQ(colliderEvents.size(), 1u);
		EXPECT_EQ(colliderEvents[0]._collider, GetBox(rigidbody));
		EXPECT_EQ(colliderEvents[0]._other, wall);
		EXPECT_NEAR(colliderEvents[0]._normal.GetX(), 1.0f, 0.001f);
		EXPECT_EQ(colliderEvents[0]._other->GetRigidbody(), nullptr);

		ASSERT_EQ(rigidbodyEvents.size(), 1u);
		EXPECT_EQ(rigidbodyEvents[0]._collider, GetBox(rigidbody));
	}

	// A static trigger zone needs no Rigidbody2d: its events on itself
	TEST_F(PhysicsColliderTest, TriggerWithoutRigidbody)
	{
		_world->SetEditorPlaying(true);
		Entity*                 zoneEntity = _scene->CreateEntity("Zone");
		BoxCollider2dComponent* zone = zoneEntity->AddComponent<BoxCollider2dComponent>();
		zone->SetTrigger(true);
		GetNode(zone)->SetPosition(Vector2(2.0f, 0.0f));
		Rigidbody2dComponent* rigidbody = NewBody();

		std::vector<TriggerEvent> zoneEvents;
		std::vector<TriggerEvent> rigidbodyEvents;
		auto zoneSlot = zone->GetOnTriggerEnterEvent().Connect([&](const TriggerEvent& event) { zoneEvents.push_back(event); });
		auto rigidbodySlot = rigidbody->GetOnTriggerEnterEvent().Connect([&](const TriggerEvent& event) { rigidbodyEvents.push_back(event); });
		rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		for (int step = 0; step < 30 && zoneEvents.empty(); ++step)
		{
			Step();
		}

		ASSERT_EQ(zoneEvents.size(), 1u);
		EXPECT_EQ(zoneEvents[0]._collider, zone);
		EXPECT_EQ(zoneEvents[0]._other, GetBox(rigidbody));
		ASSERT_EQ(rigidbodyEvents.size(), 1u);
		EXPECT_EQ(rigidbodyEvents[0]._collider, GetBox(rigidbody));
		EXPECT_EQ(rigidbodyEvents[0]._other, zone);
	}

	/// @brief A dynamic body against a static wall without a Rigidbody2d, touching it (its enter sent)
	class PhysicsContactTest : public PhysicsColliderTest
	{
	protected:
		void SetUp() override
		{
			PhysicsColliderTest::SetUp();
			_world->SetEditorPlaying(true);
			_wall = _scene->CreateEntity("Wall")->AddComponent<BoxCollider2dComponent>();
			GetNode(_wall)->SetPosition(Vector2(1.1f, 0.0f));
			_rigidbody = NewBody();
			_box = GetBox(_rigidbody);
			_wallSlots.push_back(_wall->GetOnCollisionEnterEvent().Connect([this](const CollisionEvent& event) { _wallEvents.push_back({true, event._other}); }));
			_wallSlots.push_back(_wall->GetOnCollisionExitEvent().Connect([this](const CollisionEvent& event) { _wallEvents.push_back({false, event._other}); }));
			_boxSlots.push_back(_box->GetOnCollisionEnterEvent().Connect([this](const CollisionEvent& event) { _boxEvents.push_back({true, event._other}); }));
			_boxSlots.push_back(_box->GetOnCollisionExitEvent().Connect([this](const CollisionEvent& event) { _boxEvents.push_back({false, event._other}); }));
			_rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
			for (int step = 0; step < 20 && _wallEvents.empty(); ++step)
			{
				Step();
			}
			ASSERT_EQ(_wallEvents.size(), 1u);
			ASSERT_EQ(_boxEvents.size(), 1u);
			_wallEvents.clear();
			_boxEvents.clear();
		}

		void TearDown() override
		{
			_wallSlots.clear();
			_boxSlots.clear();
			PhysicsColliderTest::TearDown();
		}

		struct Received
		{
			bool                 _enter = false;
			Collider2dComponent* _other = nullptr;
		};

		BoxCollider2dComponent* _wall = nullptr;
		Rigidbody2dComponent*   _rigidbody = nullptr;
		BoxCollider2dComponent* _box = nullptr;
		std::vector<Received>   _wallEvents;
		std::vector<Received>   _boxEvents;
		std::vector<EventConnection> _wallSlots;
		std::vector<EventConnection> _boxSlots;
	};

	// The wall removed: the box's exit sent at once, the other collider still there; nothing more after the next steps (Box2D's own
	// end event, its shape gone, not read)
	TEST_F(PhysicsContactTest, ExitWhenTheOtherIsRemoved)
	{
		Entity* wallEntity = _wall->GetOwner();
		ASSERT_TRUE(wallEntity->RemoveComponent(_wall));
		ASSERT_EQ(_boxEvents.size(), 1u);
		EXPECT_FALSE(_boxEvents[0]._enter);
		EXPECT_EQ(_boxEvents[0]._other, _wall);
		ASSERT_EQ(_wallEvents.size(), 1u); // Its own side too
		EXPECT_FALSE(_wallEvents[0]._enter);

		_wallSlots.clear();
		_wall = nullptr;
		Step();
		Step();
		EXPECT_EQ(_boxEvents.size(), 1u);
	}

	// Its body deleted (the rigidbody's entity destroyed): the wall's exit
	TEST_F(PhysicsContactTest, ExitWhenItsBodyIsDeleted)
	{
		_boxSlots.clear();
		_scene->DestroyEntity(_rigidbody->GetOwner());
		ASSERT_EQ(_wallEvents.size(), 1u);
		EXPECT_FALSE(_wallEvents[0]._enter);
		Step();
		Step();
		EXPECT_EQ(_wallEvents.size(), 1u);
	}

	// Its shapes built again (a property changed) while touching: an exit, then an enter with the new ones
	TEST_F(PhysicsContactTest, ExitThenEnterWhenRebuilt)
	{
		_wall->SetSize(Vector2(1.0f, 2.0f));
		_world->Update(); // Its synchronization at the end of the frame
		ASSERT_GE(_boxEvents.size(), 1u);
		EXPECT_FALSE(_boxEvents[0]._enter);

		_rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		for (int step = 0; step < 10 && _boxEvents.size() < 2; ++step)
		{
			Step();
		}
		ASSERT_EQ(_boxEvents.size(), 2u);
		EXPECT_TRUE(_boxEvents[1]._enter);
		EXPECT_EQ(_boxEvents[1]._other, _wall);
	}

	// A callback destroying the other side while the events are gone through: the events left for it skipped, no crash
	TEST_F(PhysicsColliderTest, OtherDestroyedByACallback)
	{
		_world->SetEditorPlaying(true);
		BoxCollider2dComponent* wall = _scene->CreateEntity("Wall")->AddComponent<BoxCollider2dComponent>();
		GetNode(wall)->SetPosition(Vector2(1.1f, 0.0f));
		Rigidbody2dComponent* rigidbody = NewBody();
		Entity*               bodyEntity = rigidbody->GetOwner();
		int                   wallEnters = 0;
		auto slot = wall->GetOnCollisionEnterEvent().Connect(
		    [&](const CollisionEvent&)
		    {
			    ++wallEnters;
			    _scene->DestroyEntity(bodyEntity);
		    });
		rigidbody->SetVelocity(Vector2(6.0f, 0.0f));
		for (int step = 0; step < 20 && wallEnters == 0; ++step)
		{
			Step();
		}
		EXPECT_EQ(wallEnters, 1);
		Step();
		Step();
	}

	// A trigger zone left by a body destroyed in it: its exit
	TEST_F(PhysicsColliderTest, TriggerExitWhenTheVisitorIsDestroyed)
	{
		_world->SetEditorPlaying(true);
		BoxCollider2dComponent* zone = _scene->CreateEntity("Zone")->AddComponent<BoxCollider2dComponent>();
		zone->SetTrigger(true);
		Rigidbody2dComponent* rigidbody = NewBody();
		int                   enters = 0;
		int                   exits = 0;
		auto enterSlot = zone->GetOnTriggerEnterEvent().Connect([&](const TriggerEvent&) { ++enters; });
		auto exitSlot = zone->GetOnTriggerExitEvent().Connect([&](const TriggerEvent&) { ++exits; });
		Step();
		Step();
		ASSERT_EQ(enters, 1);

		_scene->DestroyEntity(rigidbody->GetOwner());
		EXPECT_EQ(exits, 1);
		Step();
		Step();
		EXPECT_EQ(exits, 1);
	}

	// Its shapes given by code, before or after its construction
	TEST_F(PhysicsColliderTest, MultiShape)
	{
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Static);
		rigidbody->GetOwner()->RemoveComponent<BoxCollider2dComponent>();
		MultiShapeCollider2dComponent* collider = rigidbody->GetOwner()->AddComponent<MultiShapeCollider2dComponent>();
		collider->AddCircleShape({Vector2(1.0f, 0.0f), 0.5f});
		_world->Update();
		collider->AddBoxShape({Vector2(-1.0f, 0.0f), Vector2::One, 0.0f});
		_world->Update();

		ShapesTarget drawn = Draw();
		ASSERT_EQ(drawn._circles.size(), 1u);
		EXPECT_NEAR(drawn._circles[0].first.GetX(), 1.0f, 0.001f);
		ASSERT_EQ(drawn._polygons.size(), 1u);
		ExpectBounds(drawn._polygons[0], -1.5f, -0.5f, -0.5f, 0.5f);

		collider->ClearAllShapes();
		_world->Update();
		EXPECT_EQ(rigidbody->GetInternalBody()->GetShapes().Size(), 0u);
	}

	// Its height along its y axis, turned by its rotation
	TEST_F(PhysicsColliderTest, CapsuleRotation)
	{
		Rigidbody2dComponent* rigidbody = NewBody(Rigidbody2dComponent::Mode::Static);
		rigidbody->GetOwner()->RemoveComponent<BoxCollider2dComponent>();
		CapsuleCollider2dComponent* collider = rigidbody->GetOwner()->AddComponent<CapsuleCollider2dComponent>();
		collider->SetHeight(2.0f);
		collider->SetRadius(0.5f);
		collider->SetRotation(90.0f);
		_world->Update();

		ShapesTarget drawn = Draw();
		ASSERT_EQ(drawn._capsules.size(), 1u);
		EXPECT_NEAR(std::abs(drawn._capsules[0]._start.GetX()), 0.5f, 0.001f);
		EXPECT_NEAR(drawn._capsules[0]._start.GetY(), 0.0f, 0.001f);
		EXPECT_NEAR(drawn._capsules[0]._radius, 0.5f, 0.001f);
	}
}
