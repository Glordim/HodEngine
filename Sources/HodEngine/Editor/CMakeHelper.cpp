#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/CMakeHelper.hpp"

#include "HodEngine/Core/FileSystem/FileSystem.hpp"
#include "HodEngine/Core/Process/Process.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include <fmt/format.h>
#include <string>

#define STRINGIFY(x) #x
#define TO_STRING(x) STRINGIFY(x)

namespace hod::inline editor
{
	namespace
	{
		/// @brief cmake with these arguments, its output in the console as it comes
		bool RunCMake(Vector<String> arguments)
		{
			String commandLine = "cmake";
			for (const String& argument : arguments)
			{
				commandLine += " ";
				commandLine += argument;
			}
			OUTPUT_MESSAGE("Execute: {}", std::string_view(commandLine));

			Process::Desc desc;
			desc._program = "cmake";
			desc._arguments = std::move(arguments);
			return Process::RunToOutput(std::move(desc));
		}
	}

	std::string_view CMakeHelper::GetCurrentPlatform()
	{
		return TO_STRING(HOD_PLATFORM);
	}

	std::string_view CMakeHelper::GetCurrentAbi()
	{
		return TO_STRING(HOD_ABI);
	}

	std::string_view CMakeHelper::GetRunningConfig()
	{
		return TO_STRING(HOD_BUILD_CONFIG);
	}

	Path CMakeHelper::GetRunningToolchainPath()
	{
		return FileSystem::GetExecutablePath().ParentPath().ParentPath() / "cmake" / "toolchain.cmake";
	}

	Path CMakeHelper::GetRunningCmakeDirPath()
	{
		return FileSystem::GetExecutablePath().ParentPath().ParentPath().ParentPath().ParentPath().ParentPath().ParentPath() / "cmake";
	}

	Path CMakeHelper::GetInstalledCmakeDirPath()
	{
#ifdef HOD_INSTALL_PREFIX
		return Path(HOD_INSTALL_PREFIX) / "cmake";
#else
		// In a retail install the exe sits at Dist/platforms/<platform>/<abi>/<type>/bin/,
		// so climbing 5 parent dirs lands on Dist/.
		return FileSystem::GetExecutablePath()
		    .ParentPath()  // exe filename
		    .ParentPath()  // bin/
		    .ParentPath()  // <type>/
		    .ParentPath()  // <abi>/
		    .ParentPath()  // <platform>/
		    .ParentPath()  // platforms/
		    / "cmake";
#endif
	}

	Path CMakeHelper::GetInstalledToolchainPath()
	{
		Path toolchainPath;
#ifdef HOD_INSTALL_PREFIX
		toolchainPath = Path(HOD_INSTALL_PREFIX);
#else
		// In a retail install the exe sits at Dist/platforms/<platform>/<abi>/<type>/bin/,
		// so climbing 5 parent dirs lands on Dist/.
		toolchainPath = FileSystem::GetExecutablePath()
		    .ParentPath()  // exe filename
		    .ParentPath()  // bin/
		    .ParentPath()  // <type>/
		    .ParentPath()  // <abi>/
		    .ParentPath()  // <platform>/
		    .ParentPath()  // platforms/
#endif
		return toolchainPath / "platforms" / GetCurrentPlatform() / GetCurrentAbi() / "static" / "cmake" / "toolchain.cmake";
	}

	bool CMakeHelper::GenerateCMakeLists(const Path& outputPath, std::string_view templateContent,
	                                     std::initializer_list<std::pair<std::string_view, std::string_view>> replacements)
	{
		std::string content(templateContent);
		for (const auto& [tag, value] : replacements)
		{
			size_t pos = 0;
			while ((pos = content.find(tag, pos)) != std::string::npos)
			{
				content.replace(pos, tag.size(), value);
				pos += value.size();
			}
		}

		String contentStr(content.data(), (uint32_t)content.size());
		if (FileSystem::GetInstance()->CreateDirectories(outputPath.ParentPath()) == false ||
			FileSystem::GetInstance()->WriteAllText(outputPath, contentStr) == false)
		{
			OUTPUT_ERROR("Failed to generate {}", outputPath);
			return false;
		}
		OUTPUT_MESSAGE("{} generated", outputPath);
		return true;
	}

	bool CMakeHelper::Configure(const Path& sourceDir, const Path& buildDir, const Path& installDir, Target target, std::string_view config)
	{
		Path toolchainPath;
		Path engineDirPath;
		String projectBuildType;
		switch (target)
		{
			case Target::Application:
				engineDirPath = GetInstalledCmakeDirPath();
				toolchainPath = GetInstalledToolchainPath();
				projectBuildType = "Application";
				break;

			case Target::Editor:
				engineDirPath = GetRunningCmakeDirPath();
				toolchainPath = GetRunningToolchainPath();
				projectBuildType = "Editor";
				break;
		}

		// One argument each: the paths may have spaces
		Vector<String> arguments = {
			fmt::format("-DCMAKE_TOOLCHAIN_FILE:FILEPATH={}", toolchainPath).c_str(),
			fmt::format("-DHodEngine_DIR={}", engineDirPath).c_str(),
			fmt::format("-DHOD_PROJECT_BUILD_TYPE={}", projectBuildType).c_str(),
			fmt::format("-DCMAKE_BUILD_TYPE={}", config).c_str(),
			"--no-warn-unused-cli",
			"-B",
			buildDir.GetString(),
			"-S",
			sourceDir.GetString(),
			"-G",
			"Ninja",
		};
		if (installDir.Empty() == false)
		{
			arguments.PushBack(fmt::format("-DCMAKE_INSTALL_PREFIX={}", installDir).c_str());
		}
		return RunCMake(std::move(arguments));
	}

	bool CMakeHelper::Build(const Path& buildDir, std::string_view config)
	{
		return RunCMake({"--build", buildDir.GetString(), "--config", String(config.data(), static_cast<uint32_t>(config.size())), "--parallel"});
	}

	bool CMakeHelper::Install(const Path& buildDir, std::string_view config, std::string_view component, const Path& prefix)
	{
		Vector<String> arguments = {"--install", buildDir.GetString(), "--config", String(config.data(), static_cast<uint32_t>(config.size()))};
		if (component.empty() == false)
		{
			arguments.PushBack("--component");
			arguments.PushBack(String(component.data(), static_cast<uint32_t>(component.size())));
		}
		if (prefix.Empty() == false)
		{
			arguments.PushBack("--prefix");
			arguments.PushBack(prefix.GetString());
		}
		return RunCMake(std::move(arguments));
	}
}
