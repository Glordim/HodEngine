#include <gtest/gtest.h>

#include <HodEngine/Core/StringConversion.hpp>

#include <cmath>
#include <limits>

// A number read from a text: the whole text, std::from_chars' rules
namespace hod::parse_number_tests
{
	TEST(ParseInt, TheWholeTextOnly)
	{
		int32_t value = 0;
		EXPECT_TRUE(StringConversion::ParseInt("42", value));
		EXPECT_EQ(value, 42);
		EXPECT_TRUE(StringConversion::ParseInt("-42", value));
		EXPECT_EQ(value, -42);
		EXPECT_TRUE(StringConversion::ParseInt("007", value)); // Leading zeros accepted
		EXPECT_EQ(value, 7);
		EXPECT_TRUE(StringConversion::ParseInt(StringView("123456", 3), value)); // A view of a longer text: nothing after it read
		EXPECT_EQ(value, 123);

		value = 5;
		for (const char* text : {"", " 1", "1 ", "+1", "1a", "0x10", "1.5", "--1", "-"})
		{
			EXPECT_FALSE(StringConversion::ParseInt(text, value)) << '"' << text << '"';
		}
		EXPECT_EQ(value, 5); // Left as it was
	}

	TEST(ParseInt, TheLimitsOfItsType)
	{
		int8_t int8 = 0;
		EXPECT_TRUE(StringConversion::ParseInt("127", int8));
		EXPECT_EQ(int8, std::numeric_limits<int8_t>::max());
		EXPECT_TRUE(StringConversion::ParseInt("-128", int8));
		EXPECT_EQ(int8, std::numeric_limits<int8_t>::min());
		EXPECT_FALSE(StringConversion::ParseInt("128", int8));
		EXPECT_FALSE(StringConversion::ParseInt("-129", int8));

		uint8_t uint8 = 0;
		EXPECT_TRUE(StringConversion::ParseInt("255", uint8));
		EXPECT_EQ(uint8, std::numeric_limits<uint8_t>::max());
		uint8 = 0;
		EXPECT_TRUE(StringConversion::ParseInt("ff", uint8, 16));
		EXPECT_EQ(uint8, std::numeric_limits<uint8_t>::max());
		EXPECT_FALSE(StringConversion::ParseInt("256", uint8));
		EXPECT_FALSE(StringConversion::ParseInt("100", uint8, 16));

		int16_t int16 = 0;
		EXPECT_TRUE(StringConversion::ParseInt("32767", int16));
		EXPECT_EQ(int16, std::numeric_limits<int16_t>::max());
		EXPECT_TRUE(StringConversion::ParseInt("-32768", int16));
		EXPECT_EQ(int16, std::numeric_limits<int16_t>::min());
		EXPECT_FALSE(StringConversion::ParseInt("32768", int16));
		EXPECT_FALSE(StringConversion::ParseInt("-32769", int16));

		uint16_t uint16 = 0;
		EXPECT_TRUE(StringConversion::ParseInt("65535", uint16));
		EXPECT_EQ(uint16, std::numeric_limits<uint16_t>::max());
		uint16 = 0;
		EXPECT_TRUE(StringConversion::ParseInt("ffff", uint16, 16));
		EXPECT_EQ(uint16, std::numeric_limits<uint16_t>::max());
		EXPECT_FALSE(StringConversion::ParseInt("65536", uint16));
		EXPECT_FALSE(StringConversion::ParseInt("10000", uint16, 16));

		int32_t int32 = 0;
		EXPECT_TRUE(StringConversion::ParseInt("2147483647", int32));
		EXPECT_EQ(int32, std::numeric_limits<int32_t>::max());
		EXPECT_TRUE(StringConversion::ParseInt("-2147483648", int32));
		EXPECT_EQ(int32, std::numeric_limits<int32_t>::min());
		EXPECT_FALSE(StringConversion::ParseInt("2147483648", int32));
		EXPECT_FALSE(StringConversion::ParseInt("-2147483649", int32));

		uint32_t uint32 = 0;
		EXPECT_TRUE(StringConversion::ParseInt("4294967295", uint32));
		EXPECT_EQ(uint32, std::numeric_limits<uint32_t>::max());
		EXPECT_FALSE(StringConversion::ParseInt("4294967296", uint32));
		EXPECT_FALSE(StringConversion::ParseInt("-1", uint32)); // No '-' for an unsigned type
		EXPECT_FALSE(StringConversion::ParseInt("-0", uint32));

		int64_t int64 = 0;
		EXPECT_TRUE(StringConversion::ParseInt("9223372036854775807", int64));
		EXPECT_EQ(int64, std::numeric_limits<int64_t>::max());
		EXPECT_TRUE(StringConversion::ParseInt("-9223372036854775808", int64));
		EXPECT_EQ(int64, std::numeric_limits<int64_t>::min());
		EXPECT_FALSE(StringConversion::ParseInt("9223372036854775808", int64));

		uint64_t uint64 = 0;
		EXPECT_TRUE(StringConversion::ParseInt("18446744073709551615", uint64));
		EXPECT_EQ(uint64, std::numeric_limits<uint64_t>::max());
		EXPECT_FALSE(StringConversion::ParseInt("18446744073709551616", uint64));
	}

