#include "HodEngine/Renderer/Pch.hpp"
#include "HodEngine/Renderer/BuiltinMaterialManager.hpp"

#include "HodEngine/Renderer/Material.hpp"
#include "HodEngine/Renderer/MaterialInstance.hpp"
#include "HodEngine/RHI/Shader.hpp"

#include "HodEngine/RHI/RhiDevice.hpp"
#include "HodEngine/RHI/VertexInput.hpp"

#include "Shader/P2fT2f_Texture_Unlit_Fragment.hpp"
#include "Shader/P2fT2f_Texture_Unlit_Vertex.hpp"
#include "Shader/P2fT2f_Text_Bitmap_Fragment.hpp"
#include "Shader/P2fT2f_Text_Bitmap_Vertex.hpp"
#include "Shader/P2fT2f_Text_Sdf_Fragment.hpp"
#include "Shader/P2fT2f_Text_Sdf_Vertex.hpp"
#include "Shader/P2fT2f_Shape_Fragment.hpp"
#include "Shader/P2fT2f_Shape_Vertex.hpp"

#include "Shader/P2fC4f_Unlit_Fragment.hpp"
#include "Shader/P2fC4f_Unlit_Vertex.hpp"

#include "Shader/P2f_Unlit_Fragment.hpp"
#include "Shader/P2f_Unlit_Vertex.hpp"

#include "HodEngine/Core/Vector.hpp"
#include "HodEngine/Core/StaticArray.hpp"
#include <cstring>

namespace hod::inline renderer
{
	_SingletonConstructor(BuiltinMaterialManager) {}

	/// @brief
	BuiltinMaterialManager::~BuiltinMaterialManager()
	{
		Clear();
	}

	/// @brief
	void BuiltinMaterialManager::Clear()
	{
		std::lock_guard lock(_mutex);
		for (uint32_t index = 0; index < _builtinMaterials.Size(); ++index)
		{
			DefaultAllocator::GetInstance().Delete(_builtinDefaultInstances[index]);
			_builtinDefaultInstances[index] = nullptr;

			DefaultAllocator::GetInstance().Delete(_builtinMaterials[index]);
			_builtinMaterials[index] = nullptr;

			DefaultAllocator::GetInstance().Delete(_builtinVertexShaders[index]);
			_builtinVertexShaders[index] = nullptr;

			DefaultAllocator::GetInstance().Delete(_builtinFragmentShaders[index]);
			_builtinFragmentShaders[index] = nullptr;
		}
	}

	struct BuiltinMaterialSource
	{
		BuiltinMaterialSource(const uint8_t* vertexShaderBytecode, const uint32_t vertexShaderBytecodeSize, const char* vertexShaderReflection,
		                      const uint32_t vertexShaderReflectionSize, const uint8_t* fragmentShaderBytecode, const uint32_t fragmentShaderBytecodeSize,
		                      const char* fragmentShaderReflection, const uint32_t fragmentShaderReflectionSize, const Vector<VertexInput>& vertexInputs,
		                      Material::PolygonMode polygonMode, Material::Topology topology, BlendMode blendMode = BlendMode::Alpha)
		: _vertexShaderBytecode(vertexShaderBytecode)
		, _vertexShaderBytecodeSize(vertexShaderBytecodeSize)
		, _vertexShaderReflection(vertexShaderReflection)
		, _vertexShaderReflectionSize(vertexShaderReflectionSize)
		, _fragmentShaderBytecode(fragmentShaderBytecode)
		, _fragmentShaderBytecodeSize(fragmentShaderBytecodeSize)
		, _fragmentShaderReflection(fragmentShaderReflection)
		, _fragmentShaderReflectionSize(fragmentShaderReflectionSize)
		//, _vertexInput(vertexInput)
		, _polygonMode(polygonMode)
		, _topology(topology)
		, _blendMode(blendMode)
		{
			_vertexInputs.Resize(vertexInputs.Size());
			std::memcpy(_vertexInputs.Data(), vertexInputs.Data(), vertexInputs.Size() * sizeof(VertexInput));
		}

