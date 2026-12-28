#pragma once
#include "HodEngine/RHI/Export.hpp"

#include <vulkan/vulkan.h>
#if defined(RHI_ENABLE_VALIDATION_LAYER)

namespace hod::inline rhi
{
	class InstanceExtensionCollector;

	class HOD_RHI_API VulkanValidationLayer
	{
	public:
		/// @brief Asked for (RhiDevice::InitInfo::_validationLayers), before the instance is created: its layers looked for, next to the
		/// executable first (ValidationLayers); not found, an error and left disabled, the instance created without them
		void Enable();

		bool CollectInstanceExtensionRequirements(InstanceExtensionCollector& instanceExtensionCollector) const;

		const Vector<const char*>& GetEnabledLayers() const;

		bool IsEnabled() const { return _enableValidationLayers; }

		bool CreateMessager();
		void DestroyMessager();

	private:
		static VKAPI_ATTR VkBool32 VKAPI_CALL DebugUtilsCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageType,
		                                                         const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData);

	private:
		void SetupCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo) const;

	private:
		bool                _enableValidationLayers = false;
		Vector<const char*> _validationLayers;

		VkDebugUtilsMessengerEXT _messenger = VK_NULL_HANDLE;
	};
}

#endif