	TEST(ParseInt, ItsBase)
	{
		uint32_t value = 0;
		EXPECT_TRUE(StringConversion::ParseInt("ff", value, 16));
		EXPECT_EQ(value, 255u);
		EXPECT_TRUE(StringConversion::ParseInt("FF", value, 16));
		EXPECT_EQ(value, 255u);
		EXPECT_TRUE(StringConversion::ParseInt("101", value, 2));
		EXPECT_EQ(value, 5u);
		EXPECT_TRUE(StringConversion::ParseInt("Z", value, 36));
		EXPECT_EQ(value, 35u);
		EXPECT_FALSE(StringConversion::ParseInt("fg", value, 16));
		EXPECT_FALSE(StringConversion::ParseInt("2", value, 2));
		EXPECT_FALSE(StringConversion::ParseInt("0x1f", value, 16)); // The prefix is the caller's

		int32_t negative = 0;
		EXPECT_TRUE(StringConversion::ParseInt("-ff", negative, 16));
		EXPECT_EQ(negative, -255);

		value = 5;
		EXPECT_FALSE(StringConversion::ParseInt("1", value, 0)); // From 2 to 36 only
		EXPECT_FALSE(StringConversion::ParseInt("1", value, 1));
		EXPECT_FALSE(StringConversion::ParseInt("1", value, 37));
		EXPECT_EQ(value, 5u);
	}

	TEST(ParseFloat, TheWholeTextOnly)
	{
		double value = 0.0;
		EXPECT_TRUE(StringConversion::ParseFloat("1", value));
		EXPECT_EQ(value, 1.0);
		EXPECT_TRUE(StringConversion::ParseFloat("-0.5", value));
		EXPECT_EQ(value, -0.5);
		EXPECT_TRUE(StringConversion::ParseFloat(".5", value));
		EXPECT_EQ(value, 0.5);
		EXPECT_TRUE(StringConversion::ParseFloat("5.", value));
		EXPECT_EQ(value, 5.0);
		EXPECT_TRUE(StringConversion::ParseFloat("1.5e-3", value));
		EXPECT_EQ(value, 1.5e-3);
		EXPECT_TRUE(StringConversion::ParseFloat("1E+2", value));
		EXPECT_EQ(value, 100.0);
		EXPECT_TRUE(StringConversion::ParseFloat("inf", value));
		EXPECT_EQ(value, std::numeric_limits<double>::infinity());
		EXPECT_TRUE(StringConversion::ParseFloat("-Infinity", value));
		EXPECT_EQ(value, -std::numeric_limits<double>::infinity());
		EXPECT_TRUE(StringConversion::ParseFloat("nan", value));
		EXPECT_TRUE(std::isnan(value));
		EXPECT_TRUE(StringConversion::ParseFloat(StringView("1.5xyz", 3), value)); // A view of a longer text: nothing after it read
		EXPECT_EQ(value, 1.5);
		EXPECT_TRUE(StringConversion::ParseFloat("1.000000000000000000000000000000000000000000000000000000000000000000000000001", value)); // Longer than its copy on the stack
		EXPECT_EQ(value, 1.0);

		value = 2.0;
		for (const char* text : {"", " 1", "1 ", "+1", "0x1p3", "-0x1p3", "1,5", "1.5.2", "-", "e5", "1e", "abc"})
		{
			EXPECT_FALSE(StringConversion::ParseFloat(text, value)) << '"' << text << '"';
		}
		const char withNull[] = {'1', '\0', '2'};
		EXPECT_FALSE(StringConversion::ParseFloat(StringView(withNull, sizeof(withNull)), value));
		EXPECT_EQ(value, 2.0); // Left as it was
	}

	// Too large an infinity (how DocumentWriterJson writes one), too small 0; a float rounded once, from the text
	TEST(ParseFloat, OutOfRange)
	{
		double value = 0.0;
		EXPECT_TRUE(StringConversion::ParseFloat("1e999", value));
		EXPECT_EQ(value, std::numeric_limits<double>::infinity());
		EXPECT_TRUE(StringConversion::ParseFloat("-1e999", value));
		EXPECT_EQ(value, -std::numeric_limits<double>::infinity());
		EXPECT_TRUE(StringConversion::ParseFloat("1e-999", value));
		EXPECT_EQ(value, 0.0);

		float single = 0.0f;
		EXPECT_TRUE(StringConversion::ParseFloat("1e39", single));
		EXPECT_EQ(single, std::numeric_limits<float>::infinity());
		EXPECT_TRUE(StringConversion::ParseFloat("3.4028235e+38", single));
		EXPECT_EQ(single, std::numeric_limits<float>::max());
		EXPECT_TRUE(StringConversion::ParseFloat("0.1", single));
		EXPECT_EQ(single, 0.1f);
	}
}
