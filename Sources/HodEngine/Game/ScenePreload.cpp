#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/ScenePreload.hpp"

#include "HodEngine/Game/Scene.hpp"
#include "HodEngine/Game/SceneResource.hpp"

#include <HodEngine/Core/Math.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/GameSystems/Job/BackgroundScheduler.hpp>
#include <HodEngine/GameSystems/Resource/ResourceManager.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>

namespace hod::inline game
{
	/// @brief
	ScenePreload::ScenePreload() = default;

	/// @brief
	ScenePreload::~ScenePreload()
	{
		Cancel();
		WaitForJob();
		Delete(_scene); // Ready and not taken: dropped by Cancel already
	}

	/// @brief
	/// @param scene
	void ScenePreload::Start(const SoftResourceRef<SceneResource>& scene)
	{
		const UID& uid = scene.GetUid();
		if (uid == _uid)
		{
			State state = State::Canceled;
			if (_state.compare_exchange_strong(state, State::Preparing))
			{
				return; // Wanted again before its preparation is over: it goes on
			}
			if (state == State::Preparing || state == State::Ready)
			{
				return;
			}
		}

		Cancel();
		WaitForJob(); // A preparation canceled may still be going on: it uses _uid

		_uid = uid;
		_referenceCount = UnknownCount;
		_doneCount = 0;
		if (uid == UID::INVALID_UID)
		{
			OUTPUT_ERROR("ScenePreload::Start: no scene");
			_state = State::Failed;
			return;
		}

		_state = State::Preparing;
		BackgroundScheduler* scheduler = BackgroundScheduler::GetInstance();
		if (scheduler == nullptr)
		{
			Prepare(); // Here, at once
			return;
		}
		scheduler->Push(_job, BackgroundJob::Priority::Low);
	}

	/// @brief
	void ScenePreload::Cancel()
	{
		State state = State::Preparing;
		if (_state.compare_exchange_strong(state, State::Canceled))
		{
			BackgroundScheduler* scheduler = BackgroundScheduler::GetInstance();
			if (scheduler != nullptr && scheduler->Cancel(_job))
			{
				_state = State::Idle; // Not started: never will
			}
			return; // Being prepared: dropped once done (see Prepare)
		}

		if (state == State::Ready)
		{
			Delete(_scene);
			_scene = nullptr;
			_state = State::Idle;
		}
		else if (state == State::Failed)
		{
			_state = State::Idle;
		}
	}

	/// @brief
	/// @return
	bool ScenePreload::IsReady() const
	{
		return _state == State::Ready;
	}

	/// @brief
	/// @return
	bool ScenePreload::HasFailed() const
	{
		return _state == State::Failed;
	}

	/// @brief
	/// @return
	float ScenePreload::GetProgress() const
	{
		const State state = _state;
		if (state == State::Ready)
		{
			return 1.0f;
		}
		const uint32_t referenceCount = _referenceCount;
		if ((state != State::Preparing && state != State::Canceled) || referenceCount == UnknownCount)
		{
			return 0.0f;
		}
		return (referenceCount == 0) ? 1.0f : Min(static_cast<float>(_doneCount) / static_cast<float>(referenceCount), 1.0f);
	}

	/// @brief
	/// @return
	bool ScenePreload::IsPreparing() const
	{
		const State state = _state;
		return state == State::Preparing || state == State::Canceled;
	}

	/// @brief
	void ScenePreload::Wait()
	{
		const State state = _state;
		if (state == State::Preparing || state == State::Canceled)
		{
			WaitForJob();
		}
	}

	/// @brief
	/// @return
	Scene* ScenePreload::TakeScene()
	{
		Wait();
		State state = State::Ready;
		if (_state.compare_exchange_strong(state, State::Idle))
		{
			Scene* scene = _scene; // Not touched by its job anymore once published
			_scene = nullptr;
			return scene;
		}
		if (state == State::Failed)
		{
			_state = State::Idle;
		}
		return nullptr;
	}

	/// @brief
	void ScenePreload::PrepareJob::Execute()
	{
		_preload.Prepare();
	}

	/// @brief Step by step, each one only while it is wanted. Over (done, failed, or not wanted anymore): published, or dropped, decided by compare and
	/// swap, a Start or a Cancel being able to change its state meanwhile
	void ScenePreload::Prepare()
	{
		enum class Step : uint8_t
		{
			LoadResource,
			ReadScene,
			LoadReferences,
			Done,
		};

		ResourceHandle<SceneResource>  resource;
		Scene*                         scene = nullptr;
		Vector<const ResourceRefBase*> references; // Into scene
		Step                           step = Step::LoadResource;
		bool                           failed = false;
		while (true)
		{
			State state = _state;
			if (state == State::Preparing && failed == false && step != Step::Done)
			{
				switch (step)
				{
					case Step::LoadResource:
					{
						ResourceManager* resourceManager = ResourceManager::GetInstance();
						resource = (resourceManager != nullptr) ? resourceManager->GetResource<SceneResource>(_uid) : nullptr;
						failed = (resource == nullptr);
						step = Step::ReadScene;
					}
					break;

					case Step::ReadScene:
					{
						scene = resource->CreateScene(references);
						failed = (scene == nullptr);
						if (scene != nullptr)
						{
							_referenceCount = references.Size();
						}
						step = Step::LoadReferences;
					}
					break;

					case Step::LoadReferences:
					{
						ResourceRefBase::LoadMandatory(references, ResourceRequest::Priority::Preloaded, &_doneCount);
						resource = nullptr; // The scene read, its file isn't needed anymore
						step = Step::Done;
					}
					break;

					case Step::Done:
						break;
				}
				continue;
			}

			if (state == State::Preparing) // Over: published
			{
				if (failed)
				{
					Delete(scene);
					scene = nullptr;
				}
				_scene = scene;
				if (_state.compare_exchange_strong(state, failed ? State::Failed : State::Ready))
				{
					return;
				}
				_scene = nullptr; // Canceled meanwhile: decided again
				continue;
			}

			if (_state.compare_exchange_strong(state, State::Idle)) // Canceled: dropped
			{
				Delete(scene);
				return;
			}
			// Started again meanwhile: it goes on
		}
	}

	/// @brief
	void ScenePreload::WaitForJob()
	{
		if (BackgroundScheduler* scheduler = BackgroundScheduler::GetInstance())
		{
			scheduler->Wait(_job);
		}
	}

	/// @brief Not in a world, nothing constructed: from any thread
	/// @param scene
	void ScenePreload::Delete(Scene* scene)
	{
		if (scene != nullptr)
		{
			DefaultAllocator::GetInstance().Delete(scene);
		}
	}
}
