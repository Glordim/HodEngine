#include "HodEngine/RendererComponents/Pch.hpp"
#include "HodEngine/Game/Components/Node2dComponent.hpp"
#include "HodEngine/RendererComponents/Components/TextureRendererComponent.hpp"
#include "HodEngine/Game/Entity.hpp"

#include <HodEngine/Math/Color.hpp>
#include <HodEngine/Renderer/BuiltinMaterialManager.hpp>
#include <HodEngine/Renderer/P2fC4f.hpp>
#include <HodEngine/Renderer/P2fT2f.hpp>
#include <HodEngine/Renderer/RenderCommand/RenderCommandMesh.hpp>
#include <HodEngine/RHI/RhiDevice.hpp>
#include <HodEngine/Renderer/RenderView.hpp>
#include <HodEngine/Renderer/Material.hpp>
#include <HodEngine/Renderer/MaterialInstance.hpp>
#include <HodEngine/Renderer/Sprite.hpp>
#include <HodEngine/Renderer/SpriteAtlas.hpp>
#include <HodEngine/Core/StaticArray.hpp>
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

namespace hod::inline renderer
{
	DESCRIBE_REFLECTED_CLASS(TextureRendererComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_IMAGE);
		HOD_TRAIT(ReflectionTraitCategory, "Rendering");
		HOD_TRAIT(ReflectionTraitDescription, "Draws a texture, tinted by a color");

		HOD_PROPERTY(_texture, &TextureRendererComponent::SetTexture);
		HOD_PROPERTY(_material, &TextureRendererComponent::SetMaterialInstanceResource);
		HOD_PROPERTY(_pixelPerUnit);
		HOD_PROPERTY(_color, &TextureRendererComponent::SetColor);
	}

	TextureRendererComponent::TextureRendererComponent() {}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	TextureRendererComponent::~TextureRendererComponent()
	{
		DefaultAllocator::GetInstance().Delete(_builtinMaterialInstance);
	}

	/// @brief
	void TextureRendererComponent::OnConstruct()
	{
		ResourceHandle<MaterialInstanceResource> materialInstanceResource = _material.GetResource();
		if (materialInstanceResource != nullptr)
		{
			_materialInstance = materialInstanceResource->GetMaterialInstance();
		}
		RefreshMaterialInstance();
	}

	/*
	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	void TextureRendererComponent::SetSprite(std::shared_ptr<Sprite> sprite)
	{
	    _sprite = sprite;

	    _materialInstance->SetTexture("textureSampler", _sprite->GetSpriteAtlas()->GetTexture());
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	const Sprite* TextureRendererComponent::GetSprite() const
	{
	    return _sprite;
	}
	*/

	/// @brief
	/// @param materialInstance
	void TextureRendererComponent::SetMaterialInstanceResource(const ResourceRef<MaterialInstanceResource>& material)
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
			RefreshMaterialInstance();
		}
		else
		{
			_materialInstance = nullptr;
		}
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	MaterialInstance* TextureRendererComponent::GetMaterialInstance() const
	{
		return _materialInstance;
	}

	//-----------------------------------------------------------------------------
	//! @brief
	//-----------------------------------------------------------------------------
	void TextureRendererComponent::PushRenderCommand(RenderView& renderView)
	{
		Rect bb = GetBoundingBox();

		StaticArray<Vector2, 4> vertices = {
			Vector2(-0.5f * bb._size.GetX(), 0.5f * bb._size.GetY()),
			Vector2(0.5f * bb._size.GetX(), 0.5f * bb._size.GetY()),
			Vector2(0.5f * bb._size.GetX(), -0.5f * bb._size.GetY()),
			Vector2(-0.5f * bb._size.GetX(), -0.5f * bb._size.GetY()),
		};

		static StaticArray<Vector2, 4> uvs = {
			Vector2(0, 0),
			Vector2(1, 0),
			Vector2(1, 1),
			Vector2(0, 1),
		};

		static StaticArray<uint16_t, 3 * 2> indices = {
			0, 1, 2, 0, 2, 3,
		};

		if (_materialInstance == nullptr)
		{
			const Material* material =
				BuiltinMaterialManager::GetInstance()->GetBuiltinMaterial(BuiltinMaterialManager::BuiltinMaterial::P2fT2f_Texture_Unlit_Color);
			_builtinMaterialInstance = MaterialInstance::Create(material);
			_materialInstance = _builtinMaterialInstance;
			RefreshMaterialInstance();
		}

		renderView.PushRenderCommand(DefaultAllocator::GetInstance().New<RenderCommandMesh>(
			vertices.Data(), uvs.Data(), nullptr, (uint32_t)vertices.Size(), indices.Data(), (uint32_t)indices.Size(), _node2d->GetWorldMatrix(), _materialInstance,
			_node2d->GetZOrder().GetValue(), (uint32_t)GetOwner()->GetInstanceId()));
	}

	/// @brief
	/// @param texture
	void TextureRendererComponent::SetTexture(const ResourceRef<TextureResource>& texture)
	{
		_texture = texture;
		RefreshMaterialInstance();
	}

	/// @brief
	void TextureRendererComponent::RefreshMaterialInstance()
	{
		if (_materialInstance != nullptr)
		{
			ResourceHandle<TextureResource> textureResourceLock = _texture.GetResource();
			if (textureResourceLock != nullptr)
			{
				_materialInstance->SetTexture("image", textureResourceLock->GetTexture());
			}
			else
			{
				_materialInstance->SetTexture("image", nullptr);
			}

			Vector4 vec4Color;
			vec4Color.SetX(_color.r);
			vec4Color.SetY(_color.g);
			vec4Color.SetZ(_color.b);
			vec4Color.SetW(_color.a);
			_materialInstance->SetVec4("ubo.color", vec4Color);
		}
	}

	/// @brief
	/// @return
	Rect TextureRendererComponent::GetBoundingBox() const
	{
		float width = _pixelPerUnit;
		float height = _pixelPerUnit;

		ResourceHandle<TextureResource> textureResourceLock = _texture.GetResource();
		if (textureResourceLock != nullptr)
		{
			width = (float)textureResourceLock->GetTexture()->GetWidth();
			height = (float)textureResourceLock->GetTexture()->GetHeight();
		}

		return Rect::FromCenter(Vector2::Zero, Vector2(width, height) / _pixelPerUnit);
	}

	/// @brief
	/// @param color
	void TextureRendererComponent::SetColor(const Color& color)
	{
		_color = color;
		RefreshMaterialInstance();
	}

	/// @brief
	/// @return
	const Color& TextureRendererComponent::GetColor() const
	{
		return _color;
	}
}
