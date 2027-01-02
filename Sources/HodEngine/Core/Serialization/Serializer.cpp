#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"
#include "HodEngine/Core/Reflection/Rtti.hpp"
#include "HodEngine/Core/Serialization/Serializer.hpp"

#include "HodEngine/Core/Reflection/Properties/ReflectionPropertyArray.hpp"
#include "HodEngine/Core/Reflection/Properties/ReflectionPropertyObject.hpp"
#include "HodEngine/Core/Reflection/Properties/ReflectionPropertyVariable.hpp"
#include "HodEngine/Core/Reflection/ReflectionDescriptor.hpp"

#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCustomSerialization.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitNoSerialization.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitSerializedByCallback.hpp"

#include <cstring>

namespace hod::inline core
{
	namespace
	{
		/// @brief An element of an array of values; refused (another kind, out of its range), an error and its type's default, so the others keep their index
		template<typename T>
		T ReadElement(const DocumentNode& node, const ReflectionPropertyArray& property)
		{
			T value {};
			if (node.TryGet(value) == false)
			{
				OUTPUT_ERROR("Serializer: an element of {} ({}) can't be {}: its type's default instead", property.GetName(),
				             ReflectionPropertyVariable::_typeLabels[static_cast<uint8_t>(property.GetType())], node.DescribeValue());
			}
			return value;
		}

