#include "ScoreEditorWindows.h"
#include "SettingsLayout.h"
#include <cmath>

namespace MikuMikuWorld
{
	using namespace Preferences;

	static std::string compactKey(std::string text)
	{
		text.erase(std::remove(text.begin(), text.end(), ' '), text.end());
		return text;
	}

	void SettingsWindow::stopListening()
	{
		listeningAction = listeningSlot = -1;
		keyConflict = nullptr;
		conflictAction = -1;
		revealBinding = false;
	}

	void SettingsWindow::updateKeyConfig(bool barVisible)
	{
		auto list = allBindings(config.input);
		const auto saved = allBindings(config.appliedPreferences().input);
		const auto& input = config.input;
		const Layout::Category groups[] = {
			{"prefs_all", ICON_FA_TH_LARGE}, {"file", ICON_FA_FILE_ALT}, {"edit", ICON_FA_PEN},
			{"prefs_transport", ICON_FA_PLAY}, {"view", ICON_FA_EYE},
			{"prefs_tools", ICON_FA_COLUMNS}, {"prefs_other", ICON_FA_TOOLS}
		};
		const MultiInputBinding* starts[] = {nullptr, &input.create, &input.undo, &input.togglePlayback,
		                                    &input.decreaseNoteSize, &input.timelineSelect, &input.openHelp};
		static_assert(std::size(starts) == std::size(groups));
		const float gap = ImGui::GetStyle().ItemSpacing.x;
		const float frame = ImGui::GetFrameHeight();
		const float scale = Layout::unit();
		const float width = ImGui::GetContentRegionAvail().x;
		auto listen = [&](int index, int slot) {
			stopListening();
			revealBinding = true;
			listeningAction = index;
			listeningSlot = slot;
		};
		auto assign = [&](InputBinding key) {
			keyConflict = conflict(config.input, listeningAction, listeningSlot, key);
			if (keyConflict)
			{
				conflictAction = listeningAction;
				revealBinding = true;
				return;
			}
			auto& action = *list[listeningAction];
			if (listeningSlot == action.count) action.addBinding(key);
			else action.bindings[listeningSlot] = key;
			stopListening();
		};

		int& filter = categories[(int)Page::Keys];
		const bool wide = width >= 590*scale;
		bool filtered = wide && Layout::categoryRail(groups, IM_ARRAYSIZE(groups), filter);
		ImGui::BeginChild("##bindings", {0, 0});
		ImGui::Dummy({0, 6 * scale});
		if (!wide)
		{
			ImGui::SetNextItemWidth(std::min(154*scale, width*0.38f));
			if (ImGui::BeginCombo("##category", getString(groups[filter].label)))
			{
				for (int i = 0; i < IM_ARRAYSIZE(groups); ++i)
					if (ImGui::Selectable(getString(groups[i].label), i == filter))
					{
						filter = i;
						filtered = true;
					}
				ImGui::EndCombo();
			}
			ImGui::SameLine();
		}
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ScrollbarSize);
		const auto search = std::string(ICON_FA_SEARCH "   ") + getString("prefs_search");
		ImGui::PushStyleColor(ImGuiCol_TextDisabled, Layout::muted());
		filtered |= ImGui::InputTextWithHint("##key_search", search.c_str(), &keySearch);
		ImGui::PopStyleColor();
		if (filtered || ImGui::IsItemActive() || ImGui::IsPopupOpen("##category")) stopListening();
		ImGui::Dummy({0, 10 * scale});

		if (listeningAction >= 0)
		{
			for (int key = ImGuiKey_NamedKey_BEGIN; key <= ImGuiKey_KeypadEqual; ++key)
			{
				if (!ImGui::IsKeyPressed((ImGuiKey)key, false)) continue;
				if (key == ImGuiKey_Escape) { stopListening(); break; }
				if (key >= ImGuiKey_LeftCtrl && key <= ImGuiKey_RightSuper) continue;
				assign(InputBinding((ImGuiKey)key, (ImGuiModFlags_)ImGui::GetIO().KeyMods));
				break;
			}
		}

		ImGui::BeginChild("##actions");
		if (filtered) ImGui::SetScrollY(0);
		const float rowWidth = ImGui::GetContentRegionAvail().x;
		const float insetX = 10 * scale;
		const float inner = rowWidth - 2 * insetX;
		const float right = rowWidth - Layout::gutter();
		const auto highlight = ImLerp(Layout::accent(), Layout::ink(), 0.25f);
		const auto clip = ImGui::GetCurrentWindow()->ClipRect;
		const char* prompt = getString("prefs_press_keys");
		const char* bind = getString("prefs_bind_escape");
		const char* stop = getString("prefs_stop_listening");
		const float controls = ImGui::CalcTextSize(stop).x + 2 * ImGui::GetStyle().FramePadding.x;
		const bool wrap = ImGui::CalcTextSize(prompt).x + controls + gap > inner;

