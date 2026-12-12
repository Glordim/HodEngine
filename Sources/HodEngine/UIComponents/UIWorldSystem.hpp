#pragma once
#include "HodEngine/UIComponents/Export.hpp"

#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/Core/Weakable/WeakPtr.hpp>
#include <HodEngine/Game/WorldSystem.hpp>

namespace hod::inline ui
{
	class UIComponent;

	/// @brief The UI of a game::World: gives its time to the canvases of its UIComponents (their transitions, animations, scrolling), each by its
	/// time mode (UIComponent::TimeMode). UI knows no world: its CanvasManager only lays the canvases out and gives them the pointer
	class HOD_UI_COMPONENTS_API UIWorldSystem : public game::WorldSystem
	{
	public:
		explicit UIWorldSystem(game::World& world);

	public:
		static const game::WorldSystemType& GetType();

		/// @return nullptr if the world has no UI (the UIComponents module isn't registered)
		static UIWorldSystem* Get(const game::World& world);

		/// @brief By the UIComponent, from its OnConstruct to its OnDestruct
		void AddComponent(UIComponent& component);
		void RemoveComponent(UIComponent& component);

		/// @brief After the scenes' Update: the canvases advance by the world's frame
		void OnUpdate(float deltaTime) override;

		/// @brief The world not running (the editor, a pause): what changed in the canvases is applied (a slider's fill, a disabled
		/// button's look...), no time elapsed
		void OnSynchronize() override;

	private:
		void Advance(float scaledDeltaTime, float unscaledDeltaTime);

	private:
		Vector<WeakPtr<UIComponent>> _components;
	};
}
