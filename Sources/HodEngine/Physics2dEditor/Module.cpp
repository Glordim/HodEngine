#include "HodEngine/Physics2dEditor/Pch.hpp"
#include <HodEngine/Core/Module.hpp>

#include "HodEngine/Physics2dEditor/ComponentGizmo/Collider2dGizmo.hpp"
#include "HodEngine/Physics2dEditor/ComponentGizmo/Rigidbody2dGizmo.hpp"

#include <HodEngine/Editor/EditorRegistrar.hpp>
#include <HodEngine/GameEditor/EntityBasedTabEditor/ViewportDebugView.hpp>
#include <HodEngine/GameEditor/EntityBasedTabEditor/ViewportPlayDrag.hpp>
#include <HodEngine/GameEditor/GameEditorRegistrar.hpp>

#include <HodEngine/Physics2dComponents/Components/Rigidbody2dComponent.hpp>

#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/World.hpp>
#include <HodEngine/Physics2dComponents/Physics2dWorldSystem.hpp>
#include <HodEngine/Physics2d/World.hpp>

#include <HodEngine/Renderer/ShapeDrawer.hpp>
#include <HodEngine/Renderer/ShapeList.hpp>

#include <HodEngine/ImGui/DearImGui/imgui.h>
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

#include <HodEngine/Core/Memory/MemoryOperator.hpp>

REDIRECT_NEW_DELETE_OPERATOR_TO_MEMORY_MANAGER

namespace hod::inline physics2d
{
	namespace
	{
		/// @brief The physics shapes of the world, in place of its render or over it: the physics' debug view gathered in a ShapeList, drawn at once
		class Physics2dViewportDebugView : public ViewportDebugView, public DebugDrawTarget
		{
		public:
			void Draw(renderer::RenderView& renderView, game::World& world, uint32_t sortingOrder) override
			{
				physics2d::World* physicsWorld = Physics2dWorldSystem::GetPhysicsWorld(world);
				if (physicsWorld != nullptr)
				{
					// The bodies follow the nodes edited meanwhile: Physics2dWorldSystem::OnSynchronize, each frame
					_shapes.Clear();
					physicsWorld->GetDebugDrawer().Draw(*this);
					renderer::ShapeDrawer::Draw(renderView, _shapes, sortingOrder);
				}
			}

			void Polygon(const Vector2* points, uint32_t pointCount, const Color& color, bool filled) override
			{
				if (filled)
				{
					_shapes.FilledPolygon(points, pointCount, color);
				}
				else
				{
					_shapes.Polyline(points, pointCount, true, color);
				}
			}

			void Circle(const Vector2& center, float radius, const Color& color, bool filled) override
			{
				if (filled)
				{
					_shapes.FilledCircle(center, radius, color);
				}
				else
				{
					_shapes.Circle(center, radius, color);
				}
			}

			void Capsule(const Vector2& start, const Vector2& end, float radius, const Color& color, bool filled) override
			{
				if (filled)
				{
					_shapes.FilledCapsule(start, end, radius, color);
				}
				else
				{
					_shapes.Capsule(start, end, radius, color);
				}
			}

			void Segment(const Vector2& start, const Vector2& end, const Color& color) override
			{
				_shapes.Line(start, end, color);
			}

			void Point(const Vector2& position, float pixelSize, const Color& color) override
			{
				_shapes.Point(position, pixelSize, color);
			}

		private:
			renderer::ShapeList _shapes; // kept: its capacity reused from frame to frame
		};

