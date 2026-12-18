#include "ScoreEditorWindows.h"
#include "Inspector.h"
#include "ScoreContext.h"
#include "../../Utilities.h"

namespace MikuMikuWorld
{
	namespace
	{
		void pinnedHeader()
		{
			using namespace Preferences;
			Inspector::heading(ICON_FA_THUMBTACK, "pinned_settings");
			const auto label = getString("edit");
			const float w = ImGui::CalcTextSize(label).x + 16*Layout::unit();
			ImGui::SameLine();
			if (ImGui::GetContentRegionAvail().x < w) ImGui::NewLine();
			ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.f, ImGui::GetContentRegionAvail().x - w));
			if (Layout::quietButton(label, {w, ImGui::GetFrameHeight()}, true, true))
				ImGui::OpenPopup("##pins");

			if (!ImGui::BeginPopup("##pins")) return;
			const char* pages[] = {"general", "timeline", "preview"};
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8*Layout::unit(), 6*Layout::unit()});
			for (int i = 0; i < (int)std::size(pages); ++i)
			{
				if (!ImGui::BeginMenu(getString(pages[i]))) continue;
				std::string_view section;
				for (const auto& item : settings)
				{
					if ((int)item.page != i) continue;
					if (section != item.section)
					{
						section = item.section;
						ImGui::TextColored(Layout::muted(), "%s", getString(item.section));
					}
					ImGui::PushID(item.id);
					if (ImGui::Selectable(getString(item.label), pinned(config, item.id),
					                      ImGuiSelectableFlags_DontClosePopups))
						togglePin(config, config, item.id);
					ImGui::PopID();
				}
				ImGui::EndMenu();
			}
			ImGui::PopStyleVar();
			ImGui::EndPopup();
		}
	}

	TimelineMode ScoreOptionsWindow::update(ScoreContext& context, EditArgs& edit, TimelineMode currentMode,
	                                        bool& backgroundChangePending)
	{
		using namespace Inspector;
		int mode = (int)currentMode;
		const bool placing = currentMode != TimelineMode::Select && currentMode != TimelineMode::MakeCritical &&
		                     currentMode != TimelineMode::MakeDummy && currentMode != TimelineMode::MakeFriction;
		choice(placing ? "inspector_next" : "inspector_tool", mode, timelineModes,
		       (int)TimelineMode::TimelineModeMax, false, 0, &edit);
		const auto next = static_cast<TimelineMode>(mode);
		if (next == TimelineMode::InsertTap || next == TimelineMode::InsertDamage ||
		    next == TimelineMode::InsertFlick || next == TimelineMode::InsertLong ||
		    next == TimelineMode::InsertLongMid || next == TimelineMode::InsertGuide)
			number("note_width", edit.noteWidth, MIN_NOTE_WIDTH, MAX_NOTE_WIDTH, getString("inspector_lanes"));
		switch (next)
		{
		case TimelineMode::InsertFlick:
			select("flick", edit.flickType, flickDirectionKeys, false, (int)FlickType::Default);
			break;
		case TimelineMode::InsertLong:
			select("hold_start_type", edit.holdStartType, holdEndTypes);
			select("hold_end_type", edit.holdEndType, holdEndTypes);
			select("ease_type", edit.easeType, easeTypes);
			break;
		case TimelineMode::InsertLongMid:
			select("step_type", edit.stepType, stepTypes);
			break;
		case TimelineMode::InsertGuide:
			select("ease_type", edit.easeType, easeTypes);
			guidePalette(edit.colorType);
			select("fade_type", edit.fadeType, fadeTypes);
			break;
		case TimelineMode::InsertBPM:
			if (number("bpm", edit.bpm))
				edit.bpm = std::clamp(edit.bpm, MIN_BPM, MAX_BPM);
			break;
		case TimelineMode::InsertTimeSign:
			timeSignature(edit.timeSignatureNumerator, edit.timeSignatureDenominator);
			break;
		case TimelineMode::InsertHiSpeed:
			number("hi_speed_speed", edit.hiSpeed, "%g", u8"\u00D7");
			select("hi_speed_ease", edit.hiSpeedEase, hiSpeedEaseNames);
			number("hi_speed_skip_beat", edit.hiSpeedSkip, "%.3f", getString("beat"));
			toggle("hi_speed_hide_notes", edit.hiSpeedHideNotes);
			break;
		}

		divider();
		heading(ICON_FA_FILE_ALT, "inspector_chart");
		if (number("lane_extension", context.workingData.laneExtension, 0, 100, getString("inspector_lanes")))
			context.commitProperties(ImGui::GetActiveID());
		bool locked = context.score.audioTrack.locked;
		if (toggle("audio_lock", locked))
		{
			Score prev = context.score;
			context.score.audioTrack.locked = locked;
			context.pushHistory("Toggle Audio Lock", std::move(prev));
		}

		divider();
		pinnedHeader();
		SettingsWindow::drawPinned(context, backgroundChangePending);
		return next;
	}
}
