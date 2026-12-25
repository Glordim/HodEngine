#pragma once
#include "HodEngine/Editor/Export.hpp"

#include "HodEngine/Editor/Build/BuildJob.hpp"

#include <HodEngine/Core/FileSystem/Path.hpp>

#include <cstdint>

namespace hod::inline editor
{
	/// @brief The project built into an application, in its Build folder (see Project::GetBuildDirPath), as a BuildJob: its startup scene checked (on
	/// the main thread: the asset database), its CMakeLists generated, configured against the installed engine (see CMakeHelper::Configure), built,
	/// installed (its executable), its data copied (Datas: the resources, the project settings); for Android, its data copied then an Android Studio
	/// project made, built by Android Studio. By Editor::Build
	class HOD_EDITOR_API ApplicationBuild : public BuildJob
	{
	public:
		enum class Platform : uint8_t
		{
			Windows,
			Macos,
			Linux,
			Android,
		};

	public:
		explicit ApplicationBuild(Platform platform);

	public:
		Platform           GetPlatform() const;
		/// @brief As the users read it
		static const char* GetPlatformName(Platform platform);

		/// @brief What it makes once it succeeded: the Build folder, its Android Studio project for Android
		Path GetOutputPath() const;

	protected:
		bool RunMainThreadSteps() override;
		void ExecuteSteps() override;

	private:
		/// @brief The application starts on it (see Application::InitWorld): refused here rather than once launched
		static bool CheckStartupScene();
		static bool CopyDatas(const Path& buildDir);
		static bool MakeAndroidStudioProject(const Path& buildDir);

	private:
		Platform _platform = Platform::Windows;

		static constexpr uint32_t NoStep = UINT32_MAX; // Not one of its platform's

		uint32_t _checkStep = NoStep;
		uint32_t _prepareStep = NoStep; // Its folders, its CMakeLists
		uint32_t _configureStep = NoStep;
		uint32_t _buildStep = NoStep;
		uint32_t _installStep = NoStep;
		uint32_t _datasStep = NoStep;
		uint32_t _androidStudioProjectStep = NoStep;
	};
}
