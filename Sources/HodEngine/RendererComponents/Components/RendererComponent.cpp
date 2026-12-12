#include "HodEngine/RendererComponents/Pch.hpp"
#include "HodEngine/RendererComponents/Components/RendererComponent.hpp"

#include <HodEngine/Game/Components/Node2dComponent.hpp>

namespace hod::inline renderer
{
	DESCRIBE_REFLECTED_CLASS(RendererComponent)
	{
		HOD_REQUIRED_COMPONENT(_node2d);
	}

	/// @brief
	/// @param renderView
	void RendererComponent::PushScreenRenderCommand([[maybe_unused]] RenderView& renderView) {}

	/// @brief
	/// @return
	Rect RendererComponent::GetWorldBoundingBox() const
	{
		return GetBoundingBox().Transform(_node2d->GetWorldMatrix());
	}
}
