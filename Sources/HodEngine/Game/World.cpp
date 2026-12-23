#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/World.hpp"

#include "HodEngine/Game/Scene.hpp"

#include "HodEngine/Game/Component.hpp"
#include "HodEngine/Game/ComponentFactory.hpp"
#include "HodEngine/Game/TimeSettings.hpp"
#include "HodEngine/Game/WeakComponent.hpp"

#include "HodEngine/Core/Math.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include "HodEngine/Core/Serialization/Serializer.hpp"
#include <HodEngine/GameSystems/Frame/FrameSequencer.hpp>
#include <HodEngine/GameSystems/Job/BackgroundScheduler.hpp>

#include "HodEngine/Game/WorldSystem.hpp"

#include <algorithm>

namespace hod::inline game
{
	/// @brief
	/// @param drawnOnMainWindow
	void World::SetDrawnOnMainWindow(bool drawnOnMainWindow)
	{
		_drawnOnMainWindow = drawnOnMainWindow;
	}

	/// @brief
	/// @return
	bool World::IsDrawnOnMainWindow() const
	{
		return _drawnOnMainWindow;
	}

	/// @brief
	void World::Play()
	{
		if (_playing)
		{
			return;
		}
		_playing = true;
		_lastUpdateTimestamp = SystemTime::Now(); // Its play starts now

		// Constructed already: now awaked, enabled, started, each step for all its scenes before the next
		for (Scene::PlayStep step : {Scene::PlayStep::Awake, Scene::PlayStep::Enable, Scene::PlayStep::Start})
		{
			for (Scene* scene : GetUpdatedScenes())
			{
				scene->ProcessPlayStep(step);
			}
		}
	}

	/// @brief
	/// @return
	bool World::IsPlaying() const
	{
		return _playing;
	}

	/// @brief
	void World::Pause()
	{
		_paused = true;
	}

	/// @brief
	void World::Resume()
	{
		_paused = false;
	}

	/// @brief
	/// @return
	bool World::IsPaused() const
	{
		return _paused;
	}

	/// @brief
	void World::StepFrame()
	{
		_stepFrame = true;
	}

	//

	/// @brief
	/// @param
	World::World()
	: _updateJob(this, &World::Update)
	, _persistanteScene(DefaultAllocator::GetInstance().New<Scene>())
	{
		_persistanteScene->SetWorld(this);
	}

	/// @brief
	class World::DeleteSceneJob : public BackgroundJob
	{
	public:
		explicit DeleteSceneJob(Scene* scene)
		: _scene(scene)
		{
		}

		/// @brief By its thread, or by the world's when the scheduler canceled it (destroyed before it ran)
		void DeleteScene()
		{
			DefaultAllocator::GetInstance().Delete(_scene);
			_scene = nullptr;
		}

	protected:
		void Execute() override
		{
			DeleteScene();
		}

	private:
		Scene* _scene = nullptr;
	};

	/// @brief
	World::~World()
	{
		if (_jobInserted)
		{
			FrameSequencer::GetInstance()->RemoveJob(&_updateJob, FrameSequencer::Step::Logic);
		}

		Clear();

		DefaultAllocator::GetInstance().Delete(_persistanteScene);

		// After the scenes: their components may still use the systems (a rigidbody its physics world)
		if (_systemsCreated)
		{
			WorldSystemRegistry::RemoveWorld(*this);
		}
		for (auto it = _systems.RBegin(); it != _systems.REnd(); ++it)
		{
			DefaultAllocator::GetInstance().Delete(it->_system);
		}
		_systems.Clear();
	}

	/// @brief
	/// @return
	bool World::Init()
	{
		// Before the scenes: their components may use the systems from their construction
		if (_systemsCreated == false)
		{
			for (const WorldSystemType* type : WorldSystemRegistry::GetTypes())
			{
				AddSystem(*type);
			}
			WorldSystemRegistry::AddWorld(*this);
			_systemsCreated = true;
		}

		_lastUpdateTimestamp = SystemTime::Now();

		// The project's time settings (none registered: the defaults)
		if (const TimeSettings* timeSettings = TimeSettings::Get())
		{
			_time.SetFixedTimestep(timeSettings->GetFixedTimestep());
			_time.SetMaxDeltaTime(timeSettings->GetMaxDeltaTime());
		}

		FrameSequencer::GetInstance()->InsertJob(&_updateJob, FrameSequencer::Step::Logic);
		_jobInserted = true;

		return true;
	}

	/// @brief
	void World::Clear()
	{
		WaitForSceneDeletions(); // Before its systems and the modules' code go

		for (Scene* scene : _scenes)
		{
			DefaultAllocator::GetInstance().Delete(scene); // Its entities destructed and deleted
		}
		_scenes.Clear();
		for (Scene* scene : _scenesToDelete)
		{
			DefaultAllocator::GetInstance().Delete(scene);
		}
		_scenesToDelete.Clear();

		_persistanteScene->DestroyEntities();
	}

