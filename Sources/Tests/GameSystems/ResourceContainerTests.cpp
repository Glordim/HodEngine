#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/FileSystem.hpp>
#include <HodEngine/Core/Stream/MemoryStream.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/GameSystems/Resource/ResourceContainer.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace hod::resource_container_tests
{
	/// @brief Resources written in a directory of their own
	class ResourceContainerTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			_ownsFileSystem = FileSystem::GetInstance() == nullptr;
			if (_ownsFileSystem)
			{
				ASSERT_TRUE(FileSystem::CreateInstance()->Init());
			}
			_directory = FileSystem::GetTemporaryPath() / ("HodResourceContainer_" + UID::GenerateUID().ToString());
			ASSERT_TRUE(FileSystem::GetInstance()->CreateDirectories(_directory));
		}

		void TearDown() override
		{
			std::filesystem::remove_all(_directory.GetString().CStr());
			if (_ownsFileSystem)
			{
				FileSystem::DestroyInstance();
			}
		}

		/// @brief With these dependencies and a data block holding content
		Path Save(const Vector<UID>& mandatory, const Vector<UID>& soft, std::string_view content, const char* name = "Cooked.res")
		{
			MemoryStream stream;
			stream.Write(content.data(), static_cast<uint32_t>(content.size()));
			stream.Seek(0, Stream::SeekOrigin::Begin);

			ResourceContainer container;
			container.SetType(42);
			container.SetCookerVersion(7);
			container.SetAssetContentHash(1234);
			container.SetDependencies(mandatory, soft);
			container.SetDataBlock("Data", stream, false);
			const Path path = _directory / name;
			EXPECT_TRUE(container.Save(path, _directory));
			return path;
		}

		static std::string ReadBytes(const Path& path)
		{
			std::ifstream file(path.GetString().CStr(), std::ios::binary);
			return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
		}

		static std::string ReadBlock(const ResourceContainer& container)
		{
			const ResourceContainer::DataBlockInfo* block = container.FindDataBlock("Data");
			if (block == nullptr)
			{
				return "";
			}
			std::string content(block->_uncompressedSize, '\0');
			block->_stream->Read(content.data(), static_cast<uint32_t>(content.size()));
			return content;
		}

		template<typename T>
		static T ReadAt(const std::string& bytes, size_t offset)
		{
			T value {};
			std::memcpy(&value, bytes.data() + offset, sizeof(T));
			return value;
		}

		Path _directory;
		bool _ownsFileSystem = false;
	};

	// The header alone, then the dependencies asked for (the mandatory ones only, or all), then the data blocks without the dependencies
	TEST_F(ResourceContainerTest, Dependencies)
	{
		const UID  first = UID::GenerateUID();
		const UID  second = UID::GenerateUID();
		const UID  soft = UID::GenerateUID();
		const Path path = Save({first, second}, {soft}, "Content");

		ResourceContainer header;
		ASSERT_TRUE(header.LoadHeader(path));
		EXPECT_EQ(header.GetType(), 42u);
		EXPECT_EQ(header.GetCookerVersion(), 7u);
		EXPECT_EQ(header.GetAssetContentHash(), 1234u);
		EXPECT_EQ(header.GetMandatoryDependencyCount(), 2u);
		EXPECT_EQ(header.GetSoftDependencyCount(), 1u);
		EXPECT_TRUE(header.GetMandatoryDependencies().Empty()); // Counted, not read

		ResourceContainer mandatory;
		ASSERT_TRUE(mandatory.LoadDependencies(path, ReferenceFilter::Mandatory));
		ASSERT_EQ(mandatory.GetMandatoryDependencies().Size(), 2u);
		EXPECT_EQ(mandatory.GetMandatoryDependencies()[0], first); // In their order
		EXPECT_EQ(mandatory.GetMandatoryDependencies()[1], second);
		EXPECT_TRUE(mandatory.GetSoftDependencies().Empty());

		ResourceContainer all;
		ASSERT_TRUE(all.LoadDependencies(path, ReferenceFilter::All));
		EXPECT_EQ(all.GetMandatoryDependencies().Size(), 2u);
		ASSERT_EQ(all.GetSoftDependencies().Size(), 1u);
		EXPECT_EQ(all.GetSoftDependencies()[0], soft);

		ResourceContainer whole;
		ASSERT_TRUE(whole.Load(path));
		EXPECT_EQ(ReadBlock(whole), "Content");
		EXPECT_TRUE(whole.GetMandatoryDependencies().Empty()); // Skipped
	}

	TEST_F(ResourceContainerTest, WithoutDependencies)
	{
		const Path path = Save({}, {}, "Content");

		ResourceContainer all;
		ASSERT_TRUE(all.LoadDependencies(path, ReferenceFilter::All));
		EXPECT_TRUE(all.GetMandatoryDependencies().Empty());
		EXPECT_TRUE(all.GetSoftDependencies().Empty());

		ResourceContainer whole;
		ASSERT_TRUE(whole.Load(path));
		EXPECT_EQ(ReadBlock(whole), "Content");
	}

	// Its layout, everything found from the header: the header (48 bytes), the mandatory UIDs then the soft ones (16 bytes each), the table (32 bytes
	// a block), the blocks
	TEST_F(ResourceContainerTest, Layout)
	{
		const UID         first = UID::GenerateUID();
		const UID         soft = UID::GenerateUID();
		const Path        path = Save({first}, {soft}, "Content");
		const std::string bytes = ReadBytes(path);

		const size_t tableOffset = 48 + 16 * 2;
		const size_t blockOffset = tableOffset + 32;
		ASSERT_EQ(bytes.size(), blockOffset + std::strlen("Content"));
		EXPECT_EQ(bytes.compare(0, 6, "HRESRC"), 0);
		EXPECT_EQ(ReadAt<uint32_t>(bytes, 12), 7u);     // Cooker version
		EXPECT_EQ(ReadAt<uint64_t>(bytes, 16), 42u);    // Type
		EXPECT_EQ(ReadAt<uint64_t>(bytes, 24), 1234u);  // Asset content hash
		EXPECT_EQ(ReadAt<uint32_t>(bytes, 32), 1u);     // Mandatory dependencies
		EXPECT_EQ(ReadAt<uint32_t>(bytes, 36), 1u);     // Soft dependencies
		EXPECT_EQ(ReadAt<uint32_t>(bytes, 40), 1u);     // Data blocks
		EXPECT_EQ(ReadAt<uint64_t>(bytes, 48), first.GetLow());
		EXPECT_EQ(ReadAt<uint64_t>(bytes, 56), first.GetHigh());
		EXPECT_EQ(ReadAt<uint64_t>(bytes, 64), soft.GetLow());
		EXPECT_EQ(ReadAt<uint64_t>(bytes, 72), soft.GetHigh());
		EXPECT_EQ(ReadAt<uint64_t>(bytes, tableOffset + 8), blockOffset); // The block's position, absolute
		EXPECT_EQ(bytes.compare(blockOffset, std::string::npos, "Content"), 0);
	}

	// Nothing undetermined written (no padding): the same content, the same bytes
	TEST_F(ResourceContainerTest, SameBytesForTheSameContent)
	{
		const UID dependency = UID::GenerateUID();
		EXPECT_EQ(ReadBytes(Save({dependency}, {}, "Content", "First.res")), ReadBytes(Save({dependency}, {}, "Content", "Second.res")));
	}
}
