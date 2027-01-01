#include <gtest/gtest.h>

#include <Tests/Game/CookedResources.hpp>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Serialization/Serializer.hpp>
#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/GameSystems/Resource/Resource.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>

#include <atomic>
#include <functional>
#include <iterator>

namespace hod::resource_ref_tests
{
	/// @brief Counts the ones loaded
	class ReferencedResource : public Resource
	{
		REFLECTED_CLASS(ReferencedResource, Resource)

	public:
		~ReferencedResource() override
		{
			--_aliveCount;
		}

		bool Initialize(const ResourceContainer& /*resourceContainer*/) override
		{
			++_aliveCount;
			++_loadedCount;
			if (_onInitialize != nullptr)
			{
				_onInitialize(*this);
			}
			return true;
		}

		ResourceRef<ReferencedResource> _reference;

		static inline std::atomic<int>                         _aliveCount = 0;
		static inline std::atomic<int>                         _loadedCount = 0;
		static inline std::function<void(ReferencedResource&)> _onInitialize = nullptr;
	};

	DESCRIBE_REFLECTED_CLASS(ReferencedResource)
	{
		HOD_PROPERTY(_reference);
	}

	struct Nested
	{
		REFLECTED_CLASS_NO_VIRTUAL(Nested)

	public:
		ResourceRef<ReferencedResource>     _mandatory;
		SoftResourceRef<ReferencedResource> _soft;
	};

	DESCRIBE_REFLECTED_CLASS(Nested)
	{
		HOD_PROPERTY(_mandatory);
		HOD_PROPERTY(_soft);
	}

	class HolderBase
	{
		REFLECTED_CLASS_NO_PARENT(HolderBase)

	public:
		virtual ~HolderBase() = default;

		ResourceRef<ReferencedResource> _inherited;
	};

	DESCRIBE_REFLECTED_CLASS(HolderBase)
	{
		HOD_PROPERTY(_inherited);
	}

	class Holder : public HolderBase
	{
		REFLECTED_CLASS(Holder, HolderBase)

	public:
		int32_t                                     _value = 0;
		Vector<int32_t>                             _values;
		ResourceRef<ReferencedResource>             _mandatory;
		SoftResourceRef<ReferencedResource>         _soft;
		Vector<ResourceRef<ReferencedResource>>     _mandatoryArray;
		Vector<SoftResourceRef<ReferencedResource>> _softArray;
		Nested                                      _nested;
		Vector<Nested>                              _nestedArray;
	};

	DESCRIBE_REFLECTED_CLASS(Holder)
	{
		HOD_PROPERTY(_value);
		HOD_PROPERTY(_values);
		HOD_PROPERTY(_mandatory);
		HOD_PROPERTY(_soft);
		HOD_PROPERTY(_mandatoryArray);
		HOD_PROPERTY(_softArray);
		HOD_PROPERTY(_nested);
		HOD_PROPERTY(_nestedArray);
	}