	/// @brief
	/// @return
	World* World::Clone()
	{
		World* clone = DefaultAllocator::GetInstance().New<World>();
		clone->Init();

		Document persistentDocument;
		_persistanteScene->SerializeInDocument(persistentDocument.GetRootNode());
		clone->_persistanteScene->DeserializeFromDocument(persistentDocument.GetRootNode());

		for (Scene* scene : _scenes)
		{
			clone->AddScene(scene->Clone());
		}

		return clone;
	}

	/// @brief
	/// @return
	Scene* World::CreateScene()
	{
		Scene* scene = DefaultAllocator::GetInstance().New<Scene>();
		AddScene(scene);
		return scene;
	}

	/// @brief
	/// @param pScene
	void World::DestroyScene(Scene* scene)
	{
		if (RemoveScene(scene) == false)
		{
			return;
		}
		if (_updating)
		{
			_scenesToDelete.PushBack(scene); // Its own update may be running
		}
		else
		{
			DeleteInBackground(scene);
		}
	}

	/// @brief
	/// @param scene
	void World::DeleteInBackground(Scene* scene)
	{
		// By this thread, from now: nothing reaches its entities and components through a reference anymore
		scene->InvalidateWeakReferences();

		BackgroundScheduler* scheduler = BackgroundScheduler::GetInstance();
		if (scheduler == nullptr)
		{
			DefaultAllocator::GetInstance().Delete(scene);
			return;
		}
		DeleteSceneJob* job = DefaultAllocator::GetInstance().New<DeleteSceneJob>(scene);
		_sceneDeletions.PushBack(job);
		scheduler->Push(*job, BackgroundJob::Priority::Low);
	}

	/// @brief
	void World::WaitForSceneDeletions()
	{
		BackgroundScheduler* scheduler = BackgroundScheduler::GetInstance();
		for (DeleteSceneJob* job : _sceneDeletions)
		{
			if (scheduler != nullptr)
			{
				scheduler->Wait(*job); // Still queued: run by this thread
			}
			if (job->GetState() != BackgroundJob::State::Done)
			{
				job->DeleteScene(); // Canceled by the scheduler's destruction: never run
			}
			DefaultAllocator::GetInstance().Delete(job);
		}
		_sceneDeletions.Clear();
	}

	/// @brief
	/// @param scene
	/// @return
	bool World::AddScene(Scene* scene)
	{
		if (scene->GetWorld() != nullptr)
		{
			OUTPUT_ERROR("World: the scene '{}' is in a world already", scene->GetName());
			return false;
		}

		scene->SetWorld(this);
		_scenes.PushBack(scene);
		scene->ProcessActivation();
		return true;
	}

	/// @brief
	/// @param scene
	/// @return
	bool World::RemoveScene(Scene* scene)
	{
		auto it = std::find(_scenes.Begin(), _scenes.End(), scene);
		if (it == _scenes.End())
		{
			OUTPUT_ERROR("World: the scene '{}' isn't in this world", scene->GetName());
			return false;
		}

		// In the world until their lives end: their services are its systems
		scene->DestructEntities();
		scene->ResetEntitiesLifecycle();

		it = std::find(_scenes.Begin(), _scenes.End(), scene); // Again: a hook may have changed the scenes, or removed this one
		if (it == _scenes.End())
		{
			return true;
		}
		_scenes.Erase(it);
		scene->SetWorld(nullptr);
		return true;
	}

	/// @brief
	void World::Update()
	{
		// todo
		SystemTime::TimeStamp now = SystemTime::Now();
		if (_playing == false || (_paused && _stepFrame == false))
		{
			_lastUpdateTimestamp = now; // The time spent stopped or paused isn't to catch up when it runs again
		}
		else
		{
			_updating = true;
			UpdatePlaying(now);
			_updating = false;
		}

		// Played or not: the editor's edits reach the services too
		for (const SystemInstance& systemInstance : _systems)
		{
			systemInstance._system->OnSynchronize();
		}

		for (Scene* scene : _scenesToDelete)
		{
			DeleteInBackground(scene);
		}
		_scenesToDelete.Clear();

		// The deletions over: the scheduler doesn't touch their jobs anymore
		uint32_t index = 0;
		while (index < _sceneDeletions.Size())
		{
			if (_sceneDeletions[index]->GetState() == BackgroundJob::State::Done)
			{
				DefaultAllocator::GetInstance().Delete(_sceneDeletions[index]);
				_sceneDeletions.Erase(index);
			}
			else
			{
				++index;
			}
		}

		TrimChangeLog();
	}

	void World::RecordChange(Component& component, ChangeKind kind)
	{
		if (_changeReaders.Empty())
		{
			return;
		}
		_changes.PushBack({WeakPtr<Component>(component), kind});
	}

	uint32_t World::GetChangeLogSize() const
	{
		return _changes.Size();
	}

	void World::AddChangeReader(WorldSystem& reader)
	{
		_changeReaders.PushBack(&reader);
	}

	void World::RemoveChangeReader(WorldSystem& reader)
	{
		auto it = std::find(_changeReaders.Begin(), _changeReaders.End(), &reader);
		if (it != _changeReaders.End())
		{
			_changeReaders.Erase(it);
		}
	}

