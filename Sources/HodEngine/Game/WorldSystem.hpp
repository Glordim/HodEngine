#pragma once
#include "HodEngine/Game/Export.hpp"

#include <HodEngine/Core/Vector.hpp>

#include <cstdint>
#include <functional>

namespace hod::inline game
{
	class Component;
	class World;
	class WorldSystem;
	enum class ChangeKind : uint8_t;

	/// @brief A kind of WorldSystem, registered by a runtime module (see GameRegistrar::RegisterWorldSystem): each World gets one
	/// instance of every registered type, the existing worlds included, in the registration order (the modules' order: dependencies first),
	/// destroyed in the reverse order. Identified by its address: define it once, in the module's code (a static of a function).
	struct HOD_GAME_API WorldSystemType
	{
		const char* _name = nullptr;
		WorldSystem* (*_create)(World& world) = nullptr;
	};

	/// @brief What a module adds to every World (the physics simulation...), without the World knowing it (see WorldSystemType)
	class HOD_GAME_API WorldSystem
	{
	public:
		explicit WorldSystem(World& world);
		WorldSystem(const WorldSystem&) = delete;
		WorldSystem(WorldSystem&&) = delete;
		virtual ~WorldSystem();

		WorldSystem& operator=(const WorldSystem&) = delete;
		WorldSystem& operator=(WorldSystem&&) = delete;

	public:
		/// @brief Each fixed step (see WorldTime::GetFixedTimestep), after the scenes' FixedUpdate
		virtual void OnFixedUpdate(float fixedDeltaTime);

		/// @brief Each frame the world is updated, after the scenes' Update (deltaTime scaled, see WorldTime)
		virtual void OnUpdate(float deltaTime);

		/// @brief Each frame, played or not (the editor's edits too), after the updates: where a system mirroring the world in its
		/// service synchronizes what changed since its last time (see World::AdvanceChangeTick)
		virtual void OnSynchronize();

		World& GetWorld() const;

	protected:
		/// @brief Its world's changes kept for it from now on (World::RecordChange): in the constructor of a system mirroring the world in
		/// its service. Read with ForEachChange
		void EnableChangeLog();
		/// @brief The changes recorded since its last call, in order: a component may come several times, one destroyed or out of the world
		/// since (its scene removed) is skipped. Those recorded by function are for its next call
		void ForEachChange(const std::function<void(Component& component, ChangeKind kind)>& function);

	private:
		friend class World; // Its cursor, for the log's trim

		World&   _world;
		bool     _readsChangeLog = false;
		uint64_t _changeCursor = 0; // In its world's log (World::GetChangeLogEnd)
	};

	/// @brief The registered WorldSystemType, and the live worlds they are instantiated in
	class HOD_GAME_API WorldSystemRegistry
	{
	public:
		/// @brief Instantiated in the existing worlds right away
		/// @return false (with an error) if registered already
		static bool Register(const WorldSystemType& type);

		/// @brief Its instances are destroyed first, in every world
		static bool Unregister(const WorldSystemType& type);

		static const Vector<const WorldSystemType*>& GetTypes();

	private:
		friend class World;

		static void AddWorld(World& world);
		static void RemoveWorld(World& world);
	};
}
