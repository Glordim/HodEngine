#pragma once
#include "HodEngine/Editor/Export.hpp"
#include "HodEngine/Core/FileSystem/Path.hpp"

#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace hod::inline editor
{
	class HOD_EDITOR_API CMakeHelper
	{
	public:
		enum class Target : uint8_t
		{
			Editor,      // The project's modules loaded by the editor, against the engine running it (HOD_PROJECT_BUILD_TYPE=Editor)
			Application, // The game's executable, against the installed engine (HOD_PROJECT_BUILD_TYPE=Application)
		};

		static std::string_view GetCurrentPlatform();
		static std::string_view GetCurrentAbi();
		/// @brief The editor's build config (Debug, Development: see CMake/BuildConfigs.cmake), the one the project's modules are built in
		static std::string_view GetRunningConfig();

		static Path             GetRunningToolchainPath();
		static Path             GetInstalledToolchainPath();

		static Path             GetRunningCmakeDirPath();
		static Path             GetInstalledCmakeDirPath();

		static bool GenerateCMakeLists(const Path& outputPath, std::string_view templateContent,
		                               std::initializer_list<std::pair<std::string_view, std::string_view>> replacements);

		/// @brief The project in sourceDir configured in buildDir for target, in config (CMAKE_BUILD_TYPE: Debug, Development, Shipping; the engine
		/// built in it, see HodEngineConfig.cmake), with Ninja
		static bool Configure(const Path& sourceDir, const Path& buildDir, const Path& installDir, Target target, std::string_view config);
		static bool Build(const Path& buildDir, std::string_view config);
		/// @brief What buildDir installs in config: only component when given (Runtime, Symbols: see HodEngineConfig.cmake), into prefix when given
		/// (its CMAKE_INSTALL_PREFIX otherwise)
		static bool Install(const Path& buildDir, std::string_view config, std::string_view component = {}, const Path& prefix = Path());
	};
}
