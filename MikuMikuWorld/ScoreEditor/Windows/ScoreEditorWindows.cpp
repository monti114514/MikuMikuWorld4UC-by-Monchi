#include "ScoreEditorWindows.h"
#include "Inspector.h"
#include "ScoreContext.h"
#include "../../Utilities.h"

namespace MikuMikuWorld
{
	void PlacementWindow::update(EditArgs& edit, TimelineMode currentMode)
	{
		using namespace Inspector;
		// Changing a drawing tool can reveal its defaults. Browsing these tabs
		// never changes the active tool or the notes already on the chart.
		if (lastMode != currentMode)
		{
			lastMode = currentMode;
			switch (currentMode)
			{
			case TimelineMode::InsertTap:
			case TimelineMode::InsertDamage:
			case TimelineMode::InsertFlick: page = Notes; break;
			case TimelineMode::InsertLong:
			case TimelineMode::InsertLongMid: page = Holds; break;
			case TimelineMode::InsertGuide: page = Guides; break;
			case TimelineMode::InsertBPM:
			case TimelineMode::InsertTimeSign:
			case TimelineMode::InsertHiSpeed: page = Events; break;
			}
		}

		constexpr const char* pages[] = {"defaults_notes", "hold", "guide", "defaults_events"};
		const float s = unit();
		const float available = ImGui::GetContentRegionAvail().x;
		float tab = 0;
		for (auto key : pages)
			tab = std::max(tab, ImGui::CalcTextSize(getString(key)).x + 14*s);
		const bool compact = tab * std::size(pages) > available;
		tabStripBackground(compact);
		if (compact)
		{
			ImGui::SetNextItemWidth(-1);
			if (ImGui::BeginCombo("##category", getString(pages[page])))
			{
				for (int i = 0; i < (int)std::size(pages); ++i)
					if (ImGui::Selectable(getString(pages[i]), page == i)) page = static_cast<Page>(i);
				ImGui::EndCombo();
			}
			ImGui::Dummy({0,4*s});
		}
		else
		{
			for (int i = 0; i < (int)std::size(pages); ++i)
			{
				if (i) ImGui::SameLine(0, 0);
				if (UI::sectionTab(getString(pages[i]), page == i, std::min(available/std::size(pages), 90*s)))
					page = static_cast<Page>(i);
			}
		}

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {3*s, 6*s});
		const bool visible = ImGui::BeginChild(pages[page], {}, false, ImGuiWindowFlags_AlwaysUseWindowPadding);
		ImGui::PopStyleVar();
		if (visible)
		{
			if (page != Events)
				number("note_width", edit.noteWidth, MIN_NOTE_WIDTH, MAX_NOTE_WIDTH, getString("inspector_lanes"));
			switch (page)
			{
			case Notes:
				select("flick", edit.flickType, flickDirectionKeys, false, (int)FlickType::Default);
				break;
			case Holds:
				select("hold_start_type", edit.holdStartType, holdEndTypes);
				select("hold_end_type", edit.holdEndType, holdEndTypes);
				select("step_type", edit.stepType, stepTypes);
				select("ease_type", edit.easeType, easeTypes);
				break;
			case Guides:
				guidePalette(edit.colorType);
				select("fade_type", edit.fadeType, fadeTypes);
				select("ease_type", edit.easeType, easeTypes);
				break;
			case Events:
				if (number("bpm", edit.bpm))
					edit.bpm = std::clamp(edit.bpm, MIN_BPM, MAX_BPM);
				timeSignature(edit.timeSignatureNumerator, edit.timeSignatureDenominator);
				divider();
				heading(ICON_FA_BOLT, "hi_speed");
				number("hi_speed_speed", edit.hiSpeed, "%g", u8"\u00D7");
				select("hi_speed_ease", edit.hiSpeedEase, hiSpeedEaseNames);
				number("hi_speed_skip_beat", edit.hiSpeedSkip, "%.3f", getString("beat"));
				toggle("hi_speed_hide_notes", edit.hiSpeedHideNotes);
				break;
			}
		}
		ImGui::EndChild();
	}
}
