#include <gtest/gtest.h>

#include <HodEngine/Game/Component.hpp>
#include <HodEngine/Game/ComponentFactory.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/World.hpp>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/GameSystems/Frame/FrameSequencer.hpp>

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

		void OnUpdate(float /*deltaTime*/) override
		{
			Record("Update");
			if (_onUpdate)
			{
				_onUpdate();
			}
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
		std::function<void()> _onUpdate;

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
		_scene->DestroyEntity(entity);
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
		_scene->DestroyEntity(entity);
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
		_scene->DestroyEntity(parent->GetOwner());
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
		_scene->DestroyEntity(entity);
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
		_scene->DestroyEntity(parent->GetOwner());
		EXPECT_EQ(events, std::vector<std::string>({"Child Disable", "Child Destruct", "Parent Destruct"}));
	}

	// ---------------------------------------------------------------------------------------------------------------------------------
	// A scene's life in a world: nothing constructed out of one, AddScene as one batch, RemoveScene ending the lives

	static size_t Count(const std::string& hook)
	{
		return std::count_if(events.begin(), events.end(), [&](const std::string& event) { return event.ends_with(" " + hook); });
	}

	/// @brief Every event of first before every event of then (each present)
	static bool AllBefore(const std::string& first, const std::string& then)
	{
		size_t lastFirst = 0;
		size_t firstThen = events.size();
		bool   foundFirst = false;
		for (size_t index = 0; index < events.size(); ++index)
		{
			if (events[index].ends_with(" " + first))
			{
				lastFirst = index;
				foundFirst = true;
			}
			if (events[index].ends_with(" " + then) && index < firstThen)
			{
				firstThen = index;
			}
		}
		return foundFirst && firstThen < events.size() && lastFirst < firstThen;
	}

	/// @brief A world (not initialized: no frame job nor systems needed) and a scene, not in it
	class SceneLifecycleTest : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			events.clear();
			ComponentFactory::CreateInstance(); // To load it (cloned, deserialized)
			ComponentFactory::GetInstance()->Register<RecordingComponent>();
			_scene = DefaultAllocator::GetInstance().New<Scene>();
		}

		void TearDown() override
		{
			if (_scene != nullptr && _scene->GetWorld() == nullptr)
			{
				DefaultAllocator::GetInstance().Delete(_scene); // Otherwise its world's
			}
			ComponentFactory::DestroyInstance();
		}

		/// @brief Root > Child, and Other: three entities with a RecordingComponent
		void Build(Scene& scene)
		{
			Entity* root = scene.CreateEntity("Root");
			Entity* child = scene.CreateEntity("Child");
			child->SetParent(root);
			scene.CreateEntity("Other");
			for (const auto& entityPair : scene.GetEntities())
			{
				entityPair.second->AddComponent<RecordingComponent>();
			}
		}

		World  _world;
		Scene* _scene = nullptr;
	};

	// Prepared out of a world (loaded, built, changed): nothing constructed, no service touched
	TEST_F(SceneLifecycleTest, NothingConstructedOutOfAWorld)
	{
		Build(*_scene);
		for (const auto& entityPair : _scene->GetEntities())
		{
			Entity* entity = entityPair.second;
			entity->SetActive(false);
			entity->SetActive(true);
			EXPECT_EQ(entity->GetInternalState(), Entity::InternalState::None);
			EXPECT_FALSE(entity->IsActiveInHierarchy());
			EXPECT_EQ(entity->GetComponents()[0]->GetInternalState(), Component::InternalState::None);
		}
		Entity* source = _scene->CreateEntity("Source");
		_scene->Instantiate(source, nullptr);
		EXPECT_TRUE(events.empty());
	}

	TEST_F(SceneLifecycleTest, AddedInTheEditorConstructedOnly)
	{
		Build(*_scene);
		EXPECT_TRUE(_world.AddScene(_scene));
		EXPECT_EQ(_scene->GetWorld(), &_world);
		EXPECT_EQ(events.size(), 3u);
		EXPECT_EQ(Count("Construct"), 3u);
		for (const auto& entityPair : _scene->GetEntities())
		{
			EXPECT_TRUE(entityPair.second->GetComponents()[0]->IsEnabledInHierarchy());
		}
	}

	// Its roots together: every component awaked before any is enabled, every one enabled before any is started
	TEST_F(SceneLifecycleTest, AddedInPlayEachStepForAll)
	{
		_world.SetEditorPlaying(true);
		Build(*_scene);
		_world.AddScene(_scene);
		EXPECT_EQ(Count("Start"), 3u);
		EXPECT_TRUE(AllBefore("Construct", "Awake"));
		EXPECT_TRUE(AllBefore("Awake", "Enable"));
		EXPECT_TRUE(AllBefore("Enable", "Start"));
	}

	// Ended as destroyed, its roots together; kept, back to not constructed, given back
	TEST_F(SceneLifecycleTest, RemovedEndsTheirLives)
	{
		_world.SetEditorPlaying(true);
		Build(*_scene);
		_world.AddScene(_scene);
		events.clear();

		EXPECT_TRUE(_world.RemoveScene(_scene));
		EXPECT_EQ(Count("Disable"), 3u);
		EXPECT_EQ(Count("Destruct"), 3u);
		EXPECT_TRUE(AllBefore("Disable", "Destruct"));
		EXPECT_EQ(_scene->GetWorld(), nullptr);
		EXPECT_TRUE(_world.GetScenes().Empty());
		EXPECT_EQ(_scene->GetEntities().size(), 3u);
		for (const auto& entityPair : _scene->GetEntities())
		{
			EXPECT_EQ(entityPair.second->GetInternalState(), Entity::InternalState::None);
			EXPECT_FALSE(entityPair.second->GetComponents()[0]->IsEnabledInHierarchy());
		}

		// Out of a world again: nothing constructed
		events.clear();
		_scene->CreateEntity("Later")->AddComponent<RecordingComponent>();
		EXPECT_TRUE(events.empty());
	}

	// Removed then added again, to another world: they live again from their construction
	TEST_F(SceneLifecycleTest, AddedAgain)
	{
		_world.SetEditorPlaying(true);
		Build(*_scene);
		_world.AddScene(_scene);
		_world.RemoveScene(_scene);
		events.clear();

		World other;
		other.SetEditorPlaying(true);
		EXPECT_TRUE(other.AddScene(_scene));
		EXPECT_EQ(Count("Construct"), 3u);
		EXPECT_EQ(Count("Awake"), 3u);
		EXPECT_EQ(Count("Start"), 3u);
		EXPECT_TRUE(other.RemoveScene(_scene));
	}

	// In one world at a time; removed only from its own
	TEST_F(SceneLifecycleTest, OneWorldAtATime)
	{
		World other;
		EXPECT_TRUE(_world.AddScene(_scene));
		EXPECT_FALSE(other.AddScene(_scene));
		EXPECT_FALSE(_world.AddScene(_scene));
		EXPECT_FALSE(other.RemoveScene(_scene));
		EXPECT_EQ(_scene->GetWorld(), &_world);
		EXPECT_EQ(_world.GetScenes().Size(), 1u);
	}

	// Constructed in the editor, then played (the editor plays a copy of its world): awaked, enabled, started, not constructed again
	TEST_F(SceneLifecycleTest, PlayedOnceConstructed)
	{
		Build(*_scene);
		_world.AddScene(_scene);
		Entity* persistent = _world.CreateEntity("Persistent");
		persistent->AddComponent<RecordingComponent>();
		events.clear();

		_world.SetEditorPlaying(true);
		EXPECT_EQ(Count("Construct"), 0u);
		EXPECT_EQ(Count("Awake"), 4u);
		EXPECT_EQ(Count("Start"), 4u);
		EXPECT_TRUE(AllBefore("Awake", "Enable"));
	}

	// The copy of the editor's world: its scenes and its persistent entities, constructed in the editor's way
	TEST_F(SceneLifecycleTest, Cloned)
	{
		FrameSequencer::CreateInstance(); // For World::Init
		Build(*_scene);
		_world.AddScene(_scene);
		_world.CreateEntity("Persistent")->AddComponent<RecordingComponent>();
		events.clear();

		World* clone = _world.Clone();
		ASSERT_EQ(clone->GetScenes().Size(), 1u);
		EXPECT_NE(clone->GetScenes()[0], _scene);
		EXPECT_EQ(clone->GetScenes()[0]->GetEntities().size(), 3u);
		EXPECT_EQ(clone->GetPersistentScene()->GetEntities().size(), 1u);
		EXPECT_EQ(Count("Construct"), 4u);
		EXPECT_EQ(Count("Awake"), 0u);

		DefaultAllocator::GetInstance().Delete(clone);
		FrameSequencer::DestroyInstance();
	}

	// Loaded into a scene of a world (the editor's undo): activated as one batch; out of a world: not
	TEST_F(SceneLifecycleTest, Deserialized)
	{
		Build(*_scene);
		Document document;
		ASSERT_TRUE(_scene->SerializeInDocument(document.GetRootNode()));

		Scene* loaded = DefaultAllocator::GetInstance().New<Scene>();
		ASSERT_TRUE(loaded->DeserializeFromDocument(document.GetRootNode()));
		EXPECT_TRUE(events.empty());
		DefaultAllocator::GetInstance().Delete(loaded);

		Scene* inWorld = _world.CreateScene();
		ASSERT_TRUE(inWorld->DeserializeFromDocument(document.GetRootNode()));
		EXPECT_EQ(Count("Construct"), 3u);
	}

	// Destroyed with its descendants, deleted (the leak detector checks it)
	TEST_F(SceneLifecycleTest, DestroyedEntityDeleted)
	{
		Build(*_scene);
		_world.AddScene(_scene);
		Entity*    root = nullptr;
		WeakEntity child;
		for (const auto& entityPair : _scene->GetEntities())
		{
			if (entityPair.second->GetName() == "Root")
			{
				root = entityPair.second;
			}
			if (entityPair.second->GetName() == "Child")
			{
				child = WeakEntity(entityPair.second);
			}
		}
		ASSERT_NE(root, nullptr);
		events.clear();

		_world.DestroyEntity(root);
		EXPECT_EQ(Count("Destruct"), 2u);
		EXPECT_EQ(child.Get(), nullptr);
		EXPECT_EQ(_scene->GetEntities().size(), 1u);
		EXPECT_EQ(_scene->GetRootEntities().Size(), 1u);
	}

	TEST_F(SceneLifecycleTest, DestroyedScene)
	{
		Scene* first = _world.CreateScene();
		Scene* second = _world.CreateScene();
		Build(*second);
		events.clear();

		_world.DestroyScene(second);
		EXPECT_EQ(Count("Destruct"), 3u);
		ASSERT_EQ(_world.GetScenes().Size(), 1u);
		EXPECT_EQ(_world.GetScenes()[0], first);
	}

	// From the update of one of its components: ended at once, deleted at the end of the frame; the other scenes updated
	TEST_F(SceneLifecycleTest, DestroyedFromItsOwnUpdate)
	{
		_world.SetEditorPlaying(true);
		Scene* doomed = _world.CreateScene();
		Scene* kept = _world.CreateScene();
		RecordingComponent* destroyer = doomed->CreateEntity("Destroyer")->AddComponent<RecordingComponent>();
		destroyer->_onUpdate = [&]() { _world.DestroyScene(doomed); };
		kept->CreateEntity("Kept")->AddComponent<RecordingComponent>();
		events.clear();

		_world.Update();
		EXPECT_EQ(std::count(events.begin(), events.end(), "Destroyer Update"), 1);
		EXPECT_EQ(std::count(events.begin(), events.end(), "Destroyer Destruct"), 1);
		EXPECT_EQ(std::count(events.begin(), events.end(), "Kept Update"), 1);
		ASSERT_EQ(_world.GetScenes().Size(), 1u);
		EXPECT_EQ(_world.GetScenes()[0], kept);
	}

	// Another one, not updated yet in this frame, removed and deleted there by its owner: not updated anymore
	TEST_F(SceneLifecycleTest, OtherRemovedFromAnUpdate)
	{
		_world.SetEditorPlaying(true);
		Scene* killer = _world.CreateScene();
		Scene* doomed = _world.CreateScene(); // After it
		RecordingComponent* destroyer = killer->CreateEntity("Killer")->AddComponent<RecordingComponent>();
		destroyer->_onUpdate = [&]()
		{
			if (doomed != nullptr)
			{
				_world.RemoveScene(doomed);
				DefaultAllocator::GetInstance().Delete(doomed);
				doomed = nullptr;
			}
		};
		doomed->CreateEntity("Doomed")->AddComponent<RecordingComponent>();
		events.clear();

		_world.Update();
		EXPECT_EQ(std::count(events.begin(), events.end(), "Doomed Destruct"), 1);
		EXPECT_EQ(std::count(events.begin(), events.end(), "Doomed Update"), 0);
		EXPECT_EQ(_world.GetScenes().Size(), 1u);
	}

	// From an update: constructed and started at once, updated from the next frame
	TEST_F(SceneLifecycleTest, AddedFromAnUpdate)
	{
		_world.SetEditorPlaying(true);
		RecordingComponent* adder = _world.CreateScene()->CreateEntity("Adder")->AddComponent<RecordingComponent>();
		_scene->CreateEntity("Added")->AddComponent<RecordingComponent>();
		adder->_onUpdate = [&]()
		{
			if (_scene->GetWorld() == nullptr)
			{
				_world.AddScene(_scene);
			}
		};
		events.clear();

		_world.Update();
		EXPECT_EQ(std::count(events.begin(), events.end(), "Added Start"), 1);
		EXPECT_EQ(std::count(events.begin(), events.end(), "Added Update"), 0);
		_world.Update();
		EXPECT_EQ(std::count(events.begin(), events.end(), "Added Update"), 1);
	}

	// Emptied: its scenes deleted, its persistent entities destroyed
	TEST_F(SceneLifecycleTest, Cleared)
	{
		Build(*_world.CreateScene());
		_world.CreateEntity("Persistent")->AddComponent<RecordingComponent>();
		events.clear();

		_world.Clear();
		EXPECT_EQ(Count("Destruct"), 4u);
		EXPECT_TRUE(_world.GetScenes().Empty());
		EXPECT_TRUE(_world.GetPersistentScene()->GetEntities().empty());
	}

	// The entities created in the world itself are updated too
	TEST_F(SceneLifecycleTest, PersistentUpdated)
	{
		_world.SetEditorPlaying(true);
		_world.CreateEntity("Persistent")->AddComponent<RecordingComponent>();
		events.clear();
		_world.Update();
		EXPECT_EQ(Count("Update"), 1u);
	}
}
