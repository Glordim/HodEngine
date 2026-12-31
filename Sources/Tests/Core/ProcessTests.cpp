#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/FileSystem/Path.hpp>
#include <HodEngine/Core/FileSystem/StdPath.hpp>
#include <HodEngine/Core/OS.hpp>
#include <HodEngine/Core/Process/Process.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/StringConversion.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>

using namespace hod;

// The child of these tests is this executable itself, running ProcessChild.DISABLED_Main: portable, and its arguments are parsed
// by the C runtime (what Process quotes them for). Its answer is between markers, apart from what gtest prints.

namespace
{
	constexpr std::string_view BeginMarker = "@@BEGIN@@\n";
	constexpr std::string_view EndMarker = "@@END@@\n";

	Process::Desc ChildDesc(std::initializer_list<const char*> childArguments)
	{
		Process::Desc desc;
		desc._program = FileSystem::GetExecutablePath().GetString(); // Absolute, in UTF-8: not argv[0], in the ANSI code page on Windows
		desc._arguments.PushBack("--gtest_filter=ProcessChild.DISABLED_Main");
		desc._arguments.PushBack("--gtest_also_run_disabled_tests");
		desc._arguments.PushBack("--");
		for (const char* childArgument : childArguments)
		{
			desc._arguments.PushBack(childArgument);
		}
		return desc;
	}

	std::string Between(const String& output)
	{
		std::string text(output.CStr(), output.Size());
		std::erase(text, '\r'); // Text mode outputs of the Windows C runtime
		const size_t begin = text.find(BeginMarker);
		const size_t end = text.rfind(EndMarker);
		if (begin == std::string::npos || end == std::string::npos || end < begin)
		{
			return "<no markers in: " + text + ">";
		}
		return text.substr(begin + BeginMarker.size(), end - begin - BeginMarker.size());
	}
}

TEST(ProcessChild, DISABLED_Main)
{
	std::vector<std::string> arguments;
	bool                     afterSeparator = false;
	for (const std::string& argument : ::testing::internal::GetArgvs())
	{
		if (afterSeparator)
		{
			arguments.push_back(argument);
		}
		else if (argument == "--")
		{
			afterSeparator = true;
		}
	}
	ASSERT_FALSE(arguments.empty());

	const std::string& command = arguments[0];
	int                exitCode = 0;
	std::cout << BeginMarker;
	if (command == "args")
	{
		for (size_t index = 1; index < arguments.size(); ++index)
		{
			std::cout << "[" << arguments[index] << "]\n";
		}
	}
	else if (command == "launchArguments") // Those after its own read by OS::GetLaunchArguments, in UTF-8 (Windows: argv is in the ANSI code page)
	{
		std::vector<std::string> argvs = ::testing::internal::GetArgvs();
		std::vector<char*>       argv;
		for (std::string& argument : argvs)
		{
			argv.push_back(argument.data());
		}
		const Vector<String> launchArguments = OS::GetLaunchArguments(static_cast<int>(argv.size()), argv.data());
		bool                 afterCommand = false;
		for (const String& argument : launchArguments)
		{
			if (afterCommand)
			{
				std::cout << "[" << argument.CStr() << "]\n";
			}
			else if (argument == "launchArguments")
			{
				afterCommand = true;
			}
		}
	}
	else if (command == "outputs") // outputs <stdout> <stderr> <exit code>
	{
		std::cout << arguments[1] << "\n";
		std::cerr << BeginMarker << arguments[2] << "\n" << EndMarker;
		if (StringConversion::ParseInt(StringView(arguments[3].c_str(), static_cast<uint32_t>(arguments[3].size())), exitCode) == false)
		{
			std::cerr << "outputs: \"" << arguments[3] << "\" isn't an exit code\n";
			exitCode = 1;
		}
	}
	else if (command == "stdin")
	{
		// Not "cout << cin.rdbuf()": with nothing to copy, it sets cout's failbit, the end marker isn't written
		const std::string input {std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>()};
		std::cout << input;
	}
	else if (command == "env")
	{
		const char* value = std::getenv(arguments[1].c_str());
		std::cout << (value != nullptr ? value : "<unset>");
	}
	else if (command == "cwd")
	{
		std::cout << Path::Current().GetString().CStr(); // UTF-8, as the engine's texts
	}
	else if (command == "partial") // Its last line without end of line, no end marker
	{
		std::cout << "last without end of line";
		std::cout.flush();
		std::exit(0);
	}
	else if (command == "sleep")
	{
		std::this_thread::sleep_for(std::chrono::seconds(30));
	}
	else if (command == "big") // Both outputs much bigger than a pipe's buffer, interleaved
	{
		const std::string line(1023, 'x');
		for (int index = 0; index < 2048; ++index)
		{
			std::cout << line << '\n';
			std::cerr << line << '\n';
		}
	}
	std::cout << EndMarker;
	std::cout.flush();
	std::cerr.flush();
	std::exit(exitCode);
}

