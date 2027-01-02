#include <gtest/gtest.h>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>
#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/Hash.hpp>

#include <HodEngine/Core/Stream/MemoryStream.hpp>

#include <cmath>
#include <cstring>
#include <limits>

#undef min
#undef max

namespace hod
{
	// FillDocument's document as compact JSON: what DocumentWriterJson writes with Style::Compact
	static const char* compactJson = "{\"bools\":{\"true\":true,\"false\":false,\"array\":[true,false]},\"integers\":{\"uint8\":{\"min\":0,\"max\":255,\"array\":[0,255]},\"uint16\":{\"min\":0,\"max\":65535,\"array\":[0,65535]},\"uint32\":{\"min\":0,\"max\":4294967295,\"array\":[0,4294967295]},\"uint64\":{\"min\":0,\"max\":18446744073709551615,\"array\":[0,18446744073709551615]},\"int8\":{\"min\":-128,\"max\":127,\"array\":[-128,127]},\"int16\":{\"min\":-32768,\"max\":32767,\"array\":[-32768,32767]},\"int32\":{\"min\":-2147483648,\"max\":2147483647,\"array\":[-2147483648,2147483647]},\"int64\":{\"min\":-9223372036854775808,\"max\":9223372036854775807,\"array\":[-9223372036854775808,9223372036854775807]}},\"floatings\":{\"float32\":{\"min\":1.1754944e-38,\"max\":3.4028235e+38,\"array\":[1.1754944e-38,3.4028235e+38]},\"float64\":{\"min\":2.2250738585072014e-308,\"max\":1.7976931348623157e+308,\"array\":[2.2250738585072014e-308,1.7976931348623157e+308]}},\"strings\":{\"basic\":\"Hello World\",\"escaped\":\"a\\tb\\nc\\bd\\\"e\\rf\\fg\\\\h\",\"array\":[\"Item 0\",\"Item 1\"]},\"objects\":{\"toto\":{},\"tata\":{},\"array\":[{\"toto\":{},\"tata\":{}},{\"toto\":{},\"tata\":{}}]}}";

	/// @brief T's minimum and maximum (a floating point's smallest positive one), alone and in an array: set as any value of T is
	template<typename T>
	void FillLimits(DocumentNode& parent, std::string_view name)
	{
		DocumentNode& node = parent.AddChild(name);
		node.AddChild("min").SetValue(std::numeric_limits<T>::min());
		node.AddChild("max").SetValue(std::numeric_limits<T>::max());
		DocumentNode& arrayNode = node.AddChild("array");
		arrayNode.AddChild("").SetValue(std::numeric_limits<T>::min());
		arrayNode.AddChild("").SetValue(std::numeric_limits<T>::max());
	}

	void FillDocument(Document& document)
	{
		DocumentNode& boolsNode = document.GetRootNode().AddChild("bools");
		{
			boolsNode.AddChild("true").SetBool(true);
			boolsNode.AddChild("false").SetBool(false);
			DocumentNode& boolsArrayNode = boolsNode.AddChild("array");
			boolsArrayNode.AddChild("").SetBool(true);
			boolsArrayNode.AddChild("").SetBool(false);
		}

		DocumentNode& intergersNode = document.GetRootNode().AddChild("integers");
		FillLimits<uint8_t>(intergersNode, "uint8");
		FillLimits<uint16_t>(intergersNode, "uint16");
		FillLimits<uint32_t>(intergersNode, "uint32");
		FillLimits<uint64_t>(intergersNode, "uint64");
		FillLimits<int8_t>(intergersNode, "int8");
		FillLimits<int16_t>(intergersNode, "int16");
		FillLimits<int32_t>(intergersNode, "int32");
		FillLimits<int64_t>(intergersNode, "int64");

		DocumentNode& floatingsNode = document.GetRootNode().AddChild("floatings");
		FillLimits<float>(floatingsNode, "float32");
		FillLimits<double>(floatingsNode, "float64");

		DocumentNode& stringsNode = document.GetRootNode().AddChild("strings");
		{
			stringsNode.AddChild("basic").SetString("Hello World");
			stringsNode.AddChild("escaped").SetString("a\tb\nc\bd\"e\rf\fg\\h");
			DocumentNode& arrayNode = stringsNode.AddChild("array");
			arrayNode.AddChild("").SetString("Item 0");
			arrayNode.AddChild("").SetString("Item 1");
		}

		DocumentNode& objectsNode = document.GetRootNode().AddChild("objects");
		{
			objectsNode.AddChild("toto");
			objectsNode.AddChild("tata");
			DocumentNode& arrayNode = objectsNode.AddChild("array");
			DocumentNode& child0 = arrayNode.AddChild("");
			child0.AddChild("toto");
			child0.AddChild("tata");
			DocumentNode& child1 = arrayNode.AddChild("");
			child1.AddChild("toto");
			child1.AddChild("tata");
		}
	}

	/// @brief FillLimits' values, of their kind, read as T
	template<typename T>
	void VerifyLimits(const DocumentNode* parent, std::string_view name, DocumentNode::Type type)
	{
		ASSERT_NE(parent, nullptr);
		const DocumentNode* node = parent->GetChild(name);
		ASSERT_NE(node, nullptr) << name;
		const DocumentNode* arrayNode = node->GetChild("array");
		ASSERT_NE(arrayNode, nullptr) << name;
		EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array) << name;
		ASSERT_EQ(arrayNode->GetChildCount(), 2u) << name;

