#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Core/Reflection/EnumDescriptor.hpp"
#include "HodEngine/Core/Reflection/Properties/ReflectionPropertyArray.hpp"
#include "HodEngine/Core/Reflection/Properties/ReflectionPropertyObject.hpp"
#include "HodEngine/Core/Reflection/Properties/ReflectionPropertyVariable.hpp"
#include "HodEngine/Core/Reflection/ReflectionDescriptor.hpp"
#include "HodEngine/Core/Reflection/ReflectionProperty.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitColumns.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDescription.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitDevelopmentOnly.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitLocal.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitEnabledIf.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitHide.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitPlaceholder.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitTabs.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitVisibleIf.hpp"
#include "HodEngine/Editor/PropertyDrawer/PropertyDrawer.hpp"
#include "HodEngine/Editor/PropertyDrawer/PropertyDrawerRegistry.hpp"
#include "HodEngine/Editor/PropertyHighlight.hpp"
#include "HodEngine/Editor/ReflectionDrawer.hpp"

#include <HodEngine/Core/Math.hpp>
#include <HodEngine/Math/Vector2.hpp>

#include "HodEngine/Core/Reflection/ReflectionTrait.hpp"

#include "HodEngine/ImGui/DearImGui/imgui.h"
#include "HodEngine/ImGui/DearImGui/imgui_internal.h"
#include "HodEngine/ImGui/Font/IconsMaterialDesignIcons.h"
#include "HodEngine/ImGui/Widgets.hpp"

#include "HodEngine/Editor/EditorReflectedObject.hpp"
#include "HodEngine/Editor/EditorReflectedProperty.hpp"

#include <cmath>
#include <unordered_map>

namespace hod::inline editor
{
	namespace
	{
		std::unordered_map<const EnumDescriptor*, ReflectionDrawer::EnumValuePreview> enumValuePreviews;

		/// @brief The frame of a highlighted property around min/max, pulsing (its alpha and its margin) in the color of the asset browser's ping
		void DrawHighlightFrame(const ImVec2& min, const ImVec2& max)
		{
			constexpr float pulseSpeed = 6.0f; // About once a second
			float           pulse = 0.5f + 0.5f * std::cos((float)ImGui::GetTime() * pulseSpeed);
			float           margin = 1.0f + 2.0f * pulse;
			ImU32           color = ImGui::GetColorU32(ImVec4(1.0f, 0.5f, 0.2f, 0.4f + 0.6f * pulse));
			ImGui::GetWindowDrawList()->AddRect(ImVec2(min.x - margin, min.y - margin), ImVec2(max.x + margin, max.y + margin), color, ImGui::GetStyle().FrameRounding, 2.0f);
		}

		/// @brief The disabled property's row hovered (not an ImGui item: its widgets are), for its tooltip
		struct DisabledRowHover
		{
			const void* _property = nullptr;
			const void* _owner = nullptr;
			double      _start = 0.0;
			bool        _stationary = false;
			int         _lastFrame = -1;
		};

		/// @return Whether the tooltip of the row can show, as an item's (SetItemTooltip: the mouse stationary once, then style.HoverDelayShort)
		bool IsDisabledRowTooltipReady(const void* property, const void* owner)
		{
			static DisabledRowHover hover;

			int frame = ImGui::GetFrameCount();
			if (hover._property != property || hover._owner != owner || hover._lastFrame < frame - 1)
			{
				hover = DisabledRowHover {property, owner, ImGui::GetTime(), false, frame};
			}
			hover._lastFrame = frame;

			const ImGuiContext& context = *ImGui::GetCurrentContext();
			hover._stationary |= context.MouseStationaryTimer >= context.Style.HoverStationaryDelay;
			return hover._stationary && ImGui::GetTime() - hover._start >= context.Style.HoverDelayShort;
		}

		/// @brief What the property is for (ReflectionTraitDescription), once its label, the last item, is hovered as long as a tooltip. Disabled
		/// with a reason, its row's tooltip takes its place (ShowDisabledReason)
		void DrawDescriptionTooltip(const ReflectionProperty& property)
		{
			const ReflectionTraitDescription* description = property.FindTrait<ReflectionTraitDescription>();
			if (description != nullptr && ImGui::BeginItemTooltip())
			{
				ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
				ImGui::TextUnformatted(description->GetValue().CStr());
				ImGui::PopTextWrapPos();
				ImGui::EndTooltip();
			}
		}

		/// @return The editor's highlighted properties, up to date with the ImGui frame
		PropertyHighlight& GetPropertyHighlight()
		{
			static PropertyHighlight propertyHighlight;
			static int               frame = -1;
			if (frame != ImGui::GetFrameCount())
			{
				frame = ImGui::GetFrameCount();
				propertyHighlight.NewFrame();
			}
			return propertyHighlight;
		}