TEST(Process, RunCapturesOutputsAndExitCode)
{
	Process::Result result;
	ASSERT_TRUE(Process::Run(ChildDesc({"outputs", "to out", "to err", "3"}), result));
	EXPECT_EQ(result._exitCode, 3);
	EXPECT_EQ(Between(result._output), "to out\n");
	EXPECT_EQ(Between(result._error), "to err\n");
	EXPECT_FALSE(result._timedOut);
	EXPECT_FALSE(result._canceled);
}

TEST(Process, RunPassesArgumentsAsTheyAre)
{
	Process::Result result;
	// Not a non-ASCII one: the char argv of the Windows C runtime is in the ANSI code page
	ASSERT_TRUE(Process::Run(ChildDesc({"args", "a b", "c\"d", "e\\", "f\\\"g", "", "h\\ i\\\\", "j\tk"}), result));
	EXPECT_EQ(result._exitCode, 0);
	EXPECT_EQ(Between(result._output), "[a b]\n[c\"d]\n[e\\]\n[f\\\"g]\n[]\n[h\\ i\\\\]\n[j\tk]\n");
}

TEST(Process, RunWritesInput)
{
	std::string input;
	for (int index = 0; index < 20000; ++index) // Bigger than a pipe's buffer
	{
		input += "line " + std::to_string(index) + "\n";
	}

	Process::Desc desc = ChildDesc({"stdin"});
	desc._input = input;
	Process::Result result;
	ASSERT_TRUE(Process::Run(desc, result));
	EXPECT_EQ(result._exitCode, 0);
	EXPECT_EQ(Between(result._output), input);
}

TEST(Process, RunWithoutInputGetsNoInput)
{
	Process::Result result;
	ASSERT_TRUE(Process::Run(ChildDesc({"stdin"}), result));
	EXPECT_EQ(Between(result._output), "");
}

TEST(Process, RunSetsEnvironment)
{
	Process::Desc desc = ChildDesc({"env", "HOD_PROCESS_TEST"});
	desc._environment.PushBack({"HOD_PROCESS_TEST", "value with spaces"});
	Process::Result result;
	ASSERT_TRUE(Process::Run(desc, result));
	EXPECT_EQ(Between(result._output), "value with spaces");
}

TEST(Process, RunRemovesEnvironmentVariable)
{
	Process::Desc desc = ChildDesc({"env", "PATH"});
	desc._environment.PushBack({"PATH", ""});
	Process::Result result;
	ASSERT_TRUE(Process::Run(desc, result));
	EXPECT_EQ(Between(result._output), "<unset>");
}

// Given to the child in UTF-8, read by it in UTF-8 (Process::Run quotes them for the C runtime, OS::GetLaunchArguments splits them the same way)
TEST(Process, LaunchArgumentsInUtf8)
{
	const char*     text = "\xC3\x89t\xC3\xA9 \xE3\x82\xB2\xE3\x83\xBC\xE3\x83\xA0 \xF0\x9F\x98\x80"; // Été ゲーム 😀: no ANSI code page has them all
	Process::Result result;
	ASSERT_TRUE(Process::Run(ChildDesc({"launchArguments", text, "plain"}), result));
	EXPECT_EQ(Between(result._output), std::string("[") + text + "]\n[plain]\n");
}

