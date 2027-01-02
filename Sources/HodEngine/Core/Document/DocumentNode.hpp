#pragma once
#include "HodEngine/Core/Export.hpp"

#include "HodEngine/Core/ArrayView.hpp"
#include "HodEngine/Core/String.hpp"
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>

namespace hod::inline core
{
	class Document;
	template<typename T>
	class ObjectPool;

	/// @brief A node of its Document, made in its pool (AddChild), destroyed with its parent or by its Clear
	class HOD_CORE_API DocumentNode
	{
		friend class Document;
		friend class ObjectPool<DocumentNode>;

	public:
		/// @brief What a node holds, as JSON keeps it: the kind it is read back as. JSON doesn't write the size of a number: whoever reads
		/// one says the type it wants (GetUInt8, TryGet), converted
		enum class Type : uint8_t
		{
			Object,
			Array,
			Bool,
			Integer, ///< Of [-2^63, 2^64[, whatever it was set from (SetInteger)
			Float,   ///< A floating point (SetFloat32, SetFloat64)
			String,
		};

	public:
		DocumentNode&       AddChild(const std::string_view& name);
		const DocumentNode* GetChild(const std::string_view& name) const;
		/// @brief GetChild searched from the child after previous, a child found before (what reads the children in the order they were written
		/// finds each one at once: the Serializer), then from the first up to previous; from the first without one. Of several of this name, the
		/// first after previous
		const DocumentNode* GetChild(const std::string_view& name, const DocumentNode* previous) const;
		DocumentNode&       GetOrAddChild(const std::string_view& name);

		DocumentNode* GetFirstChild() const;
		DocumentNode* GetLastChild() const;
		DocumentNode* GetNextSibling() const;
		DocumentNode* GetParent() const;

		uint32_t GetChildCount() const;

		void          SetName(const std::string_view& name);
		const String& GetName() const;

		Type GetType() const;
		void SetType(Type type);

		bool IsValid() const;
		bool IsObject() const;
		bool IsArray() const;

		template<typename T>
		void SetValues(ArrayView<T> values);

		/// @brief Of any type a Get gives: an integer of any size by SetInteger, a float by SetFloat32
		template<typename T>
		void SetValue(const T& value);
		void SetBool(bool value);
		/// @brief An Integer, whatever its type. A type of none of these (char, bool, an enum, a long that isn't int64_t) refused at compile time:
		/// cast to one of them
		void SetInteger(int8_t value);
		void SetInteger(int16_t value);
		void SetInteger(int32_t value);
		void SetInteger(int64_t value);
		void SetInteger(uint8_t value);
		void SetInteger(uint16_t value);
		void SetInteger(uint32_t value);
		void SetInteger(uint64_t value);
		template<typename T>
		void SetInteger(T value) = delete; // What the others take converted: a char or a bool promoted to an int
		/// @brief Written with a float's precision: a float's 0.1 is written 0.1, not the double it is (0.10000000149011612)
		void SetFloat32(float value);
		/// @brief Written with a double's precision, as a Float read from a text is (JSON doesn't say its precision): that text written again
		void SetFloat64(double value);
		void SetString(const std::string_view& value);

		/// @brief A Float set by SetFloat32, written with a float's precision. For the writers: a reader asks for its type (TryGet)
		bool IsSinglePrecision() const;

		/// @brief The value as the type asked for, converted from what the node holds: an integer to any integer type whose range has it,
		/// and to a floating point (the nearest); a floating point to a floating point (too large for a float, an infinity), and to an
		/// integer type if it is exactly an integer of its range (1.0, not 1.5); a String to a floating point if it is "Infinity", "-Infinity"
		/// or "NaN", exactly (how DocumentWriterJson writes what JSON has no number for; no other text, a number between quotes neither); a
		/// Bool to a bool, a String to a String. An integer type of no overload (char, long) refused at compile time
		/// @return false when it can't be one (another kind, out of its range), out left as it was
		[[nodiscard]] bool TryGet(bool& out) const;
		[[nodiscard]] bool TryGet(int8_t& out) const;
		[[nodiscard]] bool TryGet(int16_t& out) const;
		[[nodiscard]] bool TryGet(int32_t& out) const;
		[[nodiscard]] bool TryGet(int64_t& out) const;
		[[nodiscard]] bool TryGet(uint8_t& out) const;
		[[nodiscard]] bool TryGet(uint16_t& out) const;
		[[nodiscard]] bool TryGet(uint32_t& out) const;
		[[nodiscard]] bool TryGet(uint64_t& out) const;
		[[nodiscard]] bool TryGet(float& out) const;
		[[nodiscard]] bool TryGet(double& out) const;
		[[nodiscard]] bool TryGet(String& out) const;

