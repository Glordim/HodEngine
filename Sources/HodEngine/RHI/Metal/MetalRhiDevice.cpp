#include "HodEngine/RHI/Pch.hpp"
#include "HodEngine/RHI/Metal/MetalRhiDevice.hpp"

#include "HodEngine/Core/Math.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include "HodEngine/RHI/Metal/MetalAutoreleaseScope.hpp"
#include "HodEngine/RHI/Metal/MetalBindGroup.hpp"
#include "HodEngine/RHI/Metal/MetalBuffer.hpp"
#include "HodEngine/RHI/Metal/MetalCommandBuffer.hpp"
#include "HodEngine/RHI/Metal/MetalPresentationSurface.hpp"
#include "HodEngine/RHI/Metal/MetalFence.hpp"
#include "HodEngine/RHI/RenderTarget.hpp"
#include "HodEngine/RHI/Metal/MetalGraphicsPipeline.hpp"
#include "HodEngine/RHI/Metal/MetalSampler.hpp"
#include "HodEngine/RHI/Metal/MetalSemaphore.hpp"
#include "HodEngine/RHI/Metal/MetalShader.hpp"
#include "HodEngine/RHI/Metal/MetalTexture.hpp"

#include "HodEngine/Window/Desktop/MacOs/MacOsWindow.hpp"

#include <Metal/Metal.hpp>

namespace hod::inline rhi
{
	namespace
	{
		/// @brief The objects the GPU is done with: the first ones, as their submission indices only grow
		template<typename Deferred>
		uint32_t CountCompleted(const Vector<Deferred>& objects, uint64_t completedSubmissionIndex)
		{
			uint32_t completedCount = 0;
			while (completedCount < objects.Size() && objects[completedCount]._submissionIndex <= completedSubmissionIndex)
			{
				++completedCount;
			}
			return completedCount;
		}

		/// @brief The ones left are shifted to the front, as on Vulkan: only the ones still in flight, once per frame
		template<typename Deferred>
		void EraseFirst(Vector<Deferred>& objects, uint32_t count)
		{
			if (count == 0)
			{
				return;
			}

			for (uint32_t index = count; index < objects.Size(); ++index)
			{
				objects[index - count] = objects[index];
			}
			objects.Resize(objects.Size() - count);
		}
	}

	_SingletonOverrideConstructor(MetalRhiDevice)
	: RhiDevice()
	{
	}

	/// @brief
	MetalRhiDevice::~MetalRhiDevice()
	{
		WaitIdle();

		for (FrameData& frame : _frames)
		{
			frame._commandAllocator->release();
			for (MTL::Buffer* transientBuffer : frame._transientBuffers)
			{
				DeferReleaseResident(transientBuffer);
			}
		}
		_frames.Clear();

		// Nothing is submitted anymore: what was released after the last submission can go too
		ReleaseCompletedDeletions(UINT64_MAX);

		_submissionEvent->release();
		_residencySet->release();
		_commandQueue->release();
		_device->release();
	}

	/// @brief Blocks until the GPU is done with everything submitted so far
	void MetalRhiDevice::WaitIdle()
	{
		if (_commandQueue == nullptr)
		{
			return;
		}

		uint64_t submissionIndex = 0;
		{
			std::lock_guard uploadLock(_uploadMutex);
			FlushUploads();
			SignalSubmissionIndex();
			submissionIndex = _lastSubmissionIndex.load();
		}
		_submissionEvent->waitUntilSignaledValue(submissionIndex, UINT64_MAX);

		ReleaseCompletedDeletions(submissionIndex);
	}

	/// @brief
	void MetalRhiDevice::SignalSubmissionIndex()
	{
		const uint64_t submissionIndex = _lastSubmissionIndex.load() + 1;
		_lastSubmissionIndex.store(submissionIndex);
		_commandQueue->signalEvent(_submissionEvent, submissionIndex);
	}

	/// @brief
	/// @return
	uint64_t MetalRhiDevice::GetDeferredDeletionSubmissionIndex() const
	{
		return _lastSubmissionIndex.load() + 1;
	}

	/// @brief
	/// @param object
	void MetalRhiDevice::DeferRelease(NS::Object* object)
	{
		if (object != nullptr)
		{
			std::lock_guard lock(_deletionMutex);
			_objectsToRelease.PushBack({object, GetDeferredDeletionSubmissionIndex()});
		}
	}

