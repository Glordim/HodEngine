#pragma once
#include "HodEngine/Game/Export.hpp"

#include "HodEngine/Game/Entity.hpp"
#include "HodEngine/Game/WorldTime.hpp"

#include "HodEngine/Core/Vector.hpp"
#include <memory>
#include <map>

#include "HodEngine/Core/Event.hpp"
#include "HodEngine/Core/Document/Document.hpp"
#include <HodEngine/GameSystems/Job/MemberFunctionJob.hpp>

#include <HodEngine/Core/Time/SystemTime.hpp>

namespace hod::inline math { struct Color; class Vector2; }

namespace hod::inline game
{
	class Scene;
	class WorldSystem;
	struct WorldSystemType;

	//-----------------------------------------------------------------------------
	//! @brief		
	//-----------------------------------------------------------------------------
	class HOD_GAME_API World
	{
	public:

									World();
									~World();

		bool						Init();
		void						Clear();

		/// @brief Drawn each frame on the main window by what renders the worlds (the Renderer's module, see RendererWorldSystem), the
		/// default; false for the worlds drawn by their owner (the editor's tabs, in their viewports)
		void						SetDrawnOnMainWindow(bool drawnOnMainWindow);
		bool						IsDrawnOnMainWindow() const;

// todo
		/// @brief Set to true, its entities in effect are awaked, enabled and started, then updated: the editor plays a copy of its
		/// world (Clone), constructed in edit mode. Back to false isn't supported
		void						SetEditorPlaying(bool editorPlaying);
		bool						GetEditorPlaying() const;

		void						SetEditorPaused(bool editorPaused);
		bool						GetEditorPaused() const;

		void						EditorNextFrame();
//

		/// @brief Its scenes copied (not playing: see SetEditorPlaying)
		World*						Clone();

		void						Update();

		/// @brief An empty scene, added to it
		Scene*						CreateScene();
		/// @brief Removed (see RemoveScene) and deleted. From an update (its own scene's included): deleted at the end of the frame
		void						DestroyScene(Scene* scene);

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

	private:
		friend class WorldSystemRegistry;

		void						AddSystem(const WorldSystemType& type);
		void						RemoveSystem(const WorldSystemType& type);

		void						UpdatePlaying(SystemTime::TimeStamp now);
		/// @brief What its frame updates: its scenes at the time, the persistent one included (one added meanwhile waits for the next
		/// loop, one removed is skipped, see IsUpdated)
		Vector<Scene*>				GetUpdatedScenes() const;
		bool						IsUpdated(const Scene* scene) const;

	private:
// todo
		bool						_editorPlaying = false;
		bool						_editorPaused = false;
		bool						_editorNextFrame = false;
///
		MemberFunctionJob<World>	_updateJob;
		bool						_drawnOnMainWindow = true;

		Vector<Scene*>				_scenes;
		Scene*						_persistanteScene = nullptr;

		SystemTime::TimeStamp		_lastUpdateTimestamp = SystemTime::INVALID_TIMESTAMP;

		bool						_jobInserted = false;
		bool						_updating = false;
		Vector<Scene*>				_scenesToDelete; // Destroyed during an update

		WorldTime					_time;
		uint64_t					_changeTick = 1;

		struct SystemInstance
		{
			const WorldSystemType*	_type = nullptr;
			WorldSystem*			_system = nullptr;
		};
		Vector<SystemInstance>		_systems; // In the WorldSystemRegistry order
		bool						_systemsCreated = false;
	};
}
