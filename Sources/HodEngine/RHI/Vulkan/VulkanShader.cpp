#include "HodEngine/RHI/Pch.hpp"
#include "HodEngine/RHI/Vulkan/VulkanShader.hpp"

#include "HodEngine/Core/Vector.hpp"
#include <cstring>
#include <string_view>

#include "HodEngine/RHI/Vulkan/VulkanRhiDevice.hpp"

#include <HodEngine/Core/Output/OutputService.hpp>

#undef min
#undef max

namespace hod::inline rhi
{
	/// @brief
	/// @param type
	VulkanShader::VulkanShader(ShaderType type)
	: Shader(type)
	{
	}

	/// @brief
	VulkanShader::~VulkanShader()
	{
		VulkanRhiDevice* rhiDevice = (VulkanRhiDevice*)RhiDevice::GetInstance();

		if (_shaderModule != VK_NULL_HANDLE)
		{
			vkDestroyShaderModule(rhiDevice->GetVkDevice(), _shaderModule, nullptr);
		}
	}

	/// @brief
	/// @param data
	/// @param Size
	/// @return
	bool VulkanShader::LoadFromIR(const void* bytecode, uint32_t bytecodeSize, const char* reflection, uint32_t reflectionSize)
	{
		VkShaderModuleCreateInfo createInfo = {};
		createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
		createInfo.flags = 0;
		createInfo.pNext = nullptr;
		createInfo.codeSize = bytecodeSize;
		createInfo.pCode = reinterpret_cast<const uint32_t*>(bytecode);

		VulkanRhiDevice* rhiDevice = (VulkanRhiDevice*)RhiDevice::GetInstance();

		if (vkCreateShaderModule(rhiDevice->GetVkDevice(), &createInfo, nullptr, &_shaderModule) != VK_SUCCESS)
		{
			OUTPUT_ERROR("VulkanShader : Failed to create Shader Module");
			return false;
		}

		_buffer.Resize(bytecodeSize);
		memcpy(_buffer.Data(), bytecode, bytecodeSize);
		CollectInputLocations(reinterpret_cast<const uint32_t*>(_buffer.Data()), bytecodeSize / sizeof(uint32_t));

		if (GenerateDescriptors(reflection, reflectionSize) == false)
		{
			vkDestroyShaderModule(rhiDevice->GetVkDevice(), _shaderModule, nullptr);
			_shaderModule = VK_NULL_HANDLE;

			OUTPUT_ERROR("VulkanShader : Failed to extract descriptor");
			return false;
		}

		return true;
	}

	/// @brief
	/// @return
	VkShaderModule VulkanShader::GetShaderModule() const
	{
		return _shaderModule;
	}

	/// @brief
	/// @param location
	/// @return
	bool VulkanShader::ReadsInputLocation(uint32_t location) const
	{
		return location < 32 && (_inputLocations & (1u << location)) != 0;
	}

	/// @brief Its Input variables decorated with a Location, from the SPIR-V: what the compiler kept (read by the shader)
	/// @param words
	/// @param wordCount
	void VulkanShader::CollectInputLocations(const uint32_t* words, uint32_t wordCount)
	{
		constexpr uint32_t HeaderWordCount = 5;
		constexpr uint32_t OpDecorate = 71;
		constexpr uint32_t OpVariable = 59;
		constexpr uint32_t DecorationLocation = 30;
		constexpr uint32_t StorageClassInput = 1;

		struct DecoratedLocation
		{
			uint32_t _id;
			uint32_t _location;
		};

		// The decorations come before the variables (the module's layout)
		Vector<DecoratedLocation> locations;
		_inputLocations = 0;
		uint32_t index = HeaderWordCount;
		while (index < wordCount)
		{
			const uint32_t instructionWordCount = words[index] >> 16;
			const uint32_t opcode = words[index] & 0xFFFF;
			if (instructionWordCount == 0 || index + instructionWordCount > wordCount)
			{
				break; // Malformed: what was read kept
			}
			if (opcode == OpDecorate && instructionWordCount >= 4 && words[index + 2] == DecorationLocation)
			{
				locations.PushBack({words[index + 1], words[index + 3]});
			}
			else if (opcode == OpVariable && instructionWordCount >= 4 && words[index + 3] == StorageClassInput)
			{
				const uint32_t id = words[index + 2];
				for (const DecoratedLocation& decorated : locations)
				{
					if (decorated._id == id && decorated._location < 32)
					{
						_inputLocations |= 1u << decorated._location;
					}
				}
			}
			index += instructionWordCount;
		}
	}
}
