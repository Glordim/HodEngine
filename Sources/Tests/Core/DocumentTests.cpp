#include <gtest/gtest.h>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Document/DocumentWriterJson.hpp>
#include <HodEngine/Core/Document/DocumentReaderJson.hpp>
#include <HodEngine/Core/Hash.hpp>

#include <HodEngine/Core/Stream/MemoryStream.hpp>

#include <limits>
#include <cstring>

#undef min
#undef max

namespace hod
{
	// FillDocument's document as compact JSON: what DocumentWriterJson writes with Style::Compact
	static const char* compactJson = "{\"bools\":{\"true\":true,\"false\":false,\"array\":[true,false]},\"integers\":{\"uint8\":{\"min\":0,\"max\":255,\"array\":[0,255]},\"uint16\":{\"min\":0,\"max\":65535,\"array\":[0,65535]},\"uint32\":{\"min\":0,\"max\":4294967295,\"array\":[0,4294967295]},\"uint64\":{\"min\":0,\"max\":18446744073709551615,\"array\":[0,18446744073709551615]},\"int8\":{\"min\":-128,\"max\":127,\"array\":[-128,127]},\"int16\":{\"min\":-32768,\"max\":32767,\"array\":[-32768,32767]},\"int32\":{\"min\":-2147483648,\"max\":2147483647,\"array\":[-2147483648,2147483647]},\"int64\":{\"min\":-9223372036854775808,\"max\":9223372036854775807,\"array\":[-9223372036854775808,9223372036854775807]}},\"floatings\":{\"float32\":{\"min\":1.1754944e-38,\"max\":3.4028235e+38,\"array\":[1.1754944e-38,3.4028235e+38]},\"float64\":{\"min\":2.2250738585072014e-308,\"max\":1.7976931348623157e+308,\"array\":[2.2250738585072014e-308,1.7976931348623157e+308]}},\"strings\":{\"basic\":\"Hello World\",\"escaped\":\"a\\tb\\nc\\bd\\\"e\\rf\\fg\\\\h\",\"array\":[\"Item 0\",\"Item 1\"]},\"objects\":{\"toto\":{},\"tata\":{},\"array\":[{\"toto\":{},\"tata\":{}},{\"toto\":{},\"tata\":{}}]}}";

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
		{
			DocumentNode& uint8Node = intergersNode.AddChild("uint8");
			{
				uint8Node.AddChild("min").SetUInt8(std::numeric_limits<uint8_t>::min());
				uint8Node.AddChild("max").SetUInt8(std::numeric_limits<uint8_t>::max());
				DocumentNode& arrayNode = uint8Node.AddChild("array");
				arrayNode.AddChild("").SetUInt8(std::numeric_limits<uint8_t>::min());
				arrayNode.AddChild("").SetUInt8(std::numeric_limits<uint8_t>::max());
			}

			DocumentNode& uint16Node = intergersNode.AddChild("uint16");
			{
				uint16Node.AddChild("min").SetUInt16(std::numeric_limits<uint16_t>::min());
				uint16Node.AddChild("max").SetUInt16(std::numeric_limits<uint16_t>::max());
				DocumentNode& arrayNode = uint16Node.AddChild("array");
				arrayNode.AddChild("").SetUInt16(std::numeric_limits<uint16_t>::min());
				arrayNode.AddChild("").SetUInt16(std::numeric_limits<uint16_t>::max());
			}

			DocumentNode& uint32Node = intergersNode.AddChild("uint32");
			{
				uint32Node.AddChild("min").SetUInt32(std::numeric_limits<uint32_t>::min());
				uint32Node.AddChild("max").SetUInt32(std::numeric_limits<uint32_t>::max());
				DocumentNode& arrayNode = uint32Node.AddChild("array");
				arrayNode.AddChild("").SetUInt32(std::numeric_limits<uint32_t>::min());
				arrayNode.AddChild("").SetUInt32(std::numeric_limits<uint32_t>::max());
			}

			DocumentNode& uint64Node = intergersNode.AddChild("uint64");
			{
				uint64Node.AddChild("min").SetUInt64(std::numeric_limits<uint64_t>::min());
				uint64Node.AddChild("max").SetUInt64(std::numeric_limits<uint64_t>::max());
				DocumentNode& arrayNode = uint64Node.AddChild("array");
				arrayNode.AddChild("").SetUInt64(std::numeric_limits<uint64_t>::min());
				arrayNode.AddChild("").SetUInt64(std::numeric_limits<uint64_t>::max());
			}

			DocumentNode& int8Node = intergersNode.AddChild("int8");
			{
				int8Node.AddChild("min").SetInt8(std::numeric_limits<int8_t>::min());
				int8Node.AddChild("max").SetInt8(std::numeric_limits<int8_t>::max());
				DocumentNode& arrayNode = int8Node.AddChild("array");
				arrayNode.AddChild("").SetInt8(std::numeric_limits<int8_t>::min());
				arrayNode.AddChild("").SetInt8(std::numeric_limits<int8_t>::max());
			}

			DocumentNode& int16Node = intergersNode.AddChild("int16");
			{
				int16Node.AddChild("min").SetInt16(std::numeric_limits<int16_t>::min());
				int16Node.AddChild("max").SetInt16(std::numeric_limits<int16_t>::max());
				DocumentNode& arrayNode = int16Node.AddChild("array");
				arrayNode.AddChild("").SetInt16(std::numeric_limits<int16_t>::min());
				arrayNode.AddChild("").SetInt16(std::numeric_limits<int16_t>::max());
			}

			DocumentNode& int32Node = intergersNode.AddChild("int32");
			{
				int32Node.AddChild("min").SetInt32(std::numeric_limits<int32_t>::min());
				int32Node.AddChild("max").SetInt32(std::numeric_limits<int32_t>::max());
				DocumentNode& arrayNode = int32Node.AddChild("array");
				arrayNode.AddChild("").SetInt32(std::numeric_limits<int32_t>::min());
				arrayNode.AddChild("").SetInt32(std::numeric_limits<int32_t>::max());
			}

			DocumentNode& int64Node = intergersNode.AddChild("int64");
			{
				int64Node.AddChild("min").SetInt64(std::numeric_limits<int64_t>::min());
				int64Node.AddChild("max").SetInt64(std::numeric_limits<int64_t>::max());
				DocumentNode& arrayNode = int64Node.AddChild("array");
				arrayNode.AddChild("").SetInt64(std::numeric_limits<int64_t>::min());
				arrayNode.AddChild("").SetInt64(std::numeric_limits<int64_t>::max());
			}
		}

