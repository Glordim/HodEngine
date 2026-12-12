#include <gtest/gtest.h>

#include <HodEngine/Math/Color.hpp>

namespace hod
{
	TEST(Color, Lerp)
	{
		Color a(0.0f, 1.0f, 0.5f, 1.0f);
		Color b(1.0f, 0.0f, 0.5f, 0.0f);

		EXPECT_EQ(Color::Lerp(a, b, 0.0f), a);
		EXPECT_EQ(Color::Lerp(a, b, 1.0f), b);
		EXPECT_EQ(Color::Lerp(a, b, 0.25f), Color(0.25f, 0.75f, 0.5f, 0.75f));
	}
}
