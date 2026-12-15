#include <gtest/gtest.h>

#include "RenderTestHelpers.hpp"

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Stream/MemoryStream.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/GameSystems/Resource/ResourceContainer.hpp>
#include <HodEngine/GameSystems/Resource/ResourceManager.hpp>
#include <HodEngine/GameSystems/Resource/ResourceVariant.hpp>
#include <HodEngine/Math/Matrix4.hpp>
#include <HodEngine/Math/Rect.hpp>
#include <HodEngine/Renderer/BuiltinMaterialManager.hpp>
#include <HodEngine/Renderer/FrameResources.hpp>
#include <HodEngine/Renderer/MaterialInstance.hpp>
#include <HodEngine/Renderer/ReadbackRenderTarget.hpp>
#include <HodEngine/Renderer/RenderCommand/RenderCommandMesh.hpp>
#include <HodEngine/Renderer/Renderer.hpp>
#include <HodEngine/Renderer/RenderView.hpp>
#include <HodEngine/Renderer/Resource/TextureResource.hpp>
#include <HodEngine/RHI/RhiDevice.hpp>

#include <filesystem>
#include <memory>

namespace hod
{
	/// @brief Texture resources as cooked, loaded by the ResourceManager
	class ReleasedResourceTest : public OutputCheckedTest
	{
	protected:
		void SetUp() override
		{
			OutputCheckedTest::SetUp();
			_ownsFileSystem = FileSystem::GetInstance() == nullptr;
			if (_ownsFileSystem)
			{
				ASSERT_TRUE(FileSystem::CreateInstance()->Init());
			}
			_directory = FileSystem::GetTemporaryPath() / "HodReleasedResourceTests";
			std::filesystem::remove_all(_directory.GetString().CStr());
			ASSERT_TRUE(FileSystem::GetInstance()->CreateDirectories(_directory / ResourceVariant::UnlocalizedName));
			ResourceManager::CreateInstance()->SetResourceDirectory(_directory);
			ResourceManager::GetInstance()->SetReleaseDelay(0);
			ResourceManager::GetInstance()->StartDeferringDeletions(); // As in the application's loop
			ASSERT_TRUE(_renderTarget.Init(DefaultTargetSize, DefaultTargetSize));
		}

		void TearDown() override
		{
			RhiDevice::GetInstance()->WaitIdle();
			_renderTarget.Clear();
			ResourceManager::DestroyInstance();
			std::filesystem::remove_all(_directory.GetString().CStr());
			if (_ownsFileSystem)
			{
				FileSystem::DestroyInstance();
			}
			OutputCheckedTest::TearDown();
		}

		/// @brief A texture of one pixel, cooked then loaded
		std::shared_ptr<TextureResource> LoadTexture(const uint8_t (&pixel)[4])
		{
			const uint16_t   size = 1;
			const FilterMode filterMode = FilterMode::Nearest;
			const WrapMode   wrapMode = WrapMode::Clamp;
			const uint8_t    mipLevelCount = 1;
			MemoryStream     info;
			info.Write(&size, sizeof(size));
			info.Write(&size, sizeof(size));
			info.Write(&filterMode, sizeof(filterMode));
			info.Write(&wrapMode, sizeof(wrapMode));
			info.Write(&mipLevelCount, sizeof(mipLevelCount));
			MemoryStream pixels;
			pixels.Write(pixel, sizeof(pixel));

			ResourceContainer container;
			container.SetDataBlock("Info", info, false);
			container.SetDataBlock("Pixels", pixels, false);
			const UID uid = UID::GenerateUID();
			EXPECT_TRUE(container.Save(_directory / ResourceVariant::UnlocalizedName / (uid.ToString() + ".res"), _directory));
			return ResourceManager::GetInstance()->GetResource<TextureResource>(uid);
		}

		Path                 _directory;
		bool                 _ownsFileSystem = false;
		ReadbackRenderTarget _renderTarget;
	};

	// As in the application's loop: what uses a texture is destroyed once drawn in the frame (an entity deleted in the editor, its viewport drawn
	// before): the texture is still there when the frame is executed
	TEST_F(ReleasedResourceTest, TextureReleasedOnceDrawn)
	{
		std::shared_ptr<TextureResource> texture = LoadTexture({0, 255, 0, 255});
		ASSERT_NE(texture, nullptr);
		std::weak_ptr<TextureResource> weakTexture = texture;

		Renderer::GetInstance()->AcquireNextFrame();

		FrameResources& frameResources = Renderer::GetInstance()->GetCurrentFrameResources();
		RenderView*     renderView = frameResources.CreateRenderView();
		renderView->Init();
		renderView->Prepare(_renderTarget.GetRenderTarget(), nullptr);
		renderView->SetupCamera(Matrix4::OrthogonalProjection(-1.0f, 1.0f, -1.0f, 1.0f, -1024.0f, 1024.0f), Matrix4::Identity,
		                        Rect {Vector2::Zero, Vector2((float)DefaultTargetSize, (float)DefaultTargetSize)});
		Texture* frameTexture = _renderTarget.GetColorTexture();

		MaterialInstance* materialInstance =
			MaterialInstance::Create(BuiltinMaterialManager::GetInstance()->GetBuiltinMaterial(BuiltinMaterialManager::BuiltinMaterial::P2fT2f_Texture_Unlit));
		materialInstance->SetTexture("image", texture->GetTexture());
		materialInstance->SetVec4("ubo.color", ToVector4(White));
		const Vector2  positions[] = {Vector2(-1.0f, 1.0f), Vector2(1.0f, 1.0f), Vector2(-1.0f, -1.0f), Vector2(1.0f, -1.0f)};
		const Vector2  uvs[] = {Vector2(0.0f, 0.0f), Vector2(1.0f, 0.0f), Vector2(0.0f, 1.0f), Vector2(1.0f, 1.0f)};
		const uint16_t indices[] = {0, 1, 2, 2, 1, 3};
		renderView->PushRenderCommand(
			DefaultAllocator::GetInstance().New<RenderCommandMesh>(positions, uvs, nullptr, 4u, indices, 6u, Matrix4::Identity, materialInstance, 0u));

		frameResources.DeleteAfter(materialInstance);
		texture.reset();
		EXPECT_TRUE(weakTexture.expired());

		Renderer::GetInstance()->Render();
		ResourceManager::GetInstance()->EndFrame(); // Deleted there: the GPU may still draw with it, the RHI keeps what it uses
		RhiDevice::GetInstance()->WaitIdle();
		EXPECT_TRUE(ColorNear(frameTexture->ReadPixel(Vector2(DefaultTargetSize * 0.5f, DefaultTargetSize * 0.5f)), Green));
	}
}
