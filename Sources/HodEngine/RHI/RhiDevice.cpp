#include "HodEngine/RHI/Pch.hpp"
#include "HodEngine/RHI/RhiDevice.hpp"

#include "HodEngine/RHI/PresentationSurface.hpp"
#include "HodEngine/RHI/Texture.hpp"

namespace hod::inline rhi
{
	/// @brief
	_SingletonConstructor(RhiDevice) {}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	RhiDevice::~RhiDevice() {}

	/// @brief The device does not need a window: presentation surfaces are created afterwards with CreatePresentationSurface
	/// @param physicalDeviceIdentifier
	/// @return
	bool RhiDevice::Init(uint32_t physicalDeviceIdentifier)
	{
		if (InitDevice(physicalDeviceIdentifier) == false)
		{
			return false;
		}

		// Magenta: a texture slot nobody set is an omission, it has to stand out
		uint8_t pixels[4 * 2 * 2] = {255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255};

		Texture::CreateInfo createInfo;
		createInfo._width = 2;
		createInfo._height = 2;

		_fallbackTexture = CreateTexture();
		if (_fallbackTexture == nullptr || _fallbackTexture->Build(createInfo, pixels) == false)
		{
			OUTPUT_ERROR("RhiDevice: Unable to create the fallback texture!");
			return false;
		}

		return true;
	}

	/// @brief
	void RhiDevice::Clear()
	{
		DefaultAllocator::GetInstance().Delete(_fallbackTexture);
		_fallbackTexture = nullptr;

		for (PresentationSurface* presentationSurface : _presentationSurfaces)
		{
			DefaultAllocator::GetInstance().Delete(presentationSurface);
		}
		_presentationSurfaces.Clear();

		std::lock_guard lock(_samplerMutex);
		for (Sampler* sampler : _samplers)
		{
			DefaultAllocator::GetInstance().Delete(sampler);
		}
		_samplers.Clear();
	}

	/// @brief
	/// @param createInfo
	/// @return
	const Sampler* RhiDevice::GetSampler(const Sampler::CreateInfo& createInfo)
	{
		std::lock_guard lock(_samplerMutex);
		for (const Sampler* sampler : _samplers)
		{
			if (sampler->GetCreateInfo() == createInfo)
			{
				return sampler;
			}
		}

		Sampler* sampler = CreateSampler(createInfo);
		if (sampler != nullptr)
		{
			_samplers.PushBack(sampler);
		}
		return sampler;
	}

	/// @brief
	/// @return
	Texture* RhiDevice::GetFallbackTexture() const
	{
		return _fallbackTexture;
	}

	void RhiDevice::DestroyPresentationSurface(window::Window* window)
	{
		for (auto it = _presentationSurfaces.Begin(); it != _presentationSurfaces.End(); ++it)
		{
			if ((*it)->GetWindow() == window)
			{
				WaitIdle();
				PresentationSurface* presentationSurface = *it;
				_presentationSurfaces.Erase(it);
				DefaultAllocator::GetInstance().Delete(presentationSurface);
				return;
			}
		}
	}

	PresentationSurface* RhiDevice::FindPresentationSurface(window::Window* window) const
	{
		for (PresentationSurface* presentationSurface : _presentationSurfaces)
		{
			if (presentationSurface->GetWindow() == window)
			{
				return presentationSurface;
			}
		}
		return nullptr;
	}

	/// @brief Releases what the GPU is done with: what was released is kept until the submissions that may use it are done, whatever the frame
	void RhiDevice::BeginFrame()
	{
		FlushDeferredDeletions(_frameIndex);
	}

	void RhiDevice::EndFrame()
	{
		++_frameCount;
		_frameIndex = _frameCount % _frameInFlight;
	}

	uint32_t RhiDevice::GetFrameIndex() const
	{
		return _frameIndex;
	}

	uint32_t RhiDevice::GetFrameInFlightCount() const
	{
		return _frameInFlight;
	}
}
