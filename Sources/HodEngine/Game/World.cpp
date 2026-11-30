#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/World.hpp"

#include "HodEngine/Game/Scene.hpp"

#include "HodEngine/Game/Component.hpp"
#include "HodEngine/Game/ComponentFactory.hpp"
#include "HodEngine/Game/WeakComponent.hpp"

#include "HodEngine/Core/Math.hpp"
#include "HodEngine/Core/Output/OutputService.hpp"

#include "HodEngine/Core/Serialization/Serializer.hpp"
#include <HodEngine/GameSystems/Frame/FrameSequencer.hpp>

#include "HodEngine/Game/WorldSystem.hpp"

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

	void World::SetEditorPlaying(bool editorPlaying)
	{
		_editorPlaying = editorPlaying;
	}

	/// @brief
	/// @return
	bool World::GetEditorPlaying() const
	{
		return _editorPlaying;
	}

	/// @brief
	/// @param editorPaused
	void World::SetEditorPaused(bool editorPaused)
	{
		_editorPaused = editorPaused;
	}

	/// @brief
	/// @return
	bool World::GetEditorPaused() const
	{
		return _editorPaused;
	}

	/// @brief
	void World::EditorNextFrame()
	{
		_editorNextFrame = true;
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

		FrameSequencer::GetInstance()->InsertJob(&_updateJob, FrameSequencer::Step::Logic);
		_jobInserted = true;

		return true;
	}

	/// @brief
	void World::Clear()
	{
		for (Scene* scene : _scenes)
		{
			DefaultAllocator::GetInstance().Delete(scene);
		}
		_scenes.Clear();

		_persistanteScene->Clear();
	}

	/// @brief
	/// @return
	World* World::Clone()
	{
		World* clone = DefaultAllocator::GetInstance().New<World>();
		clone->Init();

		DefaultAllocator::GetInstance().Delete(clone->_persistanteScene);
		clone->_persistanteScene = _persistanteScene->Clone(clone);

		for (Scene* scene : _scenes)
		{
			Scene* sceneClone = scene->Clone(clone);

			clone->AddScene(sceneClone);
		}

		return clone;
	}

	/// @brief
	void World::ProcessActication()
	{
		_lastUpdateTimestamp = SystemTime::Now();

		_persistanteScene->ProcessActivation();
		for (Scene* scene : _scenes)
		{
			scene->ProcessActivation();
		}
	}

	/// @brief
	/// @return
	Scene* World::CreateScene()
	{
		Scene* pScene = DefaultAllocator::GetInstance().New<Scene>();
		pScene->SetWorld(this);

		_scenes.push_back(pScene);

		return pScene;
	}

	/// @brief
	/// @param pScene
	void World::DestroyScene(Scene* pScene)
	{
		auto it = _scenes.Begin();
		auto itEnd = _scenes.End();
		while (it != itEnd)
		{
			if (*it == pScene)
			{
				_scenes.Erase(it);
				DefaultAllocator::GetInstance().Delete(pScene);
				return;
			}
		}

		// Todo message not found
	}

	/// @brief
	/// @param scene
	/// @return
	bool World::AddScene(Scene* scene)
	{
		auto it = _scenes.Begin();
		auto itEnd = _scenes.End();
		while (it != itEnd)
		{
			if (*it == scene)
			{
				// Todo message already
				return false;
			}
			++it;
		}

		scene->SetWorld(this);

		_scenes.push_back(scene);
		return true;
	}

	/// @brief
	/// @param scene
	/// @return
	bool World::RemoveScene(Scene* scene)
	{
		auto it = _scenes.Begin();
		auto itEnd = _scenes.End();
		while (it != itEnd)
		{
			if (*it == scene)
			{
				_scenes.Erase(it);
				return true;
			}
			++it;
		}

		scene->SetWorld(nullptr);

		// Todo message not found
		return false;
	}

	/// @brief
	void World::Update()
	{
		// todo
		SystemTime::TimeStamp now = SystemTime::Now();
		if (_editorPlaying == false || (_editorPaused == true && _editorNextFrame == false))
		{
			_lastUpdateTimestamp = now; // The time spent stopped or paused isn't to catch up when it runs again
		}
		else
		{
			UpdatePlaying(now);
		}

		// Played or not: the editor's edits reach the services too
		for (const SystemInstance& systemInstance : _systems)
		{
			systemInstance._system->OnSynchronize();
		}
	}

	/// @brief Its gameplay and systems' frame
	void World::UpdatePlaying(SystemTime::TimeStamp now)
	{
		float                 realDeltaTime = (float)SystemTime::ElapsedTimeInSeconds(_lastUpdateTimestamp, now);
		_lastUpdateTimestamp = now;

		if (_editorNextFrame == true)
		{
			realDeltaTime = Min(realDeltaTime, 1.0f / 60.0f);
			_editorNextFrame = false;
		}
		//

		_time.Advance(realDeltaTime);

		while (_time.ConsumeFixedStep())
		{
			for (Scene* scene : _scenes)
			{
				scene->FixedUpdate();
			}
			for (const SystemInstance& systemInstance : _systems)
			{
				systemInstance._system->OnFixedUpdate(_time.GetFixedTimestep());
			}
		}

		float deltaTime = _time.GetDeltaTime();
		for (Scene* scene : _scenes)
		{
			scene->Update(deltaTime);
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
		for (Scene* scene : _scenes)
		{
			scene->DestroyEntity(entity);
		}
		_persistanteScene->DestroyEntity(entity);

		DefaultAllocator::GetInstance().Delete(entity);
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