		const DocumentNode* nodes[] = {node->GetChild("min"), arrayNode->GetFirstChild(), node->GetChild("max"), arrayNode->GetFirstChild()->GetNextSibling()};
		for (uint32_t index = 0; index < 4; ++index)
		{
			const bool isMin = index < 2;
			ASSERT_NE(nodes[index], nullptr) << name;
			EXPECT_EQ(nodes[index]->GetType(), type) << name << ' ' << index;
			T value {};
			EXPECT_TRUE(nodes[index]->TryGet(value)) << name << ' ' << index;
			EXPECT_EQ(value, isMin ? std::numeric_limits<T>::min() : std::numeric_limits<T>::max()) << name << ' ' << index;
		}
	}

	/// @brief FillDocument's values, of the same kinds once read from JSON
	void VerifyDocument(const Document& document)
	{
		const DocumentNode* boolsNode = document.GetRootNode().GetChild("bools");
		EXPECT_TRUE(boolsNode);
		{
			const DocumentNode* trueNode = boolsNode->GetChild("true");
			EXPECT_TRUE(trueNode);
			EXPECT_EQ(trueNode->GetType(), DocumentNode::Type::Bool);
			EXPECT_EQ(trueNode->GetBool(), true);

			const DocumentNode* falseNode = boolsNode->GetChild("false");
			EXPECT_TRUE(falseNode);
			EXPECT_EQ(falseNode->GetType(), DocumentNode::Type::Bool);
			EXPECT_EQ(falseNode->GetBool(), false);

			const DocumentNode* arrayNode = boolsNode->GetChild("array");
			EXPECT_TRUE(arrayNode);
			EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
			EXPECT_EQ(arrayNode->GetChildCount(), 2);
			const DocumentNode* child = arrayNode->GetFirstChild();
			EXPECT_TRUE(child);
			EXPECT_EQ(child->GetType(), DocumentNode::Type::Bool);
			EXPECT_EQ(child->GetBool(), true);
			child = child->GetNextSibling();
			EXPECT_TRUE(child);
			EXPECT_EQ(child->GetType(), DocumentNode::Type::Bool);
			EXPECT_EQ(child->GetBool(), false);
			child = child->GetNextSibling();
			EXPECT_FALSE(child);
		}

		const DocumentNode* intergersNode = document.GetRootNode().GetChild("integers");
		VerifyLimits<uint8_t>(intergersNode, "uint8", DocumentNode::Type::Integer);
		VerifyLimits<uint16_t>(intergersNode, "uint16", DocumentNode::Type::Integer);
		VerifyLimits<uint32_t>(intergersNode, "uint32", DocumentNode::Type::Integer);
		VerifyLimits<uint64_t>(intergersNode, "uint64", DocumentNode::Type::Integer);
		VerifyLimits<int8_t>(intergersNode, "int8", DocumentNode::Type::Integer);
		VerifyLimits<int16_t>(intergersNode, "int16", DocumentNode::Type::Integer);
		VerifyLimits<int32_t>(intergersNode, "int32", DocumentNode::Type::Integer);
		VerifyLimits<int64_t>(intergersNode, "int64", DocumentNode::Type::Integer);

		const DocumentNode* floatingsNode = document.GetRootNode().GetChild("floatings");
		VerifyLimits<float>(floatingsNode, "float32", DocumentNode::Type::Float);
		VerifyLimits<double>(floatingsNode, "float64", DocumentNode::Type::Float);

		const DocumentNode* stringsNode = document.GetRootNode().GetChild("strings");
		{
			const DocumentNode* basicNode = stringsNode->GetChild("basic");
			EXPECT_TRUE(basicNode);
			EXPECT_EQ(basicNode->GetType(), DocumentNode::Type::String);
			EXPECT_EQ(basicNode->GetString(), "Hello World");

			const DocumentNode* escapedNode = stringsNode->GetChild("escaped");
			EXPECT_TRUE(escapedNode);
			EXPECT_EQ(escapedNode->GetType(), DocumentNode::Type::String);
			EXPECT_EQ(escapedNode->GetString(), "a\tb\nc\bd\"e\rf\fg\\h");

			const DocumentNode* arrayNode = stringsNode->GetChild("array");
			EXPECT_TRUE(arrayNode);
			EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
			EXPECT_EQ(arrayNode->GetChildCount(), 2);
			const DocumentNode* child = arrayNode->GetFirstChild();
			EXPECT_TRUE(child);
			EXPECT_EQ(child->GetType(), DocumentNode::Type::String);
			EXPECT_EQ(child->GetString(), "Item 0");
			child = child->GetNextSibling();
			EXPECT_TRUE(child);
			EXPECT_EQ(child->GetType(), DocumentNode::Type::String);
			EXPECT_EQ(child->GetString(), "Item 1");
			child = child->GetNextSibling();
			EXPECT_FALSE(child);
		}

		const DocumentNode* objectsNode = document.GetRootNode().GetChild("objects");
		{
			const DocumentNode* totoNode = objectsNode->GetChild("toto");
			EXPECT_TRUE(totoNode);
			EXPECT_EQ(totoNode->GetType(), DocumentNode::Type::Object);

			const DocumentNode* tataNode = objectsNode->GetChild("tata");
			EXPECT_TRUE(tataNode);
			EXPECT_EQ(tataNode->GetType(), DocumentNode::Type::Object);

			const DocumentNode* arrayNode = objectsNode->GetChild("array");
			EXPECT_TRUE(arrayNode);
			EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
			EXPECT_EQ(arrayNode->GetChildCount(), 2);
			const DocumentNode* child = arrayNode->GetFirstChild();
			EXPECT_TRUE(child);
			EXPECT_EQ(child->GetType(), DocumentNode::Type::Object);
			child = child->GetNextSibling();
			EXPECT_TRUE(child);
			EXPECT_EQ(child->GetType(), DocumentNode::Type::Object);
			child = child->GetNextSibling();
			EXPECT_FALSE(child);
		}
	}

	TEST(Document, PopulateDocument)
	{
		Document document;
		FillDocument(document);

		VerifyDocument(document);
	}
	// Emptied then filled again, its nodes in the slots freed (its pool's): a subtree destroyed, a copy over it, each value its own
	TEST(Document, ClearedThenFilledAgain)
	{
		Document      document;
		DocumentNode& root = document.GetRootNode();
		for (uint32_t index = 0; index < 100; ++index)
		{
			DocumentNode& child = root.AddChild("");
			child.AddChild("value").SetInteger(index);
			child.AddChild("nested").AddChild("deep").SetString("old");
		}
		root.Clear();
		EXPECT_EQ(root.GetChildCount(), 0u);

		for (uint32_t index = 0; index < 50; ++index)
		{
			root.AddChild("").AddChild("value").SetInteger(index * 2);
		}
		ASSERT_EQ(root.GetChildCount(), 50u);
		uint32_t index = 0;
		for (const DocumentNode* child = root.GetFirstChild(); child != nullptr; child = child->GetNextSibling(), ++index)
		{
			EXPECT_EQ(child->GetChildCount(), 1u);
			EXPECT_EQ(child->GetChild("value")->GetUInt32(), index * 2);
		}

		Document other;
		other.GetRootNode().AddChild("kept").SetString("yes");
		root.Copy(other.GetRootNode());
		EXPECT_EQ(root.GetChildCount(), 1u);
		EXPECT_EQ(root["kept"].GetString(), "yes");
	}

	// A child searched from the one after the previous one found, then from the first up to it: found in any order; of several of one name,
	// the first after the previous one
	TEST(Document, ChildSearchedFromThePreviousOne)
	{
		Document      document;
		DocumentNode& root = document.GetRootNode();
		EXPECT_EQ(root.GetFirstChild(), nullptr);
		EXPECT_EQ(root.GetLastChild(), nullptr);
		const DocumentNode* a = &root.AddChild("a");
		const DocumentNode* b = &root.AddChild("b");
		const DocumentNode* c = &root.AddChild("c");
		const DocumentNode* secondA = &root.AddChild("a");
		EXPECT_EQ(root.GetFirstChild(), a);
		EXPECT_EQ(root.GetLastChild(), secondA);

		EXPECT_EQ(root.GetChild("a", nullptr), a);
		EXPECT_EQ(root.GetChild("b", a), b);       // The next one
		EXPECT_EQ(root.GetChild("a", b), secondA); // After the previous one first
		EXPECT_EQ(root.GetChild("b", c), b);       // Before it: from the first
		EXPECT_EQ(root.GetChild("c", c), c);       // Itself, searched last
		EXPECT_EQ(root.GetChild("a", secondA), a); // The last one: from the first
		EXPECT_EQ(root.GetChild("d", b), nullptr);
		EXPECT_EQ(root.GetChild("a"), a);
	}

	TEST(Document, JsonWriter)
	{
		Document document;
		FillDocument(document);

		MemoryStream output;

		DocumentWriterJson writer(DocumentWriterJson::Style::Compact);
		EXPECT_TRUE(writer.Write(document, output));

		EXPECT_EQ(output.GetSize(), strlen(compactJson));
		EXPECT_EQ(memcmp(output.GetBuffer(), compactJson, output.GetSize()), 0);
	}

	// A line per value, a tab per level, a space after the names; nothing inside what is empty
	TEST(Document, JsonWriterIndented)
	{
		Document      document;
		DocumentNode& root = document.GetRootNode();
		root.AddChild("name").SetString("Hod");
		root.AddChild("emptyObject");
		root.AddChild("emptyArray").SetType(DocumentNode::Type::Array);
		DocumentNode& arrayNode = root.AddChild("array");
		arrayNode.AddChild("").SetInteger(1);
		arrayNode.AddChild("").AddChild("flag").SetBool(true);
		root.AddChild("object").AddChild("value").SetInteger(-2);

		String             output;
		DocumentWriterJson writer; // Indented by default
		EXPECT_TRUE(writer.WriteText(document, output));

		const char* expected = "{\n"
							   "\t\"name\": \"Hod\",\n"
							   "\t\"emptyObject\": {},\n"
							   "\t\"emptyArray\": [],\n"
							   "\t\"array\": [\n"
							   "\t\t1,\n"
							   "\t\t{\n"
							   "\t\t\t\"flag\": true\n"
							   "\t\t}\n"
							   "\t],\n"
							   "\t\"object\": {\n"
							   "\t\t\"value\": -2\n"
							   "\t}\n"
							   "}";
		EXPECT_STREQ(output.CStr(), expected);

		// Its text read back as a text
		Document           readDocument;
		DocumentReaderJson reader;
		ASSERT_TRUE(reader.ReadText(readDocument, output));
		EXPECT_EQ(readDocument.GetRootNode()["name"].GetString(), "Hod");
		EXPECT_EQ(readDocument.GetRootNode()["object"]["value"].GetInt64(), -2);
	}

	TEST(Document, JsonReader)
	{
		Document document;
		DocumentReaderJson reader;
		EXPECT_TRUE(reader.Read(document, compactJson, static_cast<uint32_t>(strlen(compactJson))));

		VerifyDocument(document);
	}

	// What is read stops at its size, nothing expected after it (a null neither): a text cut by its size is read as cut
	TEST(Document, ReadToItsSize)
	{
		const char         text[] = {'{', '"', 'a', '"', ':', '1', '}'}; // No null after it
		DocumentReaderJson reader;

		Document document;
		ASSERT_TRUE(reader.Read(document, text, sizeof(text)));
		EXPECT_EQ(document.GetRootNode()["a"].GetUInt64(), 1u);

		Document cutDocument;
		EXPECT_FALSE(reader.Read(cutDocument, text, sizeof(text) - 1)); // Without its '}': refused, never completed by what follows

		Document emptyDocument;
		EXPECT_FALSE(reader.Read(emptyDocument, text, 0)); // Nothing to read
	}

	// A stream read from its position, to its end without a size
	TEST(Document, ReadWhatIsLeftOfAStream)
	{
		const char   skipped[] = "skip";
		const char   json[] = "{\"a\":2}";
		MemoryStream stream;
		stream.Write(skipped, sizeof(skipped) - 1);
		stream.Write(json, sizeof(json) - 1);
		ASSERT_TRUE(stream.Seek(sizeof(skipped) - 1, Stream::SeekOrigin::Begin));

		Document           document;
		DocumentReaderJson reader;
		ASSERT_TRUE(reader.Read(document, stream));
		EXPECT_EQ(document.GetRootNode()["a"].GetUInt64(), 2u);
	}

	namespace
	{
		bool ReadJson(Document& document, std::string_view text)
		{
			DocumentReaderJson reader;
			return reader.ReadText(document, StringView(text.data(), static_cast<uint32_t>(text.size())));
		}
	}

	template<typename T>
	concept SettableInteger = requires(DocumentNode& node, T value) { node.SetInteger(value); };

	// SetInteger takes each integer type, nothing converted to one: a char or a bool would be promoted to an int, an enum converted
	TEST(Document, SetIntegerOfIntegerTypesOnly)
	{
		enum Unscoped : uint8_t
		{
			Value,
		};
		enum class Scoped : uint8_t
		{
			Value,
		};
		static_assert(SettableInteger<int8_t> && SettableInteger<int16_t> && SettableInteger<int32_t> && SettableInteger<int64_t>);
		static_assert(SettableInteger<uint8_t> && SettableInteger<uint16_t> && SettableInteger<uint32_t> && SettableInteger<uint64_t>);
		static_assert(SettableInteger<char> == false && SettableInteger<bool> == false && SettableInteger<char16_t> == false);
		static_assert(SettableInteger<Unscoped> == false && SettableInteger<Scoped> == false && SettableInteger<float> == false);

		Document      document;
		DocumentNode& node = document.GetRootNode().AddChild("value");
		node.SetInteger(static_cast<uint8_t>(Scoped::Value)); // Cast to one
		EXPECT_EQ(node.GetType(), DocumentNode::Type::Integer);
	}

	// A number is an Integer or a Float, whatever it was set from: the kind it is read back as. A float is written with its own precision, a Float
	// read back has a double's (JSON doesn't say it): its text written again the same
	TEST(Document, ANumberIsAnIntegerOrAFloat)
	{
		Document      document;
		DocumentNode& root = document.GetRootNode();
		root.AddChild("positive").SetInteger(5);
		root.AddChild("negative").SetInteger(-5);
		root.AddChild("zero").SetInteger(0);
		root.AddChild("small").SetValue<int8_t>(-1);
		root.AddChild("unsigned").SetValue<uint16_t>(7);
		root.AddChild("largest").SetInteger(std::numeric_limits<uint64_t>::max());
		root.AddChild("float").SetValue(0.1f);
		root.AddChild("double").SetValue(0.1);
		const char* integers[] = {"positive", "negative", "zero", "small", "unsigned", "largest"};
		for (const char* name : integers)
		{
			EXPECT_EQ(root[name].GetType(), DocumentNode::Type::Integer) << name;
			EXPECT_FALSE(root[name].IsSinglePrecision()) << name; // A Float's only
		}
		EXPECT_EQ(root["float"].GetType(), DocumentNode::Type::Float);
		EXPECT_TRUE(root["float"].IsSinglePrecision());
		EXPECT_EQ(root["double"].GetType(), DocumentNode::Type::Float);
		EXPECT_FALSE(root["double"].IsSinglePrecision());

		String             text;
		DocumentWriterJson writer(DocumentWriterJson::Style::Compact);
		ASSERT_TRUE(writer.WriteText(document, text));
		const char* expected = "{\"positive\":5,\"negative\":-5,\"zero\":0,\"small\":-1,\"unsigned\":7,\"largest\":18446744073709551615,\"float\":1e-01,"
		                       "\"double\":1e-01}"; // A float's 0.1, not the double it is
		EXPECT_STREQ(text.CStr(), expected);

		Document readDocument;
		ASSERT_TRUE(ReadJson(readDocument, std::string_view(text.CStr(), text.Size())));
		DocumentNode& readRoot = readDocument.GetRootNode();
		for (const char* name : integers)
		{
			EXPECT_EQ(readRoot[name].GetType(), DocumentNode::Type::Integer) << name;
		}
		EXPECT_EQ(readRoot["negative"].GetInt64(), -5);
		EXPECT_EQ(readRoot["largest"].GetUInt64(), std::numeric_limits<uint64_t>::max());
		EXPECT_EQ(readRoot["negative"].GetFloat64(), -5.0);
		EXPECT_EQ(readRoot["largest"].GetFloat64(), std::ldexp(1.0, 64)); // The nearest double
		EXPECT_EQ(readRoot["float"].GetType(), DocumentNode::Type::Float);
		EXPECT_FALSE(readRoot["float"].IsSinglePrecision());
		EXPECT_EQ(readRoot["float"].GetFloat32(), 0.1f);
		String readText;
		ASSERT_TRUE(writer.WriteText(readDocument, readText));
		EXPECT_STREQ(readText.CStr(), expected);

		// A copy keeps the precision
		Document copy;
		copy.GetRootNode().Copy(root);
		EXPECT_TRUE(copy.GetRootNode()["float"].IsSinglePrecision());
		String copyText;
		ASSERT_TRUE(writer.WriteText(copy, copyText));
		EXPECT_STREQ(copyText.CStr(), expected);

		// Set again: nothing left of what it was
		root["negative"].SetInteger(std::numeric_limits<uint64_t>::max());
		EXPECT_EQ(root["negative"].GetUInt64(), std::numeric_limits<uint64_t>::max());
		root["float"].SetFloat64(1.0 / 3.0);
		EXPECT_FALSE(root["float"].IsSinglePrecision());
		root["float"].SetFloat32(0.5f);
		root["float"].SetBool(true);
		EXPECT_FALSE(root["float"].IsSinglePrecision()); // A Float's only
		root["double"].SetFloat32(1.0f / 3.0f);
		ASSERT_TRUE(writer.WriteText(document, text));
		EXPECT_NE(text.Find("\"negative\":18446744073709551615,"), String::Npos);
		EXPECT_NE(text.Find("\"double\":3.3333334e-01}"), String::Npos);
	}

	// Read as the type asked for, from what JSON gives (what is written by hand too): an integer in the type's range, a floating point that is
	// exactly one of its integers, any number for a floating point (an infinity and NaN as written, strings); out left as it was otherwise
	TEST(Document, TryGetConverts)
	{
		Document document;
		ASSERT_TRUE(ReadJson(document, "{\"one\":1,\"big\":300,\"minusOne\":-1,\"int8Max\":127,\"int8MaxPlusOne\":128,\"int8Min\":-128,\"int8MinMinusOne\":-129,"
		                               "\"oneFloat\":1.0,\"half\":1.5,\"minusZero\":-0.0,\"two63\":9223372036854775808.0,\"minusTwo63\":-9223372036854775808.0,"
		                               "\"huge\":1e300,\"text\":\"1.5\",\"integerText\":\"1\",\"infinity\":\"Infinity\",\"minusInfinity\":\"-Infinity\",\"nan\":\"NaN\","
		                               "\"word\":\"abc\",\"lowerInfinity\":\"infinity\",\"shortInfinity\":\"inf\",\"upperNan\":\"NAN\",\"nanPayload\":\"nan(42)\","
		                               "\"plusInfinity\":\"+Infinity\",\"nanAndMore\":\"NaN\\u0000x\",\"flag\":true}"));
		const DocumentNode& root = document.GetRootNode();

		// An integer
		float floatValue = 7.0f;
		EXPECT_TRUE(root.GetChild("one")->TryGet(floatValue)); // "_maxDeltaTime": 1 a float's 1
		EXPECT_EQ(floatValue, 1.0f);
		uint8_t uint8Value = 7;
		EXPECT_FALSE(root.GetChild("big")->TryGet(uint8Value));
		EXPECT_EQ(uint8Value, 7); // Left as it was
		uint16_t uint16Value = 0;
		EXPECT_TRUE(root.GetChild("big")->TryGet(uint16Value));
		EXPECT_EQ(uint16Value, 300);
		uint32_t uint32Value = 7;
		EXPECT_FALSE(root.GetChild("minusOne")->TryGet(uint32Value));
		EXPECT_EQ(uint32Value, 7u);
		int8_t int8Value = 0;
		EXPECT_TRUE(root.GetChild("minusOne")->TryGet(int8Value));
		EXPECT_EQ(int8Value, -1);
		EXPECT_TRUE(root.GetChild("int8Max")->TryGet(int8Value));
		EXPECT_EQ(int8Value, 127);
		EXPECT_FALSE(root.GetChild("int8MaxPlusOne")->TryGet(int8Value));
		EXPECT_TRUE(root.GetChild("int8Min")->TryGet(int8Value));
		EXPECT_EQ(int8Value, -128);
		EXPECT_FALSE(root.GetChild("int8MinMinusOne")->TryGet(int8Value));
		EXPECT_EQ(int8Value, -128);
		double doubleValue = 0.0;
		EXPECT_TRUE(root.GetChild("minusOne")->TryGet(doubleValue));
		EXPECT_EQ(doubleValue, -1.0);

		// A floating point
		int32_t int32Value = 7;
		EXPECT_TRUE(root.GetChild("oneFloat")->TryGet(int32Value));
		EXPECT_EQ(int32Value, 1);
		int32Value = 7;
		EXPECT_FALSE(root.GetChild("half")->TryGet(int32Value));
		EXPECT_EQ(int32Value, 7);
		EXPECT_TRUE(root.GetChild("half")->TryGet(floatValue));
		EXPECT_EQ(floatValue, 1.5f);
		uint32Value = 7;
		EXPECT_TRUE(root.GetChild("minusZero")->TryGet(uint32Value));
		EXPECT_EQ(uint32Value, 0u);
		int64_t  int64Value = 7;
		uint64_t uint64Value = 7;
		EXPECT_FALSE(root.GetChild("two63")->TryGet(int64Value)); // Its bounds
		EXPECT_TRUE(root.GetChild("two63")->TryGet(uint64Value));
		EXPECT_EQ(uint64Value, 9223372036854775808ull);
		EXPECT_TRUE(root.GetChild("minusTwo63")->TryGet(int64Value));
		EXPECT_EQ(int64Value, std::numeric_limits<int64_t>::min());
		uint64Value = 7;
		EXPECT_FALSE(root.GetChild("minusTwo63")->TryGet(uint64Value));
		EXPECT_EQ(uint64Value, 7u);
		EXPECT_TRUE(root.GetChild("huge")->TryGet(floatValue));
		EXPECT_EQ(floatValue, std::numeric_limits<float>::infinity()); // Too large for a float, as ParseFloat
		EXPECT_TRUE(root.GetChild("huge")->TryGet(doubleValue));
		EXPECT_EQ(doubleValue, 1e300);
		EXPECT_FALSE(root.GetChild("huge")->TryGet(int64Value));

		// A string, read as a floating point only, only an infinity or NaN as DocumentWriterJson writes them
		int32Value = 7;
		EXPECT_FALSE(root.GetChild("integerText")->TryGet(int32Value));
		EXPECT_EQ(int32Value, 7);
		EXPECT_TRUE(root.GetChild("infinity")->TryGet(floatValue));
		EXPECT_EQ(floatValue, std::numeric_limits<float>::infinity());
		EXPECT_TRUE(root.GetChild("minusInfinity")->TryGet(doubleValue));
		EXPECT_EQ(doubleValue, -std::numeric_limits<double>::infinity());
		EXPECT_TRUE(root.GetChild("nan")->TryGet(floatValue));
		EXPECT_TRUE(std::isnan(floatValue));
		EXPECT_FALSE(root.GetChild("nan")->TryGet(int32Value)); // Neither an infinity nor NaN is an integer
		EXPECT_FALSE(root.GetChild("infinity")->TryGet(int32Value));
		const char* otherTexts[] = {"text", "word", "lowerInfinity", "shortInfinity", "upperNan", "nanPayload", "plusInfinity", "nanAndMore"};
		for (const char* name : otherTexts)
		{
			floatValue = 7.0f;
			EXPECT_FALSE(root.GetChild(name)->TryGet(floatValue)) << name; // A number between quotes neither
			EXPECT_EQ(floatValue, 7.0f) << name;
			doubleValue = 7.0;
			EXPECT_FALSE(root.GetChild(name)->TryGet(doubleValue)) << name;
			EXPECT_EQ(doubleValue, 7.0) << name;
		}

		// A bool and a String are only themselves
		bool boolValue = false;
		EXPECT_TRUE(root.GetChild("flag")->TryGet(boolValue));
		EXPECT_TRUE(boolValue);
		boolValue = false;
		EXPECT_FALSE(root.GetChild("one")->TryGet(boolValue));
		EXPECT_FALSE(boolValue);
		EXPECT_FALSE(root.GetChild("flag")->TryGet(int32Value));
		String stringValue = "kept";
		EXPECT_FALSE(root.GetChild("one")->TryGet(stringValue));
		EXPECT_EQ(stringValue, "kept");
		EXPECT_TRUE(root.GetChild("word")->TryGet(stringValue));
		EXPECT_EQ(stringValue, "abc");

		// The getters: TryGet's value, or 0 with an error
		EXPECT_EQ(root.GetChild("big")->GetUInt16(), 300);
		EXPECT_EQ(root.GetChild("big")->GetUInt8(), 0);
		EXPECT_EQ(root.GetChild("minusOne")->GetUInt32(), 0u);
		EXPECT_EQ(root.GetChild("one")->GetFloat32(), 1.0f);
		EXPECT_EQ(root.GetChild("one")->GetString(), "");
		EXPECT_FALSE(root.GetChild("one")->GetBool());
		EXPECT_EQ(root.GetChild("word")->GetFloat64(), 0.0);
	}

	// What a message says of a node
	TEST(Document, DescribeValue)
	{
		Document      document;
		DocumentNode& root = document.GetRootNode();
		root.AddChild("int").SetInteger(-3);
		root.AddChild("uint").SetInteger(300);
		root.AddChild("largest").SetInteger(std::numeric_limits<uint64_t>::max());
		root.AddChild("float").SetFloat32(0.1f);
		root.AddChild("double").SetFloat64(2.5);
		root.AddChild("bool").SetBool(true);
		root.AddChild("string").SetString("abc");
		root.AddChild("array").SetType(DocumentNode::Type::Array);
		EXPECT_EQ(root["int"].DescribeValue(), "-3");
		EXPECT_EQ(root["uint"].DescribeValue(), "300");
		EXPECT_EQ(root["largest"].DescribeValue(), "18446744073709551615");
		EXPECT_EQ(root["float"].DescribeValue(), "0.1");
		EXPECT_EQ(root["double"].DescribeValue(), "2.5");
		EXPECT_EQ(root["bool"].DescribeValue(), "true");
		EXPECT_EQ(root["string"].DescribeValue(), "\"abc\"");
		EXPECT_EQ(root["array"].DescribeValue(), "an array");
		EXPECT_EQ(root.DescribeValue(), "an object");
	}

	// JSON has no infinity nor NaN: written as the strings "Infinity", "-Infinity" and "NaN", read back as them; the largest finite values
	// stay finite. 1e999, as another program may write an infinity, read as one
	TEST(Document, JsonNonFiniteFloatingPoints)
	{
		Document      document;
		DocumentNode& root = document.GetRootNode();
		root.AddChild("float32Inf").SetFloat32(std::numeric_limits<float>::infinity());
		root.AddChild("float32NegInf").SetFloat32(-std::numeric_limits<float>::infinity());
		root.AddChild("float32NaN").SetFloat32(std::numeric_limits<float>::quiet_NaN());
		root.AddChild("float32Max").SetFloat32(std::numeric_limits<float>::max());
		root.AddChild("float32Lowest").SetFloat32(std::numeric_limits<float>::lowest());
		root.AddChild("float64Inf").SetFloat64(std::numeric_limits<double>::infinity());
		root.AddChild("float64NaN").SetFloat64(std::numeric_limits<double>::quiet_NaN());
		root.AddChild("float64Max").SetFloat64(std::numeric_limits<double>::max());

		String             text;
		DocumentWriterJson writer(DocumentWriterJson::Style::Compact);
		ASSERT_TRUE(writer.WriteText(document, text));
		EXPECT_STREQ(text.CStr(), "{\"float32Inf\":\"Infinity\",\"float32NegInf\":\"-Infinity\",\"float32NaN\":\"NaN\",\"float32Max\":3.4028235e+38,"
		                          "\"float32Lowest\":-3.4028235e+38,\"float64Inf\":\"Infinity\",\"float64NaN\":\"NaN\",\"float64Max\":1.7976931348623157e+308}");

		Document readDocument;
		ASSERT_TRUE(ReadJson(readDocument, std::string_view(text.CStr(), text.Size())));
		DocumentNode& readRoot = readDocument.GetRootNode();
		EXPECT_EQ(readRoot["float32Inf"].GetFloat32(), std::numeric_limits<float>::infinity());
		EXPECT_EQ(readRoot["float32NegInf"].GetFloat32(), -std::numeric_limits<float>::infinity());
		EXPECT_TRUE(std::isnan(readRoot["float32NaN"].GetFloat32()));
		EXPECT_EQ(readRoot["float32Max"].GetFloat32(), std::numeric_limits<float>::max());
		EXPECT_EQ(readRoot["float32Lowest"].GetFloat32(), std::numeric_limits<float>::lowest());
		EXPECT_EQ(readRoot["float64Inf"].GetFloat64(), std::numeric_limits<double>::infinity());
		EXPECT_TRUE(std::isnan(readRoot["float64NaN"].GetFloat64()));
		EXPECT_EQ(readRoot["float64Max"].GetFloat64(), std::numeric_limits<double>::max());

		Document otherDocument;
		ASSERT_TRUE(ReadJson(otherDocument, "{\"inf\":1e999,\"negInf\":-1e999}"));
		EXPECT_EQ(otherDocument.GetRootNode()["inf"].GetFloat64(), std::numeric_limits<double>::infinity());
		EXPECT_EQ(otherDocument.GetRootNode()["negInf"].GetFloat32(), -std::numeric_limits<float>::infinity());
	}

	// A string given as a view is its characters, to its size: a view of a longer text (what the JSON reader gives) isn't that text
	TEST(Document, StringOfAView)
	{
		static_assert(Hash::ComputeFnv64(std::string_view("abcdef", 3)) == Hash::ComputeFnv64("abc"));
		static_assert(Hash::CompilationTimeFnv64("abc") == Hash::ComputeFnv64("abc"));
		static_assert(Hash::CompilationTimeFnv64("abc") == 15626587013303479755ull && Hash::CompilationTimeFnv64("abcdef") == 2594670854942755800ull); // What it gave

		const char    text[] = "abcdef";
		Document      document;
		DocumentNode& root = document.GetRootNode();
		root.AddChild("view").SetString(std::string_view(text, 3));
		root.AddChild("whole").SetString(text);
		root.AddChild("empty").SetString(std::string_view());
		EXPECT_EQ(root["view"].GetString(), "abc");
		EXPECT_EQ(root["whole"].GetString(), "abcdef");
		EXPECT_EQ(root["empty"].GetString(), "");
	}

	// A string, a key too, written as JSON reads back as it was, and is written again the same: an escape at its start, at its end
	TEST(Document, JsonStringEscapes)
	{
		const char control[] = {'a', '\x01', 'b', '\x1f', 'c', '\x7f', 'd'}; // \x7f isn't a control character for JSON: as it is
		const char nul[] = {'a', '\0', 'b'};

		Document      document;
		DocumentNode& root = document.GetRootNode();
		root.AddChild("quoted").SetString("\"Bonjour\"");
		root.AddChild("folder").SetString("C:\\Folder\\");
		root.AddChild("control").SetString(std::string_view(control, sizeof(control)));
		root.AddChild("nul").SetString(std::string_view(nul, sizeof(nul)));
		root.AddChild("utf8").SetString("\xC3\x89t\xC3\xA9 \xE3\x82\xB2\xE3\x83\xBC\xE3\x83\xA0 \xF0\x9F\x98\x80"); // Été ゲーム 😀
		root.AddChild("a \"key\"\\").SetString("value");

		String             text;
		DocumentWriterJson writer(DocumentWriterJson::Style::Compact);
		ASSERT_TRUE(writer.WriteText(document, text));
		EXPECT_STREQ(text.CStr(), "{\"quoted\":\"\\\"Bonjour\\\"\",\"folder\":\"C:\\\\Folder\\\\\",\"control\":\"a\\u0001b\\u001fc\x7f"
		                          "d\",\"nul\":\"a\\u0000b\",\"utf8\":\"\xC3\x89t\xC3\xA9 \xE3\x82\xB2\xE3\x83\xBC\xE3\x83\xA0 \xF0\x9F\x98\x80\",\"a "
		                          "\\\"key\\\"\\\\\":\"value\"}");

		Document readDocument;
		ASSERT_TRUE(ReadJson(readDocument, std::string_view(text.CStr(), text.Size())));
		DocumentNode& readRoot = readDocument.GetRootNode();
		EXPECT_EQ(readRoot["quoted"].GetString(), "\"Bonjour\"");
		EXPECT_EQ(readRoot["folder"].GetString(), "C:\\Folder\\");
		EXPECT_EQ(std::string_view(readRoot["control"].GetString().CStr(), readRoot["control"].GetString().Size()), std::string_view(control, sizeof(control)));
		EXPECT_EQ(std::string_view(readRoot["nul"].GetString().CStr(), readRoot["nul"].GetString().Size()), std::string_view(nul, sizeof(nul)));
		EXPECT_EQ(readRoot["utf8"].GetString(), "\xC3\x89t\xC3\xA9 \xE3\x82\xB2\xE3\x83\xBC\xE3\x83\xA0 \xF0\x9F\x98\x80");
		ASSERT_NE(readRoot.GetChild("a \"key\"\\"), nullptr);
		EXPECT_EQ(readRoot["a \"key\"\\"].GetString(), "value");

		String textAgain; // Nothing added at each save
		ASSERT_TRUE(writer.WriteText(readDocument, textAgain));
		EXPECT_EQ(textAgain, text);
	}

	// The escapes another program may write: \/, \u in either case, a pair of surrogates one character, a half alone U+FFFD
	TEST(Document, JsonReadEscapes)
	{
		Document document;
		ASSERT_TRUE(ReadJson(document, "{\"slash\":\"a\\/b\",\"e\":\"\\u00e9\\u00C9\",\"smiley\":\"\\ud83d\\ude00\",\"firstAlone\":\"\\ud83dx\","
		                               "\"secondAlone\":\"\\ude00\",\"pairBroken\":\"\\ud83d\\u0041\",\"all\":\"\\\"\\\\\\b\\f\\n\\r\\t\"}"));
		DocumentNode& root = document.GetRootNode();
		EXPECT_EQ(root["slash"].GetString(), "a/b");
		EXPECT_EQ(root["e"].GetString(), "\xC3\xA9\xC3\x89");       // éÉ
		EXPECT_EQ(root["smiley"].GetString(), "\xF0\x9F\x98\x80");  // 😀
		EXPECT_EQ(root["firstAlone"].GetString(), "\xEF\xBF\xBDx"); // U+FFFD, then what follows as itself
		EXPECT_EQ(root["secondAlone"].GetString(), "\xEF\xBF\xBD");
		EXPECT_EQ(root["pairBroken"].GetString(), "\xEF\xBF\xBD\x41"); // U+FFFD, then A as itself
		EXPECT_EQ(root["all"].GetString(), "\"\\\b\f\n\r\t");
	}

	// What JSON's grammar allows: white space around everything, an empty array (an array, not an object), numbers of any form
	TEST(Document, JsonReadsItsGrammar)
	{
		Document document;
		ASSERT_TRUE(ReadJson(document, " \r\n\t{ \"empty\" : [ ] , \"emptyObject\":{},\"zero\":0,\"negativeZero\":-0,\"exponent\":1E+2,\"small\":1.5e-3,"
		                               "\"long\":1.000000000000000000000000000000000000000000000000000000000000000000000000001 } \r\n\t"));
		DocumentNode& root = document.GetRootNode();
		EXPECT_EQ(root["empty"].GetType(), DocumentNode::Type::Array);
		EXPECT_EQ(root["empty"].GetChildCount(), 0u);
		EXPECT_EQ(root["emptyObject"].GetType(), DocumentNode::Type::Object);
		EXPECT_EQ(root["zero"].GetType(), DocumentNode::Type::Integer);
		EXPECT_EQ(root["zero"].GetUInt64(), 0u);
		EXPECT_EQ(root["negativeZero"].GetType(), DocumentNode::Type::Integer); // The integer 0
		EXPECT_EQ(root["negativeZero"].GetInt64(), 0);
		EXPECT_EQ(root["exponent"].GetType(), DocumentNode::Type::Float);
		EXPECT_EQ(root["exponent"].GetFloat64(), 100.0);
		EXPECT_EQ(root["small"].GetFloat64(), 1.5e-3);
		EXPECT_EQ(root["long"].GetFloat64(), 1.0); // Longer than the copy on the stack

		// An empty array written as one again
		String             text;
		DocumentWriterJson writer(DocumentWriterJson::Style::Compact);
		ASSERT_TRUE(writer.WriteText(document, text));
		EXPECT_EQ(text.Find("\"empty\":[]"), 1u);
	}

	// What isn't JSON, or not a document, refused: never read in part
	TEST(Document, JsonRefusesWhatIsntADocument)
	{
		const char* invalidTexts[] = {
			"{\"a\":1,}",                   // A comma after the last value
			"{\"a\":[1,]}",                 //
			"{\"a\":01}",                   // A leading zero
			"{\"a\":1.}",                   // A fraction without digit
			"{\"a\":.5}",                   //
			"{\"a\":1e}",                   // An exponent without digit
			"{\"a\":-}",                    //
			"{\"a\":1-2}",                  //
			"{\"a\":18446744073709551616}", // Above 2^64 - 1, a document's largest integer
			"{\"a\":-9223372036854775809}", // Below -2^63, its smallest
			"{\"a\":\"x}",                  // A string without its closing quote
			"{\"a\":\"\\x\"}",              // An unknown escape
			"{\"a\":\"\\u12\"}",            // \u without its 4 digits
			"{\"a\":\"\\u-123\"}",          //
			"{\"a\":\"line\nbreak\"}",      // A control character as it is
			"{\"a\" 1}",                    // No ':'
			"{\"a\":1 \"b\":2}",            // No ','
			"{a:1}",                        // A key without quotes
			"{\"a\":tru}",                  //
			"{\"a\":null}",                 // No null in a document
			"{\"\":1}",                     // An empty key: it marks an array's element
			"[1]",                          // A document is an object
			"{\"a\":1} x",                  // Something after the document's object
			"{\"a\":1}{\"b\":2}",           //
			"",                             // Nothing
			"   ",                          //
		};
		for (const char* text : invalidTexts)
		{
			Document document;
			EXPECT_FALSE(ReadJson(document, text)) << text;
		}
	}
}
