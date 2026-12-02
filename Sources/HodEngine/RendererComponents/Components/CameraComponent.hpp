#pragma once
#include "HodEngine/RendererComponents/Export.hpp"

#include "HodEngine/Core/Vector.hpp"

#include "HodEngine/Math/Matrix4.hpp"
#include "HodEngine/Game/Component.hpp"
#include "HodEngine/Game/RequiredComponent.hpp"

#include "HodEngine/Game/Scene.hpp"

namespace hod::inline game
{
	class Node2dComponent;
}

namespace hod::inline rhi
{
	class Texture;
}

namespace hod::inline renderer
{
	class MaterialInstance;
}

namespace hod::inline renderer
{
	class RenderView;
	class RenderQueue;
}

namespace hod::inline renderer
{
	/// @brief
	class HOD_RENDERER_COMPONENTS_API CameraComponent : public Component
	{
		REFLECTED_CLASS(CameraComponent, Component)

	public:
		enum class Projection : uint8_t
		{
			Perpective,
			Orthographic
		};
		REFLECTED_ENUM(HOD_RENDERER_COMPONENTS_API, Projection);

		static CameraComponent* _main;

	public:
		CameraComponent() = default;
		CameraComponent(const CameraComponent&) = delete;
		CameraComponent(CameraComponent&&) = delete;
		~CameraComponent() override = default;

		void operator=(const CameraComponent&) = delete;
		void operator=(CameraComponent&&) = delete;

	public:
		void OnAwake() override;
		void OnDestruct() override;

		void Render(Scene& scene);

		void       SetProjection(Projection projection);
		Projection GetProjection() const;
		bool       IsPerspective() const;
		bool       IsOrthographic() const;

		const Matrix4& GetProjectionMatrix();

		/// @brief The point of view of camera (its projection, its node's world matrix), or the default one without a camera in the world
		/// (camera nullptr: orthographic, a camera's default values, at the origin). Never a CameraComponent without an entity
		/// @param aspect The view's width / height
		/// @param view The camera's world matrix (RenderView::SetupCamera inverts it)
		static void GetMatrices(CameraComponent* camera, float aspect, Matrix4& projection, Matrix4& view);
		/// @brief renderView seen from camera (see GetMatrices: nullptr, the default point of view), on its whole resolution
		static void SetupRenderView(RenderView& renderView, CameraComponent* camera);

		void  SetSize(float size);
		float GetSize() const;

		void SetAspect(float aspect);

	private:
		static constexpr float DefaultSize = 5.0f;
		static constexpr float DefaultNear = -1.0f;
		static constexpr float DefaultFar = 1.0f;

		static Matrix4 ComputeOrthographic(float size, float aspect, float near, float far);

	private:
		Projection _projection = Projection::Orthographic;
		float      _size = DefaultSize;
		float      _near = DefaultNear;
		float      _far = DefaultFar;
		float      _fov = 60.0f;
		float      _aspect = 1.0f;

		bool _dirtyFlag = true;

		Matrix4 _projectionMatrix;

		RequiredComponent<Node2dComponent> _node2d;
	};
}