		const uint8_t* _vertexShaderBytecode;
		uint32_t       _vertexShaderBytecodeSize;

		const char* _vertexShaderReflection;
		uint32_t    _vertexShaderReflectionSize;

		const uint8_t* _fragmentShaderBytecode;
		uint32_t       _fragmentShaderBytecodeSize;

		const char* _fragmentShaderReflection;
		uint32_t    _fragmentShaderReflectionSize;

		Vector<VertexInput> _vertexInputs;

		Material::PolygonMode _polygonMode;
		Material::Topology    _topology;
		BlendMode             _blendMode;
	};

	/// @brief
	/// @param buildMaterial
	/// @return
	const BuiltinMaterialSource& GetBuiltinMaterialSource(BuiltinMaterialManager::BuiltinMaterial buildMaterial)
	{
		static BuiltinMaterialSource P2f_Unlit_Line(P2f_Unlit_Vertex, P2f_Unlit_Vertex_size, P2f_Unlit_Vertex_reflection, P2f_Unlit_Vertex_reflection_size, P2f_Unlit_Fragment,
		                                            P2f_Unlit_Fragment_size, P2f_Unlit_Fragment_reflection, P2f_Unlit_Fragment_reflection_size,
		                                            {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat)}, Material::PolygonMode::Fill, Material::Topology::LINE);