		const auto query = compactKey(keySearch);
		int group = 0, previous = 0;
		for (int i = 0; i < (int)list.size(); ++i)
		{
			auto& action = *list[i];
			if (group + 1 < IM_ARRAYSIZE(starts) && &action == starts[group + 1]) ++group;
			if (filter && group != filter) continue;
			const char* name = getString(action.name);
			const char* heading = getString(groups[group].label);
			if (listeningAction != i && !query.empty() &&
			    !ImStristr(name, nullptr, keySearch.c_str(), nullptr) &&
			    !ImStristr(heading, nullptr, keySearch.c_str(), nullptr) &&
			    !ImStristr(compactKey(ToFullShortcutsString(action)).c_str(), nullptr, query.c_str(), nullptr) &&
			    (action.count || !ImStristr(getString("prefs_unbound"), nullptr, keySearch.c_str(), nullptr)))
				continue;
			if (!filter && group != previous)
				Layout::section(groups[group].icon, heading, previous == 0);
			previous = group;

			ImGui::PushID(i);
			const bool recording = listeningAction == i;
			const int count = std::max(1, action.count + int(recording && listeningSlot == action.count));
			const float available = std::max(1.f, right - std::min(0.5f * right,
			                            std::max(0.38f * right, ImGui::CalcTextSize(name).x + 2 * gap)));
			const int perLine = std::clamp((int)((available + gap) / (110 * scale + gap)), 1, count);
			const float cell = std::min(110 * scale, (available - (perLine - 1) * gap) / perLine);
			const float labelWidth = right - (perLine * cell + (perLine - 1) * gap) - 2 * gap;
			const float lines = (float)((count + perLine - 1) / perLine);
			const float labelHeight = ImGui::CalcTextSize(name, nullptr, false, labelWidth).y;
			const float mainHeight = std::max(lines * Layout::rowHeight(), labelHeight + 14 * scale);
			const float helpHeight = recording ? (wrap ? 2 : 1) * Layout::rowHeight() : 0;
			char error[512];
			float errorHeight = 0;
			if (conflictAction == i && keyConflict)
			{
				ImFormatString(error, IM_ARRAYSIZE(error), getString("prefs_conflict"), getString(keyConflict));
				errorHeight = ImGui::CalcTextSize(error, nullptr, false, inner).y + gap;
			}
			const float height = mainHeight + helpHeight + errorHeight;
			const bool menuOpen = ImGui::IsPopupOpen("##key_menu");
			// Keep partly visible rows in keyboard navigation, but hide cut-off labels and keycaps.
			const float top = ImGui::GetCursorScreenPos().y;
			const float bottom = top + height;
			Layout::RowClip rowClip(height, !recording && !menuOpen && errorHeight == 0);
			Layout::Row row(height, recording || menuOpen || errorHeight > 0);
			if (recording)
			{
				ImGui::GetWindowDrawList()->AddRectFilled({row.start.x, top + 4 * scale},
				        {row.start.x + 3 * scale, top + height - 4 * scale}, ImGui::GetColorU32(highlight), 2 * scale);
			}
			row.at(insetX, (mainHeight - Layout::rowHeight()) / 2);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (frame - labelHeight) / 2);
			ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + labelWidth);
			ImGui::TextUnformatted(name);
			ImGui::PopTextWrapPos();

			int removeSlot = -1;
			for (int slot = 0; slot < count; ++slot)
			{
				const bool capturing = recording && slot == listeningSlot;
				const auto label = capturing ? getString("prefs_waiting")
				                 : action.count ? ToShortcutString(action.bindings[slot]) : getString("prefs_unbound");
				const float x = right - cell - (std::min(perLine - slot % perLine, count - slot) - 1) * (cell + gap);
				row.at(x, (slot / perLine) * Layout::rowHeight());
				ImGui::PushID(slot);
				ImGui::PushStyleColor(ImGuiCol_Button, Layout::panel());
				if (!action.count && !capturing) ImGui::PushStyleColor(ImGuiCol_Text, Layout::muted());
				if (capturing) ImGui::PushStyleColor(ImGuiCol_Border, highlight);
				if (ImGui::Button(label, {cell, frame}))
				{
					if (capturing) stopListening();
					else listen(i, slot);
				}
				if (slot < action.count && ImGui::IsItemClicked(ImGuiMouseButton_Middle))
					removeSlot = slot;
				if (ImGui::CalcTextSize(label).x + 2 * gap > cell) UI::tooltip(label);
				ImGui::PopStyleColor(1 + int(capturing || !action.count));
				ImGui::PopID();
			}

			// Wait until all the keycaps have been drawn before shifting their slots.
			if (removeSlot >= 0)
			{
				stopListening();
				action.removeAt(removeSlot);
			}
			if (recording && listeningAction == i)
			{
				row.at(insetX, mainHeight);
				ImGui::AlignTextToFramePadding();
				ImGui::TextColored(Layout::muted(), "%s", prompt);
				row.at(row.width - insetX - controls, mainHeight + (wrap ? Layout::rowHeight() : 0));
				if (Layout::quietButton(stop, {}, true, true)) stopListening();
			}
			if (errorHeight > 0)
			{
				row.at(insetX, mainHeight + helpHeight);
				ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + inner);
				ImGui::TextColored(Layout::tone(IM_COL32(154,53,31,255), IM_COL32(255,177,159,255)), "%s", error);
				ImGui::PopTextWrapPos();
			}
			if (recording && !revealBinding && (top + mainHeight <= clip.Min.y || top >= clip.Max.y))
				stopListening();
			if (revealBinding && (recording || errorHeight > 0))
			{
				ImGui::ScrollToRect(ImGui::GetCurrentWindow(), {row.start, {row.start.x + row.width, bottom}},
				                    ImGuiScrollFlags_KeepVisibleEdgeY | ImGuiScrollFlags_NoScrollParent);
				revealBinding = false;
			}

			row.at(row.width - frame - 2 * scale);
			const bool show = row.hovered || recording || menuOpen ||
			                  ImGui::GetID(ICON_FA_ELLIPSIS_H) == ImGui::GetFocusID();
			if (Layout::quietButton(ICON_FA_ELLIPSIS_H, {frame, frame}, show) ||
			    (row.hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)))
			{
				stopListening();
				ImGui::OpenPopup("##key_menu");
			}
			UI::tooltip(getString("prefs_key_options"));
			if (ImGui::BeginPopup("##key_menu"))
			{
				auto restore = [&](const MultiInputBinding& original) {
					auto probe = config.input;
					allBindings(probe)[i]->count = 0;
					keyConflict = nullptr;
					for (int k = 0; !keyConflict && k < original.count; ++k)
						keyConflict = conflict(probe, i, k, original.bindings[k]);
					if (!keyConflict) action = original;
					else
					{
						conflictAction = i;
						revealBinding = true;
					}
				};
				auto bindEscape = [&](int slot) {
					listen(i, slot);
					assign(InputBinding(ImGuiKey_Escape));
				};
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
				if (ImGui::MenuItem(getString("prefs_add_key"), nullptr, false,
				                    action.count < (int)action.bindings.size()))
					listen(i, action.count);
				if (ImGui::MenuItem(bind, nullptr, false, action.count < (int)action.bindings.size()))
					bindEscape(action.count);
				for (int j = 0; j < action.count; ++j)
				{
					ImGui::PushID(j);
					if (ImGui::BeginMenu(ToShortcutString(action.bindings[j])))
					{
						if (ImGui::MenuItem(getString("prefs_rebind"))) listen(i, j);
						if (ImGui::MenuItem(bind)) bindEscape(j);
						if (ImGui::MenuItem(getString("prefs_move_up"), nullptr, false, j > 0)) action.moveUp(j);
						if (ImGui::MenuItem(getString("prefs_move_down"), nullptr, false, j + 1 < action.count))
							action.moveDown(j);
						if (ImGui::MenuItem(getString("delete"))) action.removeAt(j);
						ImGui::EndMenu();
					}
					ImGui::PopID();
				}
				ImGui::Separator();
				if (bindingChanged(action, *saved[i]) && ImGui::MenuItem(getString("prefs_restore")))
					restore(*saved[i]);
				if (ImGui::MenuItem(getString("prefs_reset_key")))
				{
					InputConfiguration defaults;
					restore(*allBindings(defaults)[i]);
				}
				ImGui::PopStyleVar();
				ImGui::EndPopup();
			}
			row.finish();
			if (!barVisible && bindingChanged(action, *saved[i])) Layout::keepAboveActions();
			ImGui::PopID();
		}
		if (!previous) ImGui::TextWrapped("%s", getString("prefs_no_results"));
		if (barVisible) ImGui::Dummy({0, Layout::barClearance()});
		ImGui::EndChild();
		ImGui::EndChild();
	}
}
