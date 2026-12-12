#include "HodEngine/Math/Pch.hpp"
#include "HodEngine/Math/Matrix4.hpp"
#include "HodEngine/Math/Rect.hpp"
#include "HodEngine/Math/RectOffsets.hpp"

#include <HodEngine/Core/Math.hpp>

namespace hod::inline math
{
	DESCRIBE_REFLECTED_CLASS(Rect)
	{
		HOD_PROPERTY(_position);
		HOD_PROPERTY(_size);
	}

	/// @brief
	/// @param min
	/// @param max
	/// @return
	Rect Rect::FromMinMax(const Vector2& min, const Vector2& max)
	{
		Rect result;
		result._position = min;
		result._size = max - min;
		return result;
	}

	/// @brief
	/// @param center
	/// @param size
	/// @return
	Rect Rect::FromCenter(const Vector2& center, const Vector2& size)
	{
		Rect result;
		result._position = center - size * 0.5f;
		result._size = size;
		return result;
	}

	/// @brief
	/// @param points
	/// @return
	Rect Rect::FromPoints(ArrayView<Vector2> points)
	{
		if (points.Size() == 0)
		{
			return Rect();
		}

		Vector2 min = points[0];
		Vector2 max = points[0];
		for (const Vector2& point : points)
		{
			min = Vector2(Min(min.GetX(), point.GetX()), Min(min.GetY(), point.GetY()));
			max = Vector2(Max(max.GetX(), point.GetX()), Max(max.GetY(), point.GetY()));
		}
		return FromMinMax(min, max);
	}

	/// @brief
	/// @param a
	/// @param b
	/// @return
	Rect Rect::Union(const Rect& a, const Rect& b)
	{
		const Vector2 corners[] = {a.GetMin(), a.GetMax(), b.GetMin(), b.GetMax()};
		return FromPoints(corners);
	}

	/// @brief
	/// @return
	const Vector2& Rect::GetMin() const
	{
		return _position;
	}

	/// @brief
	/// @return
	Vector2 Rect::GetMax() const
	{
		return _position + _size;
	}

	/// @brief
	/// @return
	Vector2 Rect::GetCenter() const
	{
		return _position + _size * 0.5f;
	}

	/// @brief
	/// @param point
	/// @return
	bool Rect::Contains(const Vector2& point) const
	{
		Vector2 max = GetMax();
		return point.GetX() >= _position.GetX() && point.GetX() < max.GetX() && point.GetY() >= _position.GetY() && point.GetY() < max.GetY();
	}

	/// @brief
	/// @param matrix
	/// @return
	Rect Rect::Transform(const Matrix4& matrix) const
	{
		Vector2 max = GetMax();
		Vector2 corners[] = {_position, Vector2(max.GetX(), _position.GetY()), max, Vector2(_position.GetX(), max.GetY())};
		for (Vector2& corner : corners)
		{
			Vector4 transformed = matrix * Vector4(corner.GetX(), corner.GetY(), 0.0f, 1.0f);
			corner = Vector2(transformed.GetX(), transformed.GetY());
		}
		return FromPoints(corners);
	}

	/// @brief
	/// @param offsets
	/// @return
	Rect Rect::Inset(const RectOffsets& offsets) const
	{
		Rect result;
		result._position = _position + Vector2(offsets._left, offsets._bottom);
		result._size = _size - Vector2(offsets._left + offsets._right, offsets._top + offsets._bottom);
		return result;
	}
}
