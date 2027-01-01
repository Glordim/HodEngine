#include <gtest/gtest.h>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>
#include <HodEngine/Core/Reflection/Properties/ReflectionPropertyVariable.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <iterator>
#include <limits>
#include <string_view>
#include <utility>

namespace hod
{
	class SerializedValues
	{
		REFLECTED_CLASS_NO_VIRTUAL(SerializedValues)

	public:
		float           _float = 0.5f;
		uint8_t         _uint8 = 8;
		uint32_t        _uint32 = 32;
		int32_t         _sint32 = -32; // Not _int32: a keyword of MSVC's
		String          _name = "Default";
		bool            _flag = true;
		Vector<uint8_t> _bytes;
		Vector<bool>    _flags;
	};

	DESCRIBE_REFLECTED_CLASS(SerializedValues)
	{
		HOD_PROPERTY(_float);
		HOD_PROPERTY(_uint8);
		HOD_PROPERTY(_uint32);
		HOD_PROPERTY(_sint32);
		HOD_PROPERTY(_name);
		HOD_PROPERTY(_flag);
		HOD_PROPERTY(_bytes);
		HOD_PROPERTY(_flags);
	}

	namespace
	{
		bool ReadValues(SerializedValues& values, std::string_view text)
		{
			Document           document;
			DocumentReaderJson reader;
			if (reader.ReadText(document, StringView(text.data(), static_cast<uint32_t>(text.size()))) == false)
			{
				return false;
			}
			return Serializer::Deserialize(values, document.GetRootNode());
		}
	}

	// Written with each value's precision, read back the same; an array of bools too
	TEST(Serializer, WrittenAndReadBack)
	{
		SerializedValues values;
		values._float = 0.1f;
		values._uint8 = 255;
		values._uint32 = std::numeric_limits<uint32_t>::max();
		values._sint32 = std::numeric_limits<int32_t>::min();
		values._name = "Name";
		values._flag = false;
		values._bytes = {0, 255};
		values._flags = {true, false};

		Document document;
		ASSERT_TRUE(Serializer::Serialize(values, document.GetRootNode()));
		String             text;
		DocumentWriterJson writer(DocumentWriterJson::Style::Compact);
		ASSERT_TRUE(writer.WriteText(document, text));
		EXPECT_STREQ(text.CStr(), "{\"_float\":1e-01,\"_uint8\":255,\"_uint32\":4294967295,\"_sint32\":-2147483648,\"_name\":\"Name\",\"_flag\":false,\"_bytes\":[0,255],"
		                          "\"_flags\":[true,false]}");

		SerializedValues readValues;
		ASSERT_TRUE(ReadValues(readValues, std::string_view(text.CStr(), text.Size())));
		EXPECT_EQ(readValues._float, 0.1f);
		EXPECT_EQ(readValues._uint8, 255);
		EXPECT_EQ(readValues._uint32, std::numeric_limits<uint32_t>::max());
		EXPECT_EQ(readValues._sint32, std::numeric_limits<int32_t>::min());
		EXPECT_EQ(readValues._name, "Name");
		EXPECT_FALSE(readValues._flag);
		ASSERT_EQ(readValues._bytes.Size(), 2u);
		EXPECT_EQ(readValues._bytes[0], 0);
		EXPECT_EQ(readValues._bytes[1], 255);
		ASSERT_EQ(readValues._flags.Size(), 2u);
		EXPECT_TRUE(readValues._flags[0]);
		EXPECT_FALSE(readValues._flags[1]);
	}

	// A file written by hand: an integer for a float, a floating point exactly an integer for an integer
	TEST(Serializer, ANumberOfAnyKindItsTypeHas)
	{
		SerializedValues values;
		ASSERT_TRUE(ReadValues(values, "{\"_float\":1,\"_uint8\":2.0,\"_bytes\":[1.0,2]}"));
		EXPECT_EQ(values._float, 1.0f);
		EXPECT_EQ(values._uint8, 2);
		ASSERT_EQ(values._bytes.Size(), 2u);
		EXPECT_EQ(values._bytes[0], 1);
		EXPECT_EQ(values._bytes[1], 2);
	}

	// A value its type can't have (another kind, out of its range): an error, the property left as it was, the others read; an array's element
	// its type's default, the others at their index
	TEST(Serializer, AValueRefusedLeftAsItWas)
	{
		SerializedValues values;
		ASSERT_TRUE(ReadValues(values, "{\"_float\":\"abc\",\"_uint8\":300,\"_uint32\":-1,\"_sint32\":1.5,\"_name\":5,\"_flag\":1,\"_bytes\":[1,300,2],"
		                               "\"_flags\":[true,0,true]}"));
		EXPECT_EQ(values._float, 0.5f);
		EXPECT_EQ(values._uint8, 8);
		EXPECT_EQ(values._uint32, 32u);
		EXPECT_EQ(values._sint32, -32);
		EXPECT_EQ(values._name, "Default");
		EXPECT_TRUE(values._flag);
		ASSERT_EQ(values._bytes.Size(), 3u);
		EXPECT_EQ(values._bytes[0], 1);
		EXPECT_EQ(values._bytes[1], 0);
		EXPECT_EQ(values._bytes[2], 2);
		ASSERT_EQ(values._flags.Size(), 3u);
		EXPECT_TRUE(values._flags[0]);
		EXPECT_FALSE(values._flags[1]);
		EXPECT_TRUE(values._flags[2]);
	}

	// Each type's label, the one its messages say
	TEST(Serializer, TypeLabelsInTheirOrder)
	{
		using Type = ReflectionPropertyVariable::Type;
		const std::pair<Type, const char*> labels[] = {
			{Type::Bool, "Bool"},       {Type::Int8, "Int8"},     {Type::Int16, "Int16"},   {Type::Int32, "Int32"},   {Type::Int64, "Int64"},
			{Type::UInt8, "UInt8"},     {Type::UInt16, "UInt16"}, {Type::UInt32, "UInt32"}, {Type::UInt64, "UInt64"}, {Type::Float32, "Float32"},
			{Type::Float64, "Float64"}, {Type::String, "String"}, {Type::Object, "Object"},
		};
		static_assert(std::size(labels) == static_cast<size_t>(Type::Count));
		for (const std::pair<Type, const char*>& label : labels)
		{
			EXPECT_STREQ(ReflectionPropertyVariable::_typeLabels[static_cast<uint8_t>(label.first)], label.second);
		}
	}
}
