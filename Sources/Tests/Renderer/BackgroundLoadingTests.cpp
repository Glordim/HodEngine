#include <gtest/gtest.h>

#include "RenderTestHelpers.hpp"

#include <Tests/Game/BlockedLoadingThreads.hpp>
#include <Tests/Game/CookedResources.hpp>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Output/OutputBucket.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/Stream/MemoryStream.hpp>
#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/GameSystems/Resource/ResourceManager.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>
#include <HodEngine/Math/Matrix4.hpp>
#include <HodEngine/Math/Rect.hpp>
#include <HodEngine/Renderer/BuiltinMaterialManager.hpp>
#include <HodEngine/Renderer/FrameResources.hpp>
#include <HodEngine/Renderer/MaterialInstance.hpp>
#include <HodEngine/Renderer/ReadbackRenderTarget.hpp>
#include <HodEngine/Renderer/RenderCommand/RenderCommandMesh.hpp>
#include <HodEngine/Renderer/Renderer.hpp>
#include <HodEngine/Renderer/RenderView.hpp>
#include <HodEngine/Renderer/Resource/MaterialInstanceResource.hpp>
#include <HodEngine/Renderer/Resource/TextureResource.hpp>
#include <HodEngine/RendererComponents/Components/Primitive/BoxComponent.hpp>
#include <HodEngine/RendererComponents/Components/TextureRendererComponent.hpp>
#include <HodEngine/RHI/RhiDevice.hpp>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>

namespace hod::background_loading_tests
{
	/// @brief A texture resource whose loading gives what the validation reports to the test: it goes to the thread making the call
	class CheckedTextureResource : public TextureResource
	{
		REFLECTED_CLASS(CheckedTextureResource, TextureResource)

	public:
		bool Initialize(const ResourceContainer& resourceContainer) override
		{
			OutputBucket outputs;
			OutputService::PushBucket(outputs);
			const bool loaded = TextureResource::Initialize(resourceContainer);
			OutputService::PopBucket();

			std::scoped_lock lock(_mutex);
			for (const Output& output : outputs.GetOutputs())
			{
				if (_firstIssue.empty() && (output.GetType() == Output::Type::Error || output.GetType() == Output::Type::Warning))
				{
					_firstIssue = output.GetContent().CStr();
				}
			}
			return loaded;
		}

		static inline std::mutex  _mutex;
		static inline std::string _firstIssue;
	};

	DESCRIBE_REFLECTED_CLASS(CheckedTextureResource) {}

	class RendererBackgroundLoadingTest : public OutputCheckedTest
	{
	protected:
		void SetUp() override
		{
			OutputCheckedTest::SetUp();
			CheckedTextureResource::_firstIssue.clear();
			ResourceManager::GetInstance()->SetReleaseDelay(0);
			ResourceManager::GetInstance()->StartDeferringDeletions();
			ASSERT_TRUE(_renderTarget.Init(DefaultTargetSize, DefaultTargetSize));
		}

		void TearDown() override
		{
			RhiDevice::GetInstance()->WaitIdle();
			_renderTarget.Clear();
			ResourceManager::GetInstance()->StopDeferringDeletions();
			EXPECT_EQ(CheckedTextureResource::_firstIssue, "");
			OutputCheckedTest::TearDown();
		}

		UID CookTexture(uint16_t size, const uint8_t (&color)[4])
		{
			const FilterMode filterMode = FilterMode::Nearest;
			const WrapMode   wrapMode = WrapMode::Clamp;
			const uint8_t    mipLevelCount = 1;
			MemoryStream     info;
			info.Write(&size, sizeof(size));
			info.Write(&size, sizeof(size));
			info.Write(&filterMode, sizeof(filterMode));
			info.Write(&wrapMode, sizeof(wrapMode));
			info.Write(&mipLevelCount, sizeof(mipLevelCount));
			Vector<uint8_t> data;
			data.Resize(size * size * 4u);
			for (uint32_t index = 0; index < data.Size(); ++index)
			{
				data[index] = color[index % 4];
			}
			MemoryStream pixels;
			pixels.Write(data.Data(), data.Size());

			ResourceContainer container;
			container.SetDataBlock("Info", info, false);
			container.SetDataBlock("Pixels", pixels, false);
			return _resources.Save(container);
		}

