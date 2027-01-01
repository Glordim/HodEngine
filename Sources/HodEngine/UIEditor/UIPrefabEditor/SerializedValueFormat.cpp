#include "HodEngine/UIEditor/Pch.hpp"
#include "HodEngine/UIEditor/UIPrefabEditor/SerializedValueFormat.hpp"

#include <HodEngine/Core/Document/Document.hpp>

#include <cstdio>

namespace hod::inline editor
{
	/// @brief
	/// @param node
	/// @return
	String FormatSerializedValue(const DocumentNode& node)
	{
		char buffer[64] = {};
		switch (node.GetType())
		{
			case DocumentNode::Type::Object:
			case DocumentNode::Type::Array:
			{
				String text = "(";
				for (const DocumentNode* child = node.GetFirstChild(); child != nullptr; child = child->GetNextSibling())
				{
					if (child != node.GetFirstChild())
					{
						text += ", ";
					}
					text += FormatSerializedValue(*child);
				}
				return text + ")";
			}
			case DocumentNode::Type::Bool: return node.GetBool() ? "true" : "false";
			case DocumentNode::Type::Integer:
			{
				int64_t signedValue = 0; // A negative one is an int64_t; one above its range a uint64_t only
				if (node.TryGet(signedValue))
				{
					std::snprintf(buffer, sizeof(buffer), "%lld", (long long)signedValue);
				}
				else
				{
					std::snprintf(buffer, sizeof(buffer), "%llu", (unsigned long long)node.GetUInt64());
				}
				break;
			}
			case DocumentNode::Type::Float: std::snprintf(buffer, sizeof(buffer), "%.3g", node.GetFloat64()); break;
			case DocumentNode::Type::String: return String("\"") + node.GetString() + "\"";
		}
		return buffer;
	}
}
