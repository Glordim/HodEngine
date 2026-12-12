#include "HodEngine/UIComponents/Pch.hpp"
#include "HodEngine/UIComponents/UIWorldSystem.hpp"
#include "HodEngine/UIComponents/Components/UIComponent.hpp"

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Game/World.hpp>

namespace hod::inline ui
{
	/// @brief
	/// @return
	const game::WorldSystemType& UIWorldSystem::GetType()
	{
		static const game::WorldSystemType type {"UI", +[](game::World& world) -> game::WorldSystem* {
			return DefaultAllocator::GetInstance().New<UIWorldSystem>(world);
		}};
		return type;
	}

	/// @brief
	/// @param world
	UIWorldSystem::UIWorldSystem(game::World& world)
	: game::WorldSystem(world)
	{
	}

	/// @brief
	/// @param world
	/// @return
	UIWorldSystem* UIWorldSystem::Get(const game::World& world)
	{
		return static_cast<UIWorldSystem*>(world.FindSystem(GetType()));
	}

	/// @brief
	/// @param component
	void UIWorldSystem::AddComponent(UIComponent& component)
	{
		_components.PushBack(WeakPtr<UIComponent>(&component));
	}

	/// @brief
	/// @param component
	void UIWorldSystem::RemoveComponent(UIComponent& component)
	{
		for (uint32_t index = 0; index < _components.Size(); ++index)
		{
			if (_components[index].Get() == &component)
			{
				_components.Erase(index);
				return;
			}
		}
	}

	/// @brief
	/// @param deltaTime
	void UIWorldSystem::OnUpdate(float deltaTime)
	{
		Advance(deltaTime, GetWorld().GetTime().GetUnscaledDeltaTime());
	}

	/// @brief
	void UIWorldSystem::OnSynchronize()
	{
		if (GetWorld().GetEditorPlaying() == false || GetWorld().GetEditorPaused())
		{
			Advance(0.0f, 0.0f);
		}
	}

	/// @brief
	/// @param scaledDeltaTime
	/// @param unscaledDeltaTime
	void UIWorldSystem::Advance(float scaledDeltaTime, float unscaledDeltaTime)
	{
		// A copy: what an animation finished or a scroll triggers may create or destroy some of them
		const Vector<WeakPtr<UIComponent>> components = _components;
		for (const WeakPtr<UIComponent>& component : components)
		{
			if (component.Get() != nullptr && component.Get()->GetCanvas() != nullptr)
			{
				bool scaled = component.Get()->GetTimeMode() == UIComponent::TimeMode::Scaled;
				component.Get()->GetCanvas()->Update(scaled ? scaledDeltaTime : unscaledDeltaTime);
			}
		}
	}
}
