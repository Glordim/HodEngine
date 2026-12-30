#pragma once
#include "HodEngine/Core/Thread/Thread.hpp"
#include "HodEngine/Window/Export.hpp"

#include "HodEngine/Core/Singleton.hpp"
#include "HodEngine/Core/String.hpp"
#include <cstdint>

namespace hod::inline window
{
	class Window;

	class HOD_WINDOW_API DisplayManager
	{
		_SingletonAbstract(DisplayManager)

	public:
		virtual ~DisplayManager() = default;

		virtual bool Initialize() = 0;
		virtual void Update() = 0;
		virtual void Terminate() = 0;

		Window* GetMainWindow() const;

		/// @brief What its windows show and say they are, set before Initialize makes the main one (the game's ProductIdentity, see
		/// GraphicApplication::InitWindow): their title, the app id of Wayland's windows (a reverse domain name). Empty: the engine's
		void        SetApplicationIdentity(const String& name, const String& identifier);
		/// @return Its name, "Hod Engine" without one
		const char* GetApplicationName() const;
		/// @return Its identifier, "HodEngine" without one
		const char* GetApplicationIdentifier() const;

		void SetThreadId(uint32_t threadId)
		{
			_threadId = threadId;
		}

		uint32_t GetThreadId() const
		{
			return _threadId;
		}

	protected:
		Window*  _mainWindow = nullptr;
		uint32_t _threadId = 0;

	private:
		String _applicationName;
		String _applicationIdentifier;
	};
}