	class ResourceRefTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			ReferencedResource::_aliveCount = 0;
			ReferencedResource::_loadedCount = 0;
			ReferencedResource::_onInitialize = nullptr;
		}

		void TearDown() override
		{
			ReferencedResource::_onInitialize = nullptr;
		}

		UID Cook()
		{
			ResourceContainer container;
			return _resources.Save(container);
		}

		/// @brief Each of its references with a resource of its own, as deserialized: none loaded
		void Read(Holder& holder)
		{
			Holder written;
			written._values = {1, 2};
			written._inherited.SetUid(Cook());
			written._mandatory.SetUid(Cook());
			written._soft.SetUid(Cook());
			for (uint32_t index = 0; index < 2; ++index)
			{
				written._mandatoryArray.EmplaceBack().SetUid(Cook());
				written._softArray.EmplaceBack().SetUid(Cook());
				Nested& nested = written._nestedArray.EmplaceBack();
				nested._mandatory.SetUid(Cook());
				nested._soft.SetUid(Cook());
			}
			written._nested._mandatory.SetUid(Cook());
			written._nested._soft.SetUid(Cook());

			Document document;
			ASSERT_TRUE(Serializer::Serialize(written, document.GetRootNode()));
			ASSERT_TRUE(Serializer::Deserialize(holder, document.GetRootNode()));
		}

		CookedResources _resources; // Before what references them
	};

	// Read: nothing loaded. Then the mandatory ones are, wherever they are in what holds them, not the soft ones
	TEST_F(ResourceRefTest, MandatoryLoadedWithWhatHoldsThem)
	{
		Holder holder;
		Read(holder);
		EXPECT_FALSE(holder._mandatory.IsLoaded());
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);

		ResourceRefBase::LoadMandatory(holder.GetReflectionDescriptorV(), &holder);
		EXPECT_EQ(ReferencedResource::_aliveCount, 7);
		EXPECT_TRUE(holder._inherited.IsLoaded());
		EXPECT_TRUE(holder._mandatory.IsLoaded());
		ASSERT_EQ(holder._mandatoryArray.Size(), 2u);
		EXPECT_TRUE(holder._mandatoryArray[0].IsLoaded());
		EXPECT_TRUE(holder._mandatoryArray[1].IsLoaded());
		EXPECT_TRUE(holder._nested._mandatory.IsLoaded());
		ASSERT_EQ(holder._nestedArray.Size(), 2u);
		EXPECT_TRUE(holder._nestedArray[0]._mandatory.IsLoaded());
		EXPECT_TRUE(holder._nestedArray[1]._mandatory.IsLoaded());

		EXPECT_FALSE(holder._soft.IsLoaded());
		EXPECT_FALSE(holder._softArray[0].IsLoaded());
		EXPECT_FALSE(holder._softArray[1].IsLoaded());
		EXPECT_FALSE(holder._nested._soft.IsLoaded());
		EXPECT_FALSE(holder._nestedArray[0]._soft.IsLoaded());
		EXPECT_FALSE(holder._nestedArray[1]._soft.IsLoaded());

		// There when used, nothing loaded then
		const int loadedCount = ReferencedResource::_loadedCount;
		EXPECT_NE(holder._mandatory.GetResource(), nullptr);
		EXPECT_EQ(ReferencedResource::_loadedCount, loadedCount);
	}

	// Collected without being loaded: the mandatory ones, the soft ones too with All (what a cooker lists), wherever they are in what holds them
	TEST_F(ResourceRefTest, CollectedByFilter)
	{
		Holder holder;
		Read(holder);
		ASSERT_EQ(holder._mandatoryArray.Size(), 2u);
		ASSERT_EQ(holder._softArray.Size(), 2u);
		ASSERT_EQ(holder._nestedArray.Size(), 2u);

		const ResourceRefBase* mandatoryOnes[] = {
			&holder._inherited, &holder._mandatory, &holder._mandatoryArray[0], &holder._mandatoryArray[1], &holder._nested._mandatory,
			&holder._nestedArray[0]._mandatory, &holder._nestedArray[1]._mandatory,
		};
		const ResourceRefBase* softOnes[] = {
			&holder._soft, &holder._softArray[0], &holder._softArray[1], &holder._nested._soft, &holder._nestedArray[0]._soft, &holder._nestedArray[1]._soft,
		};
		auto contains = [](const Vector<const ResourceRefBase*>& references, const ResourceRefBase* reference)
		{
			for (const ResourceRefBase* collected : references)
			{
				if (collected == reference)
				{
					return true;
				}
			}
			return false;
		};

		Vector<const ResourceRefBase*> mandatory;
		ResourceRefBase::CollectReferences(holder.GetReflectionDescriptorV(), &holder, mandatory, ReferenceFilter::Mandatory);
		EXPECT_EQ(mandatory.Size(), std::size(mandatoryOnes));
		for (const ResourceRefBase* reference : mandatoryOnes)
		{
			EXPECT_TRUE(contains(mandatory, reference));
		}

		Vector<const ResourceRefBase*> all;
		ResourceRefBase::CollectReferences(holder.GetReflectionDescriptorV(), &holder, all, ReferenceFilter::All);
		EXPECT_EQ(all.Size(), std::size(mandatoryOnes) + std::size(softOnes));
		for (const ResourceRefBase* reference : mandatoryOnes)
		{
			EXPECT_TRUE(contains(all, reference));
			EXPECT_TRUE(reference->IsMandatory());
		}
		for (const ResourceRefBase* reference : softOnes)
		{
			EXPECT_TRUE(contains(all, reference));
			EXPECT_FALSE(reference->IsMandatory()); // Its kind
		}

		EXPECT_EQ(ReferencedResource::_aliveCount, 0);
	}

	// What a cooker, a build scanning the project settings, finds in a document, nothing deserialized: each UID written by a ResourceRef, a
	// SoftResourceRef, a UID property (a setting naming an asset), as a string (a UI prefab instance's prefab); not what only looks like one
	TEST_F(ResourceRefTest, UidsWrittenInADocument)
	{
		Holder holder;
		Read(holder);
		Document document;
		ASSERT_TRUE(Serializer::Serialize(holder, document.GetRootNode()));
		DocumentNode& root = document.GetRootNode();

		UID property = UID::GenerateUID();
		ASSERT_TRUE(Serializer::Serialize(property, root.AddChild("_property")));
		const UID asString = UID::GenerateUID();
		root.AddChild("Prefab").SetString(asString.ToString());

		UID invalid;
		ASSERT_TRUE(Serializer::Serialize(invalid, root.AddChild("_invalid")));
		DocumentNode& moreThanAUid = root.AddChild("_moreThanAUid");
		moreThanAUid.AddChild("_low").SetInteger(1);
		moreThanAUid.AddChild("_high").SetInteger(2);
		moreThanAUid.AddChild("_other").SetInteger(3);
		DocumentNode& negative = root.AddChild("_negative");
		negative.AddChild("_low").SetInteger(-1);
		negative.AddChild("_high").SetInteger(2);
		DocumentNode& floatingPoint = root.AddChild("_floatingPoint");
		floatingPoint.AddChild("_low").SetFloat64(1.0);
		floatingPoint.AddChild("_high").SetInteger(2);
		root.AddChild("_notHexadecimal").SetString("zzzzzzzz-zzzz-zzzz-zzzz-zzzzzzzzzzzz");
		root.AddChild("_name").SetString("Goblin");

		Vector<UID> uids;
		ResourceRefBase::CollectUids(root, uids);

		const ResourceRefBase* references[] = {
			&holder._inherited, &holder._mandatory, &holder._soft, &holder._mandatoryArray[0], &holder._mandatoryArray[1], &holder._softArray[0],
			&holder._softArray[1], &holder._nested._mandatory, &holder._nested._soft, &holder._nestedArray[0]._mandatory, &holder._nestedArray[0]._soft,
			&holder._nestedArray[1]._mandatory, &holder._nestedArray[1]._soft,
		};
		auto contains = [&uids](const UID& uid)
		{
			for (const UID& collected : uids)
			{
				if (collected == uid)
				{
					return true;
				}
			}
			return false;
		};
		EXPECT_EQ(uids.Size(), std::size(references) + 2);
		for (const ResourceRefBase* reference : references)
		{
			EXPECT_TRUE(contains(reference->GetUid()));
		}
		EXPECT_TRUE(contains(property));
		EXPECT_TRUE(contains(asString));
		EXPECT_FALSE(contains(UID(1, 2)));
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);
	}

	TEST_F(ResourceRefTest, MandatoryLoadedAsSoonAsSet)
	{
		ResourceRef<ReferencedResource> reference;
		EXPECT_FALSE(reference.IsLoaded());

		const UID first = Cook();
		reference.SetUid(first);
		EXPECT_TRUE(reference.IsLoaded());
		EXPECT_EQ(reference.GetResource()->GetUid(), first);

		const UID second = Cook();
		reference.SetUid(second);
		EXPECT_EQ(ReferencedResource::_aliveCount, 1); // The first one let go of
		EXPECT_EQ(reference.GetResource()->GetUid(), second);

		reference.SetUid(UID::INVALID_UID);
		EXPECT_FALSE(reference.IsLoaded());
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);
	}

	TEST_F(ResourceRefTest, SoftLoadedByItsFirstUse)
	{
		SoftResourceRef<ReferencedResource> reference;
		EXPECT_EQ(reference.GetResource(), nullptr);

		const UID first = Cook();
		reference.SetUid(first);
		EXPECT_FALSE(reference.IsLoaded());
		EXPECT_EQ(ReferencedResource::_loadedCount, 0);

		ASSERT_NE(reference.GetResource(), nullptr);
		EXPECT_TRUE(reference.IsLoaded()); // Kept
		EXPECT_EQ(ReferencedResource::_aliveCount, 1);
		EXPECT_EQ(reference.GetResource()->GetUid(), first);
		EXPECT_EQ(ReferencedResource::_loadedCount, 1);

		// Set again: the previous one is let go of, the new one not loaded
		reference.SetUid(Cook());
		EXPECT_FALSE(reference.IsLoaded());
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);
		EXPECT_EQ(ReferencedResource::_loadedCount, 1);
	}

	// A property goes from one to the other, its data kept
	TEST_F(ResourceRefTest, SerializedTheSame)
	{
		ResourceRef<ReferencedResource> mandatory;
		mandatory.SetUid(Cook());
		Document document;
		ASSERT_TRUE(Serializer::Serialize(mandatory, document.GetRootNode()));

		SoftResourceRef<ReferencedResource> soft;
		ASSERT_TRUE(Serializer::Deserialize(soft, document.GetRootNode()));
		EXPECT_EQ(soft.GetUid(), mandatory.GetUid());

		Document softDocument;
		ASSERT_TRUE(Serializer::Serialize(soft, softDocument.GetRootNode()));
		ResourceRef<ReferencedResource> read;
		ASSERT_TRUE(Serializer::Deserialize(read, softDocument.GetRootNode()));
		EXPECT_EQ(read.GetUid(), mandatory.GetUid());
	}

	// Resources whose mandatory references lead back to the first one: loaded, but for the reference closing the cycle (an error), and deleted: they
	// don't keep each other
	TEST_F(ResourceRefTest, MandatoryCycleCut)
	{
		const UID first = Cook();
		const UID second = Cook();
		ReferencedResource::_onInitialize = [&](ReferencedResource& resource) { resource._reference.SetUid(resource.GetUid() == first ? second : first); };

		ResourceRef<ReferencedResource> reference;
		reference.SetUid(first);
		ASSERT_TRUE(reference.IsLoaded());
		EXPECT_EQ(ReferencedResource::_aliveCount, 2);
		ASSERT_TRUE(reference.GetResource()->_reference.IsLoaded());
		EXPECT_FALSE(reference.GetResource()->_reference.GetResource()->_reference.IsLoaded());

		reference.SetUid(UID::INVALID_UID);
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);
	}

	// A tool reading references without a ResourceManager: their UIDs only
	TEST(ResourceRef, WithoutAResourceManager)
	{
		ASSERT_EQ(ResourceManager::GetInstance(), nullptr);
		ResourceRef<ReferencedResource> reference;
		const UID                       uid = UID::GenerateUID();
		reference.SetUid(uid);
		EXPECT_EQ(reference.GetUid(), uid);
		EXPECT_FALSE(reference.IsLoaded());
		EXPECT_EQ(reference.GetResource(), nullptr);
	}
}
