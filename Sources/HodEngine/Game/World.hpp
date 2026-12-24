#pragma once
#include "HodEngine/Game/Export.hpp"

#include "HodEngine/Game/Entity.hpp"
#include "HodEngine/Game/SceneLoad.hpp"
#include "HodEngine/Game/WorldTime.hpp"

#include "HodEngine/Core/Vector.hpp"
#include <memory>
#include <map>

#include "HodEngine/Core/Event.hpp"
#include "HodEngine/Core/Document/Document.hpp"
#include <HodEngine/GameSystems/Job/MemberFunctionJob.hpp>

#include <HodEngine/Core/Time/SystemTime.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Core/Weakable/WeakPtr.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>

namespace hod::inline math { struct Color; class Vector2; }

namespace hod::inline game
{
	class Component;
	class Scene;
	class ScenePreload;
	class SceneResource;
	class WorldSystem;
	struct WorldSystemType;

	/// @brief What changed of a component, in its world's log (see World::RecordChange)
	enum class ChangeKind : uint8_t
	{
		Activation, ///< It started or stopped being in effect (Component::IsEnabledInHierarchy, GetActivationTick)
		Transform,  ///< A node's world matrix: itself, an ancestor, its construction (NodeComponent::GetChangedTick)
		Properties, ///< Its own data mirrored by a service (a collider's shape), written by the component (Component::RecordPropertiesChange)
	};

	//-----------------------------------------------------------------------------
	//! @brief		
	//-----------------------------------------------------------------------------
	class HOD_GAME_API World
	{
	public:

									World();
									~World();

		bool						Init();
		/// @brief Its scenes deleted, the ones destroyed in the background waited for first (see DestroyScene)
		void						Clear();

		/// @brief Drawn each frame on the main window by what renders the worlds (the Renderer's module, see RendererWorldSystem), the
		/// default; false for the worlds drawn by their owner (the editor's tabs, in their viewports)
		void						SetDrawnOnMainWindow(bool drawnOnMainWindow);
		bool						IsDrawnOnMainWindow() const;

		/// @brief Its entities in effect are awaked, enabled and started, then updated each frame. Until then they are constructed only,
		/// not updated (a world being edited: a copy of it is played, Clone). There is no way back
		void						Play();
		bool						IsPlaying() const;

		/// @brief Playing, not updated anymore until resumed (its time with it). Not the pause of a game's menu: WorldTime::SetTimeScale.
		/// Before Play: played paused
		void						Pause();
		void						Resume();
		/// @brief Between Pause and Resume; still playing (IsPlaying)
		bool						IsPaused() const;
		/// @brief Paused, its next frame is updated, only this one
		void						StepFrame();
//

		/// @brief Its scenes copied (not playing: see Play)
		World*						Clone();

		void						Update();

		/// @brief An empty scene, added to it
		Scene*						CreateScene();
		/// @brief Removed (see RemoveScene): its entities' lives ended at once, the references to them null at once
		/// (Scene::InvalidateWeakReferences), then deleted in the background (a Low job of the BackgroundScheduler, what was the scene being
		/// data; at once without a scheduler), waited for by the world's destruction. From an update (its own scene's included): handed over
		/// at the end of the frame
		void						DestroyScene(Scene* scene);

		/// @brief Prepared in the background (as by a ScenePreload, its own), then added by the world itself (see AddScene) at the start of its
		/// next update once ready: before the updates (in play, its hooks then its first update in that frame), several ready in the order
		/// asked, each one's SceneLoad::OnLoaded called once it is added. Each call is a load (the same scene twice: two scenes). The SceneLoad
		/// follows it (polled, or OnLoaded/OnFailed), or is ignored. Its destruction cancels its
		/// loads and waits for their preparations; Clone doesn't copy them. A ScenePreload of one's own instead for what decides the moment
		/// it is added (a loading screen waiting for a key)
		SceneLoad					LoadScene(const SoftResourceRef<SceneResource>& scene);

		/// @brief Its entities constructed and activated at once (in play: awaked, enabled, started), as one batch, then updated each
		/// frame; owned by the world until removed. A scene can be loaded before (deserialized, prepared), nothing of it constructed
		/// until then. From an update: updated from the next loop
		/// @return false (with an error) if already in a world
		bool						AddScene(Scene* scene);
		/// @brief Its entities' lives ended (disabled, out of effect, destructed: their services' objects gone), the entities kept, back to
		/// not constructed: the scene is given back as before AddScene (added again, to this world or another, they live again from their
		/// construction). From its own update, never delete it there: DestroyScene
		/// @return false (with an error) if not in this world
		bool						RemoveScene(Scene* scene);

		const Vector<Scene*>&		GetScenes() const;

		/// @brief Of the entities created in the world itself (see CreateEntity), never null
		Scene*						GetPersistentScene() const;

