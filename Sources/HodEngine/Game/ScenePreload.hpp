#pragma once
#include "HodEngine/Game/Export.hpp"

#include <HodEngine/Core/UID.hpp>
#include <HodEngine/GameSystems/Job/BackgroundJob.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>

#include <atomic>
#include <cstdint>

namespace hod::inline game
{
	class Scene;
	class SceneResource;

	/// @brief A scene prepared in the background while the game goes on: its file read, its entities out of a world, everything they reference
	/// mandatorily loaded (a Low job of the BackgroundScheduler, its references Preloaded). Once it is ready, adding it to a world (World::AddScene) only
	/// constructs and activates its components: nothing left to load. Explicit and polled, no callback.
	///
	/// Loaded once close, let go of once far, beyond: two distances, so that going back and forth at one doesn't load and unload it each time
	///
	///     if (distance < _loadDistance)
	///         _preload.Start(_nextChunk);                 // Nothing done while it is being prepared, or ready
	///     else if (distance > _unloadDistance)
	///         _preload.Cancel();
	///     if (_crossed && _preload.IsReady())
	///         GetWorld()->AddScene(_preload.TakeScene());
	///
	/// From the gameplay's thread
	class HOD_GAME_API ScenePreload
	{
	public:
		ScenePreload();
		ScenePreload(const ScenePreload&) = delete;
		ScenePreload(ScenePreload&&) = delete;
		/// @brief Canceled, and its preparation waited for: it runs the code of the modules
		~ScenePreload();

		ScenePreload& operator=(const ScenePreload&) = delete;
		ScenePreload& operator=(ScenePreload&&) = delete;

	public:
		/// @brief Prepares this scene in the background. The same one being prepared or ready: nothing done (canceled while it was being prepared: wanted
		/// again, its preparation goes on). Another one: the previous one canceled, waited for if its preparation was started (a hitch)
		void Start(const SoftResourceRef<SceneResource>& scene);
		/// @brief Not wanted anymore: not started, never done; being prepared, dropped once done; ready, dropped. Never waits: its resources go after
		/// their release delay
		void Cancel();

		/// @brief Its scene is there: TakeScene gives it at once. false if it can't be (HasFailed): what must not stay stuck (a loading screen) checks both
		bool  IsReady() const;
		/// @brief Its scene couldn't be read: missing, an instance of a missing prefab. A reference missing only gives an error, the scene is ready
		bool  HasFailed() const;
		/// @brief 0 until its entities are read, then the part of what they reference mandatorily that is there (a prefab with its own), up to 1
		float GetProgress() const;
		/// @brief Its job queued or running: being prepared, or canceled while its job runs (dropping what it prepares). Deleting it meanwhile
		/// waits for its job (World::LoadScene keeps one canceled until then)
		bool  IsPreparing() const;

		/// @brief Until it is ready or failed: what isn't started done by this thread (a hitch, never a deadlock)
		void   Wait();
		/// @brief Its scene, the caller's (World::AddScene: the world's then); waits for it if it isn't ready. Null if it failed, or if nothing is
		/// prepared. Then it can be started again
		Scene* TakeScene();

	private:
		enum class State : uint8_t
		{
			Idle,      // Nothing prepared
			Preparing, // Its job queued or running
			Canceled,  // Its job running, not wanted anymore: what it prepares dropped once done, unless started again meanwhile
			Ready,     // _scene there
			Failed,
		};

		static constexpr uint32_t UnknownCount = 0xFFFFFFFF;

		/// @brief Its preparation, on a thread of the BackgroundScheduler, or on the one waiting for it
		class HOD_GAME_API PrepareJob : public BackgroundJob
		{
		public:
			explicit PrepareJob(ScenePreload& preload)
			: _preload(preload)
			{
			}

		protected:
			void Execute() override;

		private:
			ScenePreload& _preload;
		};

	private:
		/// @brief On the job's thread: the scene published, or dropped if it isn't wanted anymore
		void Prepare();
		void WaitForJob();
		static void Delete(Scene* scene);

	private:
		PrepareJob            _job {*this};
		UID                   _uid;                         // Set before its job is pushed, never while it runs
		std::atomic<State>    _state = State::Idle;         // Changed by both threads, each step decided by compare and swap
		Scene*                _scene = nullptr;             // Ready: published by _state
		std::atomic<uint32_t> _referenceCount = UnknownCount; // Its mandatory references, once its entities are read
		std::atomic<uint32_t> _doneCount = 0;               // Among them, there or failed
	};
}