		/// @brief A variable read from its node; refused (another kind, out of its range), an error and left as it was
		void ReadVariable(const ReflectionPropertyVariable& property, void* instance, const DocumentNode& varNode)
		{
			uint8_t* instanceAddress = reinterpret_cast<uint8_t*>(instance);
			uint8_t* variableAddress = instanceAddress + property.GetOffset();

			bool read = true;
			switch (property.GetType())
			{
				case ReflectionPropertyVariable::Type::Bool: read = varNode.TryGet(*reinterpret_cast<bool*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Int8: read = varNode.TryGet(*reinterpret_cast<int8_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Int16: read = varNode.TryGet(*reinterpret_cast<int16_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Int32: read = varNode.TryGet(*reinterpret_cast<int32_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Int64: read = varNode.TryGet(*reinterpret_cast<int64_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::UInt8: read = varNode.TryGet(*reinterpret_cast<uint8_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::UInt16: read = varNode.TryGet(*reinterpret_cast<uint16_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::UInt32: read = varNode.TryGet(*reinterpret_cast<uint32_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::UInt64: read = varNode.TryGet(*reinterpret_cast<uint64_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Float32: read = varNode.TryGet(*reinterpret_cast<float*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Float64: read = varNode.TryGet(*reinterpret_cast<double*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::String: read = varNode.TryGet(*reinterpret_cast<String*>(variableAddress)); break;

				default: assert(false); break;
			}
			if (read == false)
			{
				OUTPUT_ERROR("Serializer: {} ({}) can't be {}: left as it was", property.GetName(),
				             ReflectionPropertyVariable::_typeLabels[static_cast<uint8_t>(property.GetType())], varNode.DescribeValue());
			}
		}

		/// @brief An array read from its node: emptied, then its elements in their order
		bool ReadArray(const ReflectionPropertyArray& property, void* instance, const DocumentNode& arrayNode)
		{
			uint8_t* instanceAddress = reinterpret_cast<uint8_t*>(instance);
			uint8_t* arrayAddress = instanceAddress + property.GetOffset();

			// TODO reserve
			property.Clear(instance);

			const DocumentNode* varNode = arrayNode.GetFirstChild();
			while (varNode != nullptr)
			{
				switch (property.GetType())
				{
					case ReflectionPropertyVariable::Type::Bool: reinterpret_cast<Vector<bool>*>(arrayAddress)->push_back(ReadElement<bool>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::Int8: reinterpret_cast<Vector<int8_t>*>(arrayAddress)->push_back(ReadElement<int8_t>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::Int16: reinterpret_cast<Vector<int16_t>*>(arrayAddress)->push_back(ReadElement<int16_t>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::Int32: reinterpret_cast<Vector<int32_t>*>(arrayAddress)->push_back(ReadElement<int32_t>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::Int64: reinterpret_cast<Vector<int64_t>*>(arrayAddress)->push_back(ReadElement<int64_t>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::UInt8: reinterpret_cast<Vector<uint8_t>*>(arrayAddress)->push_back(ReadElement<uint8_t>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::UInt16: reinterpret_cast<Vector<uint16_t>*>(arrayAddress)->push_back(ReadElement<uint16_t>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::UInt32: reinterpret_cast<Vector<uint32_t>*>(arrayAddress)->push_back(ReadElement<uint32_t>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::UInt64: reinterpret_cast<Vector<uint64_t>*>(arrayAddress)->push_back(ReadElement<uint64_t>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::Float32: reinterpret_cast<Vector<float>*>(arrayAddress)->push_back(ReadElement<float>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::Float64: reinterpret_cast<Vector<double>*>(arrayAddress)->push_back(ReadElement<double>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::String: reinterpret_cast<Vector<String>*>(arrayAddress)->push_back(ReadElement<String>(*varNode, property)); break;
					case ReflectionPropertyVariable::Type::Object:
					{
						property.InsertElement(instance, property.GetElementCount(instance));
						void* element = property.GetValue<void*>(instance, property.GetElementCount(instance) - 1);
						if (Serializer::Deserialize(*property.GetElementReflectionDescriptor(), element, *varNode) == false)
						{
							return false;
						}
					}
					break;

					default: assert(false); break;
				}

				varNode = varNode->GetNextSibling();
			}
			return true;
		}

		/// @brief An object read from its node
		bool ReadObject(const ReflectionPropertyObject& property, void* instance, const DocumentNode& objectNode,
		                const std::function<bool(void*, const ReflectionDescriptor&, const DocumentNode&)>& customDeserializationCallback)
		{
			return Serializer::Deserialize(*property.GetReflectionDescriptor(), property.GetInstance(instance), objectNode, customDeserializationCallback);
		}

		/// @brief Serializer::Deserialize, previous the node of the property read last (its parents' too, written before its own by Serialize): the
		/// next one is searched from the node after it, found at once when the properties are in the order they were written
		bool DeserializeProperties(const ReflectionDescriptor& reflectionDescriptor, void* instance, const DocumentNode& documentNode,
		                           const std::function<bool(void*, const ReflectionDescriptor&, const DocumentNode&)>& customDeserializationCallback, const DocumentNode*& previous)
		{
			const ReflectionDescriptor* parent = reflectionDescriptor.GetParent();
			if (parent != nullptr)
			{
				if (DeserializeProperties(*parent, instance, documentNode, nullptr, previous) == false)
				{
					return false;
				}
			}

			if (reflectionDescriptor.FindTrait<ReflectionTraitSerializedByCallback>() != nullptr)
			{
				assert(customDeserializationCallback);
				if (customDeserializationCallback(instance, reflectionDescriptor, documentNode) == false)
				{
					return false;
				}
			}
			else
			{
				ReflectionTraitCustomSerialization* customSerialization = reflectionDescriptor.FindTrait<ReflectionTraitCustomSerialization>();
				if (customSerialization != nullptr)
				{
					if (customSerialization->Deserialize(instance, documentNode) == false)
					{
						return false;
					}
				}
				else
				{
					for (const ReflectionProperty* property : reflectionDescriptor.GetProperties())
					{
						ReflectionTraitNoSerialization* noSerialization = property->FindTrait<ReflectionTraitNoSerialization>();
						if (noSerialization != nullptr)
						{
							continue;
						}

						const DocumentNode* propertyNode = documentNode.GetChild(property->GetName(), previous);
						if (propertyNode == nullptr)
						{
							continue; // Not written: left as it is
						}
						previous = propertyNode;

						RttiType type = property->GetRttiType();
						switch (type)
						{
							case ReflectionPropertyVariable::GetRttiTypeStatic():
							{
								ReadVariable(*static_cast<const ReflectionPropertyVariable*>(property), instance, *propertyNode);
							}
							break;

							case ReflectionPropertyArray::GetRttiTypeStatic():
							{
								if (ReadArray(*static_cast<const ReflectionPropertyArray*>(property), instance, *propertyNode) == false)
								{
									return false;
								}
							}
							break;

							case ReflectionPropertyObject::GetRttiTypeStatic():
							{
								if (ReadObject(*static_cast<const ReflectionPropertyObject*>(property), instance, *propertyNode, customDeserializationCallback) == false)
								{
									return false;
								}
							}
							break;

							default:
							{
								assert(false);
								break;
							}
						}
					}
				}
			}

			return true;
		}

		/// @brief A variable written in its node
		void WriteVariable(const ReflectionPropertyVariable& property, const void* instance, DocumentNode& varNode)
		{
			const uint8_t* instanceAddress = reinterpret_cast<const uint8_t*>(instance);
			const uint8_t* variableAddress = instanceAddress + property.GetOffset();

			switch (property.GetType())
			{
				case ReflectionPropertyVariable::Type::Bool: varNode.SetBool(*reinterpret_cast<const bool*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Int8: varNode.SetInteger(*reinterpret_cast<const int8_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Int16: varNode.SetInteger(*reinterpret_cast<const int16_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Int32: varNode.SetInteger(*reinterpret_cast<const int32_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Int64: varNode.SetInteger(*reinterpret_cast<const int64_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::UInt8: varNode.SetInteger(*reinterpret_cast<const uint8_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::UInt16: varNode.SetInteger(*reinterpret_cast<const uint16_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::UInt32: varNode.SetInteger(*reinterpret_cast<const uint32_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::UInt64: varNode.SetInteger(*reinterpret_cast<const uint64_t*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Float32: varNode.SetFloat32(*reinterpret_cast<const float*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Float64: varNode.SetFloat64(*reinterpret_cast<const double*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::String: varNode.SetString(*reinterpret_cast<const String*>(variableAddress)); break;
				case ReflectionPropertyVariable::Type::Object: varNode.SetString(*reinterpret_cast<const String*>(variableAddress)); break;

				default: assert(false); break;
			}
		}

		/// @brief An array written in its node: its values, or each element object in a node of its own
		bool WriteArray(const ReflectionPropertyArray& property, const void* instance, DocumentNode& arrayNode)
		{
			const uint8_t* instanceAddress = reinterpret_cast<const uint8_t*>(instance);
			const uint8_t* arrayAddress = instanceAddress + property.GetOffset();

			switch (property.GetType())
			{
				case ReflectionPropertyVariable::Type::Bool: arrayNode.SetValues(ArrayView<bool>(*reinterpret_cast<const Vector<bool>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::Int8: arrayNode.SetValues(ArrayView<int8_t>(*reinterpret_cast<const Vector<int8_t>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::Int16: arrayNode.SetValues(ArrayView<int16_t>(*reinterpret_cast<const Vector<int16_t>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::Int32: arrayNode.SetValues(ArrayView<int32_t>(*reinterpret_cast<const Vector<int32_t>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::Int64: arrayNode.SetValues(ArrayView<int64_t>(*reinterpret_cast<const Vector<int64_t>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::UInt8: arrayNode.SetValues(ArrayView<uint8_t>(*reinterpret_cast<const Vector<uint8_t>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::UInt16: arrayNode.SetValues(ArrayView<uint16_t>(*reinterpret_cast<const Vector<uint16_t>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::UInt32: arrayNode.SetValues(ArrayView<uint32_t>(*reinterpret_cast<const Vector<uint32_t>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::UInt64: arrayNode.SetValues(ArrayView<uint64_t>(*reinterpret_cast<const Vector<uint64_t>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::Float32: arrayNode.SetValues(ArrayView<float>(*reinterpret_cast<const Vector<float>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::Float64: arrayNode.SetValues(ArrayView<double>(*reinterpret_cast<const Vector<double>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::String: arrayNode.SetValues(ArrayView<String>(*reinterpret_cast<const Vector<String>*>(arrayAddress))); break;
				case ReflectionPropertyVariable::Type::Object:
				{
					uint32_t elementCount = property.GetElementCount(instance);
					if (elementCount == 0)
					{
						arrayNode.SetType(DocumentNode::Type::Array);
					}
					else
					{
						for (uint32_t elementIndex = 0; elementIndex < elementCount; ++elementIndex)
						{
							void* element = property.GetValue<void*>(instance, elementIndex);
							if (Serializer::Serialize(*property.GetElementReflectionDescriptor(), element, arrayNode.AddChild("")) == false)
							{
								return false;
							}
						}
					}
				}
				break;

				default: assert(false); break;
			}
			return true;
		}

		/// @brief An object written in its node
		bool WriteObject(const ReflectionPropertyObject& property, const void* instance, DocumentNode& objectNode,
		                 const std::function<bool(const void*, const ReflectionDescriptor&, DocumentNode&)>& customSerializationCallback)
		{
			const uint8_t* instanceAddress = reinterpret_cast<const uint8_t*>(instance);
			const uint8_t* objectAddress = instanceAddress + property.GetOffset();
			const void*    objectInstance = reinterpret_cast<const void*>(objectAddress);

			return Serializer::Serialize(*property.GetReflectionDescriptor(), objectInstance, objectNode, customSerializationCallback);
		}

		/// @brief The node of a property Serialize writes: searched among the children there before it wrote anything (up to lastBefore, none
		/// without one), those its properties wrote since having other names (ReflectionDescriptor::AddProperty refuses one taken); added otherwise
		DocumentNode& FindOrAddChild(DocumentNode& documentNode, const char* name, const DocumentNode* lastBefore)
		{
			if (lastBefore != nullptr)
			{
				const std::string_view nameView(name);
				for (DocumentNode* child = documentNode.GetFirstChild(); child != nullptr; child = child->GetNextSibling())
				{
					if (child->GetName() == nameView)
					{
						return *child;
					}
					if (child == lastBefore)
					{
						break;
					}
				}
			}
			return documentNode.AddChild(name);
		}

		/// @brief Serializer::Serialize, lastBefore the last child of documentNode before it wrote anything (its parents' levels too): what its
		/// properties write isn't searched again, what a level written by hand (its trait, its callback) writes is, its names its own
		bool SerializeProperties(const ReflectionDescriptor& reflectionDescriptor, const void* instance, DocumentNode& documentNode,
		                         const std::function<bool(const void*, const ReflectionDescriptor&, DocumentNode&)>& customSerializationCallback, const DocumentNode*& lastBefore)
		{
			const ReflectionDescriptor* parent = reflectionDescriptor.GetParent();
			if (parent != nullptr)
			{
				if (SerializeProperties(*parent, instance, documentNode, nullptr, lastBefore) == false)
				{
					return false;
				}
			}

			if (reflectionDescriptor.FindTrait<ReflectionTraitSerializedByCallback>() != nullptr)
			{
				assert(customSerializationCallback);
				if (customSerializationCallback(instance, reflectionDescriptor, documentNode) == false)
				{
					return false;
				}
				lastBefore = documentNode.GetLastChild();
			}
			else
			{
				ReflectionTraitCustomSerialization* customSerialization = reflectionDescriptor.FindTrait<ReflectionTraitCustomSerialization>();
				if (customSerialization != nullptr)
				{
					if (customSerialization->Serialize(instance, documentNode) == false)
					{
						return false;
					}
					lastBefore = documentNode.GetLastChild();
				}
				else
				{
					for (const ReflectionProperty* property : reflectionDescriptor.GetProperties())
					{
						ReflectionTraitNoSerialization* noSerialization = property->FindTrait<ReflectionTraitNoSerialization>();
						if (noSerialization != nullptr)
						{
							continue;
						}

						DocumentNode& propertyNode = FindOrAddChild(documentNode, property->GetName(), lastBefore);

						RttiType type = property->GetRttiType();
						switch (type)
						{
							case ReflectionPropertyVariable::GetRttiTypeStatic():
							{
								WriteVariable(*static_cast<const ReflectionPropertyVariable*>(property), instance, propertyNode);
							}
							break;

							case ReflectionPropertyArray::GetRttiTypeStatic():
							{
								if (WriteArray(*static_cast<const ReflectionPropertyArray*>(property), instance, propertyNode) == false)
								{
									return false;
								}
							}
							break;

							case ReflectionPropertyObject::GetRttiTypeStatic():
							{
								if (WriteObject(*static_cast<const ReflectionPropertyObject*>(property), instance, propertyNode, customSerializationCallback) == false)
								{
									return false;
								}
							}
							break;

							default:
							{
								assert(false);
								break;
							}
						}
					}
				}
			}

			return true;
		}
	}

	/// @brief
	/// @param reflectionDescriptor
	/// @param instance
	/// @param documentNode
	/// @return
	bool Serializer::Serialize(const ReflectionDescriptor& reflectionDescriptor, const void* instance, DocumentNode& documentNode,
	                           const std::function<bool(const void*, const ReflectionDescriptor&, DocumentNode&)>& customSerializationCallback)
	{
		const DocumentNode* lastBefore = documentNode.GetLastChild();
		return SerializeProperties(reflectionDescriptor, instance, documentNode, customSerializationCallback, lastBefore);
	}

	/*
	/// @brief
	/// @param reflectionDescriptor
	/// @param reference
	/// @param instance
	/// @param documentNode
	/// @return
	bool Serializer::SerializeDiff(const ReflectionDescriptor* reflectionDescriptor, const void* reference, const void* instance, DocumentNode& documentNode)
	{
	    const ReflectionDescriptor* parent = reflectionDescriptor->GetParent();
	    if (parent != nullptr)
	    {
	        Serializer::SerializeDiff(parent, reference, instance, documentNode);
	    }

	    ReflectionTraitCustomSerialization* customSerialization = reflectionDescriptor->FindTrait<ReflectionTraitCustomSerialization>();
	    if (customSerialization != nullptr)
	    {
	        customSerialization->Serialize(instance, documentNode);
	    }
	    else
	    {
	        for (const ReflectionProperty* property : reflectionDescriptor->GetProperties())
	        {
	            RttiType type = property->GetRttiType();
	            switch (type)
	            {
	            case ReflectionPropertyVariable::GetRttiTypeStatic():
	            {
	                //Serializer::SerializeDiffVariable(static_cast<const ReflectionPropertyVariable*>(property), reference, instance, documentNode);
	            }
	            break;

	            case ReflectionPropertyArray::GetRttiTypeStatic():
	            {
	                Serializer::SerializeArray(static_cast<const ReflectionPropertyArray*>(property), instance, documentNode);
	            }
	            break;

	            case ReflectionPropertyObject::GetRttiTypeStatic():
	            {
	                Serializer::SerializeDiffObject(static_cast<const ReflectionPropertyObject*>(property), reference, instance, documentNode);
	            }
	            break;

	            default:
	            {
	                assert(false);
	                break;
	            }
	            }
	        }
	    }

	    return true;
	}
	*/

	/// @brief
	/// @param reflectionDescriptor
	/// @param instance
	/// @param documentNode
	/// @return
	bool Serializer::SerializeWithType(const ReflectionDescriptor& reflectionDescriptor, const void* instance, DocumentNode& documentNode)
	{
		documentNode.GetOrAddChild("Type").SetInteger(reflectionDescriptor.GetType());
		return Serializer::Serialize(reflectionDescriptor, instance, documentNode);
	}

	/// @brief
	/// @param documentNode
	/// @return
	RttiType Serializer::ReadType(const DocumentNode& documentNode)
	{
		const DocumentNode* typeNode = documentNode.GetChild("Type");
		return (typeNode != nullptr) ? typeNode->GetUInt64() : 0;
	}

	/// @brief
	/// @param documentNode
	/// @param findDescriptor
	/// @param expectedBase
	/// @return
	void* Serializer::DeserializeWithType(const DocumentNode& documentNode, const std::function<const ReflectionDescriptor*(RttiType)>& findDescriptor,
	                                      const ReflectionDescriptor& expectedBase)
	{
		RttiType type = ReadType(documentNode);
		if (type == 0)
		{
			OUTPUT_ERROR("Serializer::DeserializeWithType: no type written (a {} expected)", expectedBase.GetTypeName());
			return nullptr;
		}

		const ReflectionDescriptor* descriptor = findDescriptor(type);
		if (descriptor == nullptr)
		{
			return nullptr; // Unknown: the caller decides
		}

		if (descriptor->IsCompatible(expectedBase) == false)
		{
			OUTPUT_ERROR("Serializer::DeserializeWithType: {} isn't a {}", descriptor->GetTypeName(), expectedBase.GetTypeName());
			return nullptr;
		}
		if (descriptor->CanCreateInstance() == false)
		{
			OUTPUT_ERROR("Serializer::DeserializeWithType: {} can't be created", descriptor->GetTypeName());
			return nullptr;
		}

		void* instance = descriptor->CreateInstance();
		if (Serializer::Deserialize(*descriptor, instance, documentNode) == false)
		{
			OUTPUT_ERROR("Serializer::DeserializeWithType: unable to read a {}", descriptor->GetTypeName());
			descriptor->DeleteInstance(instance);
			return nullptr;
		}
		return instance;
	}

	/// @brief
	/// @param reflectionDescriptor
	/// @param instance
	/// @param documentNode
	/// @param customDeserializationCallback
	/// @return
	bool Serializer::Deserialize(const ReflectionDescriptor& reflectionDescriptor, void* instance, const DocumentNode& documentNode,
	                             const std::function<bool(void*, const ReflectionDescriptor&, const DocumentNode&)>& customDeserializationCallback)
	{
		const DocumentNode* previous = nullptr;
		return DeserializeProperties(reflectionDescriptor, instance, documentNode, customDeserializationCallback, previous);
	}

	/// @brief
	/// @param path
	/// @param reflectionDescriptor
	/// @param instance
	/// @param documentNode
	/// @return
	bool Serializer::DeserializeWithPath(const std::string_view& path, const ReflectionDescriptor& reflectionDescriptor, void* instance, const DocumentNode& documentNode)
	{
		const ReflectionDescriptor* finalReflectionDescriptor = &reflectionDescriptor;

		String propertyPath(path.data(), (uint32_t)path.size());
		char*  next = std::strpbrk((char*)propertyPath.CStr(), ".");
		while (next != nullptr)
		{
			std::string_view          elementName(propertyPath.CStr(), next);
			ReflectionPropertyObject* property = finalReflectionDescriptor->FindProperty<ReflectionPropertyObject>(elementName);
			if (property != nullptr)
			{
				instance = property->GetInstance(instance);
				finalReflectionDescriptor = property->GetReflectionDescriptor();
			}
			propertyPath = next + 1; // skip '/'
			next = std::strpbrk((char*)propertyPath.CStr(), ".");
		}

		next = std::strpbrk((char*)propertyPath.CStr(), "[");
		if (next != nullptr) // array
		{
			/*
			ReflectionPropertyArray* arrayProperty = reflectionDescriptor->FindProperty<ReflectionPropertyVariable>(propertyPath.CStr());
			Serializer::DeserializeArray(variableProperty, instance, documentNode, path);
			*/
			return false;
		}
		else // variable
		{
			ReflectionPropertyVariable* variableProperty = finalReflectionDescriptor->FindProperty<ReflectionPropertyVariable>(propertyPath.CStr());
			return Serializer::DeserializeVariable(variableProperty, instance, documentNode, path);
		}
	}

	/// @brief
	/// @param property
	/// @param instance
	/// @param documentNode
	/// @return
	bool Serializer::SerializeVariable(const ReflectionPropertyVariable* property, const void* instance, DocumentNode& documentNode, std::string_view overrideNodeName)
	{
		if (overrideNodeName.empty())
		{
			overrideNodeName = property->GetName();
		}
		WriteVariable(*property, instance, documentNode.GetOrAddChild(overrideNodeName));
		return true;
	}

	/// @brief
	/// @param property
	/// @param instance
	/// @param documentNode
	/// @return
	bool Serializer::DeserializeVariable(const ReflectionPropertyVariable* property, void* instance, const DocumentNode& documentNode, std::string_view overrideNodeName)
	{
		if (overrideNodeName.empty())
		{
			overrideNodeName = property->GetName();
		}
		const DocumentNode* varNode = documentNode.GetChild(overrideNodeName);
		if (varNode != nullptr)
		{
			ReadVariable(*property, instance, *varNode);
		}

		return true;
	}

	/// @brief
	/// @param property
	/// @param instance
	/// @param documentNode
	/// @return
	bool Serializer::SerializeArray(const ReflectionPropertyArray* property, const void* instance, DocumentNode& documentNode, std::string_view overrideNodeName)
	{
		if (overrideNodeName.empty())
		{
			overrideNodeName = property->GetName();
		}
		return WriteArray(*property, instance, documentNode.GetOrAddChild(overrideNodeName));
	}

	/// @brief
	/// @param property
	/// @param instance
	/// @param documentNode
	/// @return
	bool Serializer::DeserializeArray(const ReflectionPropertyArray* property, void* instance, const DocumentNode& documentNode, std::string_view overrideNodeName)
	{
		if (overrideNodeName.empty())
		{
			overrideNodeName = property->GetName();
		}
		const DocumentNode* arrayNode = documentNode.GetChild(overrideNodeName);
		if (arrayNode != nullptr)
		{
			return ReadArray(*property, instance, *arrayNode);
		}
		return true;
	}

	/// @brief
	/// @param property
	/// @param instance
	/// @param documentNode
	/// @return
	bool Serializer::SerializeObject(const ReflectionPropertyObject* property, const void* instance, DocumentNode& documentNode,
	                                 const std::function<bool(const void*, const ReflectionDescriptor&, DocumentNode&)>& customSerializationCallback,
	                                 std::string_view                                                                      overrideNodeName)
	{
		if (overrideNodeName.empty())
		{
			overrideNodeName = property->GetName();
		}
		return WriteObject(*property, instance, documentNode.GetOrAddChild(overrideNodeName), customSerializationCallback);
	}

	/// @brief
	/// @param property
	/// @param instance
	/// @param documentNode
	/// @return
	bool Serializer::DeserializeObject(const ReflectionPropertyObject* property, void* instance, const DocumentNode& documentNode,
	                                   const std::function<bool(void*, const ReflectionDescriptor&, const DocumentNode&)>& customDeserializationCallback,
	                                   std::string_view                                                                      overrideNodeName)
	{
		if (overrideNodeName.empty())
		{
			overrideNodeName = property->GetName();
		}
		const DocumentNode* objectNode = documentNode.GetChild(overrideNodeName);

		if (objectNode != nullptr)
		{
			/*
			if (property->HasSetMethod())
			{
			    void* newInstance = property->GetReflectionDescriptor()->CreateInstance();
			    bool result = Serializer::Deserialize(property->GetReflectionDescriptor(), newInstance, *objectNode);
			    if (result == false)
			    {
			        property->GetReflectionDescriptor()->DeleteInstance(newInstance);
			        return false;
			    }

			    property->SetValue(instance, newInstance);

			    property->GetReflectionDescriptor()->DeleteInstance(newInstance);
			    return true;
			}
			else
			*/
			return ReadObject(*property, instance, *objectNode, customDeserializationCallback);
		}
		return true;
	}
}