		Entity*						CreateEntity(const std::string_view& name = "");
		/// @brief Destroyed by its scene (Scene::DestroyEntity): its descendants too, deleted
		void						DestroyEntity(Entity* entity);
		
		Entity*						FindEntity(uint64_t entityId);

//			bool						Raycast(const glm::vec3& origin, const glm::vec3& dir, float distance, RaycastResult& result, bool drawDebug, const Color& debugColor, float debugDuration);

		/// @brief The instance of a WorldSystemType registered by a module, nullptr if the module isn't there
		WorldSystem*				FindSystem(const WorldSystemType& type) const;

		/// @brief Its frame's delta, elapsed time, time scale and fixed steps (what Update runs)
		WorldTime&					GetTime();
		const WorldTime&			GetTime() const;

		/// @brief What dates the changes of its content (the nodes', NodeComponent::GetChangedTick): a counter, not a time, never 0
		uint64_t					GetChangeTick() const;
		/// @brief Called by a consumer before it synchronizes: what changes from now on is for its next synchronization
		/// @return The tick until then, that it keeps: next time, it synchronizes what changed at a greater one (0 the first time)
		uint64_t					AdvanceChangeTick();

		/// @brief Recorded in its log, in order, for the systems reading it (WorldSystem::EnableChangeLog, ForEachChange): what mirrors
		/// the world in a service goes through what changed only, not through all its objects. Nothing recorded without a reader. The same
		/// component may be there several times (a change at each tick); destroyed, it is skipped. Called by Component (activation) and
		/// NodeComponent (transform), in the editor and in play
		void						RecordChange(Component& component, ChangeKind kind);
		/// @brief The changes kept: not read yet by all its readers (they are dropped at the end of its frame once all have)
		uint32_t					GetChangeLogSize() const;

	private:
		friend class WorldSystemRegistry;
		friend class WorldSystem; // Reads its log

		struct Change
		{
			WeakPtr<Component>	_component;
			ChangeKind			_kind;
		};

		void						AddChangeReader(WorldSystem& reader);
		void						RemoveChangeReader(WorldSystem& reader);
		/// @brief The position after its last change ever recorded: a reader's cursor goes up to it
		uint64_t					GetChangeLogEnd() const;
		/// @return nullptr if destroyed since
		Component*					GetChange(uint64_t position, ChangeKind& kind) const;
		/// @brief Drops what all its readers have read
		void						TrimChangeLog();

		/// @brief Deletes a scene destroyed, on a thread of the BackgroundScheduler (see DestroyScene)
		class DeleteSceneJob;
		/// @brief Out of the world: the references to it invalidated, then deleted in the background (see DestroyScene)
		void						DeleteInBackground(Scene* scene);
		/// @brief Until the scenes destroyed are deleted (a job not started run by this thread)
		void						WaitForSceneDeletions();

		/// @brief A scene being loaded (see LoadScene)
		struct PendingLoad
		{
			ScenePreload*	_preload = nullptr; // Its own
			SceneLoad		_load;
			UID				_uid;
		};
		/// @brief The scenes loaded added, at the start of its update; the canceled ones deleted once their preparation is over
		void						AddLoadedScenes();
		/// @brief Its loads canceled, their preparations waited for (see Clear)
		void						CancelSceneLoads();

		void						AddSystem(const WorldSystemType& type);
		void						RemoveSystem(const WorldSystemType& type);

		void						UpdatePlaying(SystemTime::TimeStamp now);
		/// @brief What its frame updates: its scenes at the time, the persistent one included (one added meanwhile waits for the next
		/// loop, one removed is skipped, see IsUpdated)
		Vector<Scene*>				GetUpdatedScenes() const;
		bool						IsUpdated(const Scene* scene) const;

	private:
		bool						_playing = false;
		bool						_paused = false;
		bool						_stepFrame = false;

		MemberFunctionJob<World>	_updateJob;
		bool						_drawnOnMainWindow = true;

		Vector<Scene*>				_scenes;
		Scene*						_persistanteScene = nullptr;

		SystemTime::TimeStamp		_lastUpdateTimestamp = SystemTime::INVALID_TIMESTAMP;

		bool						_jobInserted = false;
		bool						_updating = false;
		Vector<Scene*>				_scenesToDelete; // Destroyed during an update
		Vector<DeleteSceneJob*>		_sceneDeletions; // Pushed (see DeleteInBackground), deleted once over
		Vector<PendingLoad>			_sceneLoads; // In the order asked

		WorldTime					_time;
		uint64_t					_changeTick = 1;

		Vector<Change>				_changes;
		uint64_t					_changesBegin = 0; // The position of _changes[0]
		Vector<WorldSystem*>		_changeReaders;

		struct SystemInstance
		{
			const WorldSystemType*	_type = nullptr;
			WorldSystem*			_system = nullptr;
		};
		Vector<SystemInstance>		_systems; // In the WorldSystemRegistry order
		bool						_systemsCreated = false;
	};
}
