#include <gtest/gtest.h>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Editor/Cooker/Cooker.hpp>

namespace hod::cooker_tests
{
	/// @brief What a cooker's FillDataBlock declares, without cooking
	class TestCooker : public Cooker
	{
	public:
		using Cooker::AddDependencies;
		using Cooker::AddDependency;

	protected:
		bool FillDataBlock(const Asset& /*asset*/, uint32_t /*platforms*/, uint8_t /*configs*/, uint32_t /*languages*/) override
		{
			return true;
		}
	};

	// Once each, mandatory over soft whatever their order, never an invalid UID
	TEST(Cooker, DependenciesMerged)
	{
		TestCooker cooker;
		const UID  promoted = UID::GenerateUID();
		const UID  kept = UID::GenerateUID();
		const UID  soft = UID::GenerateUID();

		cooker.AddDependency(promoted, DependencyKind::Soft);
		cooker.AddDependency(promoted, DependencyKind::Mandatory); // Needed after all
		cooker.AddDependency(kept, DependencyKind::Mandatory);
		cooker.AddDependency(kept, DependencyKind::Soft);
		cooker.AddDependency(soft, DependencyKind::Soft);
		cooker.AddDependency(soft, DependencyKind::Soft);
		cooker.AddDependency(UID::INVALID_UID, DependencyKind::Mandatory);

		ASSERT_EQ(cooker.GetMandatoryDependencies().Size(), 2u);
		EXPECT_EQ(cooker.GetMandatoryDependencies()[0], promoted);
		EXPECT_EQ(cooker.GetMandatoryDependencies()[1], kept);
		ASSERT_EQ(cooker.GetSoftDependencies().Size(), 1u);
		EXPECT_EQ(cooker.GetSoftDependencies()[0], soft);
	}

	// Each UID of a document, of the kind given
	TEST(Cooker, DependenciesOfADocument)
	{
		TestCooker cooker;
		UID        first = UID::GenerateUID();
		UID        second = UID::GenerateUID();
		Document   document;
		ASSERT_TRUE(Serializer::Serialize(first, document.GetRootNode().AddChild("_first")));
		ASSERT_TRUE(Serializer::Serialize(second, document.GetRootNode().AddChild("_items").AddChild("").AddChild("_uid")));

		cooker.AddDependencies(document.GetRootNode(), DependencyKind::Mandatory);
		ASSERT_EQ(cooker.GetMandatoryDependencies().Size(), 2u);
		EXPECT_EQ(cooker.GetMandatoryDependencies()[0], first);
		EXPECT_EQ(cooker.GetMandatoryDependencies()[1], second);
		EXPECT_TRUE(cooker.GetSoftDependencies().Empty());
	}
}
