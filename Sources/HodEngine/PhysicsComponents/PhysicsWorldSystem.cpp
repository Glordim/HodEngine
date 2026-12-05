#include "HodEngine/PhysicsComponents/Pch.hpp"
#include "HodEngine/PhysicsComponents/Components/Collider2dComponent.hpp"
#include "HodEngine/PhysicsComponents/Components/Rigidbody2dComponent.hpp"
#include "HodEngine/PhysicsComponents/PhysicsWorldSystem.hpp"
#include "HodEngine/Physics/Body.hpp"
#include "HodEngine/Physics/Physics.hpp"
#include "HodEngine/Physics/World.hpp"

#include <HodEngine/Game/Components/NodeComponent.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/World.hpp>


namespace hod::inline physics
{
	/// @brief
	/// @param world
	PhysicsWorldSystem::PhysicsWorldSystem(game::World& world)
	: game::WorldSystem(world)
	, _physicsWorld(Physics::GetInstance()->CreateWorld())
	{
		EnableChangeLog();
	}

	/// @brief
	PhysicsWorldSystem::~PhysicsWorldSystem()
	{
		// Its implicit bodies with it
		DefaultAllocator::GetInstance().Delete(_physicsWorld);
	}

	/// @brief
	/// @return
	const game::WorldSystemType& PhysicsWorldSystem::GetType()
	{
		static const game::WorldSystemType type {"Physics", +[](game::World& world) -> game::WorldSystem* {
			return DefaultAllocator::GetInstance().New<PhysicsWorldSystem>(world);
		}};
		return type;
	}

	/// @brief
	/// @param world
	/// @return
	PhysicsWorldSystem* PhysicsWorldSystem::Get(const game::World& world)
	{
		return static_cast<PhysicsWorldSystem*>(world.FindSystem(GetType()));
	}

	/// @brief
	/// @param world
	/// @return
	World* PhysicsWorldSystem::GetPhysicsWorld(const game::World& world)
	{
		PhysicsWorldSystem* system = Get(world);
		return system != nullptr ? system->_physicsWorld : nullptr;
	}

	/// @brief
	/// @return
	World* PhysicsWorldSystem::GetPhysicsWorld() const
	{
		return _physicsWorld;
	}

	/// @brief
	/// @param fixedDeltaTime
	void PhysicsWorldSystem::OnFixedUpdate(float fixedDeltaTime)
	{
		Synchronize(fixedDeltaTime);
		_physicsWorld->Update(fixedDeltaTime);
	}

	void PhysicsWorldSystem::OnSynchronize()
	{
		Synchronize(GetWorld().GetTime().GetFixedTimestep());
	}

	bool PhysicsWorldSystem::IsSimulating() const
	{
		return GetWorld().GetEditorPlaying() && GetWorld().GetEditorPaused() == false;
	}

	void PhysicsWorldSystem::MarkCollider(Collider2dComponent& collider, Vector<WeakPtr<Collider2dComponent>>& colliders)
	{
		if (collider._shapesPending == false)
		{
			collider._shapesPending = true;
			colliders.PushBack(WeakPtr<Collider2dComponent>(collider));
		}
	}

	void PhysicsWorldSystem::MarkCollidersBelow(Entity& entity, Vector<WeakPtr<Collider2dComponent>>& colliders)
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

	void PhysicsWorldSystem::Synchronize(float timeStep)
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
							PlaceImplicitBody(*it->second._body, static_cast<NodeComponent&>(component));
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

	Body& PhysicsWorldSystem::AcquireImplicitBody(const Entity& entity, NodeComponent& node)
	{
		ImplicitBody& implicitBody = _implicitBodies[&entity];
		if (implicitBody._body == nullptr)
		{
			Body* body = _physicsWorld->CreateBody(Body::Type::Static, Vector2::Zero, 0.0f);
			body->SetMoveEventCallback([](const Vector2&, float) {}); // Static
			body->SetCollisionEnterCallback([body](const Collision& collision) { Collider2dComponent::EmitCollision(*body, collision, true, nullptr); });
			body->SetCollisionExitCallback([body](const Collision& collision) { Collider2dComponent::EmitCollision(*body, collision, false, nullptr); });
			body->SetTriggerEnterCallback([](const Collider& collider, const Collider& other) { Collider2dComponent::EmitTrigger(collider, other, true, nullptr); });
			body->SetTriggerExitCallback([](const Collider& collider, const Collider& other) { Collider2dComponent::EmitTrigger(collider, other, false, nullptr); });
			PlaceImplicitBody(*body, node);
			body->SetEnabled(true);
			implicitBody._body = body;
		}
		++implicitBody._colliderCount;
		return *implicitBody._body;
	}

	Body* PhysicsWorldSystem::FindImplicitBody(const Entity& entity) const
	{
		auto it = _implicitBodies.find(&entity);
		return it != _implicitBodies.end() ? it->second._body : nullptr;
	}

	void PhysicsWorldSystem::ReleaseImplicitBody(const Entity& entity)
	{
		auto it = _implicitBodies.find(&entity);
		if (it != _implicitBodies.end() && --it->second._colliderCount == 0)
		{
			_physicsWorld->DeleteBody(it->second._body);
			_implicitBodies.erase(it);
		}
	}

	Matrix4 PhysicsWorldSystem::GetImplicitBodyMatrix(NodeComponent& node)
	{
		Matrix4 matrix = node.GetWorldMatrix();
		matrix.RemoveScale();
		return matrix;
	}

	void PhysicsWorldSystem::PlaceImplicitBody(Body& body, NodeComponent& node)
	{
		ShapeTransform transform = ShapeTransform::FromMatrix(GetImplicitBodyMatrix(node));
		body.SetTransform(transform._position, transform._rotation, Vector2::One);
	}
}