		/// @brief A frame as the application's, drawing this texture over the whole target
		/// @return What it draws into, read back once the GPU is done with it
		Texture* DrawFrame(Texture* texture)
		{
			Renderer::GetInstance()->AcquireNextFrame();
			Texture* frameTexture = _renderTarget.GetColorTexture();

			FrameResources& frameResources = Renderer::GetInstance()->GetCurrentFrameResources();
			RenderView*     renderView = frameResources.CreateRenderView();
			renderView->Init();
			renderView->Prepare(_renderTarget.GetRenderTarget(), nullptr);
			renderView->SetupCamera(Matrix4::OrthogonalProjection(-1.0f, 1.0f, -1.0f, 1.0f, -1024.0f, 1024.0f), Matrix4::Identity,
			                        Rect {Vector2::Zero, Vector2((float)DefaultTargetSize, (float)DefaultTargetSize)});

			MaterialInstance* materialInstance =
				MaterialInstance::Create(BuiltinMaterialManager::GetInstance()->GetBuiltinMaterial(BuiltinMaterialManager::BuiltinMaterial::P2fT2f_Texture_Unlit));
			materialInstance->SetTexture("image", texture);
			materialInstance->SetVec4("ubo.color", ToVector4(White));
			const Vector2  positions[] = {Vector2(-1.0f, 1.0f), Vector2(1.0f, 1.0f), Vector2(-1.0f, -1.0f), Vector2(1.0f, -1.0f)};
			const Vector2  uvs[] = {Vector2(0.0f, 0.0f), Vector2(1.0f, 0.0f), Vector2(0.0f, 1.0f), Vector2(1.0f, 1.0f)};
			const uint16_t indices[] = {0, 1, 2, 2, 1, 3};
			renderView->PushRenderCommand(
				DefaultAllocator::GetInstance().New<RenderCommandMesh>(positions, uvs, nullptr, 4u, indices, 6u, Matrix4::Identity, materialInstance, 0u));
			frameResources.DeleteAfter(materialInstance);

			Renderer::GetInstance()->Render();
			ResourceManager::GetInstance()->EndFrame();
			return frameTexture;
		}

		/// @brief The color at the center of what a frame drew into
		static bool IsDrawn(Texture* frameTexture, const Color& color)
		{
			RhiDevice::GetInstance()->WaitIdle();
			return ColorNear(frameTexture->ReadPixel(Vector2(DefaultTargetSize * 0.5f, DefaultTargetSize * 0.5f)), color);
		}

		CookedResources      _resources; // Before what references them
		ReadbackRenderTarget _renderTarget;
	};

	// Textures read, built and filled by the loading threads while the frames draw another one, each drawn as soon as it is there
	TEST_F(RendererBackgroundLoadingTest, TexturesPreloadedWhileTheFramesAreDrawn)
	{
		SoftResourceRef<CheckedTextureResource> shown;
		shown.SetUid(CookTexture(4, {255, 0, 0, 255}));
		ASSERT_NE(shown.GetResource(), nullptr);

		Vector<SoftResourceRef<CheckedTextureResource>> preloaded;
		for (uint32_t index = 0; index < 24; ++index)
		{
			preloaded.EmplaceBack().SetUid(CookTexture(512, {0, 255, 0, 255}));
		}
		for (const SoftResourceRef<CheckedTextureResource>& texture : preloaded)
		{
			texture.Preload();
		}

		Vector<bool> drawn;
		drawn.Resize(preloaded.Size(), false);
		uint32_t   drawnCount = 0;
		const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(30);
		while (drawnCount < preloaded.Size() && std::chrono::steady_clock::now() < end)
		{
			EXPECT_TRUE(IsDrawn(DrawFrame(shown.GetResource()->GetTexture()), Red));
			for (uint32_t index = 0; index < preloaded.Size(); ++index)
			{
				if (drawn[index] == false && preloaded[index].IsLoaded())
				{
					EXPECT_TRUE(IsDrawn(DrawFrame(preloaded[index].GetResource()->GetTexture()), Green));
					preloaded[index].Release();
					drawn[index] = true;
					++drawnCount;
					break;
				}
			}
		}
		EXPECT_EQ(drawnCount, preloaded.Size());
	}

	// Read by a loading thread (its prefab preloaded): a component doesn't touch its material, another thread may be drawing with it. Told by its loading:
	// nothing to find here, it would be an error
	TEST_F(RendererBackgroundLoadingTest, MaterialLeftAloneByComponentsRead)
	{
		ResourceRef<MaterialInstanceResource> missing;
		Document                              document;
		Serializer::Serialize(UID::GenerateUID(), document.GetRootNode().AddChild("_uid"));
		ASSERT_TRUE(Serializer::Deserialize(missing, document.GetRootNode()));

		TextureRendererComponent* textureRenderer = TextureRendererComponent::GetReflectionDescriptor().CreateInstance<TextureRendererComponent>();
		textureRenderer->SetMaterialInstanceResource(missing);
		EXPECT_EQ(textureRenderer->GetMaterialInstance(), nullptr);
		TextureRendererComponent::GetReflectionDescriptor().DeleteInstance(textureRenderer);

		BoxComponent* box = BoxComponent::GetReflectionDescriptor().CreateInstance<BoxComponent>();
		box->SetMaterialInstanceResource(missing);
		EXPECT_EQ(box->GetMaterialInstance(), nullptr);
		BoxComponent::GetReflectionDescriptor().DeleteInstance(box);
	}
}
