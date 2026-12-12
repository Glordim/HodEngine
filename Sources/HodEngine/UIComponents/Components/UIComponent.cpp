#include "HodEngine/UIComponents/Pch.hpp"
#include "HodEngine/Core/Memory/DefaultAllocator.hpp"
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitEnabledIf.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitVisibleIf.hpp>
#include "HodEngine/UIComponents/Components/UIComponent.hpp"
#include "HodEngine/UIComponents/UIWorldSystem.hpp"
#include "HodEngine/RendererComponents/Components/CameraComponent.hpp"
#include "HodEngine/Game/Components/Node2dComponent.hpp"
#include "HodEngine/Game/Entity.hpp"
#include <HodEngine/Game/World.hpp>

#include <HodEngine/Core/Document/Document.hpp>
#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Math/Vector4.hpp>
#include <HodEngine/Renderer/RenderView.hpp>
#include <HodEngine/UI/CanvasManager.hpp>

#include <cstdint>
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitCategory.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

namespace hod::inline ui
{
	DESCRIBE_REFLECTED_ENUM(UIComponent::RenderMode)
	{
		HOD_ENUM_VALUE(Screen);
		HOD_ENUM_VALUE(World);
	}

	DESCRIBE_REFLECTED_ENUM(UIComponent::TimeMode)
	{
		HOD_ENUM_VALUE(Unscaled);
		HOD_ENUM_VALUE(Scaled);
	}

	DESCRIBE_REFLECTED_CLASS(UIComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_VIEW_DASHBOARD);
		HOD_TRAIT(ReflectionTraitCategory, "UI");
		HOD_TRAIT(ReflectionTraitDescription, "Shows a UI prefab, over the game or in the world");

