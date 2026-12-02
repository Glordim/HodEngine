#include "HodEngine/RendererComponents/Pch.hpp"
#include "HodEngine/RendererComponents/Components/CameraComponent.hpp"
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitVisibleIf.hpp>
#include "HodEngine/Game/Components/Node2dComponent.hpp"
#include "HodEngine/Game/Components/NodeComponent.hpp"

#include <HodEngine/Math/Rect.hpp>

#include <HodEngine/Renderer/Renderer.hpp>
#include <HodEngine/Renderer/RenderView.hpp>
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

namespace hod::inline renderer
{
	CameraComponent* CameraComponent::_main = nullptr;

	DESCRIBE_REFLECTED_ENUM(CameraComponent::Projection)
	{
		HOD_ENUM_VALUE(Orthographic);
		HOD_ENUM_VALUE(Perpective);
	}

	DESCRIBE_REFLECTED_CLASS(CameraComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_CAMERA);
		HOD_TRAIT(ReflectionTraitCategory, "Rendering");
		HOD_TRAIT(ReflectionTraitDescription, "Point of view the world is rendered from");

		HOD_REQUIRED_COMPONENT(_node2d);

		HOD_PROPERTY(_projection);
		HOD_PROPERTY(_near);
		HOD_PROPERTY(_far);
		HOD_PROPERTY(_fov)->AddTrait<ReflectionTraitVisibleIf>(&CameraComponent::IsPerspective);
		HOD_PROPERTY(_size, &CameraComponent::SetSize)->AddTrait<ReflectionTraitVisibleIf>(&CameraComponent::IsOrthographic);
	}

	/// @brief
	void CameraComponent::OnAwake()
	{
		_main = this;
	}

	void CameraComponent::OnDestruct()
	{
		_main = nullptr;
	}

	/// @brief
	/// @return
	const Matrix4& CameraComponent::GetProjectionMatrix()
	{
		if (_dirtyFlag == true)
		{
			if (_projection == Projection::Perpective)
			{
				_projectionMatrix = Matrix4::Identity; // todo
			}
			else
			{
				_projectionMatrix = ComputeOrthographic(_size, _aspect, _near, _far);
			}

			_dirtyFlag = false;
		}

		return _projectionMatrix;
	}

	/// @brief
	/// @param aspect
	void CameraComponent::SetAspect(float aspect)
	{
		if (aspect != _aspect)
		{
			_aspect = aspect;
			_dirtyFlag = true;
		}
	}

	/// @brief
	/// @param scene
	void CameraComponent::Render(Scene& scene)
	{
		(void)scene; // TODO
					 /*
		             RenderQueue renderQueue;
		     
		             renderQueue.SetCameraPos(GetActor()->GetComponent<SceneComponent>()->GetPosition());
		             renderQueue.SetViewMatrix(glm::inverse(GetActor()->GetComponent<SceneComponent>()->GetModelMatrix()));
		             renderQueue.SetProjMatrix(GetProjectionMatrix());
		     
		             renderQueue.SetClearFlag(RenderQueue::ClearFlag::COLOR | RenderQueue::ClearFlag::DEPTH);
		     
		             renderQueue.SetHdriMaterial(_hdriMat);
		             renderQueue.SetHdriTexture(_hdriTexture);
		     
		             RenderQueueHelper::AddSceneComponent(renderQueue, scene.GetRoot(), true);
		             RenderQueueHelper::AddScenePhysicsDebug(renderQueue, &scene);
		             RenderQueueHelper::AddDebugLines(renderQueue, &scene);
		     
		             Renderer* renderer = Renderer::GetInstance();
		             renderer->SubmitRenderQueue(renderQueue);
		             */
	}

	Matrix4 CameraComponent::ComputeOrthographic(float size, float aspect, float near, float far)
	{
		return Matrix4::OrthogonalProjection(-size * aspect, size * aspect, -size, size, near, far);
	}

	void CameraComponent::GetMatrices(CameraComponent* camera, float aspect, Matrix4& projection, Matrix4& view)
	{
		if (camera == nullptr)
		{
			projection = ComputeOrthographic(DefaultSize, aspect, DefaultNear, DefaultFar);
			view = Matrix4::Identity;
			return;
		}

		camera->SetAspect(aspect);
		projection = camera->GetProjectionMatrix();
		view = camera->_node2d->GetWorldMatrix();
	}

	void CameraComponent::SetupRenderView(RenderView& renderView, CameraComponent* camera)
	{
		Vector2 resolution = renderView.GetRenderResolution();

		Rect viewport;
		viewport._position.SetX(0);
		viewport._position.SetY(0);
		viewport._size.SetX(resolution.GetX());
		viewport._size.SetY(resolution.GetY());

		Matrix4 projection;
		Matrix4 view;
		GetMatrices(camera, resolution.GetX() / resolution.GetY(), projection, view);

		renderView.SetupCamera(projection, view, viewport);
	}

	/// @brief
	/// @param Size
	void CameraComponent::SetSize(float Size)
	{
		if (Size != _size)
		{
			_size = Size;
			_dirtyFlag = true;
		}
	}

	/// @brief
	/// @return
	float CameraComponent::GetSize() const
	{
		return _size;
	}

	/// @brief
	/// @return
	bool CameraComponent::IsPerspective() const
	{
		return _projection == Projection::Perpective;
	}

	/// @brief
	/// @return
	bool CameraComponent::IsOrthographic() const
	{
		return _projection == Projection::Orthographic;
	}
}