TEST(Process, RunInWorkingDirectory)
{
	const std::filesystem::path directory = std::filesystem::canonical(std::filesystem::temp_directory_path());

	Process::Desc desc = ChildDesc({"cwd"});
	desc._workingDirectory = FromStdPath(directory);
	Process::Result result;
	ASSERT_TRUE(Process::Run(desc, result));
	EXPECT_EQ(ToStdPath(Path(Between(result._output))), directory);
}

TEST(Process, RunReadsBothBigOutputs)
{
	Process::Result result;
	ASSERT_TRUE(Process::Run(ChildDesc({"big"}), result));
	EXPECT_EQ(result._exitCode, 0);
	EXPECT_GT(result._output.Size(), 2048u * 1024u);
	EXPECT_GE(result._error.Size(), 2048u * 1024u);
}

TEST(Process, RunTimesOut)
{
	Process::Desc desc = ChildDesc({"sleep"});
	desc._timeoutMs = 200;
	Process::Result result;

	const auto start = std::chrono::steady_clock::now();
	ASSERT_TRUE(Process::Run(desc, result));
	EXPECT_TRUE(result._timedOut);
	EXPECT_FALSE(result._canceled);
	EXPECT_NE(result._exitCode, 0);
	EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
}

TEST(Process, RunCanBeCanceled)
{
	std::atomic<bool> cancel = false;
	Process::Desc     desc = ChildDesc({"sleep"});
	desc._cancel = &cancel;

	std::thread canceler(
		[&cancel]()
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(200));
			cancel = true;
		});

	Process::Result result;
	const auto      start = std::chrono::steady_clock::now();
	ASSERT_TRUE(Process::Run(desc, result));
	canceler.join();
	EXPECT_TRUE(result._canceled);
	EXPECT_FALSE(result._timedOut);
	EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
}

TEST(Process, RunFailsOnMissingProgram)
{
	Process::Desc desc;
	desc._program = "hod-this-program-does-not-exist";
	Process::Result result;
	EXPECT_FALSE(Process::Run(desc, result));
	EXPECT_FALSE(result._error.Empty());
}

TEST(Process, LaunchDoesNotWait)
{
	const auto    start = std::chrono::steady_clock::now();
	Process::Desc desc = ChildDesc({"outputs", "a", "b", "0"});
	EXPECT_TRUE(Process::Launch(desc));
	EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5));

	Process::Desc missing;
	missing._program = "hod-this-program-does-not-exist";
	EXPECT_FALSE(Process::Launch(missing));
}

TEST(Process, RunGivesTheLinesAsTheyCome)
{
	std::vector<std::string> outputLines;
	std::vector<std::string> errorLines;
	Process::Desc            desc = ChildDesc({"big"});
	desc._onOutputLine = [&](std::string_view line, bool error) { (error ? errorLines : outputLines).emplace_back(line); };

	Process::Result result;
	ASSERT_TRUE(Process::Run(desc, result));
	EXPECT_EQ(result._exitCode, 0);

	// Each line whole, without its end of line ("\r\n" too), none lost: the 2048 ones of each output, around gtest's own lines
	const std::string line(1023, 'x');
	EXPECT_EQ(std::count(outputLines.begin(), outputLines.end(), line), 2048);
	EXPECT_EQ(std::count(errorLines.begin(), errorLines.end(), line), 2048);
	EXPECT_EQ(std::count(outputLines.begin(), outputLines.end(), std::string("@@END@@")), 1);
	EXPECT_FALSE(result._output.Empty()); // Still kept whole
}

TEST(Process, RunGivesTheLastLineWithoutEndOfLine)
{
	std::vector<std::string> outputLines;
	Process::Desc            desc = ChildDesc({"partial"});
	desc._onOutputLine = [&](std::string_view line, bool error)
	{
		if (error == false)
		{
			outputLines.emplace_back(line);
		}
	};

	Process::Result result;
	ASSERT_TRUE(Process::Run(desc, result));
	ASSERT_FALSE(outputLines.empty());
	EXPECT_EQ(outputLines.back(), "last without end of line");
}
