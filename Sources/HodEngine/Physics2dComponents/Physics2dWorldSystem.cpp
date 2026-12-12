#include "HodEngine/Physics2dComponents/Pch.hpp"
#include "HodEngine/Physics2dComponents/Components/Collider2dComponent.hpp"
#include "HodEngine/Physics2dComponents/Components/Rigidbody2dComponent.hpp"
#include "HodEngine/Physics2dComponents/Physics2dWorldSystem.hpp"

#include <HodEngine/Game/Components/NodeComponent.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/World.hpp>


namespace hod::inline physics2d
{
	/// @brief
	/// @param world
	Physics2dWorldSystem::Physics2dWorldSystem(game::World& world)
	: game::WorldSystem(world)
	{
		_physicsWorld.SetListener(this);
		EnableChangeLog();
	}

	/// @brief
	Physics2dWorldSystem::~Physics2dWorldSystem()
	{
		// Its implicit bodies with its physics2d::World
	}

	/// @brief
	/// @return
	const game::WorldSystemType& Physics2dWorldSystem::GetType()
	{
		static const game::WorldSystemType type {"Physics2d", +[](game::World& world) -> game::WorldSystem* {
			return DefaultAllocator::GetInstance().New<Physics2dWorldSystem>(world);
		}};
		return type;
	}

	/// @brief
	/// @param world
	/// @return
	Physics2dWorldSystem* Physics2dWorldSystem::Get(const game::World& world)
	{
		return static_cast<Physics2dWorldSystem*>(world.FindSystem(GetType()));
	}

	/// @brief
	/// @param world
	/// @return
	physics2d::World* Physics2dWorldSystem::GetPhysicsWorld(const game::World& world)
	{
		Physics2dWorldSystem* system = Get(world);
		return system != nullptr ? &system->_physicsWorld : nullptr;
	}

	/// @brief
	/// @return
	physics2d::World& Physics2dWorldSystem::GetPhysicsWorld()
	{
		return _physicsWorld;
	}

	/// @brief
	/// @param fixedDeltaTime
	void Physics2dWorldSystem::OnFixedUpdate(float fixedDeltaTime)
	{
		Synchronize(fixedDeltaTime);
		_physicsWorld.Step(fixedDeltaTime);
	}

	void Physics2dWorldSystem::OnSynchronize()
	{
		Synchronize(GetWorld().GetTime().GetFixedTimestep());
	}

	bool Physics2dWorldSystem::IsSimulating() const
	{
		return GetWorld().IsPlaying() && GetWorld().IsPaused() == false;
	}

	void Physics2dWorldSystem::MarkCollider(Collider2dComponent& collider, Vector<WeakPtr<Collider2dComponent>>& colliders)
	{
		if (collider._shapesPending == false)
		{
			collider._shapesPending = true;
			colliders.PushBack(WeakPtr<Collider2dComponent>(collider));
		}
	}

	void Physics2dWorldSystem::MarkCollidersBelow(Entity& entity, Vector<WeakPtr<Collider2dComponent>>& colliders)
	{
		for (Component* component : entity.GetComponents())
		{
			if (component->GetReflectionDescriptorV().IsCompatible(Collider2dComponent::GetReflectionDescriptor()))
			{
				MarkCollider(static_cast<Collider2dComponent&>(*component), colliders);
			}
		}
		for (Entity* child : entity.GetChildren())
		{
			MarkCollidersBelow(*child, colliders);
		}
	}

