#include <gtest/gtest.h>

#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/Math/Math.hpp>
#include <HodEngine/Math/Matrix4.hpp>
#include <HodEngine/Math/Rect.hpp>

namespace hod
{
	static void ExpectRect(const Rect& rect, const Vector2& min, const Vector2& max)
	{
		EXPECT_NEAR(rect.GetMin().GetX(), min.GetX(), 1e-5f);
		EXPECT_NEAR(rect.GetMin().GetY(), min.GetY(), 1e-5f);
		EXPECT_NEAR(rect.GetMax().GetX(), max.GetX(), 1e-5f);
		EXPECT_NEAR(rect.GetMax().GetY(), max.GetY(), 1e-5f);
	}

	TEST(Rect, PositionIsItsMinCorner)
	{
		Rect rect {Vector2(1.0f, 2.0f), Vector2(4.0f, 6.0f)};
		ExpectRect(rect, Vector2(1.0f, 2.0f), Vector2(5.0f, 8.0f));
		EXPECT_EQ(rect.GetCenter(), Vector2(3.0f, 5.0f));

		EXPECT_EQ(Rect::FromMinMax(Vector2(1.0f, 2.0f), Vector2(5.0f, 8.0f)), rect);
		EXPECT_EQ(Rect::FromCenter(Vector2(3.0f, 5.0f), Vector2(4.0f, 6.0f)), rect);
	}

	TEST(Rect, AroundPoints)
	{
		Vector<Vector2> points = {Vector2(1.0f, -2.0f), Vector2(-3.0f, 0.0f), Vector2(0.0f, 4.0f)};
		ExpectRect(Rect::FromPoints(points), Vector2(-3.0f, -2.0f), Vector2(1.0f, 4.0f));

		points.Resize(1); // Not around the origin
		ExpectRect(Rect::FromPoints(points), Vector2(1.0f, -2.0f), Vector2(1.0f, -2.0f));

		EXPECT_EQ(Rect::FromPoints(Vector<Vector2>()), Rect());
	}

	TEST(Rect, Union)
	{
		Rect a = Rect::FromMinMax(Vector2(0.0f, 0.0f), Vector2(1.0f, 1.0f));
		Rect b = Rect::FromMinMax(Vector2(3.0f, -2.0f), Vector2(4.0f, 0.5f));
		ExpectRect(Rect::Union(a, b), Vector2(0.0f, -2.0f), Vector2(4.0f, 1.0f));
		EXPECT_EQ(Rect::Union(a, b), Rect::Union(b, a));

		Rect inside = Rect::FromMinMax(Vector2(0.25f, 0.25f), Vector2(0.5f, 0.5f));
		ExpectRect(Rect::Union(a, inside), a.GetMin(), a.GetMax());
	}

	TEST(Rect, ContainsItsMinEdgesOnly)
	{
		Rect rect = Rect::FromMinMax(Vector2(0.0f, 0.0f), Vector2(2.0f, 1.0f));
		EXPECT_TRUE(rect.Contains(Vector2(1.0f, 0.5f)));
		EXPECT_TRUE(rect.Contains(Vector2(0.0f, 0.0f)));
		EXPECT_FALSE(rect.Contains(Vector2(2.0f, 0.5f)));
		EXPECT_FALSE(rect.Contains(Vector2(1.0f, 1.0f)));
		EXPECT_FALSE(rect.Contains(Vector2(-0.1f, 0.5f)));
	}

	TEST(Rect, AroundItselfTransformed)
	{
		Rect rect = Rect::FromMinMax(Vector2(0.0f, 0.0f), Vector2(2.0f, 1.0f));

		ExpectRect(rect.Transform(Matrix4::Translation(Vector2(3.0f, 4.0f)) * Matrix4::Scale(Vector2(2.0f, 3.0f))), Vector2(3.0f, 4.0f), Vector2(7.0f, 7.0f));
		ExpectRect(rect.Transform(Matrix4::Scale(Vector2(-1.0f, 1.0f))), Vector2(-2.0f, 0.0f), Vector2(0.0f, 1.0f)); // A mirror: its min still the smallest
		ExpectRect(rect.Transform(Matrix4::Rotation(DegreeToRadian(90.0f))), Vector2(-1.0f, 0.0f), Vector2(0.0f, 2.0f));
	}
}
