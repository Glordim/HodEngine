#pragma once
#include "HodEngine/Game/Export.hpp"

#include <cstdint>

namespace hod::inline game
{
	class Scene;
	class ScenePreload;

	/// @brief A scene loaded into a world (World::LoadScene): prepared in the background as by a ScenePreload, then added by the world itself at the
	/// start of its next update once ready. What the caller keeps to follow it, or ignores (the world adds it all the same); a copy follows the same
	/// load. Explicit and polled, no callback.
	///
	///     _level = GetWorld()->LoadScene(_nextLevel);
	///     ...
	///     _loadingBar->SetProgress(_level.GetProgress());
	///     if (_level.IsLoaded())
	///         _player->MoveTo(FindSpawn(*_level.GetScene()));
	///
	/// From the gameplay's thread
	class HOD_GAME_API SceneLoad
	{
	public:
		/// @brief Of no load: neither loading nor loaded
		SceneLoad() = default;
		SceneLoad(const SceneLoad& copy);
		SceneLoad(SceneLoad&& move) noexcept;
		~SceneLoad();

		SceneLoad& operator=(const SceneLoad& copy);
		SceneLoad& operator=(SceneLoad&& move) noexcept;

	public:
		/// @brief Asked for and not in its world yet, ready or not. false once added, failed or canceled (its world destroyed too), and without a
		/// load: what must not stay stuck (a loading screen) checks it
		bool   IsLoading() const;
		/// @brief Added to its world: GetScene gives it
		bool   IsLoaded() const;
		/// @brief Its scene couldn't be read (see ScenePreload::HasFailed): never added
		bool   HasFailed() const;
		/// @brief While loading, the part of what it references mandatorily that is there (see ScenePreload::GetProgress); 1 once loaded, 0 otherwise
		float  GetProgress() const;
		/// @brief Once loaded, a scene of its world as another one, until it is removed or destroyed (World::DestroyScene); null before
		Scene* GetScene() const;
		/// @brief Loading: never added, its preparation dropped; never waits. Once added, nothing: a scene of the world (World::DestroyScene)
		void   Cancel();

	private:
		friend class World;

		enum class Status : uint8_t
		{
			Loading,  // _preload there, the world's
			Loaded,   // _scene added
			Failed,
			Canceled, // By a handle, or by its world's destruction
		};

		/// @brief Shared by the world, while it loads, and the handles: deleted with the last of them
		struct State
		{
			uint32_t      _count = 0;
			Status        _status = Status::Loading;
			ScenePreload* _preload = nullptr;
			Scene*        _scene = nullptr;
		};

		explicit SceneLoad(State* state);

		void Release();

	private:
		State* _state = nullptr;
	};
}