		DocumentNode& floatingsNode = document.GetRootNode().AddChild("floatings");
		{
			DocumentNode& float32Node = floatingsNode.AddChild("float32");
			{
				float32Node.AddChild("min").SetFloat32(std::numeric_limits<float>::min());
				float32Node.AddChild("max").SetFloat32(std::numeric_limits<float>::max());
				DocumentNode& arrayNode = float32Node.AddChild("array");
				arrayNode.AddChild("").SetFloat32(std::numeric_limits<float>::min());
				arrayNode.AddChild("").SetFloat32(std::numeric_limits<float>::max());
			}
			DocumentNode& float64Node = floatingsNode.AddChild("float64");
			{
				float64Node.AddChild("min").SetFloat64(std::numeric_limits<double>::min());
				float64Node.AddChild("max").SetFloat64(std::numeric_limits<double>::max());
				DocumentNode& arrayNode = float64Node.AddChild("array");
				arrayNode.AddChild("").SetFloat64(std::numeric_limits<double>::min());
				arrayNode.AddChild("").SetFloat64(std::numeric_limits<double>::max());
			}
		}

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

	/// @brief The type node is expected to have: the one it was set with. Read from JSON, which doesn't write the types: the widest of its kind,
	/// UInt64 for an integer not negative, Int64 for a negative one, Float64 for a floating point (DocumentReaderJson)
	void ExpectType(const DocumentNode* node, DocumentNode::Type type, bool fromJson, bool negative = false)
	{
		DocumentNode::Type expected = type;
		if (fromJson)
		{
			switch (type)
			{
				case DocumentNode::Type::Int8:
				case DocumentNode::Type::Int16:
				case DocumentNode::Type::Int32:
				case DocumentNode::Type::Int64:
				case DocumentNode::Type::UInt8:
				case DocumentNode::Type::UInt16:
				case DocumentNode::Type::UInt32:
				case DocumentNode::Type::UInt64: expected = negative ? DocumentNode::Type::Int64 : DocumentNode::Type::UInt64; break;
				case DocumentNode::Type::Float32:
				case DocumentNode::Type::Float64: expected = DocumentNode::Type::Float64; break;
				default: break;
			}
		}
		EXPECT_EQ(node->GetType(), expected);
	}