	/// @brief
	/// @param allocation
	void MetalRhiDevice::DeferReleaseResident(MTL::Allocation* allocation)
	{
		if (allocation != nullptr)
		{
			std::lock_guard lock(_deletionMutex);
			_allocationsToRelease.PushBack({allocation, GetDeferredDeletionSubmissionIndex()});
		}
	}

	/// @brief
	/// @param completedSubmissionIndex the GPU is done with the submissions up to it
	void MetalRhiDevice::ReleaseCompletedDeletions(uint64_t completedSubmissionIndex)
	{
		std::lock_guard lock(_deletionMutex);

		uint32_t completedObjectCount = CountCompleted(_objectsToRelease, completedSubmissionIndex);
		for (uint32_t index = 0; index < completedObjectCount; ++index)
		{
			_objectsToRelease[index]._object->release();
		}
		EraseFirst(_objectsToRelease, completedObjectCount);

		// Out of the residency set, committed once for all of them, before they are released
		uint32_t completedAllocationCount = CountCompleted(_allocationsToRelease, completedSubmissionIndex);
		if (completedAllocationCount > 0)
		{
			{
				std::lock_guard residencyLock(_residencyMutex);
				for (uint32_t index = 0; index < completedAllocationCount; ++index)
				{
					_residencySet->removeAllocation(_allocationsToRelease[index]._object);
				}
				_residencySetChanged = true;
			}
			CommitResidencySet();

			for (uint32_t index = 0; index < completedAllocationCount; ++index)
			{
				_allocationsToRelease[index]._object->release();
			}
			EraseFirst(_allocationsToRelease, completedAllocationCount);
		}
	}

	/// @brief
	/// @param rhiDevice
	MetalRhiDevice::UploadScope::UploadScope(MetalRhiDevice& rhiDevice)
	: _rhiDevice(rhiDevice)
	, _lock(rhiDevice._uploadMutex)
	{
	}

	/// @brief
	/// @return
	MTL4::ComputeCommandEncoder* MetalRhiDevice::UploadScope::GetEncoder()
	{
		return _rhiDevice.GetUploadEncoder();
	}

	/// @brief No submission while the scope is held: the next one carries the copy
	/// @param uploadBuffer
	void MetalRhiDevice::UploadScope::ReleaseAfterUploads(MTL::Buffer* uploadBuffer)
	{
		_rhiDevice.DeferReleaseResident(uploadBuffer);
	}

	/// @brief
	/// @return null if it can't be recorded
	MTL4::ComputeCommandEncoder* MetalRhiDevice::GetUploadEncoder()
	{
		if (_uploadEncoder != nullptr)
		{
			return _uploadEncoder;
		}

		MetalAutoreleaseScope autoreleaseScope;

		_uploadCommandAllocator = _device->newCommandAllocator();
		_uploadCommandBuffer = _device->newCommandBuffer();
		if (_uploadCommandAllocator == nullptr || _uploadCommandBuffer == nullptr)
		{
			OUTPUT_ERROR("Metal: Unable to create the upload command buffer!");
			if (_uploadCommandAllocator != nullptr)
			{
				_uploadCommandAllocator->release();
				_uploadCommandAllocator = nullptr;
			}
			if (_uploadCommandBuffer != nullptr)
			{
				_uploadCommandBuffer->release();
				_uploadCommandBuffer = nullptr;
			}
			return nullptr;
		}
		_uploadCommandBuffer->beginCommandBuffer(_uploadCommandAllocator);

		_uploadEncoder = _uploadCommandBuffer->computeCommandEncoder(); // autoreleased, kept until EndUploads
		_uploadEncoder->retain();

		// Metal 4 does not track the hazards: the draws committed before, which may still read what is uploaded into, are done first.
		// The render passes wait for the blits in turn, see MetalCommandBuffer::StartRenderPass
		constexpr MTL::Stages renderStages = static_cast<MTL::Stages>(MTL::StageVertex | MTL::StageFragment);
		_uploadEncoder->barrierAfterQueueStages(renderStages, MTL::StageBlit, MTL4::VisibilityOptionDevice);

		return _uploadEncoder;
	}

