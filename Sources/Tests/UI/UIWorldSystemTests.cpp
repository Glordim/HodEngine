#include <gtest/gtest.h>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/World.hpp>
#include <HodEngine/GameSystems/Frame/FrameSequencer.hpp>
#include <HodEngine/UI/Button.hpp>
#include <HodEngine/UI/Canvas.hpp>
#include <HodEngine/UI/Node.hpp>
#include <HodEngine/UIComponents/Components/UIComponent.hpp>
#include <HodEngine/UIComponents/UIWorldSystem.hpp>

#include <functional>

namespace hod::ui_world_system_tests
{
	/// @brief Counts its updates and their time
	class TimeButton : public Button
	{
	public:
		void Update(float deltaTime) override
		{
			++_updates;
			_elapsed += deltaTime;
			if (_onUpdate)
			{
				_onUpdate();
			}
		}

		int                   _updates = 0;
		float                 _elapsed = 0.0f;
		std::function<void()> _onUpdate;
	};

	class UIWorldSystemTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			FrameSequencer::CreateInstance(); // For World::Init
			ASSERT_TRUE(game::WorldSystemRegistry::Register(UIWorldSystem::GetType()));
			_world = DefaultAllocator::GetInstance().New<game::World>();
			_world->Init();
			_scene = _world->CreateScene();
		}

		void TearDown() override
		{
			DefaultAllocator::GetInstance().Delete(_world);
			game::WorldSystemRegistry::Unregister(UIWorldSystem::GetType());
			FrameSequencer::DestroyInstance();
		}

		UIComponent* NewUI(UIComponent::TimeMode timeMode)
		{
			UIComponent* component = _scene->CreateEntity("UI")->AddComponent<UIComponent>();
			component->SetTimeMode(timeMode);
			return component;
		}

		static TimeButton& AddButton(UIComponent& component)
		{
			Node* node = DefaultAllocator::GetInstance().New<Node>();
			component.GetCanvas()->AddChild(node);
			return node->SetInteraction<TimeButton>();
		}

		/// @brief As World::UpdatePlaying does for a frame
		void Frame(float realDeltaTime)
		{
			_world->GetTime().Advance(realDeltaTime);
			UIWorldSystem::Get(*_world)->OnUpdate(_world->GetTime().GetDeltaTime());
		}

		game::World* _world = nullptr;
		Scene*       _scene = nullptr;
	};

	// Slowed down then paused by the time scale: the scaled canvases only. A freeze: the world's capped delta for both
	TEST_F(UIWorldSystemTest, TimeModes)
	{
		_world->SetEditorPlaying(true);
		EXPECT_EQ(UIComponent().GetTimeMode(), UIComponent::TimeMode::Unscaled); // By default
		TimeButton& unscaled = AddButton(*NewUI(UIComponent::TimeMode::Unscaled));
		TimeButton& scaled = AddButton(*NewUI(UIComponent::TimeMode::Scaled));

		_world->GetTime().SetTimeScale(0.5f);
		Frame(0.04f);
		EXPECT_FLOAT_EQ(unscaled._elapsed, 0.04f);
		EXPECT_FLOAT_EQ(scaled._elapsed, 0.02f);

		_world->GetTime().SetTimeScale(0.0f);
		Frame(0.04f);
		EXPECT_FLOAT_EQ(unscaled._elapsed, 0.08f);
		EXPECT_FLOAT_EQ(scaled._elapsed, 0.02f);

		_world->GetTime().SetTimeScale(1.0f);
		Frame(30.0f);
		EXPECT_FLOAT_EQ(unscaled._elapsed, 0.08f + _world->GetTime().GetMaxDeltaTime());
		EXPECT_FLOAT_EQ(scaled._elapsed, 0.02f + _world->GetTime().GetMaxDeltaTime());
	}

	// The editor, a pause: updated each frame (what changed is applied), no time elapsed
	TEST_F(UIWorldSystemTest, NoTimeWhileNotRunning)
	{
		TimeButton& button = AddButton(*NewUI(UIComponent::TimeMode::Unscaled));
		_world->Update();
		EXPECT_EQ(button._updates, 1);

		_world->SetEditorPlaying(true);
		_world->SetEditorPaused(true);
		_world->Update();
		EXPECT_EQ(button._updates, 2);
		EXPECT_EQ(button._elapsed, 0.0f);

		_world->SetEditorPaused(false);
		_world->Update(); // Once a frame when running too
		EXPECT_EQ(button._updates, 3);
	}

	// One destroyed by the update of another (an animation finished...): skipped. Its scene removed: not updated anymore
	TEST_F(UIWorldSystemTest, DestroyedMeanwhile)
	{
		_world->SetEditorPlaying(true);
		TimeButton&  first = AddButton(*NewUI(UIComponent::TimeMode::Unscaled));
		UIComponent* other = NewUI(UIComponent::TimeMode::Unscaled);
		AddButton(*other);
		Entity* otherEntity = other->GetOwner();
		first._onUpdate = [this, otherEntity]() { _scene->DestroyEntity(otherEntity); }; // Updated once only
		Frame(0.01f);
		EXPECT_EQ(first._updates, 1);

		_world->RemoveScene(_scene);
		Frame(0.01f); // Their canvases destroyed
		DefaultAllocator::GetInstance().Delete(_scene);
		Frame(0.01f);
	}
}
