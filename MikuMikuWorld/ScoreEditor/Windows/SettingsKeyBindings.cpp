#include "ScoreEditorWindows.h"
#include "SettingsLayout.h"

namespace MikuMikuWorld
{
	using namespace Preferences;

	void SettingsWindow::stopListening()
	{
		listeningAction = listeningSlot = -1;
		keyConflict = nullptr;
	}

	void SettingsWindow::updateKeyConfig()
	{
		auto list = allBindings(draft.input);
		const float gap = ImGui::GetStyle().ItemSpacing.x;
		const float frame = ImGui::GetFrameHeight();
		const float scale = Layout::unit();
		const float width = ImGui::GetContentRegionAvail().x;
		auto listen = [&](int index, int slot) {
			keyConflict = nullptr;
			listeningAction = index;
			listeningSlot = slot;
		};
		auto assign = [&](InputBinding key) {
			keyConflict = conflict(draft.input, listeningAction, listeningSlot, key);
			if (keyConflict) return;
			auto& action = *list[listeningAction];
			if (listeningSlot == action.count) action.addBinding(key);
			else action.bindings[listeningSlot] = key;
			stopListening();
		};

		ImGui::Dummy({0, 4 * scale});
		if (listeningAction < 0)
		{
			const auto hint = getString("prefs_key_hint");
			const float hintWidth = ImGui::CalcTextSize(hint).x;
			if (width > hintWidth + 200 * scale)
			{
				ImGui::AlignTextToFramePadding();
				ImGui::TextColored(Layout::muted(), "%s", hint);
				ImGui::SameLine(ImGui::GetCursorPosX() + width - std::min(width - hintWidth - gap, 232 * scale));
			}
			ImGui::SetNextItemWidth(-1);
			if (ImGui::InputTextWithHint("##key_search", getString("prefs_search"), &keySearch))
				stopListening();
		}
		else
		{
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(getString("prefs_listening"));
			const auto bind = getString("prefs_bind_escape");
			const float buttons = ImGui::CalcTextSize(bind).x + 2 * gap + frame + gap;
			if (ImGui::GetItemRectSize().x + gap + buttons < width)
				ImGui::SameLine(ImGui::GetCursorPosX() + width - buttons);
			if (ImGui::Button(bind)) assign(InputBinding(ImGuiKey_Escape));
			ImGui::SameLine();
			if (Layout::quietButton(ICON_FA_TIMES, {frame, frame})) stopListening();
			UI::tooltip(getString("cancel"));
			for (int key = ImGuiKey_NamedKey_BEGIN; listeningAction >= 0 && key <= ImGuiKey_KeypadEqual; ++key)
			{
				if (!ImGui::IsKeyPressed((ImGuiKey)key, false)) continue;
				if (key == ImGuiKey_Escape) { stopListening(); break; }
				if (key >= ImGuiKey_LeftCtrl && key <= ImGuiKey_RightSuper) continue;
				assign(InputBinding((ImGuiKey)key, (ImGuiModFlags_)ImGui::GetIO().KeyMods));
				break;
			}
		}
		if (keyConflict)
			ImGui::TextWrapped(getString("prefs_conflict"), getString(keyConflict));
		ImGui::Dummy({0, 6 * scale});

		ImGui::BeginChild("##actions", {0, 0});
		const auto& input = draft.input;
		const char* group = "file";
		const char* icon = ICON_FA_FILE_ALT;
		bool first = true, sectionPending = true;
		for (int i = 0; i < (int)list.size(); ++i)
		{
			auto& action = *list[i];
			auto category = [&](const MultiInputBinding& firstAction, const char* key, const char* symbol) {
				if (&action == &firstAction)
				{
					group = key;
					icon = symbol;
					sectionPending = true;
				}
			};
			category(input.undo, "edit", ICON_FA_PEN);
			category(input.togglePlayback, "prefs_transport", ICON_FA_PLAY);
			category(input.decreaseNoteSize, "view", ICON_FA_EYE);
			category(input.timelineSelect, "prefs_tools", ICON_FA_COLUMNS);
			category(input.openHelp, "prefs_other", ICON_FA_TOOLS);

			const char* name = getString(action.name);
			if (!keySearch.empty() && !ImStristr(name, nullptr, keySearch.c_str(), nullptr) &&
			    !ImStristr(getString(group), nullptr, keySearch.c_str(), nullptr) &&
			    !ImStristr(ToFullShortcutsString(action).c_str(), nullptr, keySearch.c_str(), nullptr))
				continue;
			if (sectionPending)
			{
				Layout::section(icon, getString(group), first);
				first = sectionPending = false;
			}

			ImGui::PushID(i);
			const bool recording = listeningAction == i;
			const int count = std::max(1, action.count + int(recording && listeningSlot == action.count));
			const float right = ImGui::GetContentRegionAvail().x - Layout::gutter();
			const float available = std::max(1.f, right - std::min(0.5f * right,
			                            std::max(0.38f * right, ImGui::CalcTextSize(name).x + 2 * gap)));
			const int perLine = std::clamp((int)((available + gap) / (110 * scale + gap)), 1, count);
			const float cell = std::min(110 * scale, (available - (perLine - 1) * gap) / perLine);
			const float labelWidth = right - (perLine * cell + (perLine - 1) * gap) - 2 * gap;
			const float lines = (float)((count + perLine - 1) / perLine);
			const float labelHeight = ImGui::CalcTextSize(name, nullptr, false, labelWidth).y;
			const float height = std::max(lines * Layout::rowHeight(), labelHeight + 14 * scale);
			Layout::Row row(height, recording || ImGui::IsPopupOpen("##key_menu"));
			row.at(6 * scale, (height - Layout::rowHeight()) / 2);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (frame - labelHeight) / 2);
			ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + labelWidth);
			ImGui::TextUnformatted(name);
			ImGui::PopTextWrapPos();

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
				if (capturing) ImGui::PushStyleColor(ImGuiCol_Border, Layout::ink());
				if (ImGui::Button(label, {cell, frame}))
				{
					if (capturing) stopListening();
					else listen(i, slot);
				}
				if (ImGui::CalcTextSize(label).x + 2 * gap > cell) UI::tooltip(label);
				ImGui::PopStyleColor(1 + int(capturing || !action.count));
				ImGui::PopID();
			}

			row.at(row.width - frame - 2 * scale);
			const bool show = row.hovered || recording || ImGui::IsPopupOpen("##key_menu") ||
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
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
				if (ImGui::MenuItem(getString("prefs_add_key"), nullptr, false,
				                    action.count < (int)action.bindings.size()))
					listen(i, action.count);
				for (int j = 0; j < action.count; ++j)
				{
					ImGui::PushID(j);
					if (ImGui::BeginMenu(ToShortcutString(action.bindings[j])))
					{
						if (ImGui::MenuItem(getString("prefs_rebind"))) listen(i, j);
						if (ImGui::MenuItem(getString("prefs_move_up"), nullptr, false, j > 0)) action.moveUp(j);
						if (ImGui::MenuItem(getString("prefs_move_down"), nullptr, false, j + 1 < action.count))
							action.moveDown(j);
						if (ImGui::MenuItem(getString("delete"))) action.removeAt(j);
						ImGui::EndMenu();
					}
					ImGui::PopID();
				}
				ImGui::Separator();
				if (ImGui::MenuItem(getString("prefs_reset_key")))
				{
					InputConfiguration defaults;
					const auto original = *allBindings(defaults)[i];
					auto probe = draft.input;
					allBindings(probe)[i]->count = 0;
					keyConflict = nullptr;
					for (int k = 0; !keyConflict && k < original.count; ++k)
						keyConflict = conflict(probe, i, k, original.bindings[k]);
					if (!keyConflict) action = original;
				}
				ImGui::PopStyleVar();
				ImGui::EndPopup();
			}
			row.finish();
			ImGui::PopID();
		}
		if (first) ImGui::TextWrapped("%s", getString("prefs_no_results"));
		ImGui::EndChild();
	}
}