	void Physics2dWorldSystem::Synchronize(float timeStep)
	{
		uint64_t                              tick = GetWorld().AdvanceChangeTick();
		bool                                  simulating = IsSimulating();
		Vector<WeakPtr<Rigidbody2dComponent>> moving;
		Vector<WeakPtr<Collider2dComponent>>  colliders;
		ForEachChange(
			[this, tick, simulating, timeStep, &moving, &colliders](Component& component, ChangeKind kind)
			{
				const ReflectionDescriptor& descriptor = component.GetReflectionDescriptorV();
				if (kind == ChangeKind::Activation)
				{
					if (descriptor.IsCompatible(Rigidbody2dComponent::GetReflectionDescriptor()))
					{
						static_cast<Rigidbody2dComponent&>(component).SynchronizeActivation(tick);
						// Constructed (its body new) or not: the colliders it is the closest one of come to its body
						MarkCollidersBelow(*component.GetOwner(), colliders);
					}
					else if (descriptor.IsCompatible(Collider2dComponent::GetReflectionDescriptor()))
					{
						MarkCollider(static_cast<Collider2dComponent&>(component), colliders);
					}
				}
				else if (kind == ChangeKind::Transform)
				{
					// The node of a rigidbody (its entity's): itself, an ancestor, the physics' own write back. At the end of a frame as
					// before a step: a kinematic body gets the velocity bringing it to its node over the next step, whenever it comes
					Rigidbody2dComponent* rigidbody = component.GetComponent<Rigidbody2dComponent>();
					if (rigidbody != nullptr && rigidbody->SynchronizeTransform(simulating, timeStep) && rigidbody->_movedThisStep == false)
					{
						rigidbody->_movedThisStep = true;
						moving.PushBack(WeakPtr<Rigidbody2dComponent>(rigidbody));
					}

					// The node of an implicit body: teleported, static
					if (_implicitBodies.empty() == false)
					{
						auto it = _implicitBodies.find(component.GetOwner());
						if (it != _implicitBodies.end())
						{
							PlaceImplicitBody(it->second._body, static_cast<NodeComponent&>(component));
						}
					}

					// The node of colliders: their shapes built again if it moved in their body's space only
					for (Component* sibling : component.GetOwner()->GetComponents())
					{
						if (sibling->GetReflectionDescriptorV().IsCompatible(Collider2dComponent::GetReflectionDescriptor()))
						{
							MarkCollider(static_cast<Collider2dComponent&>(*sibling), colliders);
						}
					}
				}
				else if (kind == ChangeKind::Properties)
				{
					if (descriptor.IsCompatible(Collider2dComponent::GetReflectionDescriptor()))
					{
						MarkCollider(static_cast<Collider2dComponent&>(component), colliders);
					}
				}
			});

		// After the bodies: on their nodes, in effect or not
		for (const WeakPtr<Collider2dComponent>& pending : colliders)
		{
			if (pending.Get() != nullptr)
			{
				pending.Get()->SynchronizeShapes();
			}
		}

		if (simulating == false)
		{
			_movingKinematics.Clear(); // Teleported: stopped
			return;
		}
		for (const WeakPtr<Rigidbody2dComponent>& wasMoving : _movingKinematics)
		{
			Rigidbody2dComponent* rigidbody = wasMoving.Get();
			if (rigidbody != nullptr && rigidbody->_movedThisStep == false)
			{
				rigidbody->StopKinematic(timeStep);
			}
		}
		for (const WeakPtr<Rigidbody2dComponent>& movingNow : moving)
		{
			movingNow.Get()->_movedThisStep = false;
		}
		_movingKinematics = std::move(moving);
	}

	Body Physics2dWorldSystem::AcquireImplicitBody(const Entity& entity, NodeComponent& node)
	{
		ImplicitBody& implicitBody = _implicitBodies[&entity];
		if (implicitBody._body.IsValid() == false)
		{
			// No user data: no Rigidbody2d, its colliders' events only
			implicitBody._body = _physicsWorld.CreateBody(Body::Type::Static, Vector2::Zero, 0.0f);
			PlaceImplicitBody(implicitBody._body, node);
			implicitBody._body.SetEnabled(true);
		}
		++implicitBody._colliderCount;
		return implicitBody._body;
	}

	Body Physics2dWorldSystem::FindImplicitBody(const Entity& entity) const
	{
		auto it = _implicitBodies.find(&entity);
		return it != _implicitBodies.end() ? it->second._body : Body();
	}

	void Physics2dWorldSystem::ReleaseImplicitBody(const Entity& entity)
	{
		auto it = _implicitBodies.find(&entity);
		if (it != _implicitBodies.end() && --it->second._colliderCount == 0)
		{
			Body body = it->second._body;
			_implicitBodies.erase(it);
			body.Destroy(); // Its shapes gone already
		}
	}

