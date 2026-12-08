#pragma once
#include "HodEngine/GameEditor/Export.hpp"

#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/Math/Vector2.hpp>

namespace hod::inline renderer
{
	class RenderView;
}

namespace hod::inline game
{
	class World;
}

namespace hod::inline editor
{
	/// @brief Playing (not paused), in a viewport's edit view: what a left press dragged on the world does instead of the selection
	/// rectangle (a body pulled by the mouse...). A click still selects, a press on a gizmo's handle is still the gizmo's. Lasts until
	/// the button is released, Escape, or the viewport leaves its edit view while playing; ended by its destruction
	class HOD_GAME_EDITOR_API ViewportPlayDrag
	{
	public:
		ViewportPlayDrag() = default;
		ViewportPlayDrag(const ViewportPlayDrag&) = delete;
		ViewportPlayDrag(ViewportPlayDrag&&) = delete;
		virtual ~ViewportPlayDrag() = default;

		ViewportPlayDrag& operator=(const ViewportPlayDrag&) = delete;
		ViewportPlayDrag& operator=(ViewportPlayDrag&&) = delete;

	public:
		/// @brief Each frame while it lasts
		/// @param position The mouse, in the world
		virtual void Update(const Vector2& position) = 0;

		/// @brief Each frame while it lasts, over the world, under the gizmos (what is held, where to)
		virtual void Draw(RenderView& renderView, uint32_t sortingOrder) = 0;
	};

	/// @brief A kind of ViewportPlayDrag, registered by an editor module. Identified by its address: define it once, in the module's code
	/// (a static of a function)
	struct HOD_GAME_EDITOR_API ViewportPlayDragType
	{
		const char* _name = nullptr; // For the logs

		/// @param position Where the press was, in the world
		/// @return A drag of what is there, nullptr if nothing of its kind is (the next type is asked, then the selection rectangle)
		ViewportPlayDrag* (*_begin)(game::World& world, const Vector2& position) = nullptr;
	};

	/// @brief The registered ViewportPlayDragType, in their order, and the drags going on in the viewports (one per viewport at most). The
	/// drags are owned here: unregistering a type (its module unloading) ends its drags, the viewports don't keep any pointer on them
	class HOD_GAME_EDITOR_API ViewportPlayDragRegistry
	{
	public:
		/// @return false (with an error) if registered already
		static bool Register(const ViewportPlayDragType& type);
		static void Unregister(const ViewportPlayDragType& type);

		/// @brief The types asked in their order, the first one giving a drag starts it in this viewport (the one going on there ended)
		/// @param position Where the press was, in the world
		/// @return Whether one started
		static bool Begin(const void* viewport, game::World& world, const Vector2& position);

		/// @return The drag going on in this viewport, nullptr if none
		static ViewportPlayDrag* Get(const void* viewport);

		/// @brief The drag going on in this viewport ended (none: nothing)
		static void End(const void* viewport);

		/// @brief The drags of a world ended, before it goes (a play stopped): what they hold is its
		static void EndDragsOf(const game::World& world);
	};
}
