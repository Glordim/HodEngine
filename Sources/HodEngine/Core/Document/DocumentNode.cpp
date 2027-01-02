#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Document/DocumentNode.hpp"
#include "HodEngine/Core/Assert.hpp"
#include "HodEngine/Core/Document/Document.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include <cmath>
#include <limits>
#include <string_view>
#include <type_traits>
#include <utility>

namespace hod::inline core
{
	/// @brief
	/// @param name
	DocumentNode::DocumentNode(Document& document, const std::string_view& name)
	: _document(document)
	, _type(Type::Object)
	, _name(name)
	{
	}

	/// @brief
	DocumentNode::~DocumentNode()
	{
		DocumentNode* child = _firstChild;
		while (child != nullptr)
		{
			DocumentNode* nextChild = child->_nextSibling;
			_document._nodes.Destroy(child);
			child = nextChild;
		}
	}

	/// @brief
	void DocumentNode::Detach()
	{
		if (_parent != nullptr)
		{
			_parent->Detach(*this);
		}
	}

	/// @brief
	/// @param node
	void DocumentNode::Detach(DocumentNode& node)
	{
		DocumentNode* prev = nullptr;
		DocumentNode* child = _firstChild;
		while (child != nullptr)
		{
			if (child == &node)
			{
				if (prev == nullptr)
					_firstChild = node._nextSibling;
				else
					prev->_nextSibling = node._nextSibling;
				if (_lastChild == &node)
					_lastChild = prev;
				node._parent = nullptr;
				node._nextSibling = nullptr;
				return;
			}
			prev = child;
			child = child->_nextSibling;
		}
	}

	/// @brief
	/// @param node
	void DocumentNode::Attach(DocumentNode& node)
	{
		node.Detach();
		node._parent = this;

		if (_firstChild == nullptr)
		{
			_firstChild = &node;
			_lastChild = &node;
		}
		else
		{
			_lastChild->_nextSibling = &node;
			_lastChild = &node;
		}
	}

	/// @brief
	/// @param name
	/// @return
	DocumentNode& DocumentNode::AddChild(const std::string_view& name)
	{
		// TODO check if an other child if same name exist

		DocumentNode* node = _document._nodes.Create(_document, name);
		if (node->GetName().Empty() == true)
		{
			_type = Type::Array;
		}
		Attach(*node);
		return *node;
	}

	/// @brief
	/// @param name
	/// @return
	const DocumentNode* DocumentNode::GetChild(const std::string_view& name) const
	{
		return FindChild(name);
	}

	/// @brief
	/// @param name
	/// @param previous
	/// @return
	const DocumentNode* DocumentNode::GetChild(const std::string_view& name, const DocumentNode* previous) const
	{
		if (previous == nullptr)
		{
			return FindChild(name);
		}
		Assert(previous->_parent == this);

		for (const DocumentNode* child = previous->_nextSibling; child != nullptr; child = child->_nextSibling)
		{
			if (child->_name == name)
			{
				return child;
			}
		}
		for (const DocumentNode* child = _firstChild; child != previous->_nextSibling; child = child->_nextSibling)
		{
			if (child->_name == name)
			{
				return child;
			}
		}
		return nullptr;
	}

	/// @brief
	/// @param name
	/// @return
	DocumentNode& DocumentNode::GetOrAddChild(const std::string_view& name)
	{
		DocumentNode* existing = FindChild(name);
		if (existing != nullptr)
		{
			return *existing;
		}

		DocumentNode* node = _document._nodes.Create(_document, name);
		Attach(*node);
		return *node;
	}

	/// @brief
	/// @param name
	/// @return
	DocumentNode& DocumentNode::operator[](const std::string_view& name)
	{
		return GetOrAddChild(name);
	}

	/// @brief
	/// @return
	DocumentNode::Type DocumentNode::GetType() const
	{
		return _type;
	}

	/// @brief
	/// @param type
	void DocumentNode::SetType(Type type)
	{
		// TODO verify if _type is unset otherwise the value will be corrupted
		_type = type;
	}

	/// @brief
	/// @param name
	void DocumentNode::SetName(const std::string_view& name)
	{
		_name = name;
	}

	/// @brief
	/// @return
	const String& DocumentNode::GetName() const
	{
		return _name;
	}

	/// @brief
	/// @return
	DocumentNode* DocumentNode::GetFirstChild() const
	{
		return _firstChild;
	}

