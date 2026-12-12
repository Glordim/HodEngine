#pragma once
#include "HodEngine/RendererComponents/Export.hpp"

#include "HodEngine/Core/Vector.hpp"

#include "HodEngine/Game/Component.hpp"
#include "HodEngine/Game/RequiredComponent.hpp"

#include <HodEngine/Math/Rect.hpp>

namespace hod::inline renderer
{
	class RenderView;
}

namespace hod::inline game
{
	class Node2dComponent;
}

namespace hod::inline renderer
{
	class CameraComponent;
	class PointLightComponent;

	//-----------------------------------------------------------------------------
	//! @brief		
	//-----------------------------------------------------------------------------
	class HOD_RENDERER_COMPONENTS_API RendererComponent : public Component
	{
		REFLECTED_CLASS(RendererComponent, Component)

	public:

						RendererComponent() = default;
						RendererComponent(const RendererComponent&) = delete;
						RendererComponent(RendererComponent&&) = delete;
						~RendererComponent() override = default;

		void			operator=(const RendererComponent&) = delete;
		void			operator=(RendererComponent&&) = delete;

	public:

		/// @brief What it draws in the world, seen through the camera of renderView (the game's or the editor's)
		virtual void	PushRenderCommand(RenderView& renderView) = 0;

		/// @brief What it draws over the player's screen (a Screen canvas): only in the game's view (see RendererWorldSystem::DrawScreen),
		/// never in the editor's. Nothing by default
		virtual void	PushScreenRenderCommand(RenderView& renderView);

		/// @return What it draws fits in it, in its node's space: without its node's position, rotation and scale
		virtual Rect	GetBoundingBox() const = 0;
		/// @return The one in the world, around its bounding box placed by its node (turned: around its corners)
		Rect			GetWorldBoundingBox() const;

	protected:

		RequiredComponent<Node2dComponent>	_node2d; // Drawn where its node is
	};
}
