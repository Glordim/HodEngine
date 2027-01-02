#pragma once
#include "HodEngine/RHI/Export.hpp"

#include "HodEngine/Core/String.hpp"
#include "HodEngine/Core/Vector.hpp"

#include "HodEngine/RHI/BindGroup.hpp"
#include "HodEngine/RHI/Buffer.hpp"
#include "HodEngine/RHI/GraphicsPipeline.hpp"
#include "HodEngine/RHI/Sampler.hpp"
#include "HodEngine/RHI/Shader.hpp"

#include <HodEngine/Core/Singleton.hpp>

#include <mutex>

#undef CreateSemaphore

namespace hod::inline window
{
	class Window;
}

namespace hod::inline rhi
{
	struct GpuDevice;
	class BindGroup;
	class Buffer;
	class CommandBuffer;
	class GraphicsPipeline;
	class Texture;
	class PresentationSurface;
	class VertexInput;
	class RenderTarget;
	class Semaphore;
	class Fence;

	/// @brief The GPU device.
	///
	/// What it creates (textures, buffers, samplers, shaders, pipelines, bind groups) is created, built, filled and released from any thread, as
	/// resources loaded in the background do: what it keeps shared is locked, the upload commands are recorded by one thread at a time. An object
	/// itself is used by one thread at a time. The command buffers (created, recorded, submitted), the frames (BeginFrame, EndFrame), the
	/// presentation surfaces and WaitIdle stay on the render thread.
	class HOD_RHI_API RhiDevice
	{
		_SingletonAbstract(RhiDevice)

	public:
		/// @brief How Init creates the device
		struct InitInfo
		{
			uint32_t _physicalDeviceIdentifier = 0; // 0: the recommended one
			// The graphics API's validation (Vulkan's validation layers, D3D12's debug layer): what it reports written as errors and warnings,
			// slower. Off unless asked (a game's BuildSettings, a program launched with --EnableRhiValidationLayers, the renderer's tests); compiled in every config but
			// Shipping, asked for there ignored; none on Metal (its API validation is Xcode's, or MTL_DEBUG_LAYER's)
			bool _validationLayers = false;
			// The application, as the graphics API may know it (Vulkan's VkApplicationInfo: drivers may adapt to it): the game's (ProductIdentity);
			// none on D3D12 and Metal
			String   _applicationName;
			uint32_t _applicationMajorVersion = 0;
			uint32_t _applicationMinorVersion = 0;
			uint32_t _applicationPatchVersion = 0;
		};

	public:
		virtual ~RhiDevice();

		bool         Init(const InitInfo& initInfo);
		virtual void WaitIdle() {}
		virtual void Clear();

		virtual bool GetAvailableGpuDevices(Vector<GpuDevice*>* availableDevices) = 0;

		virtual bool SubmitCommandBuffers(CommandBuffer** commandBuffers, uint32_t commandBufferCount, const Semaphore* signalSemaphore = nullptr,
		                                  const Semaphore* waitSemaphore = nullptr, const Fence* fence = nullptr) = 0;

		virtual CommandBuffer* CreateCommandBuffer() = 0;
		virtual Buffer*        CreateBuffer(Buffer::Usage usage, uint32_t size) = 0;
		virtual Semaphore*     CreateSemaphore() = 0;
		virtual Fence*         CreateFence() = 0;

		virtual Shader*           CreateShader(Shader::ShaderType type) = 0;
		virtual GraphicsPipeline* CreateGraphicsPipeline(const GraphicsPipeline::CreateInfo& createInfo) = 0;
		virtual Texture*          CreateTexture() = 0;
		virtual RenderTarget*     CreateRenderTarget() = 0;

		// uniformBuffers: one per uniform block of the set. textureBindings: one per texture block of the set.
		// Both in the order of the pipeline's ShaderSetDescriptor for that set.
		virtual BindGroup* CreateBindGroup(const GraphicsPipeline* graphicsPipeline, uint32_t set, Buffer* const* uniformBuffers, uint32_t uniformBufferCount,
		                                   const BindGroup::TextureBinding* textureBindings, uint32_t textureBindingCount) = 0;

		// Samplers are shared: the same settings always give the same Sampler, which stays owned by the device. From any thread
		const Sampler* GetSampler(const Sampler::CreateInfo& createInfo);

		// The offsets given to CommandBuffer::SetBindGroup must be multiples of this
		virtual uint32_t GetUniformBufferOffsetAlignment() const = 0;

		virtual PresentationSurface* CreatePresentationSurface(window::Window* window) = 0;
		void                         DestroyPresentationSurface(window::Window* window);
		PresentationSurface*         FindPresentationSurface(window::Window* window) const;

		// Valid texture bound to every texture slot the caller left unset, so that a shader never samples an unbound slot.
		Texture* GetFallbackTexture() const;

		// A resource may be deleted as soon as the command buffers that use it are submitted: the device keeps it until the GPU is done with them.
		// Not before they are submitted, as long as they are only recorded.
		void BeginFrame();
		void EndFrame();

		uint32_t GetFrameIndex() const;
		uint32_t GetFrameInFlightCount() const;

	protected:
		virtual bool InitDevice(const InitInfo& initInfo) = 0;
		virtual Sampler* CreateSampler(const Sampler::CreateInfo& createInfo) = 0;
		virtual void FlushDeferredDeletions(uint32_t) {}

	protected:
		Vector<PresentationSurface*> _presentationSurfaces;

		Texture* _fallbackTexture = nullptr;

		std::mutex       _samplerMutex;
		Vector<Sampler*> _samplers;

		// FIF
		uint32_t       _frameCount = 0;
		uint32_t       _frameIndex = 0;
		const uint32_t _frameInFlight = 2;
		//
	};
}
