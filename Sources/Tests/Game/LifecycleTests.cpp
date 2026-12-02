#include <gtest/gtest.h>

#include <HodEngine/Game/Component.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/World.hpp>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace hod::lifecycle_tests
{
	// What the components went through, in order: "<name of its entity> <hook>"
	static std::vector<std::string> events;

	/// @brief Records its hooks
	class RecordingComponent : public Component
	{
		REFLECTED_CLASS(RecordingComponent, Component)

	public:
		void OnConstruct() override
		{
			Record("Construct");
		}

		void OnAwake() override
		{
			Record("Awake");
			EXPECT_EQ(IsEnabledInHierarchy(), GetEnabled());
			if (_onAwake)
			{
				_onAwake();
			}
		}

		void OnEnable() override
		{
			Record("Enable");
			EXPECT_TRUE(IsEnabledInHierarchy());
		}

		void OnStart() override
		{
			Record("Start");
		}

		void OnDisable() override
		{
			Record("Disable");
			EXPECT_TRUE(IsEnabledInHierarchy()); // Its services still ready
		}

		void OnDestruct() override
		{
			Record("Destruct");
			EXPECT_FALSE(IsEnabledInHierarchy());
		}

		std::function<void()> _onAwake;

	private:
		void Record(const char* hook)
		{
			events.push_back(std::string(GetOwner()->GetName().CStr()) + " " + hook);
		}
	};

	DESCRIBE_REFLECTED_CLASS(RecordingComponent) {}

	class LifecycleTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			events.clear();
			_scene = DefaultAllocator::GetInstance().New<Scene>();
			_world.AddScene(_scene);
		}

		/// @brief Parent > Child, each with a RecordingComponent, the parent inactive: nothing activated yet
		void BuildInactiveBatch(RecordingComponent*& outParent, RecordingComponent*& outChild)
		{
			Entity* parent = _scene->CreateEntity("Parent");
			parent->SetActive(false);
			Entity* child = _scene->CreateEntity("Child");
			child->SetParent(parent);
			outParent = parent->AddComponent<RecordingComponent>();
			outChild = child->AddComponent<RecordingComponent>();
			events.clear();
		}

		/// @brief Destroyed with its descendants, and deleted: Scene::DestroyEntity only takes them out of the scene
		void Destroy(Entity* entity)
		{
			std::vector<Entity*> entities = {entity};
			for (size_t index = 0; index < entities.size(); ++index)
			{
				for (Entity* child : entities[index]->GetChildren())
				{
					entities.push_back(child);
				}
			}
			_scene->DestroyEntity(entity);
			for (Entity* destroyed : entities)
			{
				DefaultAllocator::GetInstance().Delete(destroyed);
			}
		}

		World  _world;
		Scene* _scene = nullptr;
	};

	TEST_F(LifecycleTest, EditorRunsTheEngineHooksOnly)
	{
		Entity*             entity = _scene->CreateEntity("Entity");
		RecordingComponent* component = entity->AddComponent<RecordingComponent>();
		EXPECT_EQ(events, std::vector<std::string>({"Entity Construct"}));
		EXPECT_TRUE(component->IsEnabledInHierarchy());

		// Unchecked then checked in the inspector: out of effect, then in effect again
		events.clear();
		component->SetEnabled(false);
		EXPECT_FALSE(component->IsEnabledInHierarchy());
		component->SetEnabled(true);
		EXPECT_TRUE(component->IsEnabledInHierarchy());
		entity->SetActive(false);
		EXPECT_FALSE(component->IsEnabledInHierarchy());
		EXPECT_TRUE(events.empty());

		// Disabled while its entity is inactive: nothing until the entity comes back, then still out of effect
		events.clear();
		component->SetEnabled(false);
		entity->SetActive(true);
		EXPECT_FALSE(component->IsEnabledInHierarchy());
		component->SetEnabled(true);
		EXPECT_TRUE(component->IsEnabledInHierarchy());
		EXPECT_TRUE(events.empty());

		events.clear();
		Destroy(entity);
		EXPECT_EQ(events, std::vector<std::string>({"Entity Destruct"}));
	}

	// What its services synchronize: each time it starts or stops being in effect, never otherwise, in the editor too
	TEST_F(LifecycleTest, ActivationTick)
	{
		Entity*             entity = _scene->CreateEntity("Entity");
		Entity*             child = _scene->CreateEntity("Child");
		child->SetParent(entity);
		RecordingComponent* component = child->AddComponent<RecordingComponent>();

		uint64_t lastTick = 0;
		auto hasChanged = [&]()
		{
			bool changed = component->GetActivationTick() > lastTick;
			lastTick = _world.AdvanceChangeTick();
			return changed;
		};
		EXPECT_TRUE(hasChanged());
		EXPECT_FALSE(hasChanged());

		component->SetEnabled(false);
		EXPECT_TRUE(hasChanged());
		component->SetEnabled(false);
		EXPECT_FALSE(hasChanged());

		// Disabled: its entity's changes don't change it
		entity->SetActive(false);
		entity->SetActive(true);
		EXPECT_FALSE(hasChanged());
		component->SetEnabled(true);
		EXPECT_TRUE(hasChanged());

		// Back to the same value in between: seen. Through an ancestor
		entity->SetActive(false);
		entity->SetActive(true);
		EXPECT_TRUE(component->IsEnabledInHierarchy());
		EXPECT_TRUE(hasChanged());
		Destroy(entity);
	}

	TEST_F(LifecycleTest, PlayGoesThroughEachStepForTheWholeBatch)
	{
		_world.SetEditorPlaying(true);
		RecordingComponent* parent = nullptr;
		RecordingComponent* child = nullptr;
		BuildInactiveBatch(parent, child);

		parent->GetOwner()->SetActive(true);
		EXPECT_EQ(events, std::vector<std::string>({"Parent Awake", "Child Awake", "Parent Enable", "Child Enable", "Parent Start", "Child Start"}));

		// Out of effect: the gameplay first, the children first
		events.clear();
		parent->GetOwner()->SetActive(false);
		EXPECT_EQ(events, std::vector<std::string>({"Child Disable", "Parent Disable"}));

		// Back: activated and enabled again, never awaked nor started twice
		events.clear();
		parent->GetOwner()->SetActive(true);
		EXPECT_EQ(events, std::vector<std::string>({"Parent Enable", "Child Enable"}));

		events.clear();
		Destroy(parent->GetOwner());
		EXPECT_EQ(events, std::vector<std::string>({"Child Disable", "Parent Disable", "Child Destruct", "Parent Destruct"}));
	}

	TEST_F(LifecycleTest, PlaySetEnabledPairsTheHooks)
	{
		_world.SetEditorPlaying(true);
		Entity*             entity = _scene->CreateEntity("Entity");
		RecordingComponent* component = entity->AddComponent<RecordingComponent>();
		EXPECT_EQ(events, std::vector<std::string>({"Entity Construct", "Entity Awake", "Entity Enable", "Entity Start"}));

		events.clear();
		component->SetEnabled(false);
		component->SetEnabled(false); // Once only
		component->SetEnabled(true);
		EXPECT_EQ(events, std::vector<std::string>({"Entity Disable", "Entity Enable"}));

		// Removed: out of effect first
		events.clear();
		entity->RemoveComponent(component);
		EXPECT_EQ(events, std::vector<std::string>({"Entity Disable", "Entity Destruct"}));
		Destroy(entity);
	}

	TEST_F(LifecycleTest, DisabledWhileAwakedBeforeItsStart)
	{
		_world.SetEditorPlaying(true);
		RecordingComponent* parent = nullptr;
		RecordingComponent* child = nullptr;
		BuildInactiveBatch(parent, child);

		// The parent awaked, not started yet, when the child's OnAwake disables it: never enabled
		child->_onAwake = [parent]() { parent->SetEnabled(false); };
		parent->GetOwner()->SetActive(true);
		EXPECT_EQ(parent->GetInternalState(), Component::InternalState::Started);
		EXPECT_FALSE(parent->IsEnabledInHierarchy());
		EXPECT_EQ(std::count(events.begin(), events.end(), "Parent Enable"), 0);
		EXPECT_EQ(std::count(events.begin(), events.end(), "Child Enable"), 1);

		// Destroyed: no OnDisable for what was never enabled
		events.clear();
		Destroy(parent->GetOwner());
		EXPECT_EQ(events, std::vector<std::string>({"Child Disable", "Child Destruct", "Parent Destruct"}));
	}
}
