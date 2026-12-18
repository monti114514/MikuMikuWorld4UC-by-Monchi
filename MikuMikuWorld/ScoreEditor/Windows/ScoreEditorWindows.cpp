#include "ScoreEditorWindows.h"
#include "Inspector.h"
#include "ScoreContext.h"
#include "../../Utilities.h"

namespace MikuMikuWorld
{
	void PlacementWindow::update(EditArgs& edit, TimelineMode currentMode)
	{
		using namespace Inspector;
		const float side = Layout::rowHeight();
		const auto start = ImGui::GetCursorScreenPos();
		toolIcon(toolTexture(currentMode, edit), start + ImVec2{side/2, side/2}, side - 4*unit());
		ImGui::Dummy({side, side});
		ImGui::SameLine();
		{
			Typography::Scope title(Typography::Role::Section);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(getString(timelineModes[(int)currentMode]));
		}

		if (currentMode == TimelineMode::InsertTap || currentMode == TimelineMode::InsertDamage ||
		    currentMode == TimelineMode::InsertFlick || currentMode == TimelineMode::InsertLong ||
		    currentMode == TimelineMode::InsertLongMid || currentMode == TimelineMode::InsertGuide)
			number("note_width", edit.noteWidth, MIN_NOTE_WIDTH, MAX_NOTE_WIDTH, getString("inspector_lanes"));
		switch (currentMode)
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
		case TimelineMode::InsertTap:
		case TimelineMode::InsertDamage:
			break; // Only the width is configurable.
		default:
			caption(getString("placement_hint"));
			break;
		}
	}
}