		/// @brief TryGet's value, or 0 (false, an empty String) with an error when it can't be one
		bool          GetBool() const;
		int8_t        GetInt8() const;
		int16_t       GetInt16() const;
		int32_t       GetInt32() const;
		int64_t       GetInt64() const;
		uint8_t       GetUInt8() const;
		uint16_t      GetUInt16() const;
		uint32_t      GetUInt32() const;
		uint64_t      GetUInt64() const;
		float         GetFloat32() const;
		double        GetFloat64() const;
		const String& GetString() const;

		/// @brief What it holds, for a message: its value (a String between quotes), "an object" or "an array"
		String DescribeValue() const;

		DocumentNode& operator[](const std::string_view& name);

		void Copy(const DocumentNode& source);
		void Clear();

	private:
		/// @brief The member of its type only is read
		union Value
		{
			bool     _bool;
			int64_t  _sint64; // Not _int64: a keyword of MSVC's
			uint64_t _uint64;
			double   _float; // SetFloat32's too, its precision _singlePrecision: a float is exactly a double
			uint64_t _stringHash;
		};

	private:
		DocumentNode(Document& document, const std::string_view& name);
		DocumentNode(const DocumentNode&) = delete;
		DocumentNode(DocumentNode&&) = delete;
		~DocumentNode();

		DocumentNode& operator=(const DocumentNode&) = delete;
		DocumentNode& operator=(DocumentNode&&) = delete;

	private:
		void          Detach();
		void          Detach(DocumentNode& node);
		void          Attach(DocumentNode& node);
		DocumentNode* FindChild(const std::string_view& name) const;

		/// @brief A TryGet's usual case, inline: an Integer not negative of T's range; what isn't converted out of line
		template<typename T>
		bool TryGetUsualInteger(T& out) const;
		/// @brief What a TryGet's usual case isn't: converted, or refused
		bool TryConvert(int8_t& out) const;
		bool TryConvert(int16_t& out) const;
		bool TryConvert(int32_t& out) const;
		bool TryConvert(int64_t& out) const;
		bool TryConvert(uint8_t& out) const;
		bool TryConvert(uint16_t& out) const;
		bool TryConvert(uint32_t& out) const;
		bool TryConvert(uint64_t& out) const;
		bool TryConvert(float& out) const;
		bool TryConvert(double& out) const;
		template<typename T>
		bool TryGetInteger(T& out) const;
		template<typename T>
		bool TryGetFloatingPoint(T& out) const;

		/// @brief A Get's value, its type's default with an error when it can't be one
		template<typename T>
		T    GetOrReport(const char* typeName) const;
		void ReportRefused(const char* typeName, const char* given) const;

	private:
		DocumentNode* _firstChild  = nullptr;
		DocumentNode* _lastChild   = nullptr;
		DocumentNode* _nextSibling = nullptr;
		DocumentNode* _parent      = nullptr;
		Document&     _document;

		Type   _type;
		bool   _negative = false;        // An Integer: its value is _sint64, otherwise _uint64
		bool   _singlePrecision = false; // A Float: written with a float's precision
		String _name;
		Value  _value;
	};

	// What a read does most, inline (a node of the kind asked for, an integer in its range); the rest out of line

	inline bool DocumentNode::IsSinglePrecision() const
	{
		return _type == Type::Float && _singlePrecision;
	}

	template<typename T>
	inline bool DocumentNode::TryGetUsualInteger(T& out) const
	{
		if (_type == Type::Integer && _negative == false && _value._uint64 <= static_cast<uint64_t>(std::numeric_limits<T>::max()))
		{
			out = static_cast<T>(_value._uint64);
			return true;
		}
		return TryConvert(out);
	}

	inline bool DocumentNode::TryGet(bool& out) const
	{
		if (_type != Type::Bool)
		{
			return false;
		}
		out = _value._bool;
		return true;
	}

	inline bool DocumentNode::TryGet(int8_t& out) const
	{
		return TryGetUsualInteger(out);
	}

	inline bool DocumentNode::TryGet(int16_t& out) const
	{
		return TryGetUsualInteger(out);
	}

