#include "EditorApplication.hpp"

#include <HodEngine/Editor/Editor.hpp>

#include <HodEngine/Core/ArgumentParser.hpp>
#include <HodEngine/Core/FileSystem/Path.hpp>
#include <HodEngine/Core/Math.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/SystemInfo.hpp>
#include <HodEngine/GameSystems/Job/BackgroundScheduler.hpp>

#include <filesystem> // todo remove

#include <HodEngine/Application/InitGuard.hpp>

namespace hod
{
	bool EditorApplication::RunInternal()
	{
		InitGuard initGuard;

		if (!initGuard.Push([this]{ return InitCore(); },        [this]{ TerminateCore(); }))        return false;
		if (!initGuard.Push([this]{ return InitGameSystems(); }, [this]{ TerminateGameSystems(); })) return false;

		// Its imports, cooks and builds too: as many threads as the frames leave (of a low priority), before the first job starts them
		BackgroundScheduler::GetInstance()->SetThreadCount(Max(SystemInfo::GetLogicalCoreCount(), 2u) - 1);

		if (!initGuard.Push([this]{ return InitWindow(); },      [this]{ TerminateWindow(); }))      return false;
		if (!initGuard.Push([this]{ return InitInput(); },       [this]{ TerminateInput(); }))       return false;
		if (!initGuard.Push([this]{ return InitRenderer(); },    [this]{ TerminateRenderer(); }))    return false;
		if (!initGuard.Push([this]{ return InitImGui(); },       [this]{ TerminateImGui(); }))       return false;
		if (!initGuard.Push([this]{ return InitEditor(); },      [this]{ TerminateEditor(); }))      return false;

		return RunGraphicLoop();
	}

	bool EditorApplication::InitEditor()
	{
		ArgumentParser argumentParser(_argc, _argv);

		const hod::Argument* projectPathArgument = argumentParser.GetArgument('p', "ProjectPath");
		if (projectPathArgument != nullptr && projectPathArgument->_values[0] != nullptr)
		{
			hod::Path projectPath(projectPathArgument->_values[0]);
			try
			{
				std::filesystem::current_path(projectPath.ParentPath().GetString().CStr());
			}
			catch (const std::exception& e)
			{
				OUTPUT_ERROR(e.what());
			}
		}

		hod::Editor::CreateInstance();
		if (hod::Editor::GetInstance()->Init(argumentParser) == false)
		{
			return false;
		}

		return true;
	}

	bool EditorApplication::TerminateEditor()
	{
		Editor::DestroyInstance();
		return true;
	}
}
