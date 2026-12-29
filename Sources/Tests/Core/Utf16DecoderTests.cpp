#include <gtest/gtest.h>

#include <HodEngine/Core/StringConversion.hpp>

// A typed text's code units, one at a time (Win32's WM_CHAR, macOS' unichar)
namespace hod::utf16_decoder_tests
{
	TEST(Utf16Decoder, OneUnitOneCharacter)
	{
		StringConversion::Utf16Decoder decoder;
		uint32_t                       codePoint = 0;
		ASSERT_TRUE(decoder.Decode(0x0041, codePoint)); // A
		EXPECT_EQ(codePoint, 0x41u);
		ASSERT_TRUE(decoder.Decode(0x00E9, codePoint)); // é
		EXPECT_EQ(codePoint, 0xE9u);
		ASSERT_TRUE(decoder.Decode(0x20AC, codePoint)); // €
		EXPECT_EQ(codePoint, 0x20ACu);
		ASSERT_TRUE(decoder.Decode(0x30B2, codePoint)); // ゲ
		EXPECT_EQ(codePoint, 0x30B2u);
	}

	TEST(Utf16Decoder, PairOfSurrogates)
	{
		StringConversion::Utf16Decoder decoder;
		uint32_t                       codePoint = 0;
		EXPECT_FALSE(decoder.Decode(0xD83D, codePoint)); // The first half of an emoji, waiting for its second
		ASSERT_TRUE(decoder.Decode(0xDE00, codePoint));
		EXPECT_EQ(codePoint, 0x1F600u);
	}

	TEST(Utf16Decoder, HalfAloneDropped)
	{
		StringConversion::Utf16Decoder decoder;
		uint32_t                       codePoint = 0;
		EXPECT_FALSE(decoder.Decode(0xDE00, codePoint)); // A second half without its first

		EXPECT_FALSE(decoder.Decode(0xD83D, codePoint));
		ASSERT_TRUE(decoder.Decode(0x0041, codePoint)); // A first half followed by another character: that character only
		EXPECT_EQ(codePoint, 0x41u);
		EXPECT_FALSE(decoder.Decode(0xDE00, codePoint)); // The first half was dropped

		EXPECT_FALSE(decoder.Decode(0xD83D, codePoint));
		EXPECT_FALSE(decoder.Decode(0xD83D, codePoint)); // Another first half: the newest kept
		ASSERT_TRUE(decoder.Decode(0xDE00, codePoint));
		EXPECT_EQ(codePoint, 0x1F600u);
	}
}
