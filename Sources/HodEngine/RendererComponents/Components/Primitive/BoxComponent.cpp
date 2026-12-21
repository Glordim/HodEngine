#include "HodEngine/RendererComponents/Pch.hpp"
#include "HodEngine/Game/Components/Node2dComponent.hpp"
#include "HodEngine/RendererComponents/Components/Primitive/BoxComponent.hpp"
#include "HodEngine/Game/Entity.hpp"

#include <HodEngine/Renderer/P2fT2f.hpp>
#include <HodEngine/Renderer/RenderCommand/RenderCommandMesh.hpp>
#include <HodEngine/Renderer/RenderView.hpp>
#include <HodEngine/Renderer/Material.hpp>
#include <HodEngine/Renderer/MaterialInstance.hpp>
#include <HodEngine/Renderer/Sprite.hpp>
#include <HodEngine/Renderer/SpriteAtlas.hpp>
#include <HodEngine/Renderer/BuiltinMaterialManager.hpp>
#include <HodEngine/Renderer/Renderer.hpp>

#include "HodEngine/Core/StaticArray.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

namespace hod::inline renderer
{
	// 0_____3
	// |     |
	// |_____|
	// 1     2

	static StaticArray<Vector2, 4> _positions = {
		Vector2(-0.5f, 0.5f),
		Vector2(-0.5f, -0.5f),
		Vector2(0.5f, -0.5f),
		Vector2(0.5f, 0.5f),
	};

	static StaticArray<Vector2, 4> _uvs = {
		Vector2(0, 0),
		Vector2(0, 1),
		Vector2(1, 1),
		Vector2(1, 0),
	};

	static StaticArray<uint16_t, 6> _indices = {
		0, 1, 3, 3, 1, 2,
	};

	DESCRIBE_REFLECTED_CLASS(BoxComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_SQUARE);
		HOD_TRAIT(ReflectionTraitCategory, "Rendering");
		HOD_TRAIT(ReflectionTraitDescription, "Draws a box with a material");

		HOD_PROPERTY(_material, &BoxComponent::SetMaterialInstanceResource);
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	BoxComponent::~BoxComponent() {}

	void BoxComponent::OnConstruct()
	{
		ResourceHandle<MaterialInstanceResource> materialInstanceResource = _material.GetResource();
		if (materialInstanceResource != nullptr)
		{
			_materialInstance = materialInstanceResource->GetMaterialInstance();
		}
	}

	/// @brief
	/// @param materialInstance
	void BoxComponent::SetMaterialInstanceResource(const ResourceRef<MaterialInstanceResource>& material)
	{
		_material = material;
		if (IsConstructed() == false)
		{
			return; // Deserialized: not loaded yet, left to OnConstruct
		}

		ResourceHandle<MaterialInstanceResource> materialInstanceResource = _material.GetResource();
		if (materialInstanceResource != nullptr)
		{
			_materialInstance = materialInstanceResource->GetMaterialInstance();
		}
		else
		{
			_materialInstance = nullptr;
		}
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	MaterialInstance* BoxComponent::GetMaterialInstance() const
	{
		return _materialInstance;
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	void BoxComponent::PushRenderCommand(RenderView& renderView)
	{
		renderView.PushRenderCommand(DefaultAllocator::GetInstance().New<RenderCommandMesh>(
			_positions.Data(), _uvs.Data(), nullptr, 4, _indices.Data(), (uint32_t)_indices.Size(), _node2d->GetWorldMatrix(), _materialInstance,
			_node2d->GetZOrder().GetValue(), (uint32_t)GetOwner()->GetInstanceId()));
	}

	Rect BoxComponent::GetBoundingBox() const
	{
		return Rect();
	}
}