		/// @brief The place of a property's value, after its label (the last item): the same for every row, further for a label going beyond (its
		/// badges), as long as the value keeps some room
		void SameLineValue()
		{
			const float width = ImGui::GetContentRegionAvail().x;
			const float labelEnd = ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemInnerSpacing.x;
			ImGui::SameLine(width * 0.4f);
			const ImVec2 position = ImGui::GetCursorScreenPos();
			if (labelEnd > position.x)
			{
				ImGui::SetCursorScreenPos(ImVec2(Min(labelEnd, position.x + width * 0.2f), position.y));
			}
		}

		/// @brief A word in a small frame after the last item, what it means in its tooltip
		void DrawBadge(const char* text, const char* tooltip)
		{
			constexpr float   padding = 3.0f;
			const ImGuiStyle& style = ImGui::GetStyle();
			ImGui::SameLine(0.0f, style.ItemInnerSpacing.x);
			const ImVec2      textSize = ImGui::CalcTextSize(text);
			const ImVec2      size(textSize.x + padding * 2.0f, textSize.y + 2.0f);
			const ImVec2      min(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y + (ImGui::GetFrameHeight() - size.y) * 0.5f);
			ImGui::Dummy(ImVec2(size.x, ImGui::GetFrameHeight()));
			ImGui::SetItemTooltip("%s", tooltip);

			const ImU32 color = ImGui::GetColorU32(ImGuiCol_TextDisabled);
			ImGui::GetWindowDrawList()->AddRect(min, ImVec2(min.x + size.x, min.y + size.y), color, style.FrameRounding);
			ImGui::GetWindowDrawList()->AddText(ImVec2(min.x + padding, min.y + 1.0f), color, text);
		}

		/// @brief What a property's traits say of its scope, after its label
		void DrawBadges(const ReflectionProperty& property)
		{
			if (property.FindTrait<ReflectionTraitDevelopmentOnly>() != nullptr)
			{
				DrawBadge("Dev", "Only in a Development build, without effect in Shipping");
			}
			if (property.FindTrait<ReflectionTraitLocal>() != nullptr)
			{
				DrawBadge("Local", "Only for you: saved in a file of your own, not versioned");
			}
		}

		/// @return The property of an object by its name, nullptr without it
		EditorReflectedProperty* FindReflectedProperty(EditorReflectedObject& object, std::string_view name)
		{
			for (EditorReflectedProperty* property : object.GetProperties())
			{
				if (name == property->GetReflectionProperty()->GetName())
				{
					return property;
				}
			}
			return nullptr;
		}

		/// @brief The object of a property as a table (see ReflectionTraitColumns): its name, unless only its value is drawn, then those of its
		/// objects as the header
		bool DrawObjectColumns(EditorReflectedProperty& reflectedProperty, bool onlyValue)
		{
			Vector<EditorReflectedProperty*> columns;
			for (EditorReflectedProperty* column : reflectedProperty.GetEditorReflectedObject()->GetProperties())
			{
				if (column->GetReflectionProperty()->GetRttiType() == ReflectionPropertyObject::GetRttiTypeStatic())
				{
					columns.PushBack(column);
				}
			}

			const ReflectionProperty& property = *reflectedProperty.GetReflectionProperty();
			constexpr ImGuiTableFlags flags = ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoSavedSettings;
			if (ImGui::BeginTable(property.GetName(), static_cast<int>(columns.Size()) + 1, flags) == false)
			{
				return false;
			}
			// The labels as wide as out of a table, as their text in a value's place, narrower
			const float columnWeight = 0.6f / static_cast<float>(Max(columns.Size(), 1u));
			if (onlyValue)
			{
				ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
			}
			else
			{
				ImGui::TableSetupColumn(property.GetDisplayName().CStr(), ImGuiTableColumnFlags_WidthStretch, 0.4f);
			}
			for (EditorReflectedProperty* column : columns)
			{
				ImGui::TableSetupColumn(column->GetReflectionProperty()->GetDisplayName().CStr(), ImGuiTableColumnFlags_WidthStretch, columnWeight);
			}
			ImGui::TableHeadersRow();

			bool changed = false;
			for (uint32_t ownerIndex = 0; ownerIndex < columns.Size(); ++ownerIndex)
			{
				for (EditorReflectedProperty* row : columns[ownerIndex]->GetEditorReflectedObject()->GetProperties())
				{
					const ReflectionProperty& rowProperty = *row->GetReflectionProperty();
					bool                      drawn = rowProperty.FindTrait<ReflectionTraitHide>() != nullptr;
					for (uint32_t previousIndex = 0; previousIndex < ownerIndex && drawn == false; ++previousIndex) // Its row is the first column's having it
					{
						drawn = FindReflectedProperty(*columns[previousIndex]->GetEditorReflectedObject(), rowProperty.GetName()) != nullptr;
					}
					if (drawn)
					{
						continue;
					}

					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					ImGui::AlignTextToFramePadding();
					ImGui::TextUnformatted(rowProperty.GetDisplayName().CStr());
					DrawDescriptionTooltip(rowProperty);
					DrawBadges(rowProperty);
					for (uint32_t columnIndex = 0; columnIndex < columns.Size(); ++columnIndex)
					{
						ImGui::TableNextColumn();
						ImGui::PushID(static_cast<int>(columnIndex));
						if (EditorReflectedProperty* cell = FindReflectedProperty(*columns[columnIndex]->GetEditorReflectedObject(), rowProperty.GetName()); cell != nullptr)
						{
							changed |= ReflectionDrawer::DrawProperty(*cell, true);
						}
						else
						{
							ImGui::AlignTextToFramePadding();
							ImGui::TextDisabled("-");
						}
						ImGui::PopID();
					}
				}
			}
			ImGui::EndTable();
			return changed;
		}