		/// @brief Its draw flags
		void DrawPhysicsDebugViewSettings(game::World& world)
		{
			physics2d::World* physicsWorld = Physics2dWorldSystem::GetPhysicsWorld(world);
			if (physicsWorld == nullptr)
			{
				ImGui::TextDisabled("No physics in this world");
				return;
			}

			DebugDrawer& physicsDebugDrawer = physicsWorld->GetDebugDrawer();
			uint32_t     flags = physicsDebugDrawer.GetFlags();
			for (const DebugDrawer::Flag& flag : DebugDrawer::GetAvailableFlags())
			{
				bool enabled = flags & flag._value;
				if (ImGui::Checkbox(flag._label, &enabled))
				{
					if (enabled)
					{
						flags |= flag._value;
					}
					else
					{
						flags &= ~(flag._value);
					}
					physicsDebugDrawer.SetFlags(flags);
				}
			}
		}

		const ViewportDebugViewType& GetPhysics2dViewportDebugViewType()
		{
			static const ViewportDebugViewType type {
				ICON_MDI_ATOM " Physics 2D",
				"2D physics debug",
				+[]() -> ViewportDebugView* { return DefaultAllocator::GetInstance().New<Physics2dViewportDebugView>(); },
				&DrawPhysicsDebugViewSettings,
			};
			return type;
		}

		/// @brief Playing, a dynamic body pulled by the mouse from where it was taken (a MouseJoint), through the simulation: what it meets
		/// pushes back, let go it keeps its velocity (thrown)
		class Physics2dPlayDrag : public ViewportPlayDrag
		{
		public:
			explicit Physics2dPlayDrag(MouseJoint joint)
			: _joint(joint)
			{
			}

			~Physics2dPlayDrag() override
			{
				_joint.Destroy();
			}

			void Update(const Vector2& position) override
			{
				_joint.SetTarget(position);
			}

			void Draw(renderer::RenderView& renderView, uint32_t sortingOrder) override
			{
				if (_joint.IsValid() == false) // Its body destroyed meanwhile
				{
					return;
				}

				static const Color color(1.0f, 0.8f, 0.2f, 1.0f);
				Vector2            anchor = _joint.GetAnchor();
				_shapes.Clear();
				_shapes.Line(anchor, _joint.GetTarget(), color);
				_shapes.Point(anchor, 8.0f, color);
				renderer::ShapeDrawer::Draw(renderView, _shapes, sortingOrder);
			}

		private:
			MouseJoint          _joint;
			renderer::ShapeList _shapes;
		};

		/// @brief The dynamic body under position (not a trigger's), held there
		ViewportPlayDrag* BeginPhysics2dPlayDrag(game::World& world, const Vector2& position)
		{
			physics2d::World* physicsWorld = Physics2dWorldSystem::GetPhysicsWorld(world);
			if (physicsWorld == nullptr)
			{
				return nullptr;
			}

			Vector<Shape> shapes;
			physicsWorld->QueryPoint(position, shapes);
			for (Shape shape : shapes)
			{
				Body body = shape.GetBody();
				if (shape.IsTrigger() || body.GetType() != Body::Type::Dynamic)
				{
					continue;
				}

				// Strong enough to lift it quickly, not to go through what holds it
				constexpr float gravity = 9.8f;
				MouseJoint      joint = physicsWorld->CreateMouseJoint(body, position, 1000.0f * body.GetMass() * gravity);
				if (joint.IsValid())
				{
					return DefaultAllocator::GetInstance().New<Physics2dPlayDrag>(joint);
				}
			}
			return nullptr;
		}

		const ViewportPlayDragType& GetPhysics2dPlayDragType()
		{
			static const ViewportPlayDragType type {"Physics 2D", &BeginPhysics2dPlayDrag};
			return type;
		}
	}

	HOD_STARTUP_MODULE(Physics2dEditor, registration)
	{
		GameEditorRegistrar gameEditorRegistrar(registration);
		gameEditorRegistrar.RegisterComponentGizmo<Collider2dGizmo>(); // Every collider type
		gameEditorRegistrar.RegisterComponentGizmo<Rigidbody2dGizmo>();
		gameEditorRegistrar.RegisterViewportDebugView(GetPhysics2dViewportDebugViewType());
		gameEditorRegistrar.RegisterViewportPlayDrag(GetPhysics2dPlayDragType());
		return true;
	}
}