	/// @brief
	/// @param size
	/// @return null if it can't be created
	MTL::Buffer* MetalRhiDevice::CreateUploadBuffer(uint32_t size)
	{
		// Resident for the submission that carries the upload commands, which the UploadScope recording the copy releases it after
		MTL::Buffer* buffer = _device->newBuffer(size, MTL::ResourceStorageModeShared);
		if (buffer == nullptr)
		{
			OUTPUT_ERROR("Metal: Unable to create an upload buffer!");
			return nullptr;
		}

		AddResourceToResidencySet(buffer);
		return buffer;
	}

	/// @brief
	/// @return
	MTL4::CommandBuffer* MetalRhiDevice::EndUploads()
	{
		if (_uploadEncoder == nullptr)
		{
			return nullptr;
		}

		_uploadEncoder->endEncoding();
		_uploadEncoder->release();
		_uploadEncoder = nullptr;

		_uploadCommandBuffer->endCommandBuffer();

		// Released once the submission that carries it is done: the next one
		MTL4::CommandBuffer* commandBuffer = _uploadCommandBuffer;
		DeferRelease(_uploadCommandBuffer);
		DeferRelease(_uploadCommandAllocator);
		_uploadCommandBuffer = nullptr;
		_uploadCommandAllocator = nullptr;
		return commandBuffer;
	}

	/// @brief
	void MetalRhiDevice::FlushUploads()
	{
		MTL4::CommandBuffer* commandBuffer = EndUploads();
		if (commandBuffer == nullptr)
		{
			return;
		}

		CommitResidencySet();
		_commandQueue->commit(&commandBuffer, 1);
		SignalSubmissionIndex();
	}

	bool MetalRhiDevice::SubmitCommandBuffers(CommandBuffer** commandBuffers, uint32_t commandBufferCount, const Semaphore* signalSemaphore, const Semaphore* waitSemaphore,
												const Fence* fence)
	{
		MetalAutoreleaseScope autoreleaseScope;
		std::lock_guard       uploadLock(_uploadMutex); // ends the upload commands, up to the submission index given to them

		MTL4::CommandBuffer** mtlCommandBuffers = (MTL4::CommandBuffer**)alloca(sizeof(MTL4::CommandBuffer*) * (commandBufferCount + 1));
		uint32_t              mtlCommandBufferCount = 0;

		// Ahead of what draws with what they upload: the barriers of the render passes order them before it, as it comes after them on the queue
		MTL4::CommandBuffer* uploadCommandBuffer = EndUploads();
		if (uploadCommandBuffer != nullptr)
		{
			mtlCommandBuffers[mtlCommandBufferCount++] = uploadCommandBuffer;
		}

		for (uint32_t commandBufferIndex = 0; commandBufferIndex < commandBufferCount; ++commandBufferIndex)
		{
			MetalCommandBuffer* commandBuffer = static_cast<MetalCommandBuffer*>(commandBuffers[commandBufferIndex]);
			mtlCommandBuffers[mtlCommandBufferCount++] = commandBuffer->GetNativeCommandBuffer();
		}

		if (waitSemaphore != nullptr)
		{
			const MetalSemaphore* metalSemaphore = static_cast<const MetalSemaphore*>(waitSemaphore);
			_commandQueue->wait(metalSemaphore->GetNativeSemaphore(), metalSemaphore->GetTargetValue());
		}

		// What was added since the previous submission is resident for this one
		CommitResidencySet();

		_commandQueue->commit(mtlCommandBuffers, mtlCommandBufferCount);
		SignalSubmissionIndex();

		// Their command allocators and transient memory are in use until this submission is done
		for (uint32_t commandBufferIndex = 0; commandBufferIndex < commandBufferCount; ++commandBufferIndex)
		{
			_frames[static_cast<MetalCommandBuffer*>(commandBuffers[commandBufferIndex])->GetFrameIndex()]._submissionIndex = _lastSubmissionIndex.load();
		}

		if (signalSemaphore != nullptr)
		{
			MetalSemaphore* metalSemaphore = static_cast<MetalSemaphore*>(const_cast<Semaphore*>(signalSemaphore));
			_commandQueue->signalEvent(metalSemaphore->GetNativeSemaphore(), metalSemaphore->IncrementAndGetTargetValue());
		}

		if (fence != nullptr)
		{
			const MetalFence* metalFence = static_cast<const MetalFence*>(fence);
			_commandQueue->signalEvent(metalFence->GetNativeEvent(), metalFence->GetTargetValue());
		}

		return true;
	}