		void DrawEnumValuePreview(ReflectionDrawer::EnumValuePreview preview, uint64_t value, const char* label)
		{
			if (preview != nullptr && ImGui::BeginItemTooltip())
			{
				if (label != nullptr)
				{
					ImGui::TextUnformatted(label);
				}
				preview(value);
				ImGui::EndTooltip();
			}
		}
	}

	/// @brief
	/// @param enumDescriptor
	/// @param preview
	/// @return
	bool ReflectionDrawer::RegisterEnumValuePreview(const EnumDescriptor& enumDescriptor, EnumValuePreview preview)
	{
		if (enumValuePreviews.emplace(&enumDescriptor, preview).second == false)
		{
			OUTPUT_ERROR("ReflectionDrawer::RegisterEnumValuePreview: the enum has a preview already");
			return false;
		}
		return true;
	}

	/// @brief
	/// @param enumDescriptor
	void ReflectionDrawer::UnregisterEnumValuePreview(const EnumDescriptor& enumDescriptor)
	{
		enumValuePreviews.erase(&enumDescriptor);
	}

	bool ReflectionDrawer::DrawDescriptor(EditorReflectedObject& reflectedObject)
	{
		bool changed = false;

		if (reflectedObject.GetReflectionDescriptor()->FindTrait<ReflectionTraitTabs>() != nullptr)
		{
			if (ImGui::BeginTabBar(reflectedObject.GetReflectionDescriptor()->GetTypeName().CStr()))
			{
				for (EditorReflectedProperty* property : reflectedObject.GetProperties())
				{
					const ReflectionProperty& reflectionProperty = *property->GetReflectionProperty();
					if (ImGui::BeginTabItem(reflectionProperty.GetDisplayName().CStr()) == false)
					{
						continue;
					}
					// Its name is the tab's
					if (reflectionProperty.FindTrait<ReflectionTraitColumns>() != nullptr)
					{
						changed |= ReflectionDrawer::DrawProperty(*property, true);
					}
					else
					{
						changed |= ReflectionDrawer::DrawDescriptor(*property->GetEditorReflectedObject());
					}
					ImGui::EndTabItem();
				}
				ImGui::EndTabBar();
			}
			return changed;
		}

		for (EditorReflectedProperty* property : reflectedObject.GetProperties())
		{
			changed |= ReflectionDrawer::DrawProperty(*property);
		}

		return changed;
	}

	bool ReflectionDrawer::DrawProperty(EditorReflectedProperty& reflectedProperty, bool onlyValue)
	{
		ReflectionProperty* reflectionProperty = reflectedProperty.GetReflectionProperty();
		if (reflectionProperty->FindTrait<ReflectionTraitHide>() != nullptr || IsPropertyVisible(reflectedProperty) == false)
		{
			return false;
		}

		ImGui::PushID(reflectionProperty);
		bool changed = false;
		bool enabled = IsPropertyEnabled(reflectedProperty);
		// Its row (no group: SameLine's offsets would start from it), measured for the hover of a disabled property and the highlight frame
		ImVec2 rowMin = ImGui::GetCursorScreenPos();
		float  rowWidth = ImGui::GetContentRegionAvail().x;
		ImGui::BeginDisabled(enabled == false);

		if (reflectionProperty->GetRttiType() == ReflectionPropertyVariable::GetRttiTypeStatic())
		{
			changed = DrawPropertyVariable(reflectedProperty, onlyValue);
		}
		else if (reflectionProperty->GetRttiType() == ReflectionPropertyArray::GetRttiTypeStatic())
		{
			changed = DrawPropertyArray(reflectedProperty, onlyValue);
		}
		else if (reflectionProperty->GetRttiType() == ReflectionPropertyObject::GetRttiTypeStatic())
		{
			changed = DrawPropertyObject(reflectedProperty, onlyValue);

			if (changed == true)
			{
				// objectProperty->SetValue(object, objectProperty->GetValue(object));
			}
		}
		ImGui::EndDisabled();
		ImVec2 rowMax(rowMin.x + rowWidth, Max(ImGui::GetItemRectMax().y, rowMin.y + ImGui::GetFrameHeight()));
		// Hovered long enough for a tooltip: why it is disabled, and the property deciding it highlighted at the same time
		if (enabled == false && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(rowMin, rowMax) &&
		    IsDisabledRowTooltipReady(reflectionProperty, reflectedProperty.GetInstance()))
		{
			ShowDisabledReason(reflectedProperty);
		}
		if (IsHighlighted(reflectedProperty))
		{
			DrawHighlightFrame(rowMin, rowMax);
		}
		ImGui::PopID();

		return changed;
	}