	/// @param fromJson Read from JSON: its numbers of the widest type of their kind (see ExpectType), their values the same
	void VerifyDocument(const Document& document, bool fromJson)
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
		EXPECT_TRUE(intergersNode);
		{
			const DocumentNode* uint8Node = intergersNode->GetChild("uint8");
			EXPECT_TRUE(uint8Node);
			{
				const DocumentNode* minNode = uint8Node->GetChild("min");
				EXPECT_TRUE(minNode);
				ExpectType(minNode, DocumentNode::Type::UInt8, fromJson);
				EXPECT_EQ(minNode->GetUInt8(), std::numeric_limits<uint8_t>::min());

				const DocumentNode* maxNode = uint8Node->GetChild("max");
				EXPECT_TRUE(maxNode);
				ExpectType(maxNode, DocumentNode::Type::UInt8, fromJson);
				EXPECT_EQ(maxNode->GetUInt8(), std::numeric_limits<uint8_t>::max());

				const DocumentNode* arrayNode = uint8Node->GetChild("array");
				EXPECT_TRUE(arrayNode);
				EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
				EXPECT_EQ(arrayNode->GetChildCount(), 2);
				const DocumentNode* child = arrayNode->GetFirstChild();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::UInt8, fromJson);
				EXPECT_EQ(child->GetUInt8(), std::numeric_limits<uint8_t>::min());
				child = child->GetNextSibling();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::UInt8, fromJson);
				EXPECT_EQ(child->GetUInt8(), std::numeric_limits<uint8_t>::max());
				child = child->GetNextSibling();
				EXPECT_FALSE(child);
			}

			const DocumentNode* uint16Node = intergersNode->GetChild("uint16");
			EXPECT_TRUE(uint16Node);
			{
				const DocumentNode* minNode = uint16Node->GetChild("min");
				EXPECT_TRUE(minNode);
				ExpectType(minNode, DocumentNode::Type::UInt16, fromJson);
				EXPECT_EQ(minNode->GetUInt16(), std::numeric_limits<uint16_t>::min());

				const DocumentNode* maxNode = uint16Node->GetChild("max");
				EXPECT_TRUE(maxNode);
				ExpectType(maxNode, DocumentNode::Type::UInt16, fromJson);
				EXPECT_EQ(maxNode->GetUInt16(), std::numeric_limits<uint16_t>::max());

				const DocumentNode* arrayNode = uint16Node->GetChild("array");
				EXPECT_TRUE(arrayNode);
				EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
				EXPECT_EQ(arrayNode->GetChildCount(), 2);
				const DocumentNode* child = arrayNode->GetFirstChild();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::UInt16, fromJson);
				EXPECT_EQ(child->GetUInt16(), std::numeric_limits<uint16_t>::min());
				child = child->GetNextSibling();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::UInt16, fromJson);
				EXPECT_EQ(child->GetUInt16(), std::numeric_limits<uint16_t>::max());
				child = child->GetNextSibling();
				EXPECT_FALSE(child);
			}

			const DocumentNode* uint32Node = intergersNode->GetChild("uint32");
			EXPECT_TRUE(uint32Node);
			{
				const DocumentNode* minNode = uint32Node->GetChild("min");
				EXPECT_TRUE(minNode);
				ExpectType(minNode, DocumentNode::Type::UInt32, fromJson);
				EXPECT_EQ(minNode->GetUInt32(), std::numeric_limits<uint32_t>::min());

				const DocumentNode* maxNode = uint32Node->GetChild("max");
				EXPECT_TRUE(maxNode);
				ExpectType(maxNode, DocumentNode::Type::UInt32, fromJson);
				EXPECT_EQ(maxNode->GetUInt32(), std::numeric_limits<uint32_t>::max());

				const DocumentNode* arrayNode = uint32Node->GetChild("array");
				EXPECT_TRUE(arrayNode);
				EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
				EXPECT_EQ(arrayNode->GetChildCount(), 2);
				const DocumentNode* child = arrayNode->GetFirstChild();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::UInt32, fromJson);
				EXPECT_EQ(child->GetUInt32(), std::numeric_limits<uint32_t>::min());
				child = child->GetNextSibling();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::UInt32, fromJson);
				EXPECT_EQ(child->GetUInt32(), std::numeric_limits<uint32_t>::max());
				child = child->GetNextSibling();
				EXPECT_FALSE(child);
			}

			const DocumentNode* uint64Node = intergersNode->GetChild("uint64");
			EXPECT_TRUE(uint64Node);
			{
				const DocumentNode* minNode = uint64Node->GetChild("min");
				EXPECT_TRUE(minNode);
				ExpectType(minNode, DocumentNode::Type::UInt64, fromJson);
				EXPECT_EQ(minNode->GetUInt64(), std::numeric_limits<uint64_t>::min());

				const DocumentNode* maxNode = uint64Node->GetChild("max");
				EXPECT_TRUE(maxNode);
				ExpectType(maxNode, DocumentNode::Type::UInt64, fromJson);
				EXPECT_EQ(maxNode->GetUInt64(), std::numeric_limits<uint64_t>::max());

				const DocumentNode* arrayNode = uint64Node->GetChild("array");
				EXPECT_TRUE(arrayNode);
				EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
				EXPECT_EQ(arrayNode->GetChildCount(), 2);
				const DocumentNode* child = arrayNode->GetFirstChild();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::UInt64, fromJson);
				EXPECT_EQ(child->GetUInt64(), std::numeric_limits<uint64_t>::min());
				child = child->GetNextSibling();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::UInt64, fromJson);
				EXPECT_EQ(child->GetUInt64(), std::numeric_limits<uint64_t>::max());
				child = child->GetNextSibling();
				EXPECT_FALSE(child);
			}

			const DocumentNode* int8Node = intergersNode->GetChild("int8");
			EXPECT_TRUE(int8Node);
			{
				const DocumentNode* minNode = int8Node->GetChild("min");
				EXPECT_TRUE(minNode);
				ExpectType(minNode, DocumentNode::Type::Int8, fromJson, true);
				EXPECT_EQ(minNode->GetInt8(), std::numeric_limits<int8_t>::min());

				const DocumentNode* maxNode = int8Node->GetChild("max");
				EXPECT_TRUE(maxNode);
				ExpectType(maxNode, DocumentNode::Type::Int8, fromJson);
				EXPECT_EQ(maxNode->GetInt8(), std::numeric_limits<int8_t>::max());

				const DocumentNode* arrayNode = int8Node->GetChild("array");
				EXPECT_TRUE(arrayNode);
				EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
				EXPECT_EQ(arrayNode->GetChildCount(), 2);
				const DocumentNode* child = arrayNode->GetFirstChild();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Int8, fromJson, true);
				EXPECT_EQ(child->GetInt8(), std::numeric_limits<int8_t>::min());
				child = child->GetNextSibling();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Int8, fromJson);
				EXPECT_EQ(child->GetInt8(), std::numeric_limits<int8_t>::max());
				child = child->GetNextSibling();
				EXPECT_FALSE(child);
			}

			const DocumentNode* int16Node = intergersNode->GetChild("int16");
			EXPECT_TRUE(int16Node);
			{
				const DocumentNode* minNode = int16Node->GetChild("min");
				EXPECT_TRUE(minNode);
				ExpectType(minNode, DocumentNode::Type::Int16, fromJson, true);
				EXPECT_EQ(minNode->GetInt16(), std::numeric_limits<int16_t>::min());

				const DocumentNode* maxNode = int16Node->GetChild("max");
				EXPECT_TRUE(maxNode);
				ExpectType(maxNode, DocumentNode::Type::Int16, fromJson);
				EXPECT_EQ(maxNode->GetInt16(), std::numeric_limits<int16_t>::max());

				const DocumentNode* arrayNode = int16Node->GetChild("array");
				EXPECT_TRUE(arrayNode);
				EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
				EXPECT_EQ(arrayNode->GetChildCount(), 2);
				const DocumentNode* child = arrayNode->GetFirstChild();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Int16, fromJson, true);
				EXPECT_EQ(child->GetInt16(), std::numeric_limits<int16_t>::min());
				child = child->GetNextSibling();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Int16, fromJson);
				EXPECT_EQ(child->GetInt16(), std::numeric_limits<int16_t>::max());
				child = child->GetNextSibling();
				EXPECT_FALSE(child);
			}

			const DocumentNode* int32Node = intergersNode->GetChild("int32");
			EXPECT_TRUE(int32Node);
			{
				const DocumentNode* minNode = int32Node->GetChild("min");
				EXPECT_TRUE(minNode);
				ExpectType(minNode, DocumentNode::Type::Int32, fromJson, true);
				EXPECT_EQ(minNode->GetInt32(), std::numeric_limits<int32_t>::min());

				const DocumentNode* maxNode = int32Node->GetChild("max");
				EXPECT_TRUE(maxNode);
				ExpectType(maxNode, DocumentNode::Type::Int32, fromJson);
				EXPECT_EQ(maxNode->GetInt32(), std::numeric_limits<int32_t>::max());

				const DocumentNode* arrayNode = int32Node->GetChild("array");
				EXPECT_TRUE(arrayNode);
				EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
				EXPECT_EQ(arrayNode->GetChildCount(), 2);
				const DocumentNode* child = arrayNode->GetFirstChild();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Int32, fromJson, true);
				EXPECT_EQ(child->GetInt32(), std::numeric_limits<int32_t>::min());
				child = child->GetNextSibling();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Int32, fromJson);
				EXPECT_EQ(child->GetInt32(), std::numeric_limits<int32_t>::max());
				child = child->GetNextSibling();
				EXPECT_FALSE(child);
			}

			const DocumentNode* int64Node = intergersNode->GetChild("int64");
			EXPECT_TRUE(int64Node);
			{
				const DocumentNode* minNode = int64Node->GetChild("min");
				EXPECT_TRUE(minNode);
				ExpectType(minNode, DocumentNode::Type::Int64, fromJson, true);
				EXPECT_EQ(minNode->GetInt64(), std::numeric_limits<int64_t>::min());

				const DocumentNode* maxNode = int64Node->GetChild("max");
				EXPECT_TRUE(maxNode);
				ExpectType(maxNode, DocumentNode::Type::Int64, fromJson);
				EXPECT_EQ(maxNode->GetInt64(), std::numeric_limits<int64_t>::max());

				const DocumentNode* arrayNode = int64Node->GetChild("array");
				EXPECT_TRUE(arrayNode);
				EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
				EXPECT_EQ(arrayNode->GetChildCount(), 2);
				const DocumentNode* child = arrayNode->GetFirstChild();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Int64, fromJson, true);
				EXPECT_EQ(child->GetInt64(), std::numeric_limits<int64_t>::min());
				child = child->GetNextSibling();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Int64, fromJson);
				EXPECT_EQ(child->GetInt64(), std::numeric_limits<int64_t>::max());
				child = child->GetNextSibling();
				EXPECT_FALSE(child);
			}
		}

		const DocumentNode* floatingsNode = document.GetRootNode().GetChild("floatings");
		EXPECT_TRUE(floatingsNode);
		{
			const DocumentNode* float32Node = floatingsNode->GetChild("float32");
			EXPECT_TRUE(float32Node);
			{
				const DocumentNode* minNode = float32Node->GetChild("min");
				EXPECT_TRUE(minNode);
				ExpectType(minNode, DocumentNode::Type::Float32, fromJson);
				EXPECT_EQ(minNode->GetFloat32(), std::numeric_limits<float>::min());

				const DocumentNode* maxNode = float32Node->GetChild("max");
				EXPECT_TRUE(maxNode);
				ExpectType(maxNode, DocumentNode::Type::Float32, fromJson);
				EXPECT_EQ(maxNode->GetFloat32(), std::numeric_limits<float>::max());

				const DocumentNode* arrayNode = float32Node->GetChild("array");
				EXPECT_TRUE(arrayNode);
				EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
				EXPECT_EQ(arrayNode->GetChildCount(), 2);
				const DocumentNode* child = arrayNode->GetFirstChild();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Float32, fromJson);
				EXPECT_EQ(child->GetFloat32(), std::numeric_limits<float>::min());
				child = child->GetNextSibling();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Float32, fromJson);
				EXPECT_EQ(child->GetFloat32(), std::numeric_limits<float>::max());
				child = child->GetNextSibling();
				EXPECT_FALSE(child);
			}

			const DocumentNode* float64Node = floatingsNode->GetChild("float64");
			EXPECT_TRUE(float64Node);
			{
				const DocumentNode* minNode = float64Node->GetChild("min");
				EXPECT_TRUE(minNode);
				ExpectType(minNode, DocumentNode::Type::Float64, fromJson);
				EXPECT_EQ(minNode->GetFloat64(), std::numeric_limits<double>::min());

				const DocumentNode* maxNode = float64Node->GetChild("max");
				EXPECT_TRUE(maxNode);
				ExpectType(maxNode, DocumentNode::Type::Float64, fromJson);
				EXPECT_EQ(maxNode->GetFloat64(), std::numeric_limits<double>::max());

				const DocumentNode* arrayNode = float64Node->GetChild("array");
				EXPECT_TRUE(arrayNode);
				EXPECT_EQ(arrayNode->GetType(), DocumentNode::Type::Array);
				EXPECT_EQ(arrayNode->GetChildCount(), 2);
				const DocumentNode* child = arrayNode->GetFirstChild();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Float64, fromJson);
				EXPECT_EQ(child->GetFloat64(), std::numeric_limits<double>::min());
				child = child->GetNextSibling();
				EXPECT_TRUE(child);
				ExpectType(child, DocumentNode::Type::Float64, fromJson);
				EXPECT_EQ(child->GetFloat64(), std::numeric_limits<double>::max());
				child = child->GetNextSibling();
				EXPECT_FALSE(child);
			}
		}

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

		VerifyDocument(document, false);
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
		arrayNode.AddChild("").SetUInt32(1);
		arrayNode.AddChild("").AddChild("flag").SetBool(true);
		root.AddChild("object").AddChild("value").SetInt32(-2);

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

	// JSON has no infinity: written as 1e999, read back as one. The largest finite values stay finite.
	TEST(Document, JsonFloatingPointLimits)
	{
		Document document;
		document.GetRootNode().AddChild("float32Inf").SetFloat32(std::numeric_limits<float>::infinity());
		document.GetRootNode().AddChild("float32NegInf").SetFloat32(-std::numeric_limits<float>::infinity());
		document.GetRootNode().AddChild("float32Max").SetFloat32(std::numeric_limits<float>::max());
		document.GetRootNode().AddChild("float32Lowest").SetFloat32(std::numeric_limits<float>::lowest());
		document.GetRootNode().AddChild("float64Inf").SetFloat64(std::numeric_limits<double>::infinity());
		document.GetRootNode().AddChild("float64Max").SetFloat64(std::numeric_limits<double>::max());

		MemoryStream       output;
		DocumentWriterJson writer;
		EXPECT_TRUE(writer.Write(document, output));

		Document           readDocument;
		DocumentReaderJson reader;
		ASSERT_TRUE(reader.Read(readDocument, output.GetBuffer(), output.GetSize()));

		DocumentNode& root = readDocument.GetRootNode();
		EXPECT_EQ(root["float32Inf"].GetFloat32(), std::numeric_limits<float>::infinity());
		EXPECT_EQ(root["float32NegInf"].GetFloat32(), -std::numeric_limits<float>::infinity());
		EXPECT_EQ(root["float32Max"].GetFloat32(), std::numeric_limits<float>::max());
		EXPECT_EQ(root["float32Lowest"].GetFloat32(), std::numeric_limits<float>::lowest());
		EXPECT_EQ(root["float64Inf"].GetFloat64(), std::numeric_limits<double>::infinity());
		EXPECT_EQ(root["float64Max"].GetFloat64(), std::numeric_limits<double>::max());
	}

	TEST(Document, JsonReader)
	{
		Document document;
		DocumentReaderJson reader;
		EXPECT_TRUE(reader.Read(document, compactJson, static_cast<uint32_t>(strlen(compactJson))));

		VerifyDocument(document, true);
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
		EXPECT_EQ(root["zero"].GetType(), DocumentNode::Type::UInt64);
		EXPECT_EQ(root["zero"].GetUInt64(), 0u);
		EXPECT_EQ(root["negativeZero"].GetType(), DocumentNode::Type::Int64);
		EXPECT_EQ(root["negativeZero"].GetInt64(), 0);
		EXPECT_EQ(root["exponent"].GetType(), DocumentNode::Type::Float64);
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
			"{\"a\":18446744073709551616}", // Too large for a UInt64
			"{\"a\":-9223372036854775809}", // Too small for an Int64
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
