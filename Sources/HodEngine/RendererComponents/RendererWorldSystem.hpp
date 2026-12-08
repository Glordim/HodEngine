#pragma once
#include "HodEngine/RendererComponents/Export.hpp"
#include "HodEngine/RendererComponents/DebugShapes.hpp"

#include <HodEngine/Game/WorldSystem.hpp>
#include <HodEngine/GameSystems/Job/MemberFunctionJob.hpp>

namespace hod::inline game
{
	class Scene;
}

namespace hod::inline renderer
{
	class RenderView;

	/// @brief The render of a game::World: each frame on the main window (if the world is drawn there, see World::SetDrawnOnMainWindow), or
	/// in the render view of whoever draws it (the editor's viewports)
	class HOD_RENDERER_COMPONENTS_API RendererWorldSystem : public game::WorldSystem
	{
	public:
		/// @brief Rendering order of the world's debug shapes: over its content (Node2dComponent::GetZOrder), under the editor overlays
		static constexpr uint32_t DebugShapesOrder = 0xFFFFFFFF - 2;

	public:
		explicit RendererWorldSystem(game::World& world);
		~RendererWorldSystem() override;

	public:
		static const game::WorldSystemType& GetType();

		/// @return nullptr if the world isn't rendered (the Renderer's module isn't registered)
		static RendererWorldSystem* Get(const game::World& world);

		/// @brief The debug shapes of the world (see DebugShapes), nullptr if the world isn't rendered
		static DebugShapes* GetDebugShapes(const game::World& world);
		DebugShapes&        GetDebugShapes();

		/// @brief Its renderers, then its debug shapes over them, through the camera already set up in renderView: the game's (SetupPlayCamera,
		/// the main window, a viewport's game view) or the editor's (its edit view, playing or not). At the world's time when it is playing
		/// (RenderView::SetTime: the shaders' global.time)
		void Draw(RenderView& renderView);

		/// @brief What its renderers draw over the player's screen (RendererComponent::PushScreenRenderCommand: the Screen canvases), after
		/// Draw: only in the game's view (the main window, a viewport's game view), never in the editor's
		void DrawScreen(RenderView& renderView);

		/// @brief Sets up renderView with its main camera (a builtin one without): the game's view
		void SetupPlayCamera(RenderView& renderView);

	protected:
		/// @brief Ages the debug shapes
		void OnUpdate(float deltaTime) override;

	private:
		void DrawOnMainWindow();
		void DrawScene(game::Scene& scene, RenderView& renderView, bool screen);
		void DrawDebugShapes(RenderView& renderView);

	private:
		MemberFunctionJob<RendererWorldSystem> _drawJob;
		DebugShapes                            _debugShapes;
	};
}
