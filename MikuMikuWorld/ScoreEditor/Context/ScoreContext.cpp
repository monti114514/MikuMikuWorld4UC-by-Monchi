#include "ScoreContext.h"
#include "../../Constants.h"
#include "../../IO.h"
#include "ScoreMetaEventUtils.h"
#include "../../UI.h"
#include "../../Utilities.h"
#include "../../MathUtils.h"
#include <algorithm>
#include <climits>
#include <stdio.h>
#include <map>
#include <unordered_map>
#include <vector>

using namespace IO;

namespace MikuMikuWorld
{
	void ScoreContext::setStep(HoldStepType type)
	{
		if (selectedNotes.empty())
			return;

		bool edit = false;
		Score prev = score;
		for (id_t id : selectedNotes)
		{
			const Note& note = score.notes.at(id);
			if (note.getType() != NoteType::HoldMid)
				continue;

			HoldNote& hold = score.holdNotes.at(note.parentID);
			if (hold.isGuide())
				continue;

			int pos = findHoldStep(hold, id);
			if (pos != -1)
			{
				if (type == HoldStepType::HoldStepTypeCount)
				{
					cycleStepType(hold.steps[pos]);
					edit = true;
				}
				else
				{
					// don't record history if the type did not change
					edit |= hold.steps[pos].type != type;
					hold.steps[pos].type = type;
				}
			}
		}

		if (edit)
			pushHistory("Change step type", std::move(prev));
	}

	void ScoreContext::setFlick(FlickType flick)
	{
		if (selectedNotes.empty())
			return;

		bool edit = false;
		Score prev = score;
		for (id_t id : selectedNotes)
		{
			Note& note = score.notes.at(id);
			bool canFlick = note.canFlick();

			if (note.getType() == NoteType::HoldEnd)
			{
				canFlick = score.holdNotes.at(note.parentID).endType == HoldNoteType::Normal;
			}

			if (canFlick)
			{
				if (flick == FlickType::FlickTypeCount)
				{
					cycleFlick(note);
					edit = true;
				}
				else
				{
					edit |= note.flick != flick;
					note.flick = flick;
				}
			}
		}

		if (edit)
			pushHistory("Change flick", std::move(prev));
	}

	void ScoreContext::setEase(EaseType ease)
	{
		if (selectedNotes.empty())
			return;

		bool edit = false;
		Score prev = score;
		for (id_t id : selectedNotes)
		{
			Note& note = score.notes.at(id);
			if (note.getType() == NoteType::Hold)
			{
				if (ease == EaseType::EaseTypeCount)
				{
					cycleStepEase(score.holdNotes.at(note.ID).start);
					edit = true;
				}
				else
				{
					edit |= score.holdNotes.at(note.ID).start.ease != ease;
					score.holdNotes.at(note.ID).start.ease = ease;
				}
			}
			else if (note.getType() == NoteType::HoldMid)
			{
				HoldNote& hold = score.holdNotes.at(note.parentID);
				int pos = findHoldStep(hold, id);
				if (pos != -1)
				{
					if (ease == EaseType::EaseTypeCount)
					{
						cycleStepEase(hold.steps[pos]);
						edit = true;
					}
					else
					{
						// don't record history if the type did not change
						edit |= hold.steps[pos].ease != ease;
						hold.steps[pos].ease = ease;
					}
				}
			}
		}

		if (edit)
			pushHistory("Change ease", std::move(prev));
	}

	void ScoreContext::setHoldType(HoldNoteType hold)
	{
		if (selectedNotes.empty())
			return;

		Score prev = score;
		bool edit = false;
		for (id_t id : selectedNotes)
		{
			// Invisible hold points cannot be trace notes!
			Note& note = score.notes.at(id);
			if (!(note.getType() == NoteType::Hold || note.getType() == NoteType::HoldEnd))
				continue;
			HoldNote& holdNote =
			    score.holdNotes.at(note.getType() == NoteType::Hold ? note.ID : note.parentID);

			// For now do not allow changing guides to normal holds or vice versa
			if (holdNote.isGuide())
				continue;

			if (note.getType() == NoteType::Hold)
			{
				if ((hold != HoldNoteType::Normal))
					note.friction = false;

				holdNote.startType = hold;
				edit = true;
			}
			else if (note.getType() == NoteType::HoldEnd)
			{
				// reset flick to none if the end is not normal
				if (hold != HoldNoteType::Normal)
				{
					note.flick = FlickType::None;
					note.friction = false;
				}

				holdNote.endType = hold;
				edit = true;
			}
		}

		if (edit)
			pushHistory("Change hold", std::move(prev));
	}

