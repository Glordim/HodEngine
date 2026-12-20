#pragma once
#include "HodEngine/RendererEditor/Export.hpp"

#include "HodEngine/Editor/EditorTab.hpp"

#include <HodEngine/Core/TypeTrait.hpp>
#include <HodEngine/Math/Vector2.hpp>
#include <HodEngine/Math/Vector4.hpp>
#include <HodEngine/GameSystems/Resource/ResourceRef.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>
#include <memory>
#include "HodEngine/Core/Vector.hpp"

#include "HodEngine/Renderer/Resource/MaterialSerializationHelper.hpp"
#include "HodEngine/Renderer/Resource/TextureResource.hpp"
#include "HodEngine/Renderer/Resource/MaterialResource.hpp"

namespace hod::inline renderer
{
	class MaterialInstanceResource;
}

namespace hod::inline editor
{
	class HOD_RENDERER_EDITOR_API MaterialInstanceSettings
	{
		REFLECTED_CLASS_NO_PARENT(MaterialInstanceSettings)

		virtual ~MaterialInstanceSettings() = default;

		SoftResourceRef<MaterialResource>	_material; // Named only: the instance edited is the asset's resource, with its own
		Document							_params;
	};

	/// @brief 
	class HOD_RENDERER_EDITOR_API MaterialInstanceEditorTab : public EditorTab
	{
	public:

		struct ShaderParamScalar : ShaderParameter
		{
			union
			{
				bool boolValue;
				int intValue;
				float floatValue;
			} _value;
		};

		struct ShaderParamTexture : ShaderParameter
		{
			ResourceRef<TextureResource> _value;
		};

		struct ShaderParamVec2 : ShaderParameter
		{
			Vector2 _value;
		};

		struct ShaderParamVec4 : ShaderParameter
		{
			Vector4 _value;
		};

	public:
				MaterialInstanceEditorTab(std::shared_ptr<Asset> asset);
				~MaterialInstanceEditorTab() override;

		ResourceHandle<MaterialInstanceResource>	GetMaterialInstance() const;
		MaterialInstanceSettings&					GetMaterialInstanceSettings();

		Vector<ShaderParamScalar>&					GetScalarParameters();
		Vector<ShaderParamTexture>&					GetTextureParameters();
		Vector<ShaderParamVec2>&					GetVector2Parameters();
		Vector<ShaderParamVec4>&					GetVector4Parameters();

		float										GetZoomFactor() const;
		void										SetZoomFactor(float zoomFactor);

	protected:

		void	CreateDefaultLayout() override;
		bool	DrawContent() override;
		void	DrawMenuBar() override;
		bool	OnSave() override;

	private:

		float _zoomFactor = 1.0f;

		ResourceHandle<MaterialInstanceResource>	_materialInstance;

		Vector<ShaderParameter>			_parameters;
		Vector<ShaderParamScalar>		_scalarParameters;
		Vector<ShaderParamTexture>		_textureParameters;
		Vector<ShaderParamVec2>			_vec2Parameters;
		Vector<ShaderParamVec4>			_vec4Parameters;

		MaterialInstanceSettings		_materialInstanceSettings;
	};
}
