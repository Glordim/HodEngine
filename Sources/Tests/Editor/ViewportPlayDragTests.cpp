#include <gtest/gtest.h>

#include <HodEngine/Core/ModuleHost.hpp>
#include <HodEngine/Game/World.hpp>
#include <HodEngine/GameEditor/EntityBasedTabEditor/ViewportPlayDrag.hpp>
#include <HodEngine/GameEditor/GameEditorRegistrar.hpp>

namespace hod::viewport_play_drag_tests
{
	int g_asked = 0;     // Types asked to begin, in all
	int g_destroyed = 0; // Drags ended

	class TestDrag : public ViewportPlayDrag
	{
	public:
		explicit TestDrag(int kind)
		: _kind(kind)
		{
		}

		~TestDrag() override
		{
			++g_destroyed;
		}

		void Update(const Vector2& position) override
		{
			_last = position;
		}

		void Draw(RenderView&, uint32_t) override {}

		int     _kind = 0;
		Vector2 _last = Vector2::Zero;
	};

	// Nothing to drag anywhere
	const ViewportPlayDragType& NothingType()
	{
		static const ViewportPlayDragType type {"Nothing", +[](game::World&, const Vector2&) -> ViewportPlayDrag*
		                                        {
			                                        ++g_asked;
			                                        return nullptr;
		                                        }};
		return type;
	}

	// Something to drag on the right half only
	const ViewportPlayDragType& RightType()
	{
		static const ViewportPlayDragType type {"Right", +[](game::World&, const Vector2& position) -> ViewportPlayDrag*
		                                        {
			                                        ++g_asked;
			                                        return position.GetX() > 0.0f ? DefaultAllocator::GetInstance().New<TestDrag>(1) : nullptr;
		                                        }};
		return type;
	}

	// Something to drag everywhere
	const ViewportPlayDragType& EverywhereType()
	{
		static const ViewportPlayDragType type {"Everywhere", +[](game::World&, const Vector2&) -> ViewportPlayDrag*
		                                        {
			                                        ++g_asked;
			                                        return DefaultAllocator::GetInstance().New<TestDrag>(2);
		                                        }};
		return type;
	}

	// The types in their order, the first giving a drag starts it, the next ones not asked; nothing there: no drag
	TEST(ViewportPlayDrag, TypesAskedInOrder)
	{
		game::World world;
		int         viewport = 0;
		ModuleHost  host;
		EXPECT_TRUE(host.Start("Module",
		                       [](ModuleRegistration& registration)
		                       {
			                       GameEditorRegistrar registrar(registration);
			                       return registrar.RegisterViewportPlayDrag(NothingType()) && registrar.RegisterViewportPlayDrag(RightType()) &&
			                              registrar.RegisterViewportPlayDrag(EverywhereType());
		                       }));

		g_asked = 0;
		EXPECT_TRUE(ViewportPlayDragRegistry::Begin(&viewport, world, Vector2(1.0f, 0.0f)));
		EXPECT_EQ(g_asked, 2); // Not the last one
		TestDrag* drag = static_cast<TestDrag*>(ViewportPlayDragRegistry::Get(&viewport));
		ASSERT_NE(drag, nullptr);
		EXPECT_EQ(drag->_kind, 1);

		EXPECT_TRUE(ViewportPlayDragRegistry::Begin(&viewport, world, Vector2(-1.0f, 0.0f)));
		EXPECT_EQ(static_cast<TestDrag*>(ViewportPlayDragRegistry::Get(&viewport))->_kind, 2);
		ViewportPlayDragRegistry::End(&viewport);
		EXPECT_EQ(ViewportPlayDragRegistry::Get(&viewport), nullptr);

		host.StopAll();
		EXPECT_FALSE(ViewportPlayDragRegistry::Begin(&viewport, world, Vector2(1.0f, 0.0f))); // None registered anymore
	}

	// One drag per viewport, ended by End, by another Begin there, by its world going, by its type unregistered (its module unloading): deleted each time
	TEST(ViewportPlayDrag, EndedAndDeleted)
	{
		game::World world;
		int         viewport = 0;
		int         otherViewport = 0;
		ModuleHost  host;
		EXPECT_TRUE(host.Start("Module", [](ModuleRegistration& registration) { return GameEditorRegistrar(registration).RegisterViewportPlayDrag(EverywhereType()); }));
		EXPECT_TRUE(host.Start("Again", [](ModuleRegistration& registration)
		                       { return GameEditorRegistrar(registration).RegisterViewportPlayDrag(EverywhereType()) == false; }));
		host.StopLast(1); // The refused one's undo: the first stays
		g_destroyed = 0;

		ASSERT_TRUE(ViewportPlayDragRegistry::Begin(&viewport, world, Vector2::Zero));
		ViewportPlayDragRegistry::End(&viewport);
		EXPECT_EQ(g_destroyed, 1);
		ViewportPlayDragRegistry::End(&viewport); // None: nothing
		EXPECT_EQ(g_destroyed, 1);

		ASSERT_TRUE(ViewportPlayDragRegistry::Begin(&viewport, world, Vector2::Zero));
		ASSERT_TRUE(ViewportPlayDragRegistry::Begin(&viewport, world, Vector2::Zero));
		EXPECT_EQ(g_destroyed, 2);

		ASSERT_TRUE(ViewportPlayDragRegistry::Begin(&otherViewport, world, Vector2::Zero));
		ViewportPlayDragRegistry::Get(&otherViewport)->Update(Vector2::One);
		EXPECT_EQ(static_cast<TestDrag*>(ViewportPlayDragRegistry::Get(&otherViewport))->_last, Vector2::One);
		EXPECT_EQ(g_destroyed, 2); // Each viewport its own

		// A world going: its drags only
		game::World otherWorld;
		int         thirdViewport = 0;
		ASSERT_TRUE(ViewportPlayDragRegistry::Begin(&thirdViewport, otherWorld, Vector2::Zero));
		ViewportPlayDragRegistry::EndDragsOf(otherWorld);
		EXPECT_EQ(g_destroyed, 3);
		EXPECT_EQ(ViewportPlayDragRegistry::Get(&thirdViewport), nullptr);
		EXPECT_NE(ViewportPlayDragRegistry::Get(&viewport), nullptr);

		host.StopAll();
		EXPECT_EQ(g_destroyed, 5);
		EXPECT_EQ(ViewportPlayDragRegistry::Get(&viewport), nullptr);
		EXPECT_EQ(ViewportPlayDragRegistry::Get(&otherViewport), nullptr);
	}
}
