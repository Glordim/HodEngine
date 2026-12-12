#pragma once
#include "HodEngine/Math/Export.hpp"

#include "HodEngine/Core/ArrayView.hpp"
#include "HodEngine/Core/Reflection/ReflectionMacros.hpp"

#include "HodEngine/Math/Vector2.hpp"

namespace hod::inline math
{
	class Matrix4;
	struct RectOffsets;

	//-----------------------------------------------------------------------------
	//! @brief An axis-aligned rect: its min corner (its smallest x and y, never its center, see FromCenter) and its size
	//-----------------------------------------------------------------------------
	struct HOD_MATH_API Rect
	{
		REFLECTED_CLASS_NO_VIRTUAL(Rect)

	public:
		Vector2 _position; // Its min corner
		Vector2 _size;

		static Rect FromMinMax(const Vector2& min, const Vector2& max);
		static Rect FromCenter(const Vector2& center, const Vector2& size);
		/// @return The smallest one around the points, Rect() without any
		static Rect FromPoints(ArrayView<Vector2> points);
		/// @return The smallest one around both, whatever their sizes (an empty one is still a point)
		static Rect Union(const Rect& a, const Rect& b);

		const Vector2& GetMin() const;
		Vector2        GetMax() const;
		Vector2        GetCenter() const;

		/// @return point inside, its min edges included, its max ones not: in a single one of two rects side by side
		bool Contains(const Vector2& point) const;

		/// @return The smallest one around it once transformed (bigger than it when turned)
		Rect Transform(const Matrix4& matrix) const;

		bool operator==(const Rect& right) const = default;

		// Shrinks this rect by the given offsets (left/right reduce width, top/bottom reduce height).
		Rect Inset(const RectOffsets& offsets) const;
	};
}
