#pragma once
#include "HodEngine/Math/Export.hpp"

#include "HodEngine/Core/Reflection/ReflectionMacros.hpp"

#include <cstddef>
#include <cstdint>

namespace hod::inline math
{
	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	struct HOD_MATH_API Color final
	{
		REFLECTED_CLASS_NO_VIRTUAL(Color)

	public:
		static Color White;
		static Color Black;

		Color();
		Color(float r, float g, float b, float a);
		Color(int32_t rgba);

		/// @return From a (t at 0) to b (t at 1), alpha included. t isn't clamped, as Vector2::Lerp's
		static Color Lerp(const Color& a, const Color& b, float t);

		bool operator==(const Color& right) const;

		float& operator[](size_t index)
		{
			if (index == 0)
			{
				return r;
			}
			if (index == 1)
			{
				return g;
			}
			if (index == 2)
			{
				return b;
			}
			if (index == 3)
			{
				return a;
			}
			return r;
		}

		float r;
		float g;
		float b;
		float a;
	};
}
