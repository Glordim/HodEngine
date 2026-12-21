#include <gtest/gtest.h>

#include <Tests/Game/CookedResources.hpp>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Core/Stream/MemoryStream.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>
#include <HodEngine/Renderer/Resource/FontFaceResource.hpp>
#include <HodEngine/Renderer/Resource/FontResource.hpp>
#include <HodEngine/UI/AnchoredLayoutParams.hpp>
#include <HodEngine/UI/Canvas.hpp>
#include <HodEngine/UI/InteractionFactory.hpp>
#include <HodEngine/UI/LayoutFactory.hpp>
#include <HodEngine/UI/LayoutParamsFactory.hpp>
#include <HodEngine/UI/Node.hpp>
#include <HodEngine/UI/NodeFactory.hpp>
#include <HodEngine/UI/TextNode.hpp>
#include <HodEngine/UI/View.hpp>
#include <HodEngine/UI/ViewFactory.hpp>

#include <atomic>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace hod::ui_reference_loading_tests
{
	/// @brief Stands for a texture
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
			return true;
		}

		static inline std::atomic<int> _aliveCount = 0;
	};

	DESCRIBE_REFLECTED_CLASS(ReferencedResource) {}

	class ReferencingNode : public Node
	{
		REFLECTED_CLASS(ReferencingNode, Node)

	public:
		ResourceRef<ReferencedResource>     _mandatory;
		SoftResourceRef<ReferencedResource> _soft;
	};

	DESCRIBE_REFLECTED_CLASS(ReferencingNode)
	{
		HOD_PROPERTY(_mandatory);
		HOD_PROPERTY(_soft);
	}

	class ReferencingView : public View
	{
		REFLECTED_CLASS(ReferencingView, View)

	public:
		ResourceRef<ReferencedResource> _mandatory;
	};

	DESCRIBE_REFLECTED_CLASS(ReferencingView)
	{
		HOD_PROPERTY(_mandatory);
	}

	class UIReferenceLoadingTest : public ::testing::Test
	{
	protected:
		static void SetUpTestSuite()
		{
			NodeFactory* nodeFactory = NodeFactory::CreateInstance();
			nodeFactory->Register<Node>();
			nodeFactory->Register<ReferencingNode>();
			nodeFactory->Register<TextNode>();
			LayoutParamsFactory::CreateInstance()->Register<AnchoredLayoutParams>();
			LayoutFactory::CreateInstance();
			InteractionFactory::CreateInstance();
			ViewFactory::CreateInstance()->Register<ReferencingView>();
		}

		static void TearDownTestSuite()
		{
			ViewFactory::DestroyInstance();
			InteractionFactory::DestroyInstance();
			LayoutFactory::DestroyInstance();
			LayoutParamsFactory::DestroyInstance();
			NodeFactory::DestroyInstance();
		}

		void SetUp() override
		{
			ReferencedResource::_aliveCount = 0;
		}

		UID Cook()
		{
			ResourceContainer container;
			return _resources.Save(container);
		}

		/// @brief Of a font file of the Text tests
		UID CookFontFace(const char* fileName)
		{
			std::ifstream     file(std::string(TESTS_TEXT_FIXTURES_DIR) + "/Fonts/" + fileName, std::ios::binary);
			std::vector<char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
			EXPECT_FALSE(data.empty());
			MemoryStream stream;
			stream.Write(data.data(), static_cast<uint32_t>(data.size()));
			stream.Seek(0, Stream::SeekOrigin::Begin);
			ResourceContainer container;
			container.SetDataBlock("ttf", stream, false);
			return _resources.Save(container);
		}

		/// @brief As FontCooker writes it, without fallbacks
		UID CookFont(const UID& regular, const UID& bold)
		{
			MemoryStream stream;
			auto         write = [&stream](const auto& value) { stream.Write(&value, sizeof(value)); };
			auto         writeStyle = [&write](const UID& face, FontResource::Weight weight)
			{
				write(face.GetLow());
				write(face.GetHigh());
				write(weight);
				write(false);
			};
			write(uint32_t(2));
			writeStyle(regular, FontResource::Weight::Regular);
			writeStyle(bold, FontResource::Weight::Bold);
			write(uint32_t(0));
			stream.Seek(0, Stream::SeekOrigin::Begin);
			ResourceContainer container;
			container.SetDataBlock("Info", stream, false);
			return _resources.Save(container);
		}

		CookedResources _resources; // Before what references them
	};

	// With the canvas they are read in: the nodes' at any depth, their view's, not the soft ones
	TEST_F(UIReferenceLoadingTest, WithTheirCanvas)
	{
		Document document;
		{
			Canvas           canvas;
			Node*            panel = DefaultAllocator::GetInstance().New<Node>();
			ReferencingNode* node = DefaultAllocator::GetInstance().New<ReferencingNode>();
			canvas.AddChild(panel);
			panel->AddChild(node);
			node->_mandatory.SetUid(Cook());
			node->_soft.SetUid(Cook());
			panel->SetView<ReferencingView>()._mandatory.SetUid(Cook());
			ASSERT_TRUE(canvas.SerializeInDocument(document.GetRootNode()));
		}
		ASSERT_EQ(ReferencedResource::_aliveCount, 0);

		{
			Canvas canvas;
			ASSERT_TRUE(canvas.DeserializeFromDocument(document.GetRootNode()));
			Node*            panel = canvas.GetRootNode()->GetChildren()[0];
			ReferencingNode* node = static_cast<ReferencingNode*>(panel->GetChildren()[0]);
			EXPECT_TRUE(node->_mandatory.IsLoaded());
			EXPECT_FALSE(node->_soft.IsLoaded());
			EXPECT_TRUE(panel->GetView<ReferencingView>()->_mandatory.IsLoaded());
			EXPECT_EQ(ReferencedResource::_aliveCount, 2);
		}
		EXPECT_EQ(ReferencedResource::_aliveCount, 0);
	}

	// A font only names its faces: the one a text is drawn with is loaded with the canvas, not the others
	TEST_F(UIReferenceLoadingTest, TheFacesTheTextsAreDrawnWith)
	{
		const UID regular = CookFontFace("NotoSans-Regular.ttf");
		const UID bold = CookFontFace("Silkscreen-Regular.ttf");
		Document  document;
		{
			Canvas    canvas;
			TextNode* text = DefaultAllocator::GetInstance().New<TextNode>();
			canvas.AddChild(text);
			ResourceRef<FontResource> font;
			font.SetUid(CookFont(regular, bold));
			text->SetFont(font);
			ASSERT_TRUE(canvas.SerializeInDocument(document.GetRootNode()));
		}

		Canvas canvas;
		ASSERT_TRUE(canvas.DeserializeFromDocument(document.GetRootNode()));

		// Their files gone, only what is loaded is there
		_resources.DeleteFile(regular);
		_resources.DeleteFile(bold);
		EXPECT_NE(ResourceManager::GetInstance()->GetResource<FontFaceResource>(regular), nullptr);
		EXPECT_EQ(ResourceManager::GetInstance()->GetResource<FontFaceResource>(bold), nullptr); // An error
	}
}
