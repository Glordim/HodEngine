#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/SceneLoad.hpp"

#include "HodEngine/Game/ScenePreload.hpp"

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>

namespace hod::inline game
{
	/// @brief
	/// @param state
	SceneLoad::SceneLoad(State* state)
	: _state(state)
	{
		++_state->_count;
	}

	/// @brief
	/// @param copy
	SceneLoad::SceneLoad(const SceneLoad& copy)
	: _state(copy._state)
	{
		if (_state != nullptr)
		{
			++_state->_count;
		}
	}

	/// @brief
	/// @param move
	SceneLoad::SceneLoad(SceneLoad&& move) noexcept
	: _state(move._state)
	{
		move._state = nullptr;
	}

	/// @brief
	SceneLoad::~SceneLoad()
	{
		Release();
	}

	/// @brief
	/// @param copy
	/// @return
	SceneLoad& SceneLoad::operator=(const SceneLoad& copy)
	{
		if (copy._state != nullptr)
		{
			++copy._state->_count; // First: itself assigned
		}
		Release();
		_state = copy._state;
		return *this;
	}

	/// @brief
	/// @param move
	/// @return
	SceneLoad& SceneLoad::operator=(SceneLoad&& move) noexcept
	{
		if (this != &move)
		{
			Release();
			_state = move._state;
			move._state = nullptr;
		}
		return *this;
	}

	/// @brief
	void SceneLoad::Release()
	{
		if (_state != nullptr && --_state->_count == 0)
		{
			DefaultAllocator::GetInstance().Delete(_state);
		}
		_state = nullptr;
	}

	/// @brief
	/// @return
	bool SceneLoad::IsLoading() const
	{
		return _state != nullptr && _state->_status == Status::Loading && _state->_preload->HasFailed() == false;
	}

	/// @brief
	/// @return
	bool SceneLoad::IsLoaded() const
	{
		return _state != nullptr && _state->_status == Status::Loaded;
	}

	/// @brief
	/// @return
	bool SceneLoad::HasFailed() const
	{
		if (_state == nullptr)
		{
			return false;
		}
		return _state->_status == Status::Failed || (_state->_status == Status::Loading && _state->_preload->HasFailed());
	}

	/// @brief
	/// @return
	float SceneLoad::GetProgress() const
	{
		if (_state == nullptr)
		{
			return 0.0f;
		}
		if (_state->_status == Status::Loading)
		{
			return _state->_preload->GetProgress();
		}
		return (_state->_status == Status::Loaded) ? 1.0f : 0.0f;
	}

	/// @brief
	/// @return
	Scene* SceneLoad::GetScene() const
	{
		return IsLoaded() ? _state->_scene : nullptr;
	}

	/// @brief
	void SceneLoad::Cancel()
	{
		if (_state == nullptr || _state->_status != Status::Loading)
		{
			return;
		}
		_state->_preload->Cancel(); // Never waits: its world deletes it once its preparation is over
		_state->_preload = nullptr;
		_state->_status = Status::Canceled;
		_state->DisconnectAll();
	}
}
