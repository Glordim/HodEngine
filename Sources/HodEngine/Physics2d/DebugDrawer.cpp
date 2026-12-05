#include "HodEngine/Physics2d/Pch.hpp"
#include "HodEngine/Physics2d/DebugDrawer.hpp"
#include "HodEngine/Physics2d/Box2dIds.hpp"
#include "HodEngine/Physics2d/World.hpp"

#include <box2d/box2d.h>

namespace hod::inline physics2d
{
	namespace
	{
		DebugDrawTarget& GetTarget(void* context)
		{
			return *static_cast<DebugDrawTarget*>(context);
		}

		Color ToColor(b2HexColor color)
		{
			return Color((int32_t)(((uint32_t)color << 8) | 0xff));
		}

		/// @brief Darker: the fill of a solid shape, its outline in color drawn over it
		Color ToFillColor(b2HexColor color)
		{
			Color fillColor = ToColor(color);
			fillColor[0] *= 0.5f;
			fillColor[1] *= 0.5f;
			fillColor[2] *= 0.5f;
			return fillColor;
		}

		void DrawPolygon(const b2Vec2* vertices, int vertexCount, b2HexColor color, void* context)
		{
			static_assert(sizeof(b2Vec2) == sizeof(Vector2));
			GetTarget(context).Polygon(reinterpret_cast<const Vector2*>(vertices), (uint32_t)vertexCount, ToColor(color), false);
		}

		void DrawSolidPolygon(b2Transform transform, const b2Vec2* vertices, int vertexCount, float radius, b2HexColor color, void* context)
		{
			(void)radius; // TODO rounded polygon

			Vector<Vector2> points;
			points.Reserve((uint32_t)vertexCount);
			for (int index = 0; index < vertexCount; ++index)
			{
				b2Vec2 point = b2TransformPoint(transform, vertices[index]);
				points.PushBack(Vector2(point.x, point.y));
			}

			GetTarget(context).Polygon(points.Data(), (uint32_t)points.Size(), ToFillColor(color), true);
			GetTarget(context).Polygon(points.Data(), (uint32_t)points.Size(), ToColor(color), false);
		}

		void DrawCircle(b2Vec2 center, float radius, b2HexColor color, void* context)
		{
			GetTarget(context).Circle(Vector2(center.x, center.y), radius, ToColor(color), false);
		}

		void DrawSolidCircle(b2Transform transform, float radius, b2HexColor color, void* context)
		{
			Vector2 center(transform.p.x, transform.p.y);
			GetTarget(context).Circle(center, radius, ToFillColor(color), true);
			GetTarget(context).Circle(center, radius, ToColor(color), false);
			GetTarget(context).Segment(center, center + Vector2(transform.q.c, transform.q.s) * radius, ToColor(color)); // Its rotation
		}

		void DrawSolidCapsule(b2Vec2 p1, b2Vec2 p2, float radius, b2HexColor color, void* context)
		{
			Vector2 start(p1.x, p1.y);
			Vector2 end(p2.x, p2.y);
			GetTarget(context).Capsule(start, end, radius, ToFillColor(color), true);
			GetTarget(context).Capsule(start, end, radius, ToColor(color), false);
		}

		void DrawSegment(b2Vec2 p1, b2Vec2 p2, b2HexColor color, void* context)
		{
			GetTarget(context).Segment(Vector2(p1.x, p1.y), Vector2(p2.x, p2.y), ToColor(color));
		}

		/// @brief Its axes: x in red, y in green
		void DrawTransform(b2Transform transform, void* context)
		{
			constexpr float axisLength = 0.2f;
			Vector2         origin(transform.p.x, transform.p.y);
			GetTarget(context).Segment(origin, origin + Vector2(transform.q.c, transform.q.s) * axisLength, Color(1.0f, 0.0f, 0.0f, 1.0f));
			GetTarget(context).Segment(origin, origin + Vector2(-transform.q.s, transform.q.c) * axisLength, Color(0.0f, 1.0f, 0.0f, 1.0f));
		}

		void DrawPoint(b2Vec2 p, float size, b2HexColor color, void* context)
		{
			GetTarget(context).Point(Vector2(p.x, p.y), size, ToColor(color));
		}

		void DrawString(b2Vec2, const char*, b2HexColor, void*)
		{
			// Not drawn
		}
	}

	/// @brief
	/// @param world
	DebugDrawer::DebugDrawer(const World& world)
	: _world(world)
	{
	}

	/// @brief
	/// @return
	const Vector<DebugDrawer::Flag>& DebugDrawer::GetAvailableFlags()
	{
		static Vector<Flag> flags = {
			{"Shapes", 1 << 0},   {"Joints", 1 << 1},      {"JointExtras", 1 << 2},    {"AABBs", 1 << 3},           {"Mass", 1 << 4},
			{"Contacts", 1 << 5}, {"GraphColors", 1 << 6}, {"ContactNormals", 1 << 7}, {"ContactImpulses", 1 << 8}, {"FrictionImpulses", 1 << 9},
		};
		return flags;
	}

	/// @brief
	/// @param flags
	void DebugDrawer::SetFlags(uint32_t flags)
	{
		_flags = flags;
	}

	/// @brief
	/// @return
	uint32_t DebugDrawer::GetFlags() const
	{
		return _flags;
	}

	/// @brief
	/// @param target
	void DebugDrawer::Draw(DebugDrawTarget& target) const
	{
		b2DebugDraw debugDraw = b2DefaultDebugDraw();
		debugDraw.useDrawingBounds = false;
		debugDraw.drawShapes = (_flags & (1 << 0));
		debugDraw.drawJoints = (_flags & (1 << 1));
		debugDraw.drawJointExtras = (_flags & (1 << 2));
		debugDraw.drawAABBs = (_flags & (1 << 3));
		debugDraw.drawMass = (_flags & (1 << 4));
		debugDraw.drawContacts = (_flags & (1 << 5));
		debugDraw.drawGraphColors = (_flags & (1 << 6));
		debugDraw.drawContactNormals = (_flags & (1 << 7));
		debugDraw.drawContactImpulses = (_flags & (1 << 8));
		debugDraw.drawFrictionImpulses = (_flags & (1 << 9));
		debugDraw.context = &target;
		debugDraw.DrawPolygon = &DrawPolygon;
		debugDraw.DrawSolidPolygon = &DrawSolidPolygon;
		debugDraw.DrawCircle = &DrawCircle;
		debugDraw.DrawSolidCircle = &DrawSolidCircle;
		debugDraw.DrawSolidCapsule = &DrawSolidCapsule;
		debugDraw.DrawSegment = &DrawSegment;
		debugDraw.DrawTransform = &DrawTransform;
		debugDraw.DrawPoint = &DrawPoint;
		debugDraw.DrawString = &DrawString;

		b2World_Draw(ToB2World(_world._id), &debugDraw);
	}
}
