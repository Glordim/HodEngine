#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/EditorTabWindow.hpp"
#include "HodEngine/Editor/EditorTab.hpp"

namespace hod::inline editor
{
    DESCRIBE_REFLECTED_CLASS(EditorTabWindow) {}

    /// @brief 
    /// @param owner 
    EditorTabWindow::EditorTabWindow(EditorTab* owner)
    : Window()
    , _owner(owner)
    {
        SetId(owner->GetLayoutId()); // Its name: its tab's own, the tab opened again for a reload gets new ones (see EditorTab::CreateLayout)
    }

    /// @brief 
    EditorTabWindow::~EditorTabWindow()
    {
    }

    /// @brief 
    /// @return 
    EditorTab* EditorTabWindow::GetOwner() const
    {
        return _owner;
    }
}
