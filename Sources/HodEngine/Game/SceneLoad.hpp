#pragma once
#include "HodEngine/Game/Export.hpp"

#include <HodEngine/Core/Event.hpp>

#include <cstdint>
#include <utility>

namespace hod::inline game
{
	class Scene;
	class ScenePreload;

	/// @brief A scene loaded into a world (World::LoadScene): prepared in the background as by a ScenePreload, then added by the world itself at the
	/// start of its next update once ready. What the caller keeps to follow it, or ignores (the world adds it all the same); a copy follows the same
	/// load. Polled, or told of its end by its world (OnLoaded, OnFailed: connected after it, called at once, so never too late).
	///
	///     _level = GetWorld()->LoadScene(_nextLevel);
	///     _levelLoaded = _level.OnLoaded(this, &LevelLoader::OnLevelLoaded); // An EventConnection, cut with its owner
	///     ...
	///     _loadingBar->SetProgress(_level.GetProgress());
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
		/// @brief Loading: never added, its preparation dropped, its connections cut; never waits. Once added, nothing: a scene of the world
		/// (World::DestroyScene)
		void   Cancel();

		/// @brief function(Scene&) once its scene is added, by its world's update (the scene's hooks done, before the frame's updates). Added
		/// already: called at once, before it returns (the connection given back then connects nothing). Never for a load failed or canceled
		/// (its world destroyed too), nor without a load. Its connection is kept by who it calls (cut with it: never called once it is gone);
		/// the load's connections are cut once it is over
		template<typename Function>
		EventConnection OnLoaded(Function&& function);
		/// @brief object->method(Scene&), as OnLoaded(function)
		template<typename Object, typename Method>
		EventConnection OnLoaded(Object* object, Method method);

		/// @brief function() once its world finds its scene couldn't be read, by its next update (HasFailed is true from the failure, a little
		/// before). Found already: called at once, as OnLoaded. Never for a load added or canceled, nor without a load
		template<typename Function>
		EventConnection OnFailed(Function&& function);
		/// @brief object->method(), as OnFailed(function)
		template<typename Object, typename Method>
		EventConnection OnFailed(Object* object, Method method);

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
			/// @brief Once the load is over: nothing to call anymore
			void DisconnectAll()
			{
				_onLoaded.DisconnectAll();
				_onFailed.DisconnectAll();
			}

			uint32_t      _count = 0;
			Status        _status = Status::Loading;
			ScenePreload* _preload = nullptr;
			Scene*        _scene = nullptr;
			Event<Scene&> _onLoaded; // Emitted by the world (World::AddLoadedScenes)
			Event<>       _onFailed;
		};

		explicit SceneLoad(State* state);

		void Release();

	private:
		State* _state = nullptr;
	};

	/// @brief
	/// @tparam Function
	/// @param function
	/// @return
	template<typename Function>
	EventConnection SceneLoad::OnLoaded(Function&& function)
	{
		if (_state == nullptr || _state->_status == Status::Failed || _state->_status == Status::Canceled)
		{
			return EventConnection();
		}
		if (_state->_status == Status::Loaded)
		{
			function(*_state->_scene); // Over already. Nothing of this handle touched after it: the function may let it go
			return EventConnection();
		}
		return _state->_onLoaded.Connect(std::forward<Function>(function));
	}

	/// @brief
	/// @tparam Object
	/// @tparam Method
	/// @param object
	/// @param method
	/// @return
	template<typename Object, typename Method>
	EventConnection SceneLoad::OnLoaded(Object* object, Method method)
	{
		return OnLoaded([object, method](Scene& scene) { (object->*method)(scene); });
	}

	/// @brief
	/// @tparam Function
	/// @param function
	/// @return
	template<typename Function>
	EventConnection SceneLoad::OnFailed(Function&& function)
	{
		if (_state == nullptr || _state->_status == Status::Loaded || _state->_status == Status::Canceled)
		{
			return EventConnection();
		}
		if (_state->_status == Status::Failed)
		{
			function(); // Found already, as OnLoaded
			return EventConnection();
		}
		return _state->_onFailed.Connect(std::forward<Function>(function));
	}

	/// @brief
	/// @tparam Object
	/// @tparam Method
	/// @param object
	/// @param method
	/// @return
	template<typename Object, typename Method>
	EventConnection SceneLoad::OnFailed(Object* object, Method method)
	{
		return OnFailed([object, method]() { (object->*method)(); });
	}
}
