#include "ScoreEditorWindows.h"
#include "../../UI.h"

namespace MikuMikuWorld
{
	void SettingsWindow::stopListening()
	{
		listeningAction = listeningSlot = -1;
		keyConflict = nullptr;
	}

	void SettingsWindow::updateKeyConfig()
	{
		auto list = allBindings(draft.input);
		const float gap = ImGui::GetStyle().ItemSpacing.x;
		const float button = ImGui::GetFrameHeight();
		const float line = ImGui::GetFontSize();
		ImGui::SetNextItemWidth(-1);
		if (ImGui::InputTextWithHint("##key_search", getString("prefs_search"), &keySearch))
			stopListening();

		auto assign = [&](InputBinding key) {
			keyConflict = Preferences::conflict(draft.input, listeningAction, listeningSlot, key);
			if (keyConflict) return;
			auto& action = *list[listeningAction];
			if (listeningSlot == action.count) action.addBinding(key);
			else action.bindings[listeningSlot] = key;
			stopListening();
		};

		if (listeningAction >= 0)
		{
			ImGui::TextWrapped("%s   %s", getString(list[listeningAction]->name), getString("prefs_listening"));
			if (keyConflict)
				ImGui::TextWrapped(getString("prefs_conflict"), getString(keyConflict));
			if (ImGui::Button(getString("cancel"))) stopListening();
			ImGui::SameLine();
			if (ImGui::Button(getString("prefs_bind_escape")) && listeningAction >= 0)
				assign(InputBinding(ImGuiKey_Escape));

			for (int key = ImGuiKey_NamedKey_BEGIN; listeningAction >= 0 && key <= ImGuiKey_KeypadEqual; ++key)
			{
				if (!ImGui::IsKeyPressed((ImGuiKey)key, false)) continue;
				if (key == ImGuiKey_Escape) { stopListening(); break; }
				if (key >= ImGuiKey_LeftCtrl && key <= ImGuiKey_RightSuper) continue;
				assign(InputBinding((ImGuiKey)key, (ImGuiModFlags_)ImGui::GetIO().KeyMods));
				break;
			}
		}

		// Keep search and capture status visible while scrolling the commands.
		ImGui::BeginChild("##actions", {0, 0});
		bool any = false;
		for (int i = 0; i < (int)list.size(); ++i)
		{
			auto& action = *list[i];
			const char* name = getString(action.name);
			const auto keys = ToFullShortcutsString(action);
			if (!keySearch.empty() && !ImStristr(name, nullptr, keySearch.c_str(), nullptr) &&
			    !ImStristr(keys.c_str(), nullptr, keySearch.c_str(), nullptr)) continue;

			if (any) ImGui::Separator();
			any = true;
			ImGui::PushID(i);
			const float left = ImGui::GetCursorPosX();
			const float width = ImGui::GetContentRegionAvail().x;
			const bool stacked = width < 34 * line;
			const float column = stacked ? 0 : width * 0.39f;
			ImGui::AlignTextToFramePadding();
			ImGui::PushTextWrapPos(left + (stacked ? width : column - gap));
			ImGui::TextUnformatted(name);
			ImGui::PopTextWrapPos();
			if (!stacked) ImGui::SameLine(left + column);
			const float keyWidth = std::max(button, width - column - 5 * (button + gap));
			int remove = -1;
			for (int j = 0; j < std::max(1, action.count); ++j)
			{
				ImGui::PushID(j);
				if (j) ImGui::SetCursorPosX(left + column);
				const bool capturing = listeningAction == i && listeningSlot == j;
				const char* label = capturing ? getString("cmd_key_listen")
				                    : action.count ? ToShortcutString(action.bindings[j]) : getString("none");
				if (ImGui::Button(label, {keyWidth, button}))
				{
					stopListening();
					if (!capturing) { listeningAction = i; listeningSlot = j; }
				}
				if (ImGui::CalcTextSize(label).x > keyWidth - gap) UI::tooltip(label);
				auto tool = [&](const char* icon, const char* hint, bool enabled) {
					ImGui::SameLine();
					ImGui::BeginDisabled(!enabled);
					const bool pressed = ImGui::Button(icon, {button, button});
					UI::tooltip(getString(hint));
					ImGui::EndDisabled();
					if (pressed) stopListening();
					return pressed;
				};
				if (tool(ICON_FA_CARET_UP, "prefs_move_up", j > 0)) action.moveUp(j);
				if (tool(ICON_FA_CARET_DOWN, "prefs_move_down", j + 1 < action.count)) action.moveDown(j);
				if (tool(ICON_FA_TIMES, "delete", action.count > 0)) remove = j;
				if (j == 0)
				{
					if (tool(ICON_FA_PLUS, "prefs_add_key", action.count < (int)action.bindings.size()))
					{
						listeningAction = i;
						listeningSlot = action.count;
					}
					if (tool(ICON_FA_UNDO, "prefs_reset_key", true))
					{
						InputConfiguration defaults;
						const auto original = *allBindings(defaults)[i];
						for (int k = 0; k < original.count; ++k)
						{
							auto probe = draft.input;
							allBindings(probe)[i]->count = 0;
							keyConflict = Preferences::conflict(probe, i, k, original.bindings[k]);
							if (keyConflict) break;
						}
						if (!keyConflict) action = original;
						else { listeningAction = i; listeningSlot = 0; }
					}
				}
				ImGui::PopID();
			}
			if (remove >= 0) action.removeAt(remove);
			ImGui::PopID();
		}
		if (!any) ImGui::TextWrapped("%s", getString("prefs_no_results"));
		ImGui::EndChild();
	}
}