	void ScoreContext::setFadeType(FadeType fade)
	{
		if (selectedNotes.empty())
			return;

		Score prev = score;
		bool edit = false;
		for (id_t id : selectedNotes)
		{
			// Invisible hold points cannot be trace notes!
			Note& note = score.notes.at(id);

			if (!(note.getType() == NoteType::Hold || note.getType() == NoteType::HoldEnd))
				continue;
			HoldNote& holdNote =
			    score.holdNotes.at(note.getType() == NoteType::Hold ? note.ID : note.parentID);

			if (!holdNote.isGuide())
				continue;

			holdNote.fadeType = fade;
			edit = true;
		}

		if (edit)
			pushHistory("Change fade", std::move(prev));
	}

	void ScoreContext::setGuideColor(GuideColor color)
	{
		if (selectedNotes.empty())
			return;

		Score prev = score;
		bool edit = false;
		for (id_t id : selectedNotes)
		{
			// Invisible hold points cannot be trace notes!
			Note& note = score.notes.at(id);

			if (!(note.getType() == NoteType::Hold || note.getType() == NoteType::HoldEnd))
				continue;
			HoldNote& holdNote =
			    score.holdNotes.at(note.getType() == NoteType::Hold ? note.ID : note.parentID);

			if (!holdNote.isGuide())
				continue;

			if (color == GuideColor::GuideColorCount)
			{
				holdNote.guideColor =
				    (GuideColor)(((int)holdNote.guideColor + 1) % (int)GuideColor::GuideColorCount);
				edit = true;
			}
			else
			{
				if (holdNote.guideColor != color)
				{
					holdNote.guideColor = color;
					edit = true;
				}
			}
		}

		if (edit)
			pushHistory("Change guide", std::move(prev));
	}

	void ScoreContext::setLayer(int layer)
	{
		if (selectedNotes.empty())
			return;

		bool edit = false;
		Score prev = score;
		for (id_t id : selectedNotes)
		{
			Note& note = score.notes.at(id);

			if (note.layer == layer)
				continue;
			note.layer = layer;
			edit = true;
		}

		if (edit)
			pushHistory("Change layer", std::move(prev));
	}

	void ScoreContext::toggleCriticals()
	{
		if (selectedNotes.empty())
			return;

		Score prev = score;
		std::unordered_set<int> critHolds;
		for (id_t id : selectedNotes)
		{
			Note& note = score.notes.at(id);
			if (note.getType() == NoteType::Damage)
			// noop
			{
			}
			else if (note.getType() == NoteType::Tap)
			{
				note.critical ^= true;
			}
			else if (note.getType() == NoteType::HoldEnd && (note.isFlick() || note.friction))
			{
				// if the start is critical the entire hold must be critical
				note.critical = score.notes.at(note.parentID).critical ? true : !note.critical;
			}
			else
			{
				critHolds.insert(note.getType() == NoteType::Hold ? note.ID : note.parentID);
			}
		}

		for (auto& hold : critHolds)
		{
			// flip critical state
			HoldNote& note = score.holdNotes.at(hold);

			if (note.isGuide())
			{
				if (note.guideColor == GuideColor::Yellow)
				{
					note.guideColor = GuideColor::Green;
				}
				else
				{
					note.guideColor = GuideColor::Yellow;
				}
				continue;
			}
			bool critical = !score.notes.at(note.start.ID).critical;

			// again if the hold start is critical, every note in the hold must be critical
			score.notes.at(note.start.ID).critical = critical;
			score.notes.at(note.end).critical = critical;
			for (auto& step : note.steps)
				score.notes.at(step.ID).critical = critical;
		}

		pushHistory("Change critical note", std::move(prev));
	}

	void ScoreContext::toggleFriction()
	{
		if (selectedNotes.empty())
			return;

		Score prev = score;
		bool edit = false;
		for (id_t id : selectedNotes)
		{
			// Hold steps and invisible hold points cannot be trace notes
			Note& note = score.notes.at(id);
			if (note.getType() == NoteType::HoldMid)
				continue;

			if (note.getType() == NoteType::Hold || note.getType() == NoteType::HoldEnd)
			{
				HoldNote& holdNote =
				    score.holdNotes.at(note.getType() == NoteType::Hold ? note.ID : note.parentID);
				if (holdNote.isGuide())
					continue;

				if (note.getType() == NoteType::Hold)
				{
					holdNote.startType = HoldNoteType::Normal;
				}
				else
				{
					holdNote.endType = HoldNoteType::Normal;
					if (!note.isFlick() && note.friction && !score.notes.at(note.parentID).critical)
					{
						// Prevent critical hold end if the hold start is not critical
						note.critical = false;
					}
				}
			}

			note.friction = !note.friction;
			edit = true;
		}

		if (edit)
			pushHistory("Change trace notes", std::move(prev));
	}

