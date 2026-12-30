#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/FileSystem/StdPath.hpp>
#include <HodEngine/Core/Process/Process.hpp>
#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <algorithm>
#include <filesystem>
#include <system_error>

namespace hod
{
	namespace
	{
		// Several scripts and a character out of the BMP (a pair of surrogates in UTF-16): no ANSI code page has them all
		constexpr const char* Folder = "\xC3\x89t\xC3\xA9 \xE3\x82\xB2\xE3\x83\xBC\xE3\x83\xA0 \xF0\x9F\x98\x80"; // Été ゲーム 😀
		constexpr const char* File = "Fichier \xC3\xA9 \xD0\x96.txt";                                             // Fichier é Ж.txt
		constexpr const char* Copy = "Copie \xE3\x82\xB3\xE3\x83\x94\xE3\x83\xBC.txt";                            // Copie コピー.txt
		constexpr const char* Renamed = "Renomm\xC3\xA9 \xF0\x9F\x98\x80.txt";                                    // Renommé 😀.txt
		constexpr const char* Content = "contenu \xE2\x9C\x93";                                                   // contenu ✓
	}

	/// @brief A folder of the temporary one named in several scripts, removed with what it holds
	class FileSystemUnicodeTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			_ownsFileSystem = FileSystem::GetInstance() == nullptr;
			if (_ownsFileSystem)
			{
				ASSERT_TRUE(FileSystem::CreateInstance()->Init());
			}
			String rootName = "HodFileSystemTests ";
			rootName += UID::GenerateUID().ToString();
			_root = FileSystem::GetTemporaryPath() / rootName;
			_directory = _root / Folder;
		}

		void TearDown() override
		{
			FileSystem::GetInstance()->RemoveAll(_root);
			if (_ownsFileSystem)
			{
				FileSystem::DestroyInstance();
			}
		}

		/// @return The names in directory as std::filesystem reads them (another reader than FileSystem, which doesn't list a folder), in UTF-8, sorted
		static Vector<String> NamesIn(const Path& directory)
		{
			Vector<String>  names;
			std::error_code error;
			for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(ToStdPath(directory), error))
			{
				names.PushBack(FromStdPath(entry.path().filename()).GetString());
			}
			std::sort(names.begin(), names.end());
			return names;
		}

		Path _root;
		Path _directory;
		bool _ownsFileSystem = false;
	};

	// Created, written, read, copied, renamed, removed: the names on the disk as written (Windows: the W functions, never the ANSI code page)
	TEST_F(FileSystemUnicodeTest, FilesAndFoldersOfAnyName)
	{
		FileSystem* fileSystem = FileSystem::GetInstance();
		ASSERT_TRUE(fileSystem->CreateDirectories(_directory));
		EXPECT_TRUE(fileSystem->IsDirectory(_directory));

		const Path file = _directory / File;
		ASSERT_TRUE(fileSystem->WriteAllText(file, Content));
		EXPECT_TRUE(fileSystem->Exists(file));
		EXPECT_TRUE(fileSystem->IsRegularFile(file));
		String content;
		ASSERT_TRUE(fileSystem->ReadAllText(file, content));
		EXPECT_EQ(content, Content);

		ASSERT_TRUE(fileSystem->CopyFile(file, _directory / Copy));
		ASSERT_TRUE(fileSystem->Rename(_directory / Copy, _directory / Renamed));
		EXPECT_FALSE(fileSystem->Exists(_directory / Copy));
		EXPECT_TRUE(fileSystem->IsRegularFile(_directory / Renamed));

		const Vector<String> names = NamesIn(_directory);
		ASSERT_EQ(names.Size(), 2u);
		EXPECT_EQ(names[0], File);
		EXPECT_EQ(names[1], Renamed);
		const Vector<String> folders = NamesIn(_root);
		ASSERT_EQ(folders.Size(), 1u);
		EXPECT_EQ(folders[0], Folder);

		EXPECT_TRUE(fileSystem->Remove(_directory / Renamed));
		EXPECT_FALSE(fileSystem->Exists(_directory / Renamed));
		EXPECT_TRUE(fileSystem->RemoveAll(_root));
		EXPECT_FALSE(fileSystem->Exists(_root));
	}

	// A link in what is removed is removed, never what it leads to
	TEST_F(FileSystemUnicodeTest, RemoveAllLeavesWhatALinkLeadsTo)
	{
		FileSystem* fileSystem = FileSystem::GetInstance();
		const Path  target = _directory / "Target";
		const Path  removed = _directory / "Removed";
		ASSERT_TRUE(fileSystem->CreateDirectories(target));
		ASSERT_TRUE(fileSystem->CreateDirectories(removed));
		ASSERT_TRUE(fileSystem->WriteAllText(target / File, Content));

		// A symbolic link; on Windows without its privilege, a junction (cmd's mklink /J, no privilege needed)
		const Path      link = removed / "Link";
		std::error_code error;
		std::filesystem::create_directory_symlink(ToStdPath(target), ToStdPath(link), error);
		if (error)
		{
			Process::Desc desc;
			desc._program = "cmd";
			desc._arguments = {"/c", "mklink", "/J", link.GetString(), target.GetString()};
			Process::Result result;
			if (Process::Run(desc, result) == false || result._exitCode != 0 || fileSystem->IsDirectory(link) == false)
			{
				GTEST_SKIP() << "No symbolic link nor junction here: " << error.message();
			}
		}

		EXPECT_TRUE(fileSystem->RemoveAll(removed));
		EXPECT_FALSE(fileSystem->Exists(removed));
		EXPECT_TRUE(fileSystem->IsRegularFile(target / File));
	}

	// The program's own file, found whatever its folder's name
	TEST(FileSystem, ExecutablePath)
	{
		const bool ownsFileSystem = FileSystem::GetInstance() == nullptr;
		if (ownsFileSystem)
		{
			ASSERT_TRUE(FileSystem::CreateInstance()->Init());
		}
		const Path executablePath = FileSystem::GetExecutablePath();
		EXPECT_FALSE(executablePath.Empty());
		EXPECT_TRUE(FileSystem::GetInstance()->IsRegularFile(executablePath));
		if (ownsFileSystem)
		{
			FileSystem::DestroyInstance();
		}
	}
}
