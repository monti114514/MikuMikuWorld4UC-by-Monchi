#include "ScoreEditorTimeline.h"
#include "../../Application.h"
#include "../../ApplicationConfiguration.h"
#include "../../Colors.h"
#include "../../Constants.h"
#include "../../ResourceManager.h"
#include "../../Tempo.h"
#include "../../Score.h"
#include "../../AudioTrackUtils.h"
#include "TimelineEventControls.h"
#include "../../IO.h"
#include "../../UI.h"
#include "../../Utilities.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace MikuMikuWorld
{
	void ScoreEditorTimeline::previewPaste(ScoreContext& context, Renderer* renderer)
	{
		context.pasteData.offsetLane =
		    std::clamp(hoverLane - context.pasteData.midLane, context.pasteData.minLaneOffset,
		               context.pasteData.maxLaneOffset);

		for (const auto* notes : { &context.pasteData.notes, &context.pasteData.damages })
			for (const auto& [_, note] : *notes)
				if (isNoteVisible(note, hoverTick))
				{
					if (note.getType() == NoteType::Tap)
						drawNote(note, renderer, hoverTint, hoverTick, context.pasteData.offsetLane,
						         context.showAllLayers || note.layer == context.selectedLayer);
					else if (note.getType() == NoteType::Damage)
						drawCcNote(note, renderer, hoverTint, hoverTick,
						           context.pasteData.offsetLane,
						           context.showAllLayers || note.layer == context.selectedLayer);
				}

		for (const auto& [_, hold] : context.pasteData.holds)
			drawHoldNote(context.pasteData.notes, hold, renderer, hoverTint, -1, hoverTick,
			             context.pasteData.offsetLane);

		for (const auto& [_, hsc] : context.pasteData.hiSpeedChanges)
			hiSpeedControl(context, hsc.tick + hoverTick, hsc.speed, -1, hsc.skips, hsc.ease,
			               hsc.hideNotes);
	}

	void ScoreEditorTimeline::updateInputNotes(const ScoreContext& context, EditArgs& edit)
	{
		int lane = laneFromCenterPosition(context, hoverLane, edit.noteWidth);
		int width = edit.noteWidth;
		int tick = hoverTick;

		inputNotes.tap.lane = lane;
		inputNotes.tap.width = width;
		inputNotes.tap.tick = tick;
		inputNotes.tap.flick =
		    currentMode == TimelineMode::InsertFlick ? edit.flickType : FlickType::None;
		inputNotes.tap.critical = currentMode == TimelineMode::MakeCritical || edit.critical;
		inputNotes.tap.friction = currentMode == TimelineMode::MakeFriction || edit.trace;
		inputNotes.tap.dummy = currentMode == TimelineMode::MakeDummy;

		inputNotes.holdStep.lane = lane;
		inputNotes.holdStep.width = width;
		inputNotes.holdStep.tick = tick;
		inputNotes.holdStart.critical = inputNotes.holdEnd.critical = edit.critical;

		if (insertingHold)
		{
			inputNotes.holdEnd.lane = lane;
			inputNotes.holdEnd.width = width;
			inputNotes.holdEnd.tick = tick;

			inputNotes.holdEnd.friction = edit.holdEndType == HoldEndType::Trace;
			if (inputNotes.holdStart.tick == tick)
				inputNotes.holdEnd.tick += clickLengthTicks(edit);
		}
		else
		{
			inputNotes.holdStart.lane = lane;
			inputNotes.holdStart.width = width;
			inputNotes.holdStart.tick = tick;

			inputNotes.holdStart.friction = edit.holdStartType == HoldEndType::Trace;
		}

		inputNotes.damage.lane = lane;
		inputNotes.damage.width = width;
		inputNotes.damage.tick = tick;
	}

	void ScoreEditorTimeline::insertEvent(ScoreContext& context, EditArgs& edit)
	{
		if (currentMode == TimelineMode::InsertBPM)
		{
			for (const auto& tempo : context.score.tempoChanges)
				if (tempo.tick == hoverTick)
					return;

			Score prev = context.score;
			context.score.tempoChanges.push_back({ hoverTick, edit.bpm });
			std::sort(context.score.tempoChanges.begin(), context.score.tempoChanges.end(),
			          [](const auto& a, const auto& b) { return a.tick < b.tick; });
			context.pushHistory("Insert BPM change", std::move(prev));
		}
		else if (currentMode == TimelineMode::InsertTimeSign)
		{
			int measure =
			    accumulateMeasures(hoverTick, TICKS_PER_BEAT, context.score.timeSignatures);
			if (context.score.timeSignatures.find(measure) != context.score.timeSignatures.end())
				return;

			Score prev = context.score;
			context.score.timeSignatures[measure] = { measure, edit.timeSignatureNumerator,
				                                      edit.timeSignatureDenominator };
			context.pushHistory("Insert time signature", std::move(prev));
		}
		else if (currentMode == TimelineMode::InsertHiSpeed)
		{
			for (const auto& [_, hs] : context.score.hiSpeedChanges)
				if (hs.tick == hoverTick && hs.layer == context.selectedLayer)
					return;

			Score prev = context.score;
			id_t id = getNextHiSpeedID();
			context.score.hiSpeedChanges[id] = { id,
				                                 hoverTick,
				                                 edit.hiSpeed,
				                                 context.selectedLayer,
				                                 edit.hiSpeedSkip,
				                                 edit.hiSpeedEase,
				                                 edit.hiSpeedHideNotes };
			context.pushHistory("Insert hi-speed changes", std::move(prev));
		}
		else if (currentMode == TimelineMode::InsertSkill)
		{
			for (const auto& [_, skill] : context.score.skills)
				if (skill.tick == hoverTick)
					return;

			Score prev = context.score;
			const id_t id = getNextSkillID();
			context.score.skills.emplace(
			    id, SkillTrigger{ id, hoverTick, edit.skillEffect, static_cast<uint8_t>(edit.skillLevel) });
			context.pushHistory("Insert skill", std::move(prev));
		}
	}

	void ScoreEditorTimeline::previewInput(const ScoreContext& context, EditArgs& edit,
	                                       Renderer* renderer)
	{
		updateInputNotes(context, edit);
		switch (currentMode)
		{
		case TimelineMode::InsertLong:
			if (insertingHold)
			{
				drawHoldCurve(inputNotes.holdStart, inputNotes.holdEnd, edit.easeType, false, false,
				              renderer, hoverTint);
				if (edit.holdStartType == HoldEndType::Hidden)
				{
					auto drawType = inputNotes.holdStart.critical
					                    ? StepDrawType::InvisibleHoldCritical
					                    : StepDrawType::InvisibleHold;
					drawOutline(StepDrawData{ inputNotes.holdStart, drawType });
				}
				else
				{
					drawNote(inputNotes.holdStart, renderer, hoverTint);
				}

				if (edit.holdEndType == HoldEndType::Hidden)
				{
					auto drawType = inputNotes.holdEnd.critical
					                    ? StepDrawType::InvisibleHoldCritical
					                    : StepDrawType::InvisibleHold;
					drawOutline(StepDrawData{ inputNotes.holdEnd, drawType });
				}
				else
				{
					drawNote(inputNotes.holdEnd, renderer, hoverTint);
				}
			}
			else
			{
				drawNote(inputNotes.holdStart, renderer, hoverTint);
			}
			break;

		case TimelineMode::InsertLongMid:
			drawHoldMid(inputNotes.holdStep, edit.stepType, renderer, hoverTint);
			drawOutline(StepDrawData(inputNotes.holdStep, edit.stepType == HoldStepType::Skip
			                                                  ? StepDrawType::SkipStep
			                                                  : StepDrawType::NormalStep));
			break;

		case TimelineMode::InsertGuide:
		{
			StepDrawType color = static_cast<StepDrawType>(
			    static_cast<int>(StepDrawType::GuideNeutral) + static_cast<int>(edit.colorType));
			if (insertingHold)
			{
				float a1, a2;
				switch (edit.fadeType)
				{
				case FadeType::Out:
					a1 = 1.0f;
					a2 = 0.0f;
					break;
				case FadeType::In:
					a1 = 0.0f;
					a2 = 1.0f;
					break;
				default:
					a1 = 1.0f;
					a2 = 1.0f;
				}
				if (inputNotes.holdStart.tick > inputNotes.holdEnd.tick)
					std::swap(a1, a2);
				drawHoldCurve(inputNotes.holdStart, inputNotes.holdEnd, edit.easeType, true,
				              false, renderer, noteTint, 1, 0, a1, a2, edit.colorType);
				drawOutline(StepDrawData(inputNotes.holdStart, color));
				drawOutline(StepDrawData(inputNotes.holdEnd, color));
			}
			else
			{
				drawOutline(StepDrawData(inputNotes.holdStart, color));
			}
		}
		break;

		case TimelineMode::InsertBPM:
			bpmControl(context, edit.bpm, hoverTick, false);
			break;

		case TimelineMode::InsertTimeSign:
			timeSignatureControl(context, edit.timeSignatureNumerator,
			                     edit.timeSignatureDenominator, hoverTick, false);
			break;

		case TimelineMode::InsertHiSpeed:
			hiSpeedControl(context, hoverTick, edit.hiSpeed, -1, edit.hiSpeedSkip, edit.hiSpeedEase,
			               edit.hiSpeedHideNotes);
			break;

		case TimelineMode::InsertSkill:
			skillControl(context, hoverTick, edit.skillEffect, edit.skillLevel, false);
			break;

		case TimelineMode::InsertDamage:
			drawCcNote(inputNotes.damage, renderer, hoverTint);
			break;

		default:
			drawNote(inputNotes.tap, renderer, hoverTint);
			break;
		}
	}

	int ScoreEditorTimeline::clickLengthTicks(const EditArgs& edit) const
	{
		return edit.lengthBeats > 0 ? edit.lengthBeats * TICKS_PER_BEAT : getSnapStepTicks();
	}

	void ScoreEditorTimeline::previewFeverInput(ScoreContext& context, int lengthTicks)
	{
		int startTick = insertingFever ? feverDragStartTick : hoverTick;
		int endTick = hoverTick;
		if (startTick < 0 || endTick < 0)
			return;
		if (startTick == endTick) endTick += lengthTicks;

		feverRangeControl(context, std::min(startTick, endTick), std::max(startTick, endTick),
		                  false);
	}

	void ScoreEditorTimeline::updateFeverInsertion(ScoreContext& context, const EditArgs& edit)
	{
		const int lengthTicks = clickLengthTicks(edit);
		const bool inFeverLane = isMouseInFeverDisplayLane(context);
		if (hoverTick >= 0 && (inFeverLane || insertingFever))
			previewFeverInput(context, lengthTicks);

		if (!insertingFever)
		{
			if (inFeverLane && ImGui::IsMouseClicked(0) && hoverTick >= 0)
			{
				insertingFever = true;
				feverDragStartTick = hoverTick;
				feverDragEndTick = hoverTick;
			}
			return;
		}

		if (hoverTick >= 0 && (ImGui::IsMouseDown(0) || ImGui::IsMouseReleased(0)))
			feverDragEndTick = hoverTick;

		if (ImGui::IsMouseReleased(0))
			commitFeverInsertion(context, lengthTicks);
	}

	void ScoreEditorTimeline::commitFeverInsertion(ScoreContext& context, int lengthTicks)
	{
		if (feverDragStartTick < 0 || feverDragEndTick < 0)
		{
			insertingFever = false;
			feverDragStartTick = -1;
			feverDragEndTick = -1;
			return;
		}

		int startTick = std::min(feverDragStartTick, feverDragEndTick);
		int endTick = std::max(feverDragStartTick, feverDragEndTick);
		if (startTick == endTick)
			endTick = startTick + lengthTicks;

		Score prev = context.score;
		context.score.fever.startTick = startTick;
		context.score.fever.endTick = endTick;
		context.pushHistory("Set FEVER event", std::move(prev));

		insertingFever = false;
		feverDragStartTick = -1;
		feverDragEndTick = -1;
	}

	void ScoreEditorTimeline::executeInput(ScoreContext& context, EditArgs& edit)
	{
		context.showAllLayers = false;
		switch (currentMode)
		{
		case TimelineMode::InsertTap:
		case TimelineMode::MakeCritical:
		case TimelineMode::MakeFriction:
		case TimelineMode::InsertFlick:
		case TimelineMode::MakeDummy:
			insertNote(context, edit);
			break;

		case TimelineMode::InsertLong:
		case TimelineMode::InsertGuide:
			insertingHold = true;
			break;

		case TimelineMode::InsertLongMid:
		{
			int id = findClosestHold(context, hoverLane, hoverTick);
			if (id != -1)
				insertHoldStep(context, edit, id);
		}
		break;

		case TimelineMode::InsertBPM:
		case TimelineMode::InsertTimeSign:
		case TimelineMode::InsertHiSpeed:
		case TimelineMode::InsertSkill:
			insertEvent(context, edit);
			break;

		case TimelineMode::InsertDamage:
			insertDamage(context, edit);
			break;

		default:
			break;
		}
	}

	void ScoreEditorTimeline::changeMode(TimelineMode mode, EditArgs& edit)
	{
		if (currentMode == mode)
		{
			if (mode == TimelineMode::InsertLong)
			{
				edit.easeType = EaseType((static_cast<int>(edit.easeType) + 1) %
				                         static_cast<int>(EaseType::EaseTypeCount));
			}
			if (mode == TimelineMode::InsertLongMid)
			{
				edit.stepType =
				    (HoldStepType)(((int)edit.stepType + 1) % (int)HoldStepType::HoldStepTypeCount);
			}
			else if (mode == TimelineMode::InsertFlick)
			{
				edit.flickType =
				    (FlickType)(((int)edit.flickType + 1) % (int)FlickType::FlickTypeCount);
				if (!(int)edit.flickType)
					edit.flickType = FlickType::Default;
			}
			else if (mode == TimelineMode::InsertGuide)
			{
				edit.colorType =
				    (GuideColor)(((int)edit.colorType + 1) % (int)GuideColor::GuideColorCount);
			}
		}

		if (currentMode != mode)
		{
			insertingHold = false;
			cancelGesture();
		}
		currentMode = mode;
		insertingFever = false;
		feverDragStartTick = -1;
		feverDragEndTick = -1;
	}

	int ScoreEditorTimeline::findClosestHold(ScoreContext& context, int lane, int tick)
	{
		float xt = laneToPosition(lane);
		float yt = getNoteYPosFromTick(tick);

		for (const auto& [id, hold] : context.score.holdNotes)
		{
			const Note& start = context.score.notes.at(hold.start.ID);
			const Note& end = context.score.notes.at(hold.end);

			// No need to search holds outside the cursor's reach
			if (start.tick > tick || end.tick < tick)
				continue;

			// Do not take skip steps into account
			int s1{ -1 }, s2{ -1 };
			while (++s2 < hold.steps.size())
			{
				if (hold.steps[s2].type != HoldStepType::Skip)
					break;
			}

			if (isArrayIndexInBounds(s2, hold.steps))
			{
				// Getting here means we found a non-skip step
				if ((context.showAllLayers || start.layer == context.selectedLayer ||
				     context.score.notes.at(hold.steps[s2].ID).layer == context.selectedLayer) &&
				    isMouseInHoldPath(start, context.score.notes.at(hold.steps[s2].ID),
				                      hold.start.ease, xt, yt))
					return id;

				s1 = s2;
				while (++s2 < hold.steps.size())
				{
					if (hold.steps[s2].type != HoldStepType::Skip)
					{
						const Note& m1 = context.score.notes.at(hold.steps[s1].ID);
						const Note& m2 = context.score.notes.at(hold.steps[s2].ID);
						if ((context.showAllLayers || m1.layer == context.selectedLayer ||
						     m2.layer == context.selectedLayer) &&
						    isMouseInHoldPath(m1, m2, hold.steps[s1].ease, xt, yt))
							return id;

						s1 = s2;
					}
				}

				id_t nextId = hold.steps[s1].ID;
				if ((context.showAllLayers || start.layer == context.selectedLayer ||
				     context.score.notes.at(nextId).layer == context.selectedLayer) &&
				    isMouseInHoldPath(context.score.notes.at(nextId), end, hold.steps[s1].ease, xt,
				                      yt))
					return id;
			}
			else
			{
				// Hold consists of only skip steps or no steps at all

				if ((context.showAllLayers || start.layer == context.selectedLayer ||
				     end.layer == context.selectedLayer) &&
				    isMouseInHoldPath(start, end, hold.start.ease, xt, yt))
					return id;
			}
		}

		return -1;
	}

	void ScoreEditorTimeline::insertNote(ScoreContext& context, EditArgs& edit)
	{
		Score prev = context.score;

		Note newNote = inputNotes.tap;
		newNote.ID = Note::getNextID();
		newNote.layer = context.selectedLayer;

		context.score.notes[newNote.ID] = newNote;
		context.pushHistory("Insert note", std::move(prev));
	}

	void ScoreEditorTimeline::insertHold(ScoreContext& context, EditArgs& edit)
	{
		Score prev = context.score;

		Note holdStart = inputNotes.holdStart;
		holdStart.ID = Note::getNextID();
		holdStart.layer = context.selectedLayer;

		Note holdEnd = inputNotes.holdEnd;
		holdEnd.ID = Note::getNextID();
		holdEnd.parentID = holdStart.ID;
		holdEnd.layer = context.selectedLayer;

		HoldEndType startType = edit.holdStartType;
		HoldEndType endType = edit.holdEndType;
		if (holdStart.tick > holdEnd.tick)
		{
			std::swap(holdStart.tick, holdEnd.tick);
			std::swap(holdStart.width, holdEnd.width);
			std::swap(holdStart.lane, holdEnd.lane);
			std::swap(holdStart.friction, holdEnd.friction);
			std::swap(startType, endType);
		}

		HoldNoteType holdStartType;
		if (currentMode == TimelineMode::InsertGuide)
		{
			holdStartType = HoldNoteType::Guide;
		}
		else if (startType == HoldEndType::Hidden)
		{
			holdStartType = HoldNoteType::Hidden;
		}
		else
		{
			holdStartType = HoldNoteType::Normal;
		}

		HoldNoteType holdEndType;
		if (currentMode == TimelineMode::InsertGuide)
		{
			holdEndType = HoldNoteType::Guide;
		}
		else if (endType == HoldEndType::Hidden)
		{
			holdEndType = HoldNoteType::Hidden;
		}
		else
		{
			holdEndType = HoldNoteType::Normal;
		}

		context.score.notes[holdStart.ID] = holdStart;
		context.score.notes[holdEnd.ID] = holdEnd;
		context.score.holdNotes[holdStart.ID] = { {
			                                          holdStart.ID,
			                                          HoldStepType::Normal,
			                                          edit.easeType,
			                                      },
			                                      {},
			                                      holdEnd.ID,
			                                      holdStartType,
			                                      holdEndType,
			                                      edit.fadeType,
			                                      edit.colorType };
		context.pushHistory("Insert hold", std::move(prev));
	}

	void ScoreEditorTimeline::insertHoldStep(ScoreContext& context, EditArgs& edit, int holdId)
	{
		// make sure the hold data exists
		if (context.score.holdNotes.find(holdId) == context.score.holdNotes.end())
			return;

		// make sure the parent hold note exists
		if (context.score.notes.find(holdId) == context.score.notes.end())
			return;

		Score prev = context.score;

		HoldNote& hold = context.score.holdNotes[holdId];
		Note holdStart = context.score.notes[holdId];

		Note holdStep = inputNotes.holdStep;
		holdStep.ID = Note::getNextID();
		holdStep.critical = holdStart.critical;
		holdStep.parentID = holdStart.ID;
		holdStep.layer = context.selectedLayer;

		context.score.notes[holdStep.ID] = holdStep;

		hold.steps.push_back(
		    { holdStep.ID, hold.isGuide() ? HoldStepType::Hidden : edit.stepType, edit.easeType });

		// sort steps in-case the step is inserted before/after existing steps
		sortHoldSteps(context.score, hold);
		context.pushHistory("Insert hold step", std::move(prev));
	}

	void ScoreEditorTimeline::insertDamage(ScoreContext& context, EditArgs& edit)
	{
		Score prev = context.score;

		Note newNote = inputNotes.damage;
		newNote.ID = Note::getNextID();
		newNote.layer = context.selectedLayer;

		context.score.notes[newNote.ID] = newNote;
		context.pushHistory("Insert damage", std::move(prev));
	}
}