	CommandBuffer* MetalRhiDevice::CreateCommandBuffer()
	{
		return DefaultAllocator::GetInstance().New<MetalCommandBuffer>();
	}

	Buffer* MetalRhiDevice::CreateBuffer(Buffer::Usage usage, uint32_t Size)
	{
		return DefaultAllocator::GetInstance().New<MetalBuffer>(usage, Size);
	}

	RenderTarget* MetalRhiDevice::CreateRenderTarget()
	{
		return DefaultAllocator::GetInstance().New<RenderTarget>();
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	bool MetalRhiDevice::InitDevice(const InitInfo& initInfo)
	{
		(void)initInfo; // TODO: its _physicalDeviceIdentifier; no _validationLayers on Metal (see InitInfo)

		_device = MTL::CreateSystemDefaultDevice();

		if (_device->supportsFamily(MTL::GPUFamilyMetal4) == false)
		{
			OUTPUT_ERROR("Metal: This GPU does not support Metal 4");
			return false;
		}

		_commandQueue = _device->newMTL4CommandQueue();

		_frames.Resize(GetFrameInFlightCount());
		for (FrameData& frame : _frames)
		{
			frame._commandAllocator = _device->newCommandAllocator();
		}

		MTL::ResidencySetDescriptor* residencySetDescriptor = MTL::ResidencySetDescriptor::alloc()->init();
		NS::Error*                   residencySetError = nullptr;
		_residencySet = _device->newResidencySet(residencySetDescriptor, &residencySetError);
		residencySetDescriptor->release();
		if (_residencySet == nullptr)
		{
			OUTPUT_ERROR("Metal: Unable to create residency set: {}", residencySetError->localizedDescription()->utf8String());
			return false;
		}
		_commandQueue->addResidencySet(_residencySet);

		_submissionEvent = _device->newSharedEvent();

		return true;
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	bool MetalRhiDevice::GetAvailableGpuDevices(Vector<GpuDevice*>* availableDevices)
	{
		(void)availableDevices; // TODO
		return true;
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	PresentationSurface* MetalRhiDevice::CreatePresentationSurface(window::Window* window)
	{
		MetalPresentationSurface* presentationSurface = DefaultAllocator::GetInstance().New<MetalPresentationSurface>(static_cast<MacOsWindow*>(window));
		presentationSurface->Resize(window->GetWidth(), window->GetHeight());
		_presentationSurfaces.PushBack(presentationSurface);
		return presentationSurface;
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	Shader* MetalRhiDevice::CreateShader(Shader::ShaderType type)
	{
		return DefaultAllocator::GetInstance().New<MetalShader>(type);
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	GraphicsPipeline* MetalRhiDevice::CreateGraphicsPipeline(const GraphicsPipeline::CreateInfo& createInfo)
	{
		MetalGraphicsPipeline* graphicsPipeline = DefaultAllocator::GetInstance().New<MetalGraphicsPipeline>();
		if (graphicsPipeline->Build(createInfo) == false)
		{
			DefaultAllocator::GetInstance().Delete(graphicsPipeline);
			return nullptr;
		}
		return graphicsPipeline;
	}

	/// @brief
	/// @return
	Semaphore* MetalRhiDevice::CreateSemaphore()
	{
		return DefaultAllocator::GetInstance().New<MetalSemaphore>();
	}

	/// @brief
	/// @return
	Fence* MetalRhiDevice::CreateFence()
	{
		return DefaultAllocator::GetInstance().New<MetalFence>();
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	Texture* MetalRhiDevice::CreateTexture()
	{
		return DefaultAllocator::GetInstance().New<MetalTexture>();
	}

	MTL::Device* MetalRhiDevice::GetDevice() const
	{
		return _device;
	}

	MTL4::CommandQueue* MetalRhiDevice::GetCommandQueue() const
	{
		return _commandQueue;
	}

	MTL4::CommandAllocator* MetalRhiDevice::GetCommandAllocator(uint32_t frameIndex) const
	{
		return _frames[frameIndex]._commandAllocator;
	}

	/// @brief The buffers of the frame are kept from one frame to the next: only a frame needing more than ever before makes a new one
	/// @param frameIndex the one the command buffer is recorded for
	/// @param size
	/// @param gpuAddress
	/// @return
	void* MetalRhiDevice::AllocateTransient(uint32_t frameIndex, uint32_t size, uint64_t& gpuAddress)
	{
		constexpr uint32_t alignment = 16;
		constexpr uint32_t minBufferSize = 256 * 1024;

		size = (size + alignment - 1) & ~(alignment - 1);

		auto newTransientBuffer = [this, size]()
		{
			MTL::Buffer* transientBuffer = _device->newBuffer(Max(size, minBufferSize), MTL::ResourceStorageModeShared);
			AddResourceToResidencySet(transientBuffer);
			return transientBuffer;
		};

		FrameData& frame = _frames[frameIndex];
		while (true)
		{
			if (frame._transientBufferIndex == frame._transientBuffers.Size())
			{
				frame._transientBuffers.PushBack(newTransientBuffer());
				frame._transientBufferOffset = 0;
				break;
			}

			MTL::Buffer* transientBuffer = frame._transientBuffers[frame._transientBufferIndex];
			if (frame._transientBufferOffset + size <= transientBuffer->length())
			{
				break;
			}

			if (frame._transientBufferOffset == 0)
			{
				// Too small for it even empty: replaced by one large enough, the previous one kept until the frames in flight are done with it
				DeferReleaseResident(transientBuffer);
				frame._transientBuffers[frame._transientBufferIndex] = newTransientBuffer();
				break;
			}

			++frame._transientBufferIndex;
			frame._transientBufferOffset = 0;
		}

		MTL::Buffer* transientBuffer = frame._transientBuffers[frame._transientBufferIndex];

		void* data = static_cast<uint8_t*>(transientBuffer->contents()) + frame._transientBufferOffset;
		gpuAddress = transientBuffer->gpuAddress() + frame._transientBufferOffset;
		frame._transientBufferOffset += size;
		return data;
	}

	/// @brief
	/// @param allocation
	void MetalRhiDevice::AddResourceToResidencySet(const MTL::Allocation* allocation)
	{
		std::lock_guard lock(_residencyMutex);
		_residencySet->addAllocation(allocation);
		_residencySetChanged = true;
	}

	/// @brief
	void MetalRhiDevice::CommitResidencySet()
	{
		std::lock_guard lock(_residencyMutex);
		if (_residencySetChanged)
		{
			_residencySet->commit();
			_residencySetChanged = false;
		}
	}

	/// @brief
	BindGroup* MetalRhiDevice::CreateBindGroup(const GraphicsPipeline* graphicsPipeline, uint32_t set, Buffer* const* uniformBuffers, uint32_t uniformBufferCount,
	                                           const BindGroup::TextureBinding* textureBindings, uint32_t textureBindingCount)
	{
		if (graphicsPipeline == nullptr)
		{
			return nullptr;
		}

		MetalBindGroup* bindGroup = DefaultAllocator::GetInstance().New<MetalBindGroup>();
		if (bindGroup->Build(*static_cast<const MetalGraphicsPipeline*>(graphicsPipeline), set, uniformBuffers, uniformBufferCount, textureBindings, textureBindingCount) ==
		    false)
		{
			DefaultAllocator::GetInstance().Delete(bindGroup);
			return nullptr;
		}
		return bindGroup;
	}

	/// @brief
	Sampler* MetalRhiDevice::CreateSampler(const Sampler::CreateInfo& createInfo)
	{
		MetalSampler* sampler = DefaultAllocator::GetInstance().New<MetalSampler>(createInfo);
		if (sampler->Build() == false)
		{
			DefaultAllocator::GetInstance().Delete(sampler);
			return nullptr;
		}
		return sampler;
	}

	/// @brief
	uint32_t MetalRhiDevice::GetUniformBufferOffsetAlignment() const
	{
		return 256; // TODO
	}

	/// @brief What is released is tagged with a submission index, whatever the frame.
	/// The command allocator and the transient memory of the frame are reused once the GPU is done with the last submission recorded with them:
	/// the Renderer waits for the RenderViews of the frame before, so it is usually done already.
	void MetalRhiDevice::FlushDeferredDeletions(uint32_t frameIndex)
	{
		FrameData& frame = _frames[frameIndex];
		if (_submissionEvent->signaledValue() < frame._submissionIndex)
		{
			_submissionEvent->waitUntilSignaledValue(frame._submissionIndex, UINT64_MAX);
		}

		ReleaseCompletedDeletions(_submissionEvent->signaledValue());

		frame._commandAllocator->reset();
		frame._transientBufferIndex = 0;
		frame._transientBufferOffset = 0;
	}
}
