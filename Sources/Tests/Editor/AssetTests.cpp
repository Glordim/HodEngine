#include <gtest/gtest.h>

#include <HodEngine/Core/FileSystem/Path.hpp>
#include <HodEngine/Editor/Asset.hpp>

#include <memory>

namespace hod
{
	// What another thread cooks with: the asset as it was, whatever becomes of it
	TEST(Asset, Snapshot)
	{
		Asset                        asset(Path("Folder/Goblin.texture"));
		const std::shared_ptr<Asset> snapshot = asset.CreateSnapshot();
		EXPECT_EQ(snapshot->GetUid(), asset.GetUid());
		EXPECT_EQ(snapshot->GetType(), asset.GetType());

		asset.SetPath(Path("Folder/Orc.texture"));
		EXPECT_EQ(asset.GetName(), "Orc");
		EXPECT_EQ(snapshot->GetName(), "Goblin");
		EXPECT_EQ(snapshot->GetPath(), Path("Folder/Goblin.texture"));
	}
}