	void ScoreContext::toggleDummy()
	{
		if (selectedNotes.empty())
			return;

		Score prev = score;
		bool edit = false;
		for (id_t id : selectedNotes)
		{
			Note& note = score.notes.at(id);
			note.dummy= !note.dummy;
			edit = true;
		}

		if (edit)
			pushHistory("Change dummy note", std::move(prev));
	}

	void ScoreContext::deleteSelection()
	{
		deleteObjects(selectedNotes, selectedHiSpeedChanges, selectedMetaEvents);
		clearSelection();
	}

	void ScoreContext::deleteObjects(const std::unordered_set<id_t>& notes, const std::unordered_set<id_t>& speeds,
	                                 const std::set<SelectedMetaEvent>& events)
	{
		if (notes.empty() && speeds.empty() && events.empty())
			return;

		Score prev = score;
		for (auto id : notes)
		{
			auto notePos = score.notes.find(id);
			if (notePos == score.notes.end())
				continue;

			Note& note = notePos->second;
			if (note.getType() != NoteType::Hold && note.getType() != NoteType::HoldEnd)
			{
				if (note.getType() == NoteType::HoldMid)
				{
					// find hold step and remove it from the steps data container
					if (score.holdNotes.find(note.parentID) != score.holdNotes.end())
					{
						std::vector<HoldStep>& steps = score.holdNotes.at(note.parentID).steps;
						steps.erase(std::remove_if(steps.begin(), steps.end(),
						                           [id](const HoldStep& s) { return s.ID == id; }), steps.end());
					}
				}
				score.notes.erase(id);
			}
			else
			{
				const HoldNote& hold =
				    score.holdNotes.at(note.getType() == NoteType::Hold ? note.ID : note.parentID);
				score.notes.erase(hold.start.ID);
				score.notes.erase(hold.end);

				// hold steps cannot exist without a hold
				for (const auto& step : hold.steps)
					score.notes.erase(step.ID);

				score.holdNotes.erase(hold.start.ID);
			}
		}
		for (auto id : speeds)
		{
			auto it = score.hiSpeedChanges.find(id);
			if (it != score.hiSpeedChanges.end() && it->second.tick != 0)
			{
				score.hiSpeedChanges.erase(it);
			}
		}
		bool removeFever = false;
		for (const SelectedMetaEvent& event : events)
		{
			switch (event.kind)
			{
			case MetaEventKind::Waypoint:
				score.waypoints.erase(
				    std::remove_if(score.waypoints.begin(), score.waypoints.end(),
				                   [&event](const Waypoint& waypoint)
				                   { return waypoint.runtimeId == event.key; }),
				    score.waypoints.end());
				break;
			case MetaEventKind::Bpm:
				score.tempoChanges.erase(
				    std::remove_if(score.tempoChanges.begin(), score.tempoChanges.end(),
				                   [&event](const Tempo& tempo)
				                   { return tempo.runtimeId == event.key && tempo.tick != 0; }),
				    score.tempoChanges.end());
				break;
			case MetaEventKind::TimeSignature:
				if (event.key != 0)
					score.timeSignatures.erase((int)event.key);
				break;
			case MetaEventKind::Skill:
				score.skills.erase(event.key);
				break;
			case MetaEventKind::FeverStart:
			case MetaEventKind::FeverEnd:
				removeFever = true;
				break;
			}
		}
		if (removeFever)
			score.fever.startTick = score.fever.endTick = -1;

		pushHistory("Delete notes", std::move(prev));
	}

	void ScoreContext::flipSelection()
	{
		if (selectedNotes.empty())
			return;

		Score prev = score;
		for (id_t id : selectedNotes)
		{
			Note& note = score.notes.at(id);
			note.lane = MAX_LANE - note.lane - note.width + 1;

			if (note.flick == FlickType::Left)
				note.flick = FlickType::Right;
			else if (note.flick == FlickType::Right)
				note.flick = FlickType::Left;
		}

		pushHistory("Flip notes", std::move(prev));
	}
}
