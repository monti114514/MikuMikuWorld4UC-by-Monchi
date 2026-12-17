#include "ScoreEditorWindows.h"
#include "../../Application.h"
#include "../../ApplicationConfiguration.h"
#include "../../Constants.h"
#include "../../File.h"
#include "../../NoteTypes.h"
#include "ScoreContext.h"
#include "../../AudioTrackUtils.h"
#include "../../UI.h"
#include "../../Utilities.h"
#include <algorithm>
#include <climits>
#include <cmath>

namespace MikuMikuWorld
{
	void ScoreOptionsWindow::update(ScoreContext& context, EditArgs& edit, TimelineMode currentMode,
	                                bool& backgroundChangePending)
	{
		if (ImGui::CollapsingHeader(getString("edit_assist_settings"),
		                            ImGuiTreeNodeFlags_DefaultOpen))
		{
			UI::beginPropertyColumns();
			if (UI::addIntProperty(getString("lane_extension"), context.workingData.laneExtension,
			                       0, 100))
				context.commitProperties(ImGui::GetActiveID());

			bool audioLocked = context.score.audioTrack.locked;
			if (UI::addCheckboxProperty(getString("audio_lock"), audioLocked))
			{
				Score prev = context.score;
				context.score.audioTrack.locked = audioLocked;
				context.pushHistory("Toggle Audio Lock", std::move(prev));
			}

			switch (currentMode)
			{
			default:
			case TimelineMode::InsertTap:
			case TimelineMode::InsertDamage:
			case TimelineMode::MakeCritical:
			case TimelineMode::MakeFriction:
			case TimelineMode::MakeDummy:
				UI::addIntProperty(getString("note_width"), edit.noteWidth, MIN_NOTE_WIDTH,
				                   MAX_NOTE_WIDTH);
				break;
			case TimelineMode::InsertFlick:
				UI::addIntProperty(getString("note_width"), edit.noteWidth, MIN_NOTE_WIDTH,
				                   MAX_NOTE_WIDTH);
				UI::addSelectProperty<FlickType>(getString("flick"), edit.flickType,
				                                 flickDirectionKeys,
				                                 arrayLength(flickDirectionKeys));
				break;
			case TimelineMode::InsertLong:
				UI::addIntProperty(getString("note_width"), edit.noteWidth, MIN_NOTE_WIDTH,
				                   MAX_NOTE_WIDTH);
				UI::addSelectProperty<HoldEndType>(getString("hold_start_type"),
				                                   edit.holdStartType, holdEndTypes,
				                                   arrayLength(holdEndTypes));
				UI::addSelectProperty<HoldEndType>(getString("hold_end_type"),
				                                   edit.holdEndType, holdEndTypes,
				                                   arrayLength(holdEndTypes));
				UI::addSelectProperty(getString("ease_type"), edit.easeType, easeTypes,
				                      arrayLength(easeTypes));
				break;
			case TimelineMode::InsertLongMid:
				UI::addIntProperty(getString("note_width"), edit.noteWidth, MIN_NOTE_WIDTH,
				                   MAX_NOTE_WIDTH);
				UI::addSelectProperty(getString("step_type"), edit.stepType, stepTypes,
				                      arrayLength(stepTypes));
				break;
			case TimelineMode::InsertGuide:
				UI::addIntProperty(getString("note_width"), edit.noteWidth, MIN_NOTE_WIDTH,
				                   MAX_NOTE_WIDTH);
				UI::addSelectProperty(getString("ease_type"), edit.easeType, easeTypes,
				                      arrayLength(easeTypes));
				UI::addSelectProperty<GuideColor>(getString("guide_color"), edit.colorType,
				                                  guideColorsForString, arrayLength(guideColors));
				UI::addSelectProperty<FadeType>(getString("fade_type"), edit.fadeType, fadeTypes,
				                                arrayLength(fadeTypes));
				break;
			case TimelineMode::InsertBPM:
				UI::addFloatProperty(getString("bpm"), edit.bpm, "%g BPM");
				edit.bpm = std::clamp(edit.bpm, MIN_BPM, MAX_BPM);
				break;

			case TimelineMode::InsertTimeSign:
				UI::timeSignatureSelect(edit.timeSignatureNumerator,
				                        edit.timeSignatureDenominator);
				break;

			case TimelineMode::InsertHiSpeed:
				UI::addFloatProperty(getString("hi_speed_speed"), edit.hiSpeed, "%gx");
				UI::addSelectProperty(getString("hi_speed_ease"), edit.hiSpeedEase,
				                      hiSpeedEaseNames, arrayLength(hiSpeedEaseNames));
				UI::addFloatProperty(
				    getString("hi_speed_skip_beat"), edit.hiSpeedSkip,
				    IO::formatString("%%.3f %s", getString("beat")).c_str());
				UI::addCheckboxProperty(getString("hi_speed_hide_notes"), edit.hiSpeedHideNotes);
				break;
			}
			UI::endPropertyColumns();
		}

		if (ImGui::CollapsingHeader(getString("pinned_settings"),
		                            ImGuiTreeNodeFlags_DefaultOpen))
		{
			SettingsWindow::drawPinned(context, backgroundChangePending);
		}
	}
}
