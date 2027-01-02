#include <gtest/gtest.h>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>
#include <HodEngine/Core/Reflection/Properties/ReflectionPropertyVariable.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitCustomSerialization.hpp>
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

	class SerializedBase
	{
		REFLECTED_CLASS_NO_VIRTUAL(SerializedBase)

	public:
		uint32_t _first = 0;
		uint32_t _second = 0;
	};

	DESCRIBE_REFLECTED_CLASS(SerializedBase)
	{
		HOD_PROPERTY(_first);
		HOD_PROPERTY(_second);
	}

	class SerializedDerived : public SerializedBase
	{
		REFLECTED_CLASS_NO_VIRTUAL_WITH_PARENT(SerializedDerived, SerializedBase)

	public:
		uint32_t         _third = 0;
		SerializedValues _values; // Its properties in a node of their own
		uint32_t         _fourth = 0;
	};

	DESCRIBE_REFLECTED_CLASS(SerializedDerived)
	{
		HOD_PROPERTY(_third);
		HOD_PROPERTY(_values);
		HOD_PROPERTY(_fourth);
	}

	// Written and read by hand, failing
	class SerializedFailing
	{
		REFLECTED_CLASS_NO_VIRTUAL(SerializedFailing)
	};

	DESCRIBE_REFLECTED_CLASS(SerializedFailing)
	{
		HOD_TRAIT(ReflectionTraitCustomSerialization, [](const void*, DocumentNode&) { return false; }, [](void*, const DocumentNode&) { return false; });
	}

	class SerializedHoldingFailing
	{
		REFLECTED_CLASS_NO_VIRTUAL(SerializedHoldingFailing)

	public:
		SerializedFailing _failing;
	};

	DESCRIBE_REFLECTED_CLASS(SerializedHoldingFailing)
	{
		HOD_PROPERTY(_failing);
	}

	class SerializedArrayOfFailing
	{
		REFLECTED_CLASS_NO_VIRTUAL(SerializedArrayOfFailing)

	public:
		Vector<SerializedFailing> _failings;
	};

	DESCRIBE_REFLECTED_CLASS(SerializedArrayOfFailing)
	{
		HOD_PROPERTY(_failings);
	}

	class SerializedAfterFailingParent : public SerializedHoldingFailing
	{
		REFLECTED_CLASS_NO_VIRTUAL_WITH_PARENT(SerializedAfterFailingParent, SerializedHoldingFailing)

	public:
		uint32_t _own = 0;
	};

	DESCRIBE_REFLECTED_CLASS(SerializedAfterFailingParent)
	{
		HOD_PROPERTY(_own);
	}

	namespace
	{
		template<typename T>
		bool ReadValues(T& values, std::string_view text)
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

	// Written in another order than its properties', some of them missing, a key of none of them in between: each one found still
	TEST(Serializer, ReadInAnyOrder)
	{
		SerializedValues values;
		ASSERT_TRUE(ReadValues(values, "{\"_flags\":[false],\"_unknown\":1,\"_name\":\"Reversed\",\"_sint32\":-5,\"_float\":2.5}"));
		EXPECT_EQ(values._float, 2.5f);
		EXPECT_EQ(values._uint8, 8);
		EXPECT_EQ(values._uint32, 32u);
		EXPECT_EQ(values._sint32, -5);
		EXPECT_EQ(values._name, "Reversed");
		EXPECT_TRUE(values._flag);
		EXPECT_TRUE(values._bytes.Empty());
		ASSERT_EQ(values._flags.Size(), 1u);
		EXPECT_FALSE(values._flags[0]);
	}

	// A derived class's properties written after its parent's, a nested object's in its node: read back; in another order, read still
	TEST(Serializer, ADerivedClassAfterItsParent)
	{
		SerializedDerived derived;
		derived._first = 1;
		derived._second = 2;
		derived._third = 3;
		derived._values._uint32 = 5;
		derived._values._name = "Nested";
		derived._fourth = 4;

		Document document;
		ASSERT_TRUE(Serializer::Serialize(derived, document.GetRootNode()));
		const char* const   names[] = {"_first", "_second", "_third", "_values", "_fourth"};
		const DocumentNode* child = document.GetRootNode().GetFirstChild();
		for (const char* name : names)
		{
			ASSERT_NE(child, nullptr);
			EXPECT_EQ(child->GetName(), name);
			child = child->GetNextSibling();
		}
		EXPECT_EQ(child, nullptr);

		SerializedDerived readBack;
		ASSERT_TRUE(Serializer::Deserialize(readBack, document.GetRootNode()));
		EXPECT_EQ(readBack._first, 1u);
		EXPECT_EQ(readBack._second, 2u);
		EXPECT_EQ(readBack._third, 3u);
		EXPECT_EQ(readBack._values._uint32, 5u);
		EXPECT_EQ(readBack._values._name, "Nested");
		EXPECT_EQ(readBack._fourth, 4u);

		SerializedDerived reordered;
		ASSERT_TRUE(ReadValues(reordered, "{\"_fourth\":4,\"_values\":{\"_name\":\"Nested\",\"_uint32\":5},\"_second\":2,\"_third\":3,\"_first\":1}"));
		EXPECT_EQ(reordered._first, 1u);
		EXPECT_EQ(reordered._second, 2u);
		EXPECT_EQ(reordered._third, 3u);
		EXPECT_EQ(reordered._values._uint32, 5u);
		EXPECT_EQ(reordered._values._name, "Nested");
		EXPECT_EQ(reordered._fourth, 4u);
	}

	// Written in a node that has children already: those of its properties' names written over in their place, the others kept, its other
	// properties added after them in their order; written again, the same children
	TEST(Serializer, WrittenOverWhatTheNodeHas)
	{
		Document      document;
		DocumentNode& root = document.GetRootNode();
		root.AddChild("kept").SetString("yes");
		root.AddChild("_uint8").SetInteger(uint8_t {1});

		SerializedValues values;
		values._uint8 = 200;
		for (uint32_t pass = 0; pass < 2; ++pass)
		{
			ASSERT_TRUE(Serializer::Serialize(values, root));
			const char* const   names[] = {"kept", "_uint8", "_float", "_uint32", "_sint32", "_name", "_flag", "_bytes", "_flags"};
			const DocumentNode* child = root.GetFirstChild();
			for (const char* name : names)
			{
				ASSERT_NE(child, nullptr);
				EXPECT_EQ(child->GetName(), name);
				child = child->GetNextSibling();
			}
			EXPECT_EQ(child, nullptr);
			EXPECT_EQ(root.GetChild("kept")->GetString(), "yes");
			EXPECT_EQ(root.GetChild("_uint8")->GetUInt8(), 200);
		}
	}

	// A failure (written by hand, a nested object's, an array element's, a parent's) fails what writes it, as it fails what reads it
	TEST(Serializer, AFailureFailsItsWriter)
	{
		Document document;
		EXPECT_FALSE(Serializer::Serialize(SerializedFailing(), document.GetRootNode()));

		Document holding;
		EXPECT_FALSE(Serializer::Serialize(SerializedHoldingFailing(), holding.GetRootNode()));

		SerializedArrayOfFailing arrayOfFailing;
		arrayOfFailing._failings.EmplaceBack();
		Document array;
		EXPECT_FALSE(Serializer::Serialize(arrayOfFailing, array.GetRootNode()));

		Document afterParent;
		EXPECT_FALSE(Serializer::Serialize(SerializedAfterFailingParent(), afterParent.GetRootNode()));
		SerializedAfterFailingParent read;
		EXPECT_FALSE(Serializer::Deserialize(read, holding.GetRootNode()));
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
