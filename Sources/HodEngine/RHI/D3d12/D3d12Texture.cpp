#include "HodEngine/RHI/Pch.hpp"
#include "HodEngine/RHI/D3d12/D3d12Texture.hpp"

#include "HodEngine/RHI/D3d12/D3d12CommandBuffer.hpp"
#include "HodEngine/RHI/D3d12/D3d12RhiDevice.hpp"

#include <HodEngine/Core/Math.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/StaticArray.hpp>

#include <cstring>

#include <HodEngine/Math/Vector2.hpp>

namespace hod::inline rhi
{
	namespace
	{
		constexpr uint32_t ColorPixelSize = 4; // the color RenderTarget textures, the only ones read back
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	D3d12Texture::D3d12Texture()
	: Texture()
	{
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	D3d12Texture::~D3d12Texture()
	{
		Release();
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	void D3d12Texture::Release()
	{
		D3d12RhiDevice* rhiDevice = D3d12RhiDevice::GetInstance();

		if (_renderTargetViewIndex != D3d12DescriptorHeap::InvalidIndex)
		{
			rhiDevice->DeferFree(rhiDevice->GetRenderTargetViewHeap(), _renderTargetViewIndex);
			_renderTargetViewIndex = D3d12DescriptorHeap::InvalidIndex;
		}

		if (_depthStencilViewIndex != D3d12DescriptorHeap::InvalidIndex)
		{
			rhiDevice->DeferFree(rhiDevice->GetDepthStencilViewHeap(), _depthStencilViewIndex);
			_depthStencilViewIndex = D3d12DescriptorHeap::InvalidIndex;
		}

		if (_readbackBuffer != nullptr)
		{
			D3D12_RANGE writtenRange = {0, 0}; // only read
			_readbackBuffer->Unmap(0, &writtenRange);
			rhiDevice->DeferRelease(std::move(_readbackBuffer));
			_readbackBuffer = nullptr;
		}
		_readbackMappedData = nullptr;
		_readbackReady = false;

		if (_resource != nullptr)
		{
			rhiDevice->DeferRelease(std::move(_resource));
			_resource = nullptr;
		}
	}

	/// @brief
	/// @param format
	/// @return
	DXGI_FORMAT D3d12Texture::ToDxgiFormat(PixelFormat format)
	{
		switch (format)
		{
			case PixelFormat::R8G8B8A8_UNorm: return DXGI_FORMAT_R8G8B8A8_UNORM;
			case PixelFormat::D16_UNorm: return DXGI_FORMAT_D16_UNORM;
			case PixelFormat::R8_UNorm: return DXGI_FORMAT_R8_UNORM;
			default: return DXGI_FORMAT_UNKNOWN;
		}
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	ID3D12Resource* D3d12Texture::GetResource() const
	{
		return _resource.Get();
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	D3D12_CPU_DESCRIPTOR_HANDLE D3d12Texture::GetRenderTargetView() const
	{
		return D3d12RhiDevice::GetInstance()->GetRenderTargetViewHeap().GetCpuHandle(_renderTargetViewIndex);
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	D3D12_CPU_DESCRIPTOR_HANDLE D3d12Texture::GetDepthStencilView() const
	{
		return D3d12RhiDevice::GetInstance()->GetDepthStencilViewHeap().GetCpuHandle(_depthStencilViewIndex);
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	void D3d12Texture::Transition(ID3D12GraphicsCommandList* commandList, D3D12_RESOURCE_STATES state)
	{
		if (_state == state)
		{
			return;
		}

		D3D12_RESOURCE_BARRIER barrier = {};
		barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		barrier.Transition.pResource = _resource.Get();
		barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
		barrier.Transition.StateBefore = _state;
		barrier.Transition.StateAfter = state;
		commandList->ResourceBarrier(1, &barrier);

		_state = state;
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	bool D3d12Texture::CreateResource(const CreateInfo& createInfo, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state)
	{
		D3D12_HEAP_PROPERTIES heapProperties = {};
		heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;

		D3D12_RESOURCE_DESC resourceDesc = {};
		resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		resourceDesc.Width = createInfo._width;
		resourceDesc.Height = createInfo._height;
		resourceDesc.DepthOrArraySize = 1;
		resourceDesc.MipLevels = (UINT16)createInfo._mipLevelCount;
		resourceDesc.Format = ToDxgiFormat(createInfo._format);
		resourceDesc.SampleDesc.Count = 1;
		resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
		resourceDesc.Flags = flags;

		ID3D12Device* device = D3d12RhiDevice::GetInstance()->GetDevice();
		if (FAILED(device->CreateCommittedResource(&heapProperties, D3D12_HEAP_FLAG_NONE, &resourceDesc, state, nullptr, IID_PPV_ARGS(&_resource))))
		{
			OUTPUT_ERROR("D3d12: Unable to create image!");
			return false;
		}

		_state = state;
		return true;
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	bool D3d12Texture::CreateReadbackBuffer()
	{
		ID3D12Device* device = D3d12RhiDevice::GetInstance()->GetDevice();

		D3D12_RESOURCE_DESC textureDesc = _resource->GetDesc();
		UINT64              readbackSize = 0;
		device->GetCopyableFootprints(&textureDesc, 0, 1, 0, &_readbackFootprint, nullptr, nullptr, &readbackSize);

		D3D12_HEAP_PROPERTIES heapProperties = {};
		heapProperties.Type = D3D12_HEAP_TYPE_READBACK;

		D3D12_RESOURCE_DESC bufferDesc = {};
		bufferDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
		bufferDesc.Width = readbackSize;
		bufferDesc.Height = 1;
		bufferDesc.DepthOrArraySize = 1;
		bufferDesc.MipLevels = 1;
		bufferDesc.Format = DXGI_FORMAT_UNKNOWN;
		bufferDesc.SampleDesc.Count = 1;
		bufferDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

		if (FAILED(device->CreateCommittedResource(&heapProperties, D3D12_HEAP_FLAG_NONE, &bufferDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&_readbackBuffer))))
		{
			OUTPUT_ERROR("D3d12: Texture, unable to create readback buffer");
			return false;
		}

		if (FAILED(_readbackBuffer->Map(0, nullptr, &_readbackMappedData)))
		{
			OUTPUT_ERROR("D3d12: Texture, unable to map readback buffer");
			_readbackBuffer.Reset();
			_readbackMappedData = nullptr;
			return false;
		}

		return true;
	}

	/// @brief An upload buffer, mapped, for the upload commands to copy from
	/// @param size
	/// @param uploadBuffer released by the UploadScope recording the copy (UploadScope::ReleaseAfterUploads)
	/// @param data
	/// @return
	bool D3d12Texture::CreateUploadBuffer(UINT64 size, ComPtr<ID3D12Resource>& uploadBuffer, void*& data)
	{
		D3D12_HEAP_PROPERTIES heapProperties = {};
		heapProperties.Type = D3D12_HEAP_TYPE_UPLOAD;

		D3D12_RESOURCE_DESC bufferDesc = {};
		bufferDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
		bufferDesc.Width = size;
		bufferDesc.Height = 1;
		bufferDesc.DepthOrArraySize = 1;
		bufferDesc.MipLevels = 1;
		bufferDesc.Format = DXGI_FORMAT_UNKNOWN;
		bufferDesc.SampleDesc.Count = 1;
		bufferDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

		ID3D12Device* device = D3d12RhiDevice::GetInstance()->GetDevice();
		if (FAILED(device->CreateCommittedResource(&heapProperties, D3D12_HEAP_FLAG_NONE, &bufferDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&uploadBuffer))))
		{
			OUTPUT_ERROR("D3d12: Texture, unable to create upload buffer");
			return false;
		}

		D3D12_RANGE readRange = {0, 0};
		if (FAILED(uploadBuffer->Map(0, &readRange, &data)))
		{
			OUTPUT_ERROR("D3d12: Texture, unable to map memory");
			uploadBuffer.Reset();
			return false;
		}

		return true;
	}

	/// @brief The resource is created in the state it stays in: a depth one in the one drawing into it takes, a color one in ShaderResourceState,
	/// a CopyDst one in the one of the upload commands that fill it.
	/// @param createInfo
	/// @param pixels
	/// @return
	bool D3d12Texture::BuildResource(const CreateInfo& createInfo, const uint8_t* pixels)
	{
		Release(); // A texture built again: the previous resource is kept until the GPU is done with it

		D3d12RhiDevice* rhiDevice = D3d12RhiDevice::GetInstance();
		ID3D12Device*   device = rhiDevice->GetDevice();

		const bool depth = IsDepthFormat(createInfo._format);
		const bool renderTarget = (createInfo._usage & TextureUsage::RenderTarget) != TextureUsage::None;
		const bool copyDst = (createInfo._usage & TextureUsage::CopyDst) != TextureUsage::None;

		D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_NONE;
		if (renderTarget)
		{
			flags |= depth ? D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL : D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
		}
		if ((createInfo._usage & TextureUsage::Sampled) == TextureUsage::None)
		{
			flags |= D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;
		}

		D3D12_RESOURCE_STATES state = ShaderResourceState;
		if (depth)
		{
			state = D3D12_RESOURCE_STATE_DEPTH_WRITE;
		}
		else if (copyDst)
		{
			state = D3D12_RESOURCE_STATE_COPY_DEST;
		}

		if (CreateResource(createInfo, flags, state) == false)
		{
			return false;
		}

		if (renderTarget && depth)
		{
			_depthStencilViewIndex = rhiDevice->GetDepthStencilViewHeap().Allocate();
			if (_depthStencilViewIndex == D3d12DescriptorHeap::InvalidIndex)
			{
				OUTPUT_ERROR("D3d12: Texture, the depth stencil view heap is full");
				Release();
				return false;
			}
			device->CreateDepthStencilView(_resource.Get(), nullptr, GetDepthStencilView());
		}
		else if (renderTarget)
		{
			_renderTargetViewIndex = rhiDevice->GetRenderTargetViewHeap().Allocate();
			if (_renderTargetViewIndex == D3d12DescriptorHeap::InvalidIndex)
			{
				OUTPUT_ERROR("D3d12: Texture, the render target view heap is full");
				Release();
				return false;
			}
			device->CreateRenderTargetView(_resource.Get(), nullptr, GetRenderTargetView());
		}

		// Readback goes through a separate persistently-mapped buffer
		if ((createInfo._usage & TextureUsage::Readback) != TextureUsage::None && CreateReadbackBuffer() == false)
		{
			Release();
			return false;
		}

		if (copyDst == false)
		{
			return true;
		}

		// Filled before the upload commands are held: it may be big, they are recorded by one thread at a time
		ComPtr<ID3D12Resource>                                                uploadBuffer;
		StaticArray<D3D12_PLACED_SUBRESOURCE_FOOTPRINT, D3D12_REQ_MIP_LEVELS> uploadFootprints = {}; // one per level

		if (pixels != nullptr)
		{
			D3D12_RESOURCE_DESC textureDesc = _resource->GetDesc();
			UINT64              uploadSize = 0;
			device->GetCopyableFootprints(&textureDesc, 0, createInfo._mipLevelCount, 0, uploadFootprints.Data(), nullptr, nullptr, &uploadSize);

			void* data = nullptr;
			if (CreateUploadBuffer(uploadSize, uploadBuffer, data) == false)
			{
				Release();
				return false;
			}

			// The rows of the upload buffer are further apart than the ones given, and each level is aligned
			const uint32_t pixelByteSize = GetPixelByteSize(createInfo._format);
			const uint8_t* mipPixels = pixels;
			for (uint32_t mipLevel = 0; mipLevel < createInfo._mipLevelCount; ++mipLevel)
			{
				const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& uploadFootprint = uploadFootprints[mipLevel];
				const uint32_t                            mipHeight = ComputeMipSize(createInfo._height, mipLevel);
				const uint32_t                            rowSize = ComputeMipSize(createInfo._width, mipLevel) * pixelByteSize;
				for (uint32_t row = 0; row < mipHeight; ++row)
				{
					std::memcpy(static_cast<uint8_t*>(data) + uploadFootprint.Offset + (size_t)row * uploadFootprint.Footprint.RowPitch, mipPixels + (size_t)row * rowSize,
					            rowSize);
				}
				mipPixels += (size_t)mipHeight * rowSize;
			}
			uploadBuffer->Unmap(0, nullptr);
		}

		// Filled by the upload commands, which the CPU does not wait for: before what is submitted next draws with it.
		// Pending, they make what is released kept until they are done, the upload buffer included.
		D3d12RhiDevice::UploadScope uploads(*rhiDevice);
		ID3D12GraphicsCommandList*  commandList = uploads.GetCommandList();
		if (commandList == nullptr)
		{
			Release();
			return false;
		}

		if (uploadBuffer != nullptr)
		{
			for (uint32_t mipLevel = 0; mipLevel < createInfo._mipLevelCount; ++mipLevel)
			{
				D3D12_TEXTURE_COPY_LOCATION destination = {};
				destination.pResource = _resource.Get();
				destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
				destination.SubresourceIndex = mipLevel;

				D3D12_TEXTURE_COPY_LOCATION source = {};
				source.pResource = uploadBuffer.Get();
				source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
				source.PlacedFootprint = uploadFootprints[mipLevel];

				commandList->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
			}
		}

		Transition(commandList, ShaderResourceState);

		if (uploadBuffer != nullptr)
		{
			uploads.ReleaseAfterUploads(std::move(uploadBuffer));
		}
		return true;
	}

	/// @brief The region is copied by the upload commands, between two transitions: the draws submitted before are done with the texture first
	/// @param x
	/// @param y
	/// @param width
	/// @param height
	/// @param pixels
	/// @param mipLevel
	/// @return
	bool D3d12Texture::UploadRegion(uint32_t x, uint32_t y, uint32_t width, uint32_t height, const uint8_t* pixels, uint32_t mipLevel)
	{
		D3d12RhiDevice* rhiDevice = D3d12RhiDevice::GetInstance();

		// The footprint of a texture of the size of the region: its rows aligned as a copy needs them
		D3D12_RESOURCE_DESC regionDesc = _resource->GetDesc();
		regionDesc.Width = width;
		regionDesc.Height = height;
		regionDesc.MipLevels = 1;

		D3D12_PLACED_SUBRESOURCE_FOOTPRINT uploadFootprint = {};
		UINT64                             uploadSize = 0;
		rhiDevice->GetDevice()->GetCopyableFootprints(&regionDesc, 0, 1, 0, &uploadFootprint, nullptr, nullptr, &uploadSize);

		ComPtr<ID3D12Resource> uploadBuffer;
		void*                  data = nullptr;
		if (CreateUploadBuffer(uploadSize, uploadBuffer, data) == false)
		{
			return false;
		}

		const uint32_t rowSize = width * GetPixelByteSize(GetFormat());
		for (uint32_t row = 0; row < height; ++row)
		{
			std::memcpy(static_cast<uint8_t*>(data) + uploadFootprint.Offset + (size_t)row * uploadFootprint.Footprint.RowPitch, pixels + (size_t)row * rowSize, rowSize);
		}
		uploadBuffer->Unmap(0, nullptr);

		// Held once the upload buffer is filled: the upload commands are recorded by one thread at a time
		D3d12RhiDevice::UploadScope uploads(*rhiDevice);
		ID3D12GraphicsCommandList*  commandList = uploads.GetCommandList();
		if (commandList == nullptr)
		{
			return false;
		}

		D3D12_TEXTURE_COPY_LOCATION destination = {};
		destination.pResource = _resource.Get();
		destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
		destination.SubresourceIndex = mipLevel;

		D3D12_TEXTURE_COPY_LOCATION source = {};
		source.pResource = uploadBuffer.Get();
		source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
		source.PlacedFootprint = uploadFootprint;

		Transition(commandList, D3D12_RESOURCE_STATE_COPY_DEST);
		commandList->CopyTextureRegion(&destination, x, y, 0, &source, nullptr);
		Transition(commandList, ShaderResourceState);

		uploads.ReleaseAfterUploads(std::move(uploadBuffer));
		return true;
	}

	/// @brief
	/// @param position
	/// @return
	Color D3d12Texture::ReadPixel(const Vector2& position) const
	{
		if (position.GetX() < 0 || position.GetX() >= (float)GetWidth() || position.GetY() < 0 || position.GetY() >= (float)GetHeight())
		{
			return Color(0.0f, 0.0f, 0.0f, 0.0f);
		}

		if (_readbackReady == false)
		{
			return Color(0.0f, 0.0f, 0.0f, 0.0f);
		}

		const uint8_t* pixelData = static_cast<const uint8_t*>(_readbackMappedData) + _readbackFootprint.Offset + (size_t)position.GetY() * _readbackFootprint.Footprint.RowPitch +
		                           (size_t)position.GetX() * ColorPixelSize;

		return Color(((float)pixelData[0]) / 255.0f, ((float)pixelData[1]) / 255.0f, ((float)pixelData[2]) / 255.0f, ((float)pixelData[3]) / 255.0f);
	}

	/// @brief Records, into commandBuffer, a copy of this texture's current content into its
	/// persistently-mapped readback buffer, so a later ReadPixel() call can read it back for free.
	/// No-op if this texture is not a Readback one.
	/// @param commandBuffer
	void D3d12Texture::CaptureReadback(CommandBuffer* commandBuffer)
	{
		if (_readbackBuffer == nullptr)
		{
			return;
		}

		ID3D12GraphicsCommandList* commandList = static_cast<D3d12CommandBuffer*>(commandBuffer)->GetCommandList();

		D3D12_TEXTURE_COPY_LOCATION destination = {};
		destination.pResource = _readbackBuffer.Get();
		destination.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
		destination.PlacedFootprint = _readbackFootprint;

		D3D12_TEXTURE_COPY_LOCATION source = {};
		source.pResource = _resource.Get();
		source.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
		source.SubresourceIndex = 0;

		Transition(commandList, D3D12_RESOURCE_STATE_COPY_SOURCE);
		commandList->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
		Transition(commandList, ShaderResourceState);

		_readbackReady = true;
	}
}
