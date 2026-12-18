#include <gtest/gtest.h>

#include "RenderTestHelpers.hpp"

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Output/OutputBucket.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/Math/Matrix4.hpp>
#include <HodEngine/Math/Rect.hpp>
#include <HodEngine/Renderer/BuiltinMaterialManager.hpp>
#include <HodEngine/Renderer/FrameResources.hpp>
#include <HodEngine/Renderer/MaterialInstance.hpp>
#include <HodEngine/Renderer/ReadbackRenderTarget.hpp>
#include <HodEngine/Renderer/RenderCommand/RenderCommandMesh.hpp>
#include <HodEngine/Renderer/Renderer.hpp>
#include <HodEngine/Renderer/RenderView.hpp>
#include <HodEngine/RHI/RhiDevice.hpp>
#include <HodEngine/RHI/Sampler.hpp>
#include <HodEngine/RHI/Texture.hpp>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace hod
{
	/// @brief Work done on another thread, with its own outputs: what the validation reports about a call goes to the thread making it
	class Worker
	{
	public:
		explicit Worker(std::function<void()> work)
		: _thread(
			  [this, work]()
			  {
				  OutputService::PushBucket(_outputs);
				  work();
				  OutputService::PopBucket();
			  })
		{
		}

		Worker(const Worker&) = delete;
		Worker& operator=(const Worker&) = delete;

		~Worker()
		{
			if (_thread.joinable())
			{
				_thread.join();
			}
		}

		void Join() { _thread.join(); }

		/// @return Its first error or warning, empty without any. Once joined
		std::string GetFirstIssue() const
		{
			for (const Output& output : _outputs.GetOutputs())
			{
				if (output.GetType() == Output::Type::Error || output.GetType() == Output::Type::Warning)
				{
					return output.GetContent().CStr();
				}
			}
			return "";
		}

	private:
		OutputBucket _outputs; // before the thread using it
		std::thread  _thread;
	};

	/// @brief The RHI used from other threads than the render one, as resources loaded in the background do: what the device shares is locked,
	/// the upload commands are recorded by one thread at a time
	class RhiThreadTest : public OutputCheckedTest
	{
	protected:
		void SetUp() override
		{
			OutputCheckedTest::SetUp();
			ASSERT_TRUE(_renderTarget.Init(DefaultTargetSize, DefaultTargetSize));
		}

		void TearDown() override
		{
			RhiDevice::GetInstance()->WaitIdle();
			_renderTarget.Clear();
			OutputCheckedTest::TearDown();
		}

		/// @brief A texture of one color, filled through the upload commands
		static Texture* BuildTexture(uint32_t size, const uint8_t (&color)[4])
		{
			Vector<uint8_t> pixels;
			pixels.Resize(size * size * 4);
			for (uint32_t index = 0; index < pixels.Size(); ++index)
			{
				pixels[index] = color[index % 4];
			}

			Texture* texture = RhiDevice::GetInstance()->CreateTexture();
			if (texture->Build(TextureCreateInfo(size, size), pixels.Data()) == false)
			{
				DefaultAllocator::GetInstance().Delete(texture);
				return nullptr;
			}
			return texture;
		}

		/// @brief Fills the whole texture with one color, through the upload commands
		static bool Fill(Texture& texture, const uint8_t (&color)[4])
		{
			Vector<uint8_t> pixels;
			pixels.Resize(texture.GetWidth() * texture.GetHeight() * 4);
			for (uint32_t index = 0; index < pixels.Size(); ++index)
			{
				pixels[index] = color[index % 4];
			}
			return texture.UpdateRegion(0, 0, texture.GetWidth(), texture.GetHeight(), pixels.Data());
		}

		/// @brief A frame drawing this texture over the whole target
		/// @return What it draws into, read back once the GPU is done with it
		Texture* DrawFrame(Texture* texture)
		{
			Renderer::GetInstance()->AcquireNextFrame();
			Texture* frameTexture = _renderTarget.GetColorTexture(); // the frame's: one per frame in flight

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
			return frameTexture;
		}

		/// @brief The color at its center, once the GPU is done with the frames
		static Color ReadCenter(const Texture& frameTexture)
		{
			RhiDevice::GetInstance()->WaitIdle();
			return frameTexture.ReadPixel(Vector2(DefaultTargetSize * 0.5f, DefaultTargetSize * 0.5f));
		}

		ReadbackRenderTarget _renderTarget;
	};

	static constexpr uint8_t GreenPixel[4] = {0, 255, 0, 255};
	static constexpr uint8_t RedPixel[4] = {255, 0, 0, 255};
	static constexpr uint8_t BluePixel[4] = {0, 0, 255, 255};

	// Built and filled on another thread, drawn by the render one: its upload commands are submitted ahead of the frame drawing it
	TEST_F(RhiThreadTest, TextureBuiltOnAnotherThreadIsDrawn)
	{
		Texture* texture = nullptr;
		bool     filled = false;
		Worker   worker(
			[&]()
			{
				texture = BuildTexture(4, GreenPixel);
				filled = texture != nullptr && Fill(*texture, RedPixel); // After its first content: recorded after it
			});
		worker.Join();
		EXPECT_EQ(worker.GetFirstIssue(), "");
		ASSERT_NE(texture, nullptr);
		EXPECT_TRUE(filled);

		Texture* frameTexture = DrawFrame(texture);
		EXPECT_TRUE(ColorNear(ReadCenter(*frameTexture), Red));
		DefaultAllocator::GetInstance().Delete(texture);
	}

	// Built, filled and released by several threads while the frames go, samplers wanted meanwhile: what the GPU uses is kept until it is done,
	// a sampler of the same settings is the same for all
	TEST_F(RhiThreadTest, TexturesBuiltAndReleasedByOtherThreadsWhileFramesGo)
	{
		Texture* drawn = BuildTexture(4, BluePixel);
		ASSERT_NE(drawn, nullptr);

		Sampler::CreateInfo sharedSettings;
		sharedSettings._filterMode = FilterMode::Nearest;
		sharedSettings._wrapMode = WrapMode::Repeat;

		std::atomic<bool>                    stop = false;
		std::atomic<uint32_t>                builtCount = 0;
		std::atomic<uint32_t>                failedCount = 0;
		std::atomic<const Sampler*>          sharedSampler = nullptr;
		std::vector<std::unique_ptr<Worker>> workers;
		for (uint32_t workerIndex = 0; workerIndex < 4; ++workerIndex)
		{
			workers.push_back(std::make_unique<Worker>(
				[&, workerIndex]()
				{
					for (uint32_t iteration = 0; stop == false; ++iteration)
					{
						Texture* texture = BuildTexture(8, GreenPixel);
						if (texture == nullptr || Fill(*texture, RedPixel) == false)
						{
							++failedCount;
						}

						Sampler::CreateInfo settings;
						settings._filterMode = (workerIndex % 2 == 0) ? FilterMode::Linear : FilterMode::Nearest;
						settings._wrapMode = (iteration % 2 == 0) ? WrapMode::Clamp : WrapMode::Repeat;
						const Sampler* sampler = RhiDevice::GetInstance()->GetSampler(settings);
						const Sampler* shared = RhiDevice::GetInstance()->GetSampler(sharedSettings);
						const Sampler* expected = nullptr;
						if (sampler == nullptr || shared == nullptr ||
						    (sharedSampler.compare_exchange_strong(expected, shared) == false && expected != shared))
						{
							++failedCount;
						}

						DefaultAllocator::GetInstance().Delete(texture); // At once: the device keeps what the upload commands use
						++builtCount;
					}
				}));
		}

		Texture*   frameTexture = nullptr;
		const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
		while (std::chrono::steady_clock::now() < end)
		{
			frameTexture = DrawFrame(drawn);
		}
		stop = true;
		for (const std::unique_ptr<Worker>& worker : workers)
		{
			worker->Join();
			EXPECT_EQ(worker->GetFirstIssue(), "");
		}

		EXPECT_EQ(failedCount, 0u);
		EXPECT_GT(builtCount, 0u);
		EXPECT_TRUE(ColorNear(ReadCenter(*frameTexture), Blue)); // The frames drawn meanwhile
		DefaultAllocator::GetInstance().Delete(drawn);
	}

	// Wanted by several threads at once before it is built: built once, the same for all
	TEST_F(RhiThreadTest, BuiltinMaterialsBuiltOnceForSeveralThreads)
	{
		// The frames in flight done, their render views with them: nothing uses the builtin materials anymore, they are built again when wanted
		for (uint32_t frame = 0; frame < RhiDevice::GetInstance()->GetFrameInFlightCount(); ++frame)
		{
			Renderer::GetInstance()->AcquireNextFrame();
			Renderer::GetInstance()->Render();
		}
		RhiDevice::GetInstance()->WaitIdle();
		BuiltinMaterialManager::GetInstance()->Clear();

		constexpr BuiltinMaterialManager::BuiltinMaterial kinds[] = {BuiltinMaterialManager::BuiltinMaterial::P2fT2f_Texture_Unlit,
		                                                             BuiltinMaterialManager::BuiltinMaterial::P2f_Unlit_Line,
		                                                             BuiltinMaterialManager::BuiltinMaterial::P2fC4f_Unlit_Fill_Triangle};
		constexpr uint32_t                                workerCount = 8;
		const Material*                                   materials[workerCount][3] = {};
		const MaterialInstance*                           instances[workerCount][3] = {};
		std::vector<std::unique_ptr<Worker>>              workers;
		for (uint32_t workerIndex = 0; workerIndex < workerCount; ++workerIndex)
		{
			workers.push_back(std::make_unique<Worker>(
				[&, workerIndex]()
				{
					for (uint32_t kindIndex = 0; kindIndex < 3; ++kindIndex)
					{
						// In another order on each thread
						const uint32_t kind = (kindIndex + workerIndex) % 3;
						materials[workerIndex][kind] = BuiltinMaterialManager::GetInstance()->GetBuiltinMaterial(kinds[kind]);
						instances[workerIndex][kind] = BuiltinMaterialManager::GetInstance()->GetBuiltinMaterialDefaultInstance(kinds[kind]);
					}
				}));
		}
		for (const std::unique_ptr<Worker>& worker : workers)
		{
			worker->Join();
			EXPECT_EQ(worker->GetFirstIssue(), "");
		}

		for (uint32_t kind = 0; kind < 3; ++kind)
		{
			ASSERT_NE(materials[0][kind], nullptr);
			ASSERT_NE(instances[0][kind], nullptr);
			for (uint32_t workerIndex = 1; workerIndex < workerCount; ++workerIndex)
			{
				EXPECT_EQ(materials[workerIndex][kind], materials[0][kind]);
				EXPECT_EQ(instances[workerIndex][kind], instances[0][kind]);
			}
		}
	}
}
