#pragma once
#include "HodEngine/Physics2d/Export.hpp"

#include <HodEngine/Math/Color.hpp>
#include <HodEngine/Math/Vector2.hpp>

#include "HodEngine/Core/Vector.hpp"

namespace hod::inline physics2d
{
	class World;
	
	/// @brief What receives the debug view of a physics World (see DebugDrawer::Draw), in world space: implemented by whoever draws it
	class HOD_PHYSICS2D_API DebugDrawTarget
	{
	public:
		virtual ~DebugDrawTarget() = default;

		/// @brief Convex, counter-clockwise
		virtual void Polygon(const Vector2* points, uint32_t pointCount, const Color& color, bool filled) = 0;
		virtual void Circle(const Vector2& center, float radius, const Color& color, bool filled) = 0;
		/// @brief start, end: the centers of its two half circles
		virtual void Capsule(const Vector2& start, const Vector2& end, float radius, const Color& color, bool filled) = 0;
		virtual void Segment(const Vector2& start, const Vector2& end, const Color& color) = 0;
		/// @brief pixelSize: in pixels, whatever the zoom
		virtual void Point(const Vector2& position, float pixelSize, const Color& color) = 0;
	};

	/// @brief The debug view of a World (its own, World::GetDebugDrawer): its shapes, joints... (see the flags), given to a
	/// DebugDrawTarget
	class HOD_PHYSICS2D_API DebugDrawer
	{
	public:
		struct Flag
		{
			const char* _label = nullptr;
			uint32_t    _value = 0;
		};

	public:
		/// @brief The debug view of its world, as it is now, into target
		void Draw(DebugDrawTarget& target) const;

		static const Vector<Flag>& GetAvailableFlags();
		void                       SetFlags(uint32_t flags);
		uint32_t                   GetFlags() const;

	private:
		friend class World;

		explicit DebugDrawer(const World& world);

	private:
		const World& _world;
		uint32_t            _flags = 1 << 0; // Shapes
	};
}