		HOD_PROPERTY(_prefab, &UIComponent::SetPrefab);
		HOD_PROPERTY(_renderMode, &UIComponent::SetRenderMode);
		HOD_PROPERTY(_sortingOrder, &UIComponent::SetSortingOrder)->AddTrait<ReflectionTraitVisibleIf>(&UIComponent::IsScreenSpace);
		HOD_PROPERTY(_pixelsPerUnit, &UIComponent::SetPixelsPerUnit)->AddTrait<ReflectionTraitVisibleIf>(&UIComponent::IsWorldSpace);
		// Named as before the prefab existed: the scenes saved then keep them
		HOD_PROPERTY(_overrideScaler, &UIComponent::SetOverrideScaler)->AddTrait<ReflectionTraitVisibleIf>(&UIComponent::IsScreenSpace);
		ReflectionProperty* scalerProperty = HOD_PROPERTY(_scaler, &UIComponent::SetScaler);
		scalerProperty->AddTrait<ReflectionTraitVisibleIf>(&UIComponent::IsScreenSpace);
		scalerProperty->AddTrait<ReflectionTraitEnabledIf>(&UIComponent::GetOverrideScaler, "Off: the canvas follows the project's UI settings (Edit > Project Settings)", "_overrideScaler");
		HOD_PROPERTY(_timeMode)
			->AddTrait<ReflectionTraitDescription>("The time its transitions and animations follow. Unscaled: the real time, they go on while the game is slowed down or paused by its time "
		                                           "scale (a pause menu). Scaled: the gameplay's, they slow down and stop with it (a life bar in the world)");
	}

	namespace
	{
		// Above the World canvases (z-orders, 32 bits), the Screen ones by sorting order
		constexpr int64_t ScreenPointerPriority = int64_t(1) << 40;
	}

	UIComponent::UIComponent()
	{
	}

	UIComponent::~UIComponent()
	{
		DestroyCanvas();
	}

	void UIComponent::OnConstruct()
	{
		_constructed = true;
		_onPrefabSourceChanged = PrefabInstance::GetSourceChangedEvent().Connect(
			[this](const UID& prefab)
			{
				if (_prefab.GetUid().IsValid() && PrefabInstance::Contains(_prefab.GetUid(), prefab))
				{
					BuildCanvas();
				}
			});
		BuildCanvas();
		if (UIWorldSystem* uiWorldSystem = UIWorldSystem::Get(*GetWorld()))
		{
			uiWorldSystem->AddComponent(*this);
		}
	}

	void UIComponent::OnAwake()
	{
		BindViews();
	}

	void UIComponent::OnDestruct()
	{
		_constructed = false;
		_bindViews = false;
		_onPrefabSourceChanged.Disconnect();
		if (UIWorldSystem* uiWorldSystem = UIWorldSystem::Get(*GetWorld()))
		{
			uiWorldSystem->RemoveComponent(*this);
		}
		DestroyCanvas();
	}

	/// @brief A new canvas, from the prefab as its source is now (see PrefabInstance::LoadSource: the editor's asset, the
	/// cooked resource in game)
	void UIComponent::BuildCanvas()
	{
		DestroyCanvas();
		if (_constructed == false)
		{
			return;
		}

		_canvas = DefaultAllocator::GetInstance().New<Canvas>();

		const UID& prefab = _prefab.GetUid();
		if (prefab.IsValid())
		{
			Document document;
			if (PrefabInstance::LoadSource(prefab, document))
			{
				PrefabInstance::ScopedLoading loading(prefab);
				_canvas->DeserializeFromDocument(document.GetRootNode());
			}
			else
			{
				OUTPUT_ERROR("UI prefab {} can't be loaded", prefab.ToString());
			}
		}
		if (_bindViews)
		{
			_canvas->GetRootNode()->BindViews();
		}

		_prefabOverrideScaler = _canvas->GetOverrideScaler();
		_prefabScaler = _canvas->GetScaler();
		ApplyScaler();

		_onCanvasAction = _canvas->GetActionEvent().Connect([this](const String& action, Node& node) { _actionEvent.Emit(action, node); });
		if (CanvasManager* canvasManager = CanvasManager::GetInstance())
		{
			canvasManager->AddCanvas(_canvas);
		}
		UpdatePointerMapping();
	}

	/// @brief From now on, the canvas' views run (see View::Bind)
	void UIComponent::BindViews()
	{
		_bindViews = true;
		if (_canvas != nullptr)
		{
			_canvas->GetRootNode()->BindViews();
		}
	}

	/// @brief
	void UIComponent::DestroyCanvas()
	{
		if (_canvas == nullptr)
		{
			return;
		}

		_onCanvasAction.Disconnect();
		if (CanvasManager* canvasManager = CanvasManager::GetInstance())
		{
			canvasManager->RemoveCanvas(_canvas);
		}
		DefaultAllocator::GetInstance().Delete(_canvas);
		_canvas = nullptr;
	}

	/// @brief The component's scaler on a Screen canvas overriding it, the prefab's otherwise
	void UIComponent::ApplyScaler()
	{
		if (_canvas == nullptr)
		{
			return;
		}

		bool overriding = (_renderMode == RenderMode::Screen && _overrideScaler);
		_canvas->SetScaler(overriding ? _scaler : _prefabScaler);
		_canvas->SetOverrideScaler(overriding ? true : _prefabOverrideScaler);
	}

	/// @brief The priority follows the render mode and the order it is drawn in
	void UIComponent::UpdatePointerMapping()
	{
		if (_canvas == nullptr || CanvasManager::GetInstance() == nullptr)
		{
			return;
		}

		int64_t priority = ScreenPointerPriority + _sortingOrder;
		if (_renderMode == RenderMode::World)
		{
			priority = _node2d->GetZOrder().GetValue();
		}

		CanvasManager::GetInstance()->SetPointerMapping(
			_canvas, [this](const Vector2& viewPosition, const Vector2& viewSize, Vector2& outCanvasPosition)
			{ return MapPointer(viewPosition, viewSize, outCanvasPosition); },
			priority);
	}

	/// @brief In game: playing, not paused. The editor's scene view otherwise.
	bool UIComponent::IsPlaying() const
	{
		World* world = GetWorld();
		return world != nullptr && world->GetEditorPlaying() == true && world->GetEditorPaused() == false;
	}

	/// @brief World mode: canvas space to world space
	Matrix4 UIComponent::ComputeWorldCanvasMatrix() const
	{
		float            scale = (_pixelsPerUnit > 0.0f) ? 1.0f / _pixelsPerUnit : 1.0f;
		return _node2d->GetWorldMatrix() * Matrix4::Scale(Vector2(scale, scale));
	}

	/// @brief The inverse of how PushRenderCommand draws the canvas in game
	bool UIComponent::MapPointer(const Vector2& viewPosition, const Vector2& viewSize, Vector2& outCanvasPosition) const
	{
		if (_canvas == nullptr || IsPlaying() == false || IsEnabledInHierarchy() == false || viewSize.GetX() <= 0.0f || viewSize.GetY() <= 0.0f)
		{
			return false;
		}

		if (_renderMode == RenderMode::Screen)
		{
			// The UI queue: pixels, origin at the view's center, y up
			float scale = _canvas->GetScaleFactor();
			outCanvasPosition = Vector2(viewPosition.GetX() - viewSize.GetX() * 0.5f, viewSize.GetY() * 0.5f - viewPosition.GetY()) / scale;
			return true;
		}

		// Through the camera the world is drawn with (see RendererWorldSystem::Draw), then the canvas' placement
		Matrix4 projection;
		Matrix4 view; // The camera's world matrix (RenderView::SetupCamera inverts it)
		CameraComponent::GetMatrices(CameraComponent::_main, viewSize.GetX() / viewSize.GetY(), projection, view);

		float   ndcX = (2.0f * viewPosition.GetX()) / viewSize.GetX() - 1.0f;
		float   ndcY = 1.0f - (2.0f * viewPosition.GetY()) / viewSize.GetY();
		Vector4 world = view * Matrix4::Inverse(projection) * Vector4(ndcX, ndcY, 0.0f, 1.0f);
		Vector4 canvas = Matrix4::Inverse(ComputeWorldCanvasMatrix()) * Vector4(world.GetX() / world.GetW(), world.GetY() / world.GetW(), 0.0f, 1.0f);
		outCanvasPosition = Vector2(canvas.GetX(), canvas.GetY());
		return true;
	}

	/// @brief The editor's picking selects the entity from its canvas
	/// @return
	uint32_t UIComponent::GetPickingId() const
	{
		return (GetOwner() != nullptr) ? (uint32_t)GetOwner()->GetInstanceId() : 0;
	}

	void UIComponent::PushRenderCommand(RenderView& renderView)
	{
		if (_canvas == nullptr || _renderMode != RenderMode::World)
		{
			return;
		}

		uint32_t order = _node2d->GetZOrder().GetValue();

		_canvas->SetTargetResolution(Vector2::Zero);
		_canvas->UpdateLayout();
		// Sorted as one item at its entity's z-order, its own commands in their order (see ui::DrawContext)
		_canvas->PushRenderCommand(renderView, RenderView::RenderQueueType::World, ComputeWorldCanvasMatrix(), order, 0, GetPickingId());
	}

	void UIComponent::PushScreenRenderCommand(RenderView& renderView)
	{
		if (_canvas == nullptr || _renderMode != RenderMode::Screen)
		{
			return;
		}

		// The root rect follows the render resolution's ratio (see CanvasScaler): laid out again right away so a resize never shows one
		// frame of the previous layout.
		_canvas->SetTargetResolution(renderView.GetRenderResolution());
		_canvas->UpdateLayout();
		uint32_t order = (uint32_t)((int64_t)_sortingOrder - INT32_MIN);
		_canvas->PushRenderCommand(renderView, RenderView::RenderQueueType::UI, _canvas->ComputeScaleMatrix(), order, 0, GetPickingId());
	}

	/// @brief A World canvas' rect in the world. Empty for a Screen canvas, not in the world.
	Rect UIComponent::GetBoundingBox() const
	{
		Rect boundingBox;
		if (_canvas != nullptr && _renderMode == RenderMode::World)
		{
			float scale = (_pixelsPerUnit > 0.0f) ? 1.0f / _pixelsPerUnit : 1.0f;
			boundingBox._size = _canvas->GetLayoutSize() * scale;
		}
		return boundingBox;
	}

	const ResourceRef<UIPrefabResource>& UIComponent::GetPrefab() const
	{
		return _prefab;
	}

	// May run before OnConstruct (deserialization): OnConstruct builds the canvas then.
	void UIComponent::SetPrefab(const ResourceRef<UIPrefabResource>& prefab)
	{
		_prefab = prefab;
		BuildCanvas();
	}

	UIComponent::RenderMode UIComponent::GetRenderMode() const
	{
		return _renderMode;
	}

	void UIComponent::SetRenderMode(RenderMode renderMode)
	{
		_renderMode = renderMode;
		ApplyScaler();
		UpdatePointerMapping();
	}

	int32_t UIComponent::GetSortingOrder() const
	{
		return _sortingOrder;
	}

	void UIComponent::SetSortingOrder(int32_t sortingOrder)
	{
		_sortingOrder = sortingOrder;
		UpdatePointerMapping();
	}

	float UIComponent::GetPixelsPerUnit() const
	{
		return _pixelsPerUnit;
	}

	void UIComponent::SetPixelsPerUnit(float pixelsPerUnit)
	{
		_pixelsPerUnit = pixelsPerUnit;
	}

	const CanvasScaler& UIComponent::GetScaler() const
	{
		return _scaler;
	}

	// May run before OnConstruct (deserialization): the canvas built then gets it.
	void UIComponent::SetScaler(const CanvasScaler& scaler)
	{
		_scaler = scaler;
		ApplyScaler();
	}

	bool UIComponent::GetOverrideScaler() const
	{
		return _overrideScaler;
	}

	// May run before OnConstruct (deserialization), see SetScaler.
	void UIComponent::SetOverrideScaler(bool overrideScaler)
	{
		_overrideScaler = overrideScaler;
		ApplyScaler();
	}

	UIComponent::TimeMode UIComponent::GetTimeMode() const
	{
		return _timeMode;
	}

	void UIComponent::SetTimeMode(TimeMode timeMode)
	{
		_timeMode = timeMode;
	}

	Canvas* UIComponent::GetCanvas() const
	{
		return _canvas;
	}

	Node* UIComponent::GetRootNode() const
	{
		if (_canvas == nullptr || _canvas->GetRootNode()->GetChildren().Empty())
		{
			return nullptr;
		}
		return _canvas->GetRootNode()->GetChildren()[0];
	}

	View* UIComponent::GetView()
	{
		// Asked by another component awakening before this one
		World* world = GetWorld();
		if (_bindViews == false && _constructed && world != nullptr && world->GetEditorPlaying())
		{
			BindViews();
		}

		Node* rootNode = GetRootNode();
		return (rootNode != nullptr) ? rootNode->GetView() : nullptr;
	}

	Node* UIComponent::FindNode(std::string_view path) const
	{
		Node* rootNode = GetRootNode();
		return (rootNode != nullptr) ? rootNode->FindByPath(path) : nullptr;
	}

	UIComponent::ActionEvent& UIComponent::GetActionEvent()
	{
		return _actionEvent;
	}

	/// @brief
	/// @return
	bool UIComponent::IsScreenSpace() const
	{
		return _renderMode == RenderMode::Screen;
	}

	/// @brief
	/// @return
	bool UIComponent::IsWorldSpace() const
	{
		return _renderMode == RenderMode::World;
	}
}