	Matrix4 Physics2dWorldSystem::GetImplicitBodyMatrix(NodeComponent& node)
	{
		Matrix4 matrix = node.GetWorldMatrix();
		matrix.RemoveScale();
		return matrix;
	}

	void Physics2dWorldSystem::PlaceImplicitBody(Body body, NodeComponent& node)
	{
		ShapeTransform transform = ShapeTransform::FromMatrix(GetImplicitBodyMatrix(node));
		body.SetTransform(transform._position, transform._rotation);
	}

	void Physics2dWorldSystem::OnBodyMoved(Body body, const Vector2& /*position*/, float /*rotation*/)
	{
		Rigidbody2dComponent* rigidbody = static_cast<Rigidbody2dComponent*>(body.GetUserData());
		if (rigidbody != nullptr && rigidbody->GetMode() == Rigidbody2dComponent::Mode::Dynamic)
		{
			rigidbody->WriteBackToNode();
			WriteBackBelow(*rigidbody->GetOwner()); // Right whatever the order of the moves: done again if an ancestor's comes after
		}
	}

	void Physics2dWorldSystem::WriteBackBelow(Entity& entity)
	{
		for (Entity* child : entity.GetChildren())
		{
			if (child == nullptr)
			{
				continue; // Destroyed
			}
			if (Rigidbody2dComponent* rigidbody = child->GetComponent<Rigidbody2dComponent>())
			{
				rigidbody->WriteBackToNode();
			}
			WriteBackBelow(*child);
		}
	}

	void Physics2dWorldSystem::OnContactBegin(const Contact& contact)
	{
		DispatchContact(contact, true);
	}

	void Physics2dWorldSystem::OnContactEnd(const Contact& contact)
	{
		DispatchContact(contact, false);
	}

	void Physics2dWorldSystem::OnTriggerBegin(const TriggerOverlap& overlap)
	{
		DispatchTrigger(overlap._trigger, overlap._visitor, true);
		DispatchTrigger(overlap._visitor, overlap._trigger, true);
	}

	void Physics2dWorldSystem::OnTriggerEnd(const TriggerOverlap& overlap)
	{
		DispatchTrigger(overlap._trigger, overlap._visitor, false);
		DispatchTrigger(overlap._visitor, overlap._trigger, false);
	}

	void Physics2dWorldSystem::DispatchContact(const Contact& contact, bool enter)
	{
		DispatchCollision(contact._shapeA, contact._shapeB, contact._normal, enter);
		DispatchCollision(contact._shapeB, contact._shapeA, -contact._normal, enter);
	}

	void Physics2dWorldSystem::DispatchCollision(Shape shape, Shape other, const Vector2& normal, bool enter)
	{
		// Checked each time: a callback before may have destroyed a side
		if (shape.IsValid() == false || other.IsValid() == false)
		{
			return;
		}

		CollisionEvent event;
		event._collider = static_cast<Collider2dComponent*>(shape.GetUserData());
		event._other = static_cast<Collider2dComponent*>(other.GetUserData());
		event._normal = normal;
		event._collider->EmitCollision(event, enter);
		if (Rigidbody2dComponent* rigidbody = static_cast<Rigidbody2dComponent*>(shape.GetBody().GetUserData()))
		{
			rigidbody->EmitCollision(event, enter);
		}
	}

	void Physics2dWorldSystem::DispatchTrigger(Shape shape, Shape other, bool enter)
	{
		if (shape.IsValid() == false || other.IsValid() == false)
		{
			return;
		}

		TriggerEvent event;
		event._collider = static_cast<Collider2dComponent*>(shape.GetUserData());
		event._other = static_cast<Collider2dComponent*>(other.GetUserData());
		event._collider->EmitTrigger(event, enter);
		if (Rigidbody2dComponent* rigidbody = static_cast<Rigidbody2dComponent*>(shape.GetBody().GetUserData()))
		{
			rigidbody->EmitTrigger(event, enter);
		}
	}
}