	/// @brief
	/// @return
	DocumentNode* DocumentNode::GetLastChild() const
	{
		return _lastChild;
	}

	/// @brief
	/// @return
	DocumentNode* DocumentNode::GetNextSibling() const
	{
		return _nextSibling;
	}

	/// @brief
	/// @return
	DocumentNode* DocumentNode::GetParent() const
	{
		return _parent;
	}

	/// @brief
	/// @return
	uint32_t DocumentNode::GetChildCount() const
	{
		uint32_t count = 0;

		DocumentNode* child = _firstChild;
		while (child != nullptr)
		{
			++count;
			child = child->_nextSibling;
		}
		return count;
	}

	/// @brief
	/// @param name
	/// @return
	DocumentNode* DocumentNode::FindChild(const std::string_view& name) const
	{
		DocumentNode* child = _firstChild;
		while (child != nullptr)
		{
			if (child->_name == name)
			{
				return child;
			}
			child = child->_nextSibling;
		}

		return nullptr;
	}

	void DocumentNode::SetBool(bool value)
	{
		_type = Type::Bool;
		_value._bool = value;
	}

	void DocumentNode::SetInteger(int8_t value)
	{
		SetInteger(static_cast<int64_t>(value));
	}

	void DocumentNode::SetInteger(int16_t value)
	{
		SetInteger(static_cast<int64_t>(value));
	}

	void DocumentNode::SetInteger(int32_t value)
	{
		SetInteger(static_cast<int64_t>(value));
	}

	void DocumentNode::SetInteger(int64_t value)
	{
		if (value < 0)
		{
			_type = Type::Integer;
			_negative = true;
			_value._sint64 = value;
		}
		else
		{
			SetInteger(static_cast<uint64_t>(value));
		}
	}

	void DocumentNode::SetInteger(uint8_t value)
	{
		SetInteger(static_cast<uint64_t>(value));
	}

	void DocumentNode::SetInteger(uint16_t value)
	{
		SetInteger(static_cast<uint64_t>(value));
	}

	void DocumentNode::SetInteger(uint32_t value)
	{
		SetInteger(static_cast<uint64_t>(value));
	}

	void DocumentNode::SetInteger(uint64_t value)
	{
		_type = Type::Integer;
		_negative = false;
		_value._uint64 = value;
	}

	void DocumentNode::SetFloat32(float value)
	{
		_type = Type::Float;
		_singlePrecision = true;
		_value._float = value;
	}

	void DocumentNode::SetFloat64(double value)
	{
		_type = Type::Float;
		_singlePrecision = false;
		_value._float = value;
	}

	void DocumentNode::SetString(const std::string_view& value)
	{
		_type = Type::String;
		_value._stringHash = _document.AddString(value);
	}

