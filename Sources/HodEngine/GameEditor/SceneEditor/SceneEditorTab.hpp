#pragma once
#include "HodEngine/GameEditor/Export.hpp"

#include "HodEngine/GameEditor/EntityBasedTabEditor/EntityEditorTab.hpp"

#include <memory>

namespace hod::inline editor
{
	/// @brief 
	class HOD_GAME_EDITOR_API SceneEditorTab : public EntityEditorTab
	{
	public:
				SceneEditorTab(std::shared_ptr<Asset> asset);
				~SceneEditorTab() override;

		/// @brief Writes a new scene asset at assetPath, empty, named after the file, as its tab saves it (see OnSave): valid before it is first saved
		static bool CreateEmptyScene(const Path& assetPath);

	protected:

		void	CreateDefaultLayout() override;
		bool	DrawContent() override;
		bool	OnSave() override;
	};
}
