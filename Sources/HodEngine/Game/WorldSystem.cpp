#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/WorldSystem.hpp"
#include "HodEngine/Game/World.hpp"

#include <algorithm>

namespace hod::inline game
{
	namespace
	{
		Vector<const WorldSystemType*>& WorldSystemTypes()
		{
			static Vector<const WorldSystemType*> types;
			return types;
		}

		Vector<World*>& LiveWorlds()
		{
			static Vector<World*> worlds;
			return worlds;
		}
	}

	/// @brief
	/// @param world
	WorldSystem::WorldSystem(World& world)
	: _world(world)
	{
	}

	WorldSystem::~WorldSystem()
	{
		if (_readsChangeLog)
		{
			_world.RemoveChangeReader(*this);
		}
	}

	void WorldSystem::EnableChangeLog()
	{
		if (_readsChangeLog == false)
		{
			_readsChangeLog = true;
			_changeCursor = _world.GetChangeLogEnd();
			_world.AddChangeReader(*this);
		}
	}

	void WorldSystem::ForEachChange(const std::function<void(Component& component, ChangeKind kind)>& function)
	{
		uint64_t end = _world.GetChangeLogEnd();
		for (; _changeCursor < end; ++_changeCursor)
		{
			ChangeKind kind;
			Component* component = _world.GetChange(_changeCursor, kind);
			if (component != nullptr && component->GetWorld() == &_world) // Its scene removed since: not constructed anymore
			{
				function(*component, kind);
			}
		}
	}

	/// @brief
	/// @param fixedDeltaTime
	void WorldSystem::OnFixedUpdate(float fixedDeltaTime)
	{
		(void)fixedDeltaTime;
	}

	/// @brief
	/// @param deltaTime
	void WorldSystem::OnUpdate(float deltaTime)
	{
		(void)deltaTime;
	}

	void WorldSystem::OnSynchronize() {}

	/// @brief
	/// @return
	World& WorldSystem::GetWorld() const
	{
		return _world;
	}

	/// @brief
	/// @param type
	/// @return
	bool WorldSystemRegistry::Register(const WorldSystemType& type)
	{
		if (std::find(WorldSystemTypes().Begin(), WorldSystemTypes().End(), &type) != WorldSystemTypes().End())
		{
			OUTPUT_ERROR("WorldSystemRegistry: '{}' is registered already", type._name);
			return false;
		}
		WorldSystemTypes().PushBack(&type);
		for (World* world : LiveWorlds())
		{
			world->AddSystem(type);
		}
		return true;
	}

	/// @brief
	/// @param type
	/// @return
	bool WorldSystemRegistry::Unregister(const WorldSystemType& type)
	{
		auto it = std::find(WorldSystemTypes().Begin(), WorldSystemTypes().End(), &type);
		if (it == WorldSystemTypes().End())
		{
			return false;
		}
		for (World* world : LiveWorlds())
		{
			world->RemoveSystem(type);
		}
		WorldSystemTypes().Erase(it);
		return true;
	}

	/// @brief
	/// @return
	const Vector<const WorldSystemType*>& WorldSystemRegistry::GetTypes()
	{
		return WorldSystemTypes();
	}

	/// @brief
	/// @param world
	void WorldSystemRegistry::AddWorld(World& world)
	{
		LiveWorlds().PushBack(&world);
	}

	/// @brief
	/// @param world
	void WorldSystemRegistry::RemoveWorld(World& world)
	{
		auto it = std::find(LiveWorlds().Begin(), LiveWorlds().End(), &world);
		if (it != LiveWorlds().End())
		{
			LiveWorlds().Erase(it);
		}
	}
}