	/// @brief
	/// @tparam __TYPE__
	/// @param value
	/// @return
	template<typename __TYPE__>
	bool DrawEnum(__TYPE__& value, EnumDescriptor* enumDescriptor, bool mixed)
	{
		bool changed = false;

		const char* label = mixed ? GetMixedValueLabel() : "NotFound";
		for (const std::pair<uint64_t, String>& enumValue : enumDescriptor->GetValues())
		{
			if (mixed == false && static_cast<__TYPE__>(enumValue.first) == value)
			{
				label = enumValue.second.CStr();
				break;
			}
		}

		auto                             it = enumValuePreviews.find(enumDescriptor);
		ReflectionDrawer::EnumValuePreview preview = (it != enumValuePreviews.end()) ? it->second : nullptr;

		if (ImGui::BeginCombo("", label))
		{
			for (const std::pair<uint64_t, String>& enumValue : enumDescriptor->GetValues())
			{
				// A mixed value applies even the first instance's value: to the other ones
				if (ImGui::MenuItem(enumValue.second.CStr()) && (mixed || static_cast<__TYPE__>(enumValue.first) != value))
				{
					value = static_cast<__TYPE__>(enumValue.first);
					changed = true;
				}
				DrawEnumValuePreview(preview, enumValue.first, nullptr);
			}
			ImGui::EndCombo();
		}
		else if (mixed == false)
		{
			DrawEnumValuePreview(preview, static_cast<uint64_t>(value), label);
		}

		return changed;
	}

	/// @brief
	/// @param property
	bool ReflectionDrawer::DrawPropertyVariable(EditorReflectedProperty& editorReflectedProperty, bool onlyValue)
	{
		bool changed = false;
		if (onlyValue == false)
		{
			changed |= BeginProperty(editorReflectedProperty);
			SameLineValue();
		}

		// The instances edited together differ: the widget shows a mixed value (see ImGuiItemFlags_MixedValue), an edit applies to them all
		bool mixed = editorReflectedProperty.HasDifferentValues();
		ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, mixed);