	uint64_t World::GetChangeLogEnd() const
	{
		return _changesBegin + _changes.Size();
	}

	Component* World::GetChange(uint64_t position, ChangeKind& kind) const
	{
		const Change& change = _changes[static_cast<uint32_t>(position - _changesBegin)];
		kind = change._kind;
		return change._component.Get();
	}

	void World::TrimChangeLog()
	{
		uint64_t readByAll = GetChangeLogEnd();
		for (const WorldSystem* reader : _changeReaders)
		{
			readByAll = Min(readByAll, reader->_changeCursor);
		}
		if (readByAll > _changesBegin)
		{
			_changes.Erase(0, static_cast<uint32_t>(readByAll - _changesBegin));
			_changesBegin = readByAll;
		}
	}

	Vector<Scene*> World::GetUpdatedScenes() const
	{
		Vector<Scene*> scenes;
		scenes.PushBack(_persistanteScene);
		for (Scene* scene : _scenes)
		{
			scenes.PushBack(scene);
		}
		return scenes;
	}

	bool World::IsUpdated(const Scene* scene) const
	{
		if (scene == _persistanteScene)
		{
			return true;
		}
		for (const Scene* added : _scenes)
		{
			if (added == scene)
			{
				return true;
			}
		}
		return false;
	}

	/// @brief Its gameplay and systems' frame
	void World::UpdatePlaying(SystemTime::TimeStamp now)
	{
		float                 realDeltaTime = (float)SystemTime::ElapsedTimeInSeconds(_lastUpdateTimestamp, now);
		_lastUpdateTimestamp = now;

		if (_stepFrame)
		{
			realDeltaTime = Min(realDeltaTime, 1.0f / 60.0f);
			_stepFrame = false;
		}
		//

		_time.Advance(realDeltaTime);

		while (_time.ConsumeFixedStep())
		{
			for (Scene* scene : GetUpdatedScenes())
			{
				if (IsUpdated(scene))
				{
					scene->FixedUpdate(_time.GetFixedTimestep());
				}
			}
			for (const SystemInstance& systemInstance : _systems)
			{
				systemInstance._system->OnFixedUpdate(_time.GetFixedTimestep());
			}
		}

		float deltaTime = _time.GetDeltaTime();
		for (Scene* scene : GetUpdatedScenes())
		{
			if (IsUpdated(scene))
			{
				scene->Update(deltaTime);
			}
		}
		for (const SystemInstance& systemInstance : _systems)
		{
			systemInstance._system->OnUpdate(deltaTime);
		}
	}

	/// @brief
	/// @return
	uint64_t World::GetChangeTick() const
	{
		return _changeTick;
	}

	/// @brief
	/// @return
	uint64_t World::AdvanceChangeTick()
	{
		return _changeTick++;
	}

	/// @brief
	/// @return
	const Vector<Scene*>& World::GetScenes() const
	{
		return _scenes;
	}

	/// @brief
	/// @return
	Scene* World::GetPersistentScene() const
	{
		return _persistanteScene;
	}

	/// @brief
	/// @param name
	/// @return
	Entity* World::CreateEntity(const std::string_view& name)
	{
		return _persistanteScene->CreateEntity(name);
	}

	/// @brief
	/// @param entity
	void World::DestroyEntity(Entity* entity)
	{
		Scene* scene = entity->GetScene();
		if (scene != nullptr)
		{
			scene->DestroyEntity(entity);
		}
		else
		{
			DefaultAllocator::GetInstance().Delete(entity);
		}
	}

	/// @brief
	/// @param entityId
	/// @return
	Entity* World::FindEntity(uint64_t entityId)
	{
		Entity* entity;

		for (Scene* scene : _scenes)
		{
			entity = scene->FindEntity(entityId);
			if (entity != nullptr)
			{
				return entity;
			}
		}
		return _persistanteScene->FindEntity(entityId);
	}

	/// @brief
	/// @param type
	/// @return
	WorldSystem* World::FindSystem(const WorldSystemType& type) const
	{
		for (const SystemInstance& systemInstance : _systems)
		{
			if (systemInstance._type == &type)
			{
				return systemInstance._system;
			}
		}
		return nullptr;
	}

	/// @brief
	/// @return
	WorldTime& World::GetTime()
	{
		return _time;
	}

	/// @brief
	/// @return
	const WorldTime& World::GetTime() const
	{
		return _time;
	}

	/// @brief
	/// @param type
	void World::AddSystem(const WorldSystemType& type)
	{
		WorldSystem* system = type._create(*this);
		if (system == nullptr)
		{
			OUTPUT_ERROR("World: failed to create the system '{}'", type._name);
			return;
		}
		_systems.PushBack({&type, system});
	}

	/// @brief
	/// @param type
	void World::RemoveSystem(const WorldSystemType& type)
	{
		for (auto it = _systems.Begin(); it != _systems.End(); ++it)
		{
			if (it->_type == &type)
			{
				DefaultAllocator::GetInstance().Delete(it->_system);
				_systems.Erase(it);
				return;
			}
		}
	}
}