		static BuiltinMaterialSource P2f_Unlit_Triangle(P2f_Unlit_Vertex, P2f_Unlit_Vertex_size, P2f_Unlit_Vertex_reflection, P2f_Unlit_Vertex_reflection_size, P2f_Unlit_Fragment,
		                                                P2f_Unlit_Fragment_size, P2f_Unlit_Fragment_reflection, P2f_Unlit_Fragment_reflection_size,
		                                                {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat)}, Material::PolygonMode::Fill, Material::Topology::TRIANGLE);

		static BuiltinMaterialSource P2f_Unlit_TriangleFan(P2f_Unlit_Vertex, P2f_Unlit_Vertex_size, P2f_Unlit_Vertex_reflection, P2f_Unlit_Vertex_reflection_size,
		                                                   P2f_Unlit_Fragment, P2f_Unlit_Fragment_size, P2f_Unlit_Fragment_reflection, P2f_Unlit_Fragment_reflection_size,
		                                                   {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat)}, Material::PolygonMode::Fill, Material::Topology::TRIANGLE_FAN);

		static BuiltinMaterialSource P2f_Unlit_Line_TriangleFan(P2f_Unlit_Vertex, P2f_Unlit_Vertex_size, P2f_Unlit_Vertex_reflection, P2f_Unlit_Vertex_reflection_size,
		                                                        P2f_Unlit_Fragment, P2f_Unlit_Fragment_size, P2f_Unlit_Fragment_reflection, P2f_Unlit_Fragment_reflection_size,
		                                                        {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat)}, Material::PolygonMode::Line,
		                                                        Material::Topology::TRIANGLE_FAN);

		static BuiltinMaterialSource P2f_Unlit_Line_LineStrip(P2f_Unlit_Vertex, P2f_Unlit_Vertex_size, P2f_Unlit_Vertex_reflection, P2f_Unlit_Vertex_reflection_size,
		                                                      P2f_Unlit_Fragment, P2f_Unlit_Fragment_size, P2f_Unlit_Fragment_reflection, P2f_Unlit_Fragment_reflection_size,
		                                                      {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat)}, Material::PolygonMode::Line, Material::Topology::LINE_STRIP);

		static BuiltinMaterialSource P2fT2f_Texture_Unlit(P2fT2f_Texture_Unlit_Vertex, P2fT2f_Texture_Unlit_Vertex_size, P2fT2f_Texture_Unlit_Vertex_reflection,
		                                                  P2fT2f_Texture_Unlit_Vertex_reflection_size, P2fT2f_Texture_Unlit_Fragment, P2fT2f_Texture_Unlit_Fragment_size,
		                                                  P2fT2f_Texture_Unlit_Fragment_reflection, P2fT2f_Texture_Unlit_Fragment_reflection_size,
		                                                  {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat), VertexInput(1, 8, VertexInput::Format::R32G32_SFloat)},
		                                                  Material::PolygonMode::Fill, Material::Topology::TRIANGLE);

		static BuiltinMaterialSource P2fT2f_Texture_Unlit_Color(P2fT2f_Texture_Unlit_Vertex, P2fT2f_Texture_Unlit_Vertex_size, P2fT2f_Texture_Unlit_Vertex_reflection,
		                                                        P2fT2f_Texture_Unlit_Vertex_reflection_size, P2fT2f_Texture_Unlit_Fragment, P2fT2f_Texture_Unlit_Fragment_size,
		                                                        P2fT2f_Texture_Unlit_Fragment_reflection, P2fT2f_Texture_Unlit_Fragment_reflection_size,
		                                                        {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat), VertexInput(1, 8, VertexInput::Format::R32G32_SFloat)},
		                                                        Material::PolygonMode::Fill, Material::Topology::TRIANGLE);

		static BuiltinMaterialSource P2fC4f_Unlit_Fill_Triangle(
			P2fC4f_Unlit_Vertex, P2fC4f_Unlit_Vertex_size, P2fC4f_Unlit_Vertex_reflection, P2fC4f_Unlit_Vertex_reflection_size, P2fC4f_Unlit_Fragment, P2fC4f_Unlit_Fragment_size,
			P2fC4f_Unlit_Fragment_reflection, P2fC4f_Unlit_Fragment_reflection_size,
			{VertexInput(0, 0, VertexInput::Format::R32G32_SFloat), VertexInput(1, 8, VertexInput::Format::R32G32B32A32_SFloat)}, Material::PolygonMode::Fill,
			Material::Topology::TRIANGLE);

		static BuiltinMaterialSource P2fC4f_Unlit_Fill_TriangleFan(
			P2fC4f_Unlit_Vertex, P2fC4f_Unlit_Vertex_size, P2fC4f_Unlit_Vertex_reflection, P2fC4f_Unlit_Vertex_reflection_size, P2fC4f_Unlit_Fragment, P2fC4f_Unlit_Fragment_size,
			P2fC4f_Unlit_Fragment_reflection, P2fC4f_Unlit_Fragment_reflection_size,
			{VertexInput(0, 0, VertexInput::Format::R32G32_SFloat), VertexInput(1, 8, VertexInput::Format::R32G32B32A32_SFloat)}, Material::PolygonMode::Fill,
			Material::Topology::TRIANGLE_FAN);

		static BuiltinMaterialSource P2fC4f_Unlit_Line_TriangleFan(
			P2fC4f_Unlit_Vertex, P2fC4f_Unlit_Vertex_size, P2fC4f_Unlit_Vertex_reflection, P2fC4f_Unlit_Vertex_reflection_size, P2fC4f_Unlit_Fragment, P2fC4f_Unlit_Fragment_size,
			P2fC4f_Unlit_Fragment_reflection, P2fC4f_Unlit_Fragment_reflection_size,
			{VertexInput(0, 0, VertexInput::Format::R32G32_SFloat), VertexInput(1, 8, VertexInput::Format::R32G32B32A32_SFloat)}, Material::PolygonMode::Line,
			Material::Topology::TRIANGLE_FAN);

		static BuiltinMaterialSource P2fC4f_Unlit_Line_Line(P2fC4f_Unlit_Vertex, P2fC4f_Unlit_Vertex_size, P2fC4f_Unlit_Vertex_reflection, P2fC4f_Unlit_Vertex_reflection_size,
		                                                    P2fC4f_Unlit_Fragment, P2fC4f_Unlit_Fragment_size, P2fC4f_Unlit_Fragment_reflection,
		                                                    P2fC4f_Unlit_Fragment_reflection_size,
		                                                    {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat), VertexInput(1, 8, VertexInput::Format::R32G32B32A32_SFloat)},
		                                                    Material::PolygonMode::Line, Material::Topology::LINE);

		static BuiltinMaterialSource P2f_Unlit_Triangle_Opaque(P2f_Unlit_Vertex, P2f_Unlit_Vertex_size, P2f_Unlit_Vertex_reflection, P2f_Unlit_Vertex_reflection_size,
		                                                       P2f_Unlit_Fragment, P2f_Unlit_Fragment_size, P2f_Unlit_Fragment_reflection, P2f_Unlit_Fragment_reflection_size,
		                                                       {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat)}, Material::PolygonMode::Fill, Material::Topology::TRIANGLE,
		                                                       BlendMode::Opaque);

		static BuiltinMaterialSource P2fT2f_Text_Bitmap(P2fT2f_Text_Bitmap_Vertex, P2fT2f_Text_Bitmap_Vertex_size, P2fT2f_Text_Bitmap_Vertex_reflection,
		                                                P2fT2f_Text_Bitmap_Vertex_reflection_size, P2fT2f_Text_Bitmap_Fragment, P2fT2f_Text_Bitmap_Fragment_size,
		                                                P2fT2f_Text_Bitmap_Fragment_reflection, P2fT2f_Text_Bitmap_Fragment_reflection_size,
		                                                {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat), VertexInput(1, 8, VertexInput::Format::R32G32_SFloat)},
		                                                Material::PolygonMode::Fill, Material::Topology::TRIANGLE);

		static BuiltinMaterialSource P2fT2f_Text_Sdf(P2fT2f_Text_Sdf_Vertex, P2fT2f_Text_Sdf_Vertex_size, P2fT2f_Text_Sdf_Vertex_reflection, P2fT2f_Text_Sdf_Vertex_reflection_size,
		                                             P2fT2f_Text_Sdf_Fragment, P2fT2f_Text_Sdf_Fragment_size, P2fT2f_Text_Sdf_Fragment_reflection,
		                                             P2fT2f_Text_Sdf_Fragment_reflection_size,
		                                             {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat), VertexInput(1, 8, VertexInput::Format::R32G32_SFloat)},
		                                             Material::PolygonMode::Fill, Material::Topology::TRIANGLE);

		static BuiltinMaterialSource P2fT2f_Shape(P2fT2f_Shape_Vertex, P2fT2f_Shape_Vertex_size, P2fT2f_Shape_Vertex_reflection, P2fT2f_Shape_Vertex_reflection_size,
		                                          P2fT2f_Shape_Fragment, P2fT2f_Shape_Fragment_size, P2fT2f_Shape_Fragment_reflection, P2fT2f_Shape_Fragment_reflection_size,
		                                          {VertexInput(0, 0, VertexInput::Format::R32G32_SFloat), VertexInput(1, 8, VertexInput::Format::R32G32_SFloat)},
		                                          Material::PolygonMode::Fill, Material::Topology::TRIANGLE);

		static StaticArray<const BuiltinMaterialSource*, std::to_underlying(BuiltinMaterialManager::BuiltinMaterial::Count)> _builtinMaterialSources = {
			&P2f_Unlit_Line,         &P2f_Unlit_Triangle,         &P2f_Unlit_TriangleFan,      &P2f_Unlit_Line_TriangleFan,    &P2f_Unlit_Line_LineStrip,
			&P2fT2f_Texture_Unlit,   &P2fT2f_Texture_Unlit_Color, &P2fC4f_Unlit_Fill_Triangle, &P2fC4f_Unlit_Fill_TriangleFan, &P2fC4f_Unlit_Line_TriangleFan,
			&P2fC4f_Unlit_Line_Line, &P2f_Unlit_Triangle_Opaque,  &P2fT2f_Text_Bitmap,
			&P2fT2f_Text_Sdf,        &P2fT2f_Shape,
		};

		return *_builtinMaterialSources[static_cast<uint32_t>(buildMaterial)]; // c++23 std::to_underlying
	}

	/// @brief
	/// @param buildMaterial
	/// @return
	const Material* BuiltinMaterialManager::GetBuiltinMaterial(BuiltinMaterial buildMaterial)
	{
		std::lock_guard lock(_mutex);
		return GetOrBuild(buildMaterial);
	}

	/// @brief
	/// @param buildMaterial
	/// @return
	const Material* BuiltinMaterialManager::GetOrBuild(BuiltinMaterial buildMaterial)
	{
		assert(buildMaterial != BuiltinMaterial::Count);

		Material* material = _builtinMaterials[static_cast<uint32_t>(buildMaterial)]; // c++23 std::to_underlying
		if (material == nullptr)
		{
			RhiDevice* rhiDevice = RhiDevice::GetInstance();

			const BuiltinMaterialSource& builtinMaterialSource = GetBuiltinMaterialSource(buildMaterial);

			Shader* vertexShader = rhiDevice->CreateShader(Shader::ShaderType::Vertex);
			if (vertexShader->LoadFromIR(builtinMaterialSource._vertexShaderBytecode, builtinMaterialSource._vertexShaderBytecodeSize,
			                             builtinMaterialSource._vertexShaderReflection, builtinMaterialSource._vertexShaderReflectionSize) == false)
			{
				DefaultAllocator::GetInstance().Delete(vertexShader);
				return nullptr;
			}

			Shader* fragmentShader = rhiDevice->CreateShader(Shader::ShaderType::Fragment);
			if (fragmentShader->LoadFromIR(builtinMaterialSource._fragmentShaderBytecode, builtinMaterialSource._fragmentShaderBytecodeSize,
			                               builtinMaterialSource._fragmentShaderReflection, builtinMaterialSource._fragmentShaderReflectionSize) == false)
			{
				DefaultAllocator::GetInstance().Delete(vertexShader);
				DefaultAllocator::GetInstance().Delete(fragmentShader);
				return nullptr;
			}

			Material::CreateInfo createInfo;
			createInfo._vertexInputs = builtinMaterialSource._vertexInputs.Data();
			createInfo._vertexInputCount = (uint32_t)builtinMaterialSource._vertexInputs.Size();
			createInfo._vertexShader = vertexShader;
			createInfo._fragmentShader = fragmentShader;
			createInfo._polygonMode = builtinMaterialSource._polygonMode;
			createInfo._topology = builtinMaterialSource._topology;
			createInfo._blendMode = builtinMaterialSource._blendMode;

			material = Material::Create(createInfo);

			if (material == nullptr)
			{
				DefaultAllocator::GetInstance().Delete(vertexShader);
				DefaultAllocator::GetInstance().Delete(fragmentShader);
				return nullptr;
			}

			_builtinMaterials[static_cast<uint32_t>(buildMaterial)] = material; // c++23 std::to_underlying
			_builtinVertexShaders[static_cast<uint32_t>(buildMaterial)] = vertexShader;
			_builtinFragmentShaders[static_cast<uint32_t>(buildMaterial)] = fragmentShader;
			_builtinDefaultInstances[static_cast<uint32_t>(buildMaterial)] = MaterialInstance::Create(material);
		}
		return material;
	}

	/// @brief
	/// @param buildMaterial
	/// @return
	const MaterialInstance* BuiltinMaterialManager::GetBuiltinMaterialDefaultInstance(BuiltinMaterial buildMaterial)
	{
		std::lock_guard lock(_mutex);
		if (GetOrBuild(buildMaterial) == nullptr)
		{
			return nullptr;
		}
		return _builtinDefaultInstances[static_cast<uint32_t>(buildMaterial)];
	}
}