	inline bool DocumentNode::TryGet(int32_t& out) const
	{
		return TryGetUsualInteger(out);
	}

	inline bool DocumentNode::TryGet(int64_t& out) const
	{
		return TryGetUsualInteger(out);
	}

	inline bool DocumentNode::TryGet(uint8_t& out) const
	{
		return TryGetUsualInteger(out);
	}

	inline bool DocumentNode::TryGet(uint16_t& out) const
	{
		return TryGetUsualInteger(out);
	}

	inline bool DocumentNode::TryGet(uint32_t& out) const
	{
		return TryGetUsualInteger(out);
	}

	inline bool DocumentNode::TryGet(uint64_t& out) const
	{
		return TryGetUsualInteger(out);
	}

	inline bool DocumentNode::TryGet(float& out) const
	{
		if (_type == Type::Float)
		{
			out = static_cast<float>(_value._float);
			return true;
		}
		return TryConvert(out);
	}

	inline bool DocumentNode::TryGet(double& out) const
	{
		if (_type == Type::Float)
		{
			out = static_cast<double>(_value._float);
			return true;
		}
		return TryConvert(out);
	}

	template<typename T>
	inline T DocumentNode::GetOrReport(const char* typeName) const
	{
		T value {};
		if (TryGet(value) == false)
		{
			ReportRefused(typeName, std::is_same_v<T, bool> ? "false" : "0");
		}
		return value;
	}

	inline bool DocumentNode::GetBool() const
	{
		return GetOrReport<bool>("Bool");
	}

	inline int8_t DocumentNode::GetInt8() const
	{
		return GetOrReport<int8_t>("Int8");
	}

	inline int16_t DocumentNode::GetInt16() const
	{
		return GetOrReport<int16_t>("Int16");
	}

	inline int32_t DocumentNode::GetInt32() const
	{
		return GetOrReport<int32_t>("Int32");
	}

	inline int64_t DocumentNode::GetInt64() const
	{
		return GetOrReport<int64_t>("Int64");
	}

	inline uint8_t DocumentNode::GetUInt8() const
	{
		return GetOrReport<uint8_t>("UInt8");
	}

	inline uint16_t DocumentNode::GetUInt16() const
	{
		return GetOrReport<uint16_t>("UInt16");
	}

	inline uint32_t DocumentNode::GetUInt32() const
	{
		return GetOrReport<uint32_t>("UInt32");
	}

	inline uint64_t DocumentNode::GetUInt64() const
	{
		return GetOrReport<uint64_t>("UInt64");
	}

	inline float DocumentNode::GetFloat32() const
	{
		return GetOrReport<float>("Float32");
	}

	inline double DocumentNode::GetFloat64() const
	{
		return GetOrReport<double>("Float64");
	}

	template<typename T>
	void DocumentNode::SetValues(ArrayView<T> values)
	{
		// TODO ensure no child
		_type = Type::Array;

		for (const T& value : values)
		{
			DocumentNode& child = AddChild("");
			child.SetValue(value);
		}
	}

	template<>
	inline void DocumentNode::SetValue(const bool& value)
	{
		SetBool(value);
	}

	template<>
	inline void DocumentNode::SetValue(const int8_t& value)
	{
		SetInteger(value);
	}

	template<>
	inline void DocumentNode::SetValue(const int16_t& value)
	{
		SetInteger(value);
	}

	template<>
	inline void DocumentNode::SetValue(const int32_t& value)
	{
		SetInteger(value);
	}

	template<>
	inline void DocumentNode::SetValue(const int64_t& value)
	{
		SetInteger(value);
	}

	template<>
	inline void DocumentNode::SetValue(const uint8_t& value)
	{
		SetInteger(value);
	}

	template<>
	inline void DocumentNode::SetValue(const uint16_t& value)
	{
		SetInteger(value);
	}

	template<>
	inline void DocumentNode::SetValue(const uint32_t& value)
	{
		SetInteger(value);
	}

	template<>
	inline void DocumentNode::SetValue(const uint64_t& value)
	{
		SetInteger(value);
	}

	template<>
	inline void DocumentNode::SetValue(const float& value)
	{
		SetFloat32(value);
	}

	template<>
	inline void DocumentNode::SetValue(const double& value)
	{
		SetFloat64(value);
	}

	template<>
	inline void DocumentNode::SetValue(const String& value)
	{
		SetString(value);
	}

	template<>
	inline void DocumentNode::SetValue(const std::string_view& value)
	{
		SetString(value);
	}
}