		ReflectionPropertyVariable* property = static_cast<ReflectionPropertyVariable*>(editorReflectedProperty.GetReflectionProperty());
		switch (property->GetType())
		{
			case ReflectionPropertyVariable::Type::Bool:
			{
				ImGui::PushID(property);
				bool value = (mixed == false) && editorReflectedProperty.GetValue<bool>(); // a click on a mixed value checks them all
				ImGui::SetNextItemWidth(-1);
				if (ImGui::Checkbox("", &value))
				{
					editorReflectedProperty.SetValue(value);
					changed = true;
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::Int8:
			{
				ImGui::PushID(property);
				int8_t value = editorReflectedProperty.GetValue<int8_t>();
				ImGui::SetNextItemWidth(-1);
				if (property->GetEnumDescriptor() != nullptr)
				{
					if (DrawEnum(value, property->GetEnumDescriptor(), mixed))
					{
						editorReflectedProperty.SetValue<int8_t>((int8_t)value);
						changed = true;
					}
				}
				else
				{
					if (ImGui::DragScalar("", ImGuiDataType_S8, &value, 1.0f))
					{
						editorReflectedProperty.SetValue<int8_t>((int8_t)value);
						changed = true;
					}
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::UInt8:
			{
				ImGui::PushID(property);
				uint8_t value = editorReflectedProperty.GetValue<uint8_t>();
				ImGui::SetNextItemWidth(-1);
				if (property->GetEnumDescriptor() != nullptr)
				{
					if (DrawEnum(value, property->GetEnumDescriptor(), mixed))
					{
						editorReflectedProperty.SetValue<uint8_t>((uint8_t)value);
						changed = true;
					}
				}
				else
				{
					if (ImGui::DragScalar("", ImGuiDataType_U8, &value, 1.0f))
					{
						editorReflectedProperty.SetValue<uint8_t>((uint8_t)value);
						changed = true;
					}
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::Int16:
			{
				ImGui::PushID(property);
				int16_t value = editorReflectedProperty.GetValue<int16_t>();
				ImGui::SetNextItemWidth(-1);
				if (property->GetEnumDescriptor() != nullptr)
				{
					if (DrawEnum(value, property->GetEnumDescriptor(), mixed))
					{
						editorReflectedProperty.SetValue<int16_t>((int16_t)value);
						changed = true;
					}
				}
				else
				{
					if (ImGui::DragScalar("", ImGuiDataType_S16, &value, 1.0f))
					{
						editorReflectedProperty.SetValue<int16_t>((int16_t)value);
						changed = true;
					}
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::UInt16:
			{
				ImGui::PushID(property);
				uint16_t value = editorReflectedProperty.GetValue<uint16_t>();
				ImGui::SetNextItemWidth(-1);
				if (property->GetEnumDescriptor() != nullptr)
				{
					if (DrawEnum(value, property->GetEnumDescriptor(), mixed))
					{
						editorReflectedProperty.SetValue<uint16_t>((uint16_t)value);
						changed = true;
					}
				}
				else
				{
					if (ImGui::DragScalar("", ImGuiDataType_U16, &value, 1.0f))
					{
						editorReflectedProperty.SetValue<uint16_t>((uint16_t)value);
						changed = true;
					}
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::Int32:
			{
				ImGui::PushID(property);
				int32_t value = editorReflectedProperty.GetValue<int32_t>();
				ImGui::SetNextItemWidth(-1);
				if (property->GetEnumDescriptor() != nullptr)
				{
					if (DrawEnum(value, property->GetEnumDescriptor(), mixed))
					{
						editorReflectedProperty.SetValue<int32_t>((int32_t)value);
						changed = true;
					}
				}
				else
				{
					if (ImGui::DragScalar("", ImGuiDataType_S32, &value, 1.0f))
					{
						editorReflectedProperty.SetValue<int32_t>((int32_t)value);
						changed = true;
					}
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::UInt32:
			{
				ImGui::PushID(property);
				uint32_t value = editorReflectedProperty.GetValue<uint32_t>();
				ImGui::SetNextItemWidth(-1);
				if (property->GetEnumDescriptor() != nullptr)
				{
					if (DrawEnum(value, property->GetEnumDescriptor(), mixed))
					{
						editorReflectedProperty.SetValue<uint32_t>((uint32_t)value);
						changed = true;
					}
				}
				else
				{
					if (ImGui::DragScalar("", ImGuiDataType_U32, &value, 1.0f))
					{
						editorReflectedProperty.SetValue<uint32_t>((uint32_t)value);
						changed = true;
					}
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::Int64:
			{
				ImGui::PushID(property);
				int64_t value = editorReflectedProperty.GetValue<int64_t>();
				ImGui::SetNextItemWidth(-1);
				if (property->GetEnumDescriptor() != nullptr)
				{
					if (DrawEnum(value, property->GetEnumDescriptor(), mixed))
					{
						editorReflectedProperty.SetValue<int64_t>((int64_t)value);
						changed = true;
					}
				}
				else
				{
					if (ImGui::DragScalar("", ImGuiDataType_S64, &value, 1.0f))
					{
						editorReflectedProperty.SetValue<int64_t>((int64_t)value);
						changed = true;
					}
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::UInt64:
			{
				ImGui::PushID(property);
				uint64_t value = editorReflectedProperty.GetValue<uint64_t>();
				ImGui::SetNextItemWidth(-1);
				if (property->GetEnumDescriptor() != nullptr)
				{
					if (DrawEnum(value, property->GetEnumDescriptor(), mixed))
					{
						editorReflectedProperty.SetValue<uint64_t>((uint64_t)value);
						changed = true;
					}
				}
				else
				{
					if (ImGui::DragScalar("", ImGuiDataType_U64, &value, 1.0f))
					{
						editorReflectedProperty.SetValue<uint64_t>((uint64_t)value);
						changed = true;
					}
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::Float32:
			{
				ImGui::PushID(property);
				float value = editorReflectedProperty.GetValue<float>();
				ImGui::SetNextItemWidth(-1);
				if (ImGui::DragScalar("", ImGuiDataType_Float, &value, 0.01f))
				{
					editorReflectedProperty.SetValue<float>((float)value);
					changed = true;
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::Float64:
			{
				ImGui::PushID(property);
				double value = editorReflectedProperty.GetValue<double>();
				ImGui::SetNextItemWidth(-1);
				if (ImGui::DragScalar("", ImGuiDataType_Double, &value, 0.01f))
				{
					editorReflectedProperty.SetValue<double>((double)value);
					changed = true;
				}
				ImGui::PopID();
			}
			break;

			case ReflectionPropertyVariable::Type::String:
			{
				ImGui::PushID(property);
				String value = editorReflectedProperty.GetValue<String>();
				value.Reserve(512);
				ImGui::SetNextItemWidth(-1);
				const String placeholder = (mixed == false) ? GetPlaceholder(editorReflectedProperty) : String();
				if (ImGui::InputTextWithHint("", placeholder.Empty() ? nullptr : placeholder.CStr(), value.Data(), value.Capacity()))
				{
					value = value.CStr();
					editorReflectedProperty.SetValue<String>(value);
					changed = true;
				}
				ImGui::PopID();
			}
			break;

			default:
			{
				ImGui::TextUnformatted("Unsupported type");
			}
			break;
		}
		ImGui::PopItemFlag();

		return changed;
	}

	/// @brief
	/// @param property
	bool ReflectionDrawer::DrawPropertyArray(EditorReflectedProperty& editorReflectedProperty, bool onlyValue)
	{
		bool changed = false;
		if (onlyValue == false)
		{
			changed |= BeginProperty(editorReflectedProperty);
			SameLineValue();
		}

		// Their elements and size are edited on the first instance only for now
		if (editorReflectedProperty.IsEditingMultipleInstance())
		{
			ImGui::TextDisabled("%s", GetMixedValueLabel());
			ImGui::SetItemTooltip("An array is edited one object at a time");
			return changed;
		}

		float cursorX = ImGui::GetCursorPosX();

		ReflectionPropertyArray*         property = static_cast<ReflectionPropertyArray*>(editorReflectedProperty.GetReflectionProperty());
		ReflectionPropertyVariable::Type type = property->GetType();

		void* object = editorReflectedProperty.GetInstance();

		uint32_t elementCount = editorReflectedProperty.GetArraySize();

		ImGui::PushID(property);
		if (elementCount > 0 && ImGui::BeginTable("Items", 2, ImGuiTableFlags_PadOuterX) == true)
		{
			ImGui::TableSetupColumn("Index", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoResize);
			ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_NoResize);

			for (uint32_t index = 0; index < elementCount; ++index)
			{
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::AlignTextToFramePadding();
				ImGui::Text("%i", index);
				ImGui::TableNextColumn();
				ImGui::PushID(index);
				switch (type)
				{
					case ReflectionPropertyVariable::Type::Float32:
					{
						float value = editorReflectedProperty.GetValueAtIndex<float>(index);
						// float value = property->GetValue<float>(object, index);
						bool elementChanged = ImGui::DragScalar("", ImGuiDataType_Float, &value, 1.0f);
						if (elementChanged == true)
						{
							editorReflectedProperty.SetValueAtIndex<float>(index, (float)value);
							changed = true;
						}
					}
					break;

					case ReflectionPropertyVariable::Type::Object:
					{
						EditorReflectedProperty elementProperty = editorReflectedProperty.GenerateElementProperty(index);
						changed |= ReflectionDrawer::DrawPropertyObject(elementProperty);

						/*
						void* value = property->GetValue<void*>(object, index);
						EditorReflectedObject subEditorReflectedObject(value, property->GetElementReflectionDescriptor(), nullptr);
						if (ImGui::CollapsingHeader(property->GetDisplayName().c_str()))
						{
						    ImGui::Indent();
						    //void* value = property->GetValue<void*>(object, index);
						    changed |= ReflectionDrawer::DrawDescriptor(subEditorReflectedObject);
						    ImGui::Unindent();
						}
						*/
					}
					break;

					default: assert(false); break;
				}
				ImGui::PopID();

				if (index < elementCount - 1)
				{
					ImGui::SameLine();
				}
			}
			ImGui::EndTable();
		}
		ImGui::SetCursorPosX(cursorX);
		if (ImGui::Button(ICON_MDI_PLUS) == true)
		{
			property->InsertElement(object, elementCount);
			changed = true;
		}
		ImGui::PopID();

		return changed;
	}

	/// @brief
	/// @param property
	bool ReflectionDrawer::DrawPropertyObject(EditorReflectedProperty& reflectedProperty, bool onlyValue)
	{
		ReflectionDescriptor* instanceDescriptor;

		ReflectionProperty* property = reflectedProperty.GetReflectionProperty();
		if (property->GetRttiType() == ReflectionPropertyObject::GetRttiTypeStatic())
		{
			ReflectionPropertyObject* propertyObject = static_cast<ReflectionPropertyObject*>(property);
			instanceDescriptor = propertyObject->GetReflectionDescriptor();
		}
		else if (property->GetRttiType() == ReflectionPropertyArray::GetRttiTypeStatic())
		{
			ReflectionPropertyArray* propertyArray = static_cast<ReflectionPropertyArray*>(property);
			instanceDescriptor = propertyArray->GetElementReflectionDescriptor();
		}
		else
		{
			assert(false);
			return false;
		}

		bool changed = false;

		PropertyDrawerBase* propertyDrawer = PropertyDrawerRegistry::Find(*instanceDescriptor);
		if (propertyDrawer != nullptr)
		{
			if (onlyValue == false)
			{
				changed |= BeginProperty(reflectedProperty);
				SameLineValue();
			}
			PropertyValuesBase values(reflectedProperty);
			changed |= propertyDrawer->Draw(values);
		}
		else if (property->FindTrait<ReflectionTraitColumns>() != nullptr)
		{
			changed |= DrawObjectColumns(reflectedProperty, onlyValue);
		}
		else if (instanceDescriptor->FindTrait<ReflectionTraitTabs>() != nullptr)
		{
			if (onlyValue == false)
			{
				changed |= BeginProperty(reflectedProperty);
				SameLineValue();
			}
			ImGui::BeginGroup(); // The tab bar and what is under it, all in the value's place
			changed |= ReflectionDrawer::DrawDescriptor(*reflectedProperty.GetEditorReflectedObject());
			ImGui::EndGroup();
		}
		else
		{
			bool opened = ImGui::CollapsingHeader(property->GetDisplayName().CStr());
			DrawDescriptionTooltip(*property);
			if (onlyValue == false)
			{
				changed |= DrawContextMenu(reflectedProperty);
			}
			if (opened == true)
			{
				changed |= ReflectionDrawer::DrawDescriptor(*reflectedProperty.GetEditorReflectedObject());
			}
		}
		return changed;
	}

	/// @brief
	/// @param value
	/// @param descriptor
	/// @return
	bool ReflectionDrawer::DrawValue(void* value, const ReflectionDescriptor& descriptor)
	{
		ImGui::PushID(value);
		bool changed = false;

		PropertyDrawerBase* propertyDrawer = PropertyDrawerRegistry::Find(descriptor);
		if (propertyDrawer != nullptr)
		{
			PropertyValuesBase values(value);
			changed = propertyDrawer->Draw(values);
		}
		else
		{
			EditorReflectedObject reflectedObject(value, &descriptor, nullptr, nullptr);
			changed = DrawDescriptor(reflectedObject);
		}

		ImGui::PopID();
		return changed;
	}

	bool ReflectionDrawer::BeginProperty(EditorReflectedProperty& editorReflectedProperty)
	{
		bool changed = false;
		editorReflectedProperty.GetEditorReflectedObject(); // todo remove...
		bool isOverride = editorReflectedProperty.IsOverride();
		if (isOverride)
		{
			float height = ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.y * 2;
			ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(ImGui::GetWindowPos().x, ImGui::GetCursorScreenPos().y),
			                                          ImVec2(ImGui::GetWindowPos().x + 2.0f, ImGui::GetCursorScreenPos().y + height), IM_COL32(0, 170, 255, 255));
		}

		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(editorReflectedProperty.GetReflectionProperty()->GetDisplayName().CStr());
		DrawDescriptionTooltip(*editorReflectedProperty.GetReflectionProperty());
		changed |= DrawContextMenu(editorReflectedProperty);
		DrawBadges(*editorReflectedProperty.GetReflectionProperty());

		return changed;
	}

	/// @brief
	/// @param owner
	/// @param property
	void ReflectionDrawer::RequestHighlight(const void* owner, std::string_view property)
	{
		GetPropertyHighlight().Request(owner, property);
	}

	/// @brief
	/// @param editorReflectedProperty
	/// @return
	bool ReflectionDrawer::IsHighlighted(const EditorReflectedProperty& editorReflectedProperty)
	{
		if (editorReflectedProperty.GetInstances().Empty())
		{
			return false;
		}
		return GetPropertyHighlight().IsHighlighted(editorReflectedProperty.GetInstances()[0], editorReflectedProperty.GetReflectionProperty()->GetName());
	}

	/// @brief
	/// @param editorReflectedProperty
	void ReflectionDrawer::ShowDisabledReason(const EditorReflectedProperty& editorReflectedProperty)
	{
		ReflectionTraitEnabledIf* enabledIf = editorReflectedProperty.GetReflectionProperty()->FindTrait<ReflectionTraitEnabledIf>();
		if (enabledIf == nullptr)
		{
			return;
		}
		if (enabledIf->GetReason().Empty() == false)
		{
			ImGui::SetTooltip("%s", enabledIf->GetReason().CStr());
		}
		for (const String& decidingProperty : enabledIf->GetDecidingProperties())
		{
			RequestHighlight(editorReflectedProperty.GetInstance(), decidingProperty);
		}
	}

	/// @brief
	void ReflectionDrawer::HighlightLastItem()
	{
		DrawHighlightFrame(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
	}

	/// @brief
	/// @param min
	/// @param max
	void ReflectionDrawer::HighlightRect(const Vector2& min, const Vector2& max)
	{
		DrawHighlightFrame(ImVec2(min.GetX(), min.GetY()), ImVec2(max.GetX(), max.GetY()));
	}

	/// @brief
	/// @param editorReflectedProperty
	/// @return
	bool ReflectionDrawer::IsPropertyVisible(const EditorReflectedProperty& editorReflectedProperty)
	{
		ReflectionTraitVisibleIf* visibleIf = editorReflectedProperty.GetReflectionProperty()->FindTrait<ReflectionTraitVisibleIf>();
		if (visibleIf == nullptr)
		{
			return true;
		}
		for (const void* owner : editorReflectedProperty.GetInstances())
		{
			if (visibleIf->IsVisible(owner))
			{
				return true;
			}
		}
		return false;
	}

	/// @brief
	/// @param editorReflectedProperty
	/// @return
	bool ReflectionDrawer::IsPropertyEnabled(const EditorReflectedProperty& editorReflectedProperty)
	{
		ReflectionTraitEnabledIf* enabledIf = editorReflectedProperty.GetReflectionProperty()->FindTrait<ReflectionTraitEnabledIf>();
		if (enabledIf == nullptr)
		{
			return true;
		}
		for (const void* owner : editorReflectedProperty.GetInstances())
		{
			if (enabledIf->IsEnabled(owner))
			{
				return true;
			}
		}
		return false;
	}

	/// @brief
	/// @param editorReflectedProperty
	/// @return
	String ReflectionDrawer::GetPlaceholder(const EditorReflectedProperty& editorReflectedProperty)
	{
		ReflectionTraitPlaceholder* placeholderTrait = editorReflectedProperty.GetReflectionProperty()->FindTrait<ReflectionTraitPlaceholder>();
		if (placeholderTrait == nullptr)
		{
			return String();
		}
		const Vector<void*>& owners = editorReflectedProperty.GetInstances();
		if (owners.Empty())
		{
			return String();
		}
		String placeholder = placeholderTrait->GetPlaceholder(owners[0]);
		for (uint32_t index = 1; index < owners.Size(); ++index)
		{
			if (placeholderTrait->GetPlaceholder(owners[index]) != placeholder)
			{
				return String(); // Not one text for them all
			}
		}
		return placeholder;
	}

	/// @brief Find the root object owning the property and the chain of object properties leading from it to the property owner
	/// @return nullptr if the owner can't be resolved from a default constructed root (array element, no default constructor...)
	static const ReflectionDescriptor* FindDefaultRoot(EditorReflectedProperty& editorReflectedProperty, Vector<ReflectionPropertyObject*>& path)
	{
		ReflectionProperty* reflectionProperty = editorReflectedProperty.GetReflectionProperty();
		if (reflectionProperty->GetRttiType() == ReflectionPropertyArray::GetRttiTypeStatic())
		{
			return nullptr; // ReflectionPropertyArray::Copy is not implemented
		}

		EditorReflectedObject* root = editorReflectedProperty.GetParent();
		while (root != nullptr && root->GetSourceProperty() != nullptr)
		{
			ReflectionProperty* sourceProperty = root->GetSourceProperty()->GetReflectionProperty();
			if (sourceProperty->GetRttiType() != ReflectionPropertyObject::GetRttiTypeStatic())
			{
				return nullptr;
			}
			path.push_back(static_cast<ReflectionPropertyObject*>(sourceProperty));
			root = root->GetSourceProperty()->GetParent();
		}

		if (root == nullptr || root->GetReflectionDescriptor() == nullptr || root->GetReflectionDescriptor()->CanCreateInstance() == false)
		{
			return nullptr;
		}
		return root->GetReflectionDescriptor();
	}

	/// @brief Copies the property's value from source to destination through its set method, when it has one, so the owner
	/// reacts as to any edit (e.g. a ui node marked for a new layout pass). ReflectionPropertyObject::Copy writes the object
	/// in place, bypassing it.
	static void CopyThroughSetter(ReflectionProperty* reflectionProperty, const void* source, void* destination)
	{
		if (reflectionProperty->GetRttiType() == ReflectionPropertyObject::GetRttiTypeStatic())
		{
			ReflectionPropertyObject* objectProperty = static_cast<ReflectionPropertyObject*>(reflectionProperty);
			if (objectProperty->HasSetMethod())
			{
				objectProperty->SetValue(destination, objectProperty->GetValue(source));
				return;
			}
		}
		reflectionProperty->Copy(source, destination); // ReflectionPropertyVariable::Copy already goes through SetValue
	}

	/// @brief Reset the property to the value it has in a default constructed root object
	/// Starting from the root keeps the defaults set by the owning type (ex: a Node anchor) instead of the ones of the nested type (a zero Vector2)
	static bool ResetToDefault(EditorReflectedProperty& editorReflectedProperty)
	{
		Vector<ReflectionPropertyObject*> path;
		const ReflectionDescriptor*       rootDescriptor = FindDefaultRoot(editorReflectedProperty, path);
		if (rootDescriptor == nullptr)
		{
			return false;
		}

		void* defaultRoot = rootDescriptor->CreateInstance();
		void* defaultOwner = defaultRoot;
		for (uint32_t index = path.Size(); index > 0; --index)
		{
			defaultOwner = path[index - 1]->GetInstance(defaultOwner);
		}

		ReflectionProperty* reflectionProperty = editorReflectedProperty.GetReflectionProperty();
		for (void* instance : editorReflectedProperty.GetInstances())
		{
			CopyThroughSetter(reflectionProperty, defaultOwner, instance);
		}

		rootDescriptor->DeleteInstance(defaultRoot);
		return true;
	}

	bool ReflectionDrawer::DrawContextMenu(EditorReflectedProperty& editorReflectedProperty)
	{
		bool changed = false;
		if (ImGui::BeginPopupContextItem("PropertyContext") == true)
		{
			if (ImGui::MenuItem("Revert", nullptr, false, editorReflectedProperty.IsOverride()) == true)
			{
				ReflectionProperty* reflectionProperty = editorReflectedProperty.GetReflectionProperty();
				CopyThroughSetter(reflectionProperty, editorReflectedProperty.GetSourceInstance(), editorReflectedProperty.GetInstance());
				changed = true;
			}

			Vector<ReflectionPropertyObject*> path;
			if (ImGui::MenuItem("Reset", nullptr, false, FindDefaultRoot(editorReflectedProperty, path) != nullptr) == true)
			{
				changed |= ResetToDefault(editorReflectedProperty);
			}
			ImGui::EndPopup();
		}
		return changed;
	}
}