	static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559, "A double too large for a float converted to an infinity");

	/// @brief An integer in T's range, or a floating point exactly an integer of it
	template<typename T>
	bool DocumentNode::TryGetInteger(T& out) const
	{
		switch (_type)
		{
			case Type::Integer:
			{
				if (_negative)
				{
					if (std::in_range<T>(_value._sint64) == false)
					{
						return false;
					}
					out = static_cast<T>(_value._sint64);
					return true;
				}
				if (std::in_range<T>(_value._uint64) == false)
				{
					return false;
				}
				out = static_cast<T>(_value._uint64);
				return true;
			}

			case Type::Float:
			{
				// T's range is [-2^digits, 2^digits[ (unsigned: from 0), its bounds exact in a double: an infinity and NaN out of it
				const double end = std::ldexp(1.0, std::numeric_limits<T>::digits);
				const double begin = std::is_signed_v<T> ? -end : 0.0;
				const double value = _value._float;
				if (value >= begin && value < end && std::trunc(value) == value)
				{
					out = static_cast<T>(value);
					return true;
				}
				return false;
			}

			default: return false;
		}
	}

	namespace
	{
		/// @brief "Infinity", "-Infinity" or "NaN", exactly (to its size: a null in the text isn't its end): how DocumentWriterJson writes what
		/// JSON has no number for, no other text
		template<typename T>
		bool ReadNonFinite(const String& text, T& out)
		{
			const std::string_view view(text.CStr(), text.Size());
			if (view == "Infinity")
			{
				out = std::numeric_limits<T>::infinity();
				return true;
			}
			if (view == "-Infinity")
			{
				out = -std::numeric_limits<T>::infinity();
				return true;
			}
			if (view == "NaN")
			{
				out = std::numeric_limits<T>::quiet_NaN();
				return true;
			}
			return false;
		}
	}

	/// @brief Any number, the nearest of T; an infinity or NaN as DocumentWriterJson writes them
	template<typename T>
	bool DocumentNode::TryGetFloatingPoint(T& out) const
	{
		switch (_type)
		{
			case Type::Integer: out = _negative ? static_cast<T>(_value._sint64) : static_cast<T>(_value._uint64); return true;
			case Type::Float: out = static_cast<T>(_value._float); return true;
			case Type::String: return ReadNonFinite(_document.GetString(_value._stringHash), out);
			default: return false;
		}
	}

	bool DocumentNode::TryConvert(int8_t& out) const
	{
		return TryGetInteger(out);
	}

	bool DocumentNode::TryConvert(int16_t& out) const
	{
		return TryGetInteger(out);
	}

	bool DocumentNode::TryConvert(int32_t& out) const
	{
		return TryGetInteger(out);
	}

	bool DocumentNode::TryConvert(int64_t& out) const
	{
		return TryGetInteger(out);
	}

	bool DocumentNode::TryConvert(uint8_t& out) const
	{
		return TryGetInteger(out);
	}

	bool DocumentNode::TryConvert(uint16_t& out) const
	{
		return TryGetInteger(out);
	}

	bool DocumentNode::TryConvert(uint32_t& out) const
	{
		return TryGetInteger(out);
	}

	bool DocumentNode::TryConvert(uint64_t& out) const
	{
		return TryGetInteger(out);
	}

	bool DocumentNode::TryConvert(float& out) const
	{
		return TryGetFloatingPoint(out);
	}

	bool DocumentNode::TryConvert(double& out) const
	{
		return TryGetFloatingPoint(out);
	}

	bool DocumentNode::TryGet(String& out) const
	{
		if (_type != Type::String)
		{
			return false;
		}
		out = _document.GetString(_value._stringHash);
		return true;
	}

	namespace
	{
		/// @brief Who a message is about
		const char* NameForMessage(const String& name)
		{
			return name.Empty() ? "an array's element" : name.CStr();
		}
	}

	void DocumentNode::ReportRefused(const char* typeName, const char* given) const
	{
		OUTPUT_ERROR("DocumentNode::Get{}: {} isn't one ({}), {} given", typeName, DescribeValue(), NameForMessage(_name), given);
	}

	const String& DocumentNode::GetString() const
	{
		if (_type != Type::String)
		{
			OUTPUT_ERROR("DocumentNode::GetString: {} isn't one ({}), \"\" given", DescribeValue(), NameForMessage(_name));
			static const String empty;
			return empty;
		}
		return _document.GetString(_value._stringHash);
	}

	/// @brief
	/// @return
	String DocumentNode::DescribeValue() const
	{
		switch (_type)
		{
			case Type::Object: return "an object";
			case Type::Array: return "an array";
			case Type::Bool: return _value._bool ? "true" : "false";
			case Type::Integer: return _negative ? fmt::format("{}", _value._sint64).c_str() : fmt::format("{}", _value._uint64).c_str();
			case Type::Float: return _singlePrecision ? fmt::format("{}", static_cast<float>(_value._float)).c_str() : fmt::format("{}", _value._float).c_str();
			case Type::String: return fmt::format("\"{}\"", _document.GetString(_value._stringHash)).c_str();
		}
		return String();
	}

	/// @brief
	/// @param source
	void DocumentNode::Copy(const DocumentNode& source)
	{
		Clear();

		DocumentNode* sourceChild = source._firstChild;
		while (sourceChild != nullptr)
		{
			DocumentNode& child = AddChild("");
			child.Copy(*sourceChild);

			sourceChild = sourceChild->_nextSibling;
		}

		_name = source._name;
		_type = source._type;
		_negative = source._negative;
		_singlePrecision = source._singlePrecision;

		if (_type == Type::String)
		{
			SetString(source.GetString());
		}
		else
		{
			_value = source._value;
		}
	}

	/// @brief
	void DocumentNode::Clear()
	{
		DocumentNode* child = _firstChild;
		_firstChild = nullptr;
		_lastChild = nullptr;

		while (child != nullptr)
		{
			DocumentNode* nextChild = child->_nextSibling;
			_document._nodes.Destroy(child);
			child = nextChild;
		}
	}
}
