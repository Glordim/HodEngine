#pragma once
#include "HodEngine/RHI/Export.hpp"

#include "HodEngine/RHI/Shader.hpp"

#include "HodEngine/Core/String.hpp"
#include <vulkan/vulkan.h>

namespace hod::inline rhi
{
	/// @brief
	class HOD_RHI_API VulkanShader : public Shader
	{
	public:
		VulkanShader(ShaderType type);
		~VulkanShader() override;

		VkShaderModule GetShaderModule() const;

		/// @return Whether the shader reads its input at location (a vertex shader: the attribute of a pipeline's VertexInput of this index).
		/// One the compiler removed, declared but never read, isn't: Vulkan warns about an attribute its vertex shader doesn't consume
		bool ReadsInputLocation(uint32_t location) const;

	protected:
		bool LoadFromIR(const void* bytecode, uint32_t bytecodeSize, const char* reflection, uint32_t reflectionSize) override;

	private:
		void CollectInputLocations(const uint32_t* words, uint32_t wordCount);

	private:
		VkShaderModule _shaderModule = VK_NULL_HANDLE;
		uint32_t       _inputLocations = 0; // A bit per location read (a vertex attribute takes one: the formats of VertexInput)
	};
}
