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
	void ScoreContext::shrinkSelection(Direction direction)
	{
		if ((selectedNotes.size() + selectedHiSpeedChanges.size()) < 2)
			return;

		enum class Type
		{
			Note,
			HiSpeed
		};

		Score prev = score;

		std::vector<std::pair<Type, id_t>> sortedSelection;
		for (auto noteID : selectedNotes)
			sortedSelection.push_back({ Type::Note, noteID });
		for (auto hscID : selectedHiSpeedChanges)
			sortedSelection.push_back({ Type::HiSpeed, hscID });
		std::sort(sortedSelection.begin(), sortedSelection.end(),
		          [this](auto a, auto b)
		          {
			          auto [aType, aId] = a;
			          auto [bType, bId] = b;

			          const int n1 = aType == Type::Note ? score.notes.at(aId).tick
			                                             : score.hiSpeedChanges.at(aId).tick;
			          const int n2 = bType == Type::Note ? score.notes.at(bId).tick
			                                             : score.hiSpeedChanges.at(bId).tick;
			          return n1 < n2;
		          });

		int factor = 1; // tick increment/decrement amount
		if (direction == Direction::Up)
		{
			// start from the last note
			std::reverse(sortedSelection.begin(), sortedSelection.end());
			factor = -1;
		}

		auto first = *sortedSelection.begin();

		int firstTick = first.first == Type::Note ? score.notes.at(first.second).tick
		                                          : score.hiSpeedChanges.at(first.second).tick;
		for (int i = 0; i < sortedSelection.size(); ++i)
		{

			if (sortedSelection[i].first == Type::Note)
			{
				Note& note = score.notes.at(sortedSelection[i].second);
				note.tick = firstTick + (i * factor);
			}
			else
			{
				HiSpeedChange& hsc = score.hiSpeedChanges.at(sortedSelection[i].second);
				hsc.tick = firstTick + (i * factor);
			}
		}

		const std::unordered_set<int> holds = getHoldsFromSelection();
		for (const auto& hold : holds)
			sortHoldSteps(score, score.holdNotes.at(hold));

		pushHistory("Shrink notes", std::move(prev));
	}

	void ScoreContext::compressSelection()
	{
		enum class Type
		{
			Note,
			HiSpeed
		};

		Score prev = score;

		std::map<int, std::vector<std::pair<Type, int>>> selection;
		for (auto noteID : selectedNotes)
		{
			int tick = score.notes.at(noteID).tick;
			selection[tick].push_back({ Type::Note, noteID });
		}
		for (auto hscID : selectedHiSpeedChanges)
		{
			int tick = score.hiSpeedChanges.at(hscID).tick;
			selection[tick].push_back({ Type::HiSpeed, hscID });
		}

		if (selection.size() < 2)
			return;
		auto it = selection.begin();
		auto selectedLayer = selectedNotes.size() + selectedHiSpeedChanges.size() >= 1
		                         ? score.notes.at(*selectedNotes.begin()).layer
		                         : score.hiSpeedChanges.at(*selectedHiSpeedChanges.begin()).layer;
		int firstTick = it->first;
		float hiSpeedAtStart = 1.0;
		int latestHiSpeedTick = -1;
		for (auto [id, hsc] : score.hiSpeedChanges)
		{
			if (hsc.layer != selectedLayer || hsc.tick > firstTick)
			{
				continue;
			}
			if (hsc.tick > latestHiSpeedTick)
			{
				latestHiSpeedTick = hsc.tick;
				hiSpeedAtStart = hsc.speed;
			}
		}
		float currentHiSpeed = 1.0;
		for (size_t i = 0; i < selection.size(); i++)
		{
			auto elements = &(it->second);
			auto next = std::next(it);
			int newTick = firstTick + i;
			// Shrink notes
			for (size_t j = 0; j < elements->size(); j++)
			{
				if (elements->at(j).first == Type::Note)
				{
					Note& note = score.notes.at(elements->at(j).second);
					note.tick = newTick;
				}
				else
				{
					// Handle the Hi-Speed change
					HiSpeedChange& hsc = score.hiSpeedChanges.at(elements->at(j).second);
					currentHiSpeed = hsc.speed;

				}
			}
			// Add Hi-Speed
			id_t id = getNextHiSpeedID();
			this->score.hiSpeedChanges[id].ID = id;
			this->score.hiSpeedChanges[id].tick = newTick;
			if (elements->front().first == Type::Note)
			{
				Note& note = score.notes.at(elements->front().second);
				this->score.hiSpeedChanges[id].layer = note.layer;
			}
			else
			{
				HiSpeedChange& hsc = score.hiSpeedChanges.at(elements->front().second);
				this->score.hiSpeedChanges[id].layer = hsc.layer;
			}
			if (i == selection.size() - 1)
				this->score.hiSpeedChanges[id].speed = hiSpeedAtStart;

			else
				this->score.hiSpeedChanges[id].speed = (next->first - it->first) * currentHiSpeed;

			// Erase other Hi-Speed changes
			for (size_t j = 0; j < elements->size(); j++)
			{
				if (elements->at(j).first == Type::HiSpeed)
				{
					// Erase the Hi-Speed change and deselect it
					score.hiSpeedChanges.erase(elements->at(j).second);
					selectedHiSpeedChanges.erase(elements->at(j).second);
				}
			}

			selectedHiSpeedChanges.insert(id);

			it = next;
		}

		const std::unordered_set<int> holds = getHoldsFromSelection();
		for (const auto& hold : holds)
			sortHoldSteps(score, score.holdNotes.at(hold));

		pushHistory("Compress notes", std::move(prev));
	}

	void ScoreContext::connectHoldsInSelection()
	{
		if (!selectionCanConnect())
			return;

		Score prev = score;
		Note& note1 = score.notes[*selectedNotes.begin()];
		Note& note2 = score.notes[*std::next(selectedNotes.begin())];

		// Determine correct order of notes
		Note& earlierNote = note1.getType() == NoteType::HoldEnd ? note1 : note2;
		Note& laterNote = note1.getType() == NoteType::HoldEnd ? note2 : note1;

		HoldNote& earlierHold = score.holdNotes[earlierNote.parentID];
		HoldNote& laterHold = score.holdNotes[laterNote.ID];

		// Connect both ends
		earlierHold.end = laterHold.end;
		laterNote.parentID = earlierHold.start.ID;

		// We need to determine whether the new end will be critical
		Note& earlierHoldStart = score.notes.at(earlierHold.start.ID);
		Note& laterHoldEnd = score.notes.at(score.holdNotes.at(laterNote.ID).end);
		laterHoldEnd.critical =
		    earlierHoldStart.critical ? true : laterHoldEnd.isFlick() && laterHoldEnd.critical;

		// Update later note's end parent ID
		laterHoldEnd.parentID = earlierHold.start.ID;

		// Copy over later note's steps
		for (auto& step : laterHold.steps)
		{
			if (earlierHold.isGuide())
			{
				step.type = HoldStepType::Hidden;
			}
			earlierHold.steps.push_back(step);

			Note& note = score.notes.at(step.ID);
			note.critical = earlierHoldStart.critical;
			note.parentID = earlierHold.start.ID;
		}

		// Create new steps to connect both ends
		Note earlierNoteAsMid =
		    Note(NoteType::HoldMid, earlierNote.tick, earlierNote.lane, earlierNote.width);
		earlierNoteAsMid.ID = Note::getNextID();
		earlierNoteAsMid.critical = earlierHoldStart.critical;
		earlierNoteAsMid.parentID = earlierHold.start.ID;
		earlierNoteAsMid.layer = earlierHoldStart.layer;

		Note laterNoteAsMid =
		    Note(NoteType::HoldMid, laterNote.tick, laterNote.lane, laterNote.width);
		laterNoteAsMid.ID = Note::getNextID();
		laterNoteAsMid.critical = earlierHoldStart.critical;
		laterNoteAsMid.parentID = earlierHold.start.ID;
		laterNoteAsMid.layer = earlierHoldStart.layer;

		// Insert new steps to their appropriate containers
		score.notes[earlierNoteAsMid.ID] = earlierNoteAsMid;
		score.notes[laterNoteAsMid.ID] = laterNoteAsMid;
		earlierHold.steps.push_back(
		    { earlierNoteAsMid.ID,
		      earlierHold.isGuide() ? HoldStepType::Hidden : HoldStepType::Normal,
		      EaseType::Linear });
		earlierHold.steps.push_back(
		    { laterNoteAsMid.ID,
		      earlierHold.isGuide() ? HoldStepType::Hidden : laterHold.start.type,
		      laterHold.start.ease });

		// Remove old notes
		score.notes.erase(earlierNote.ID);
		score.notes.erase(laterNote.ID);
		score.holdNotes.erase(laterHold.start.ID);

		sortHoldSteps(score, earlierHold);

		selectedNotes.clear();
		selectedHiSpeedChanges.clear();
		selectedNotes.insert(earlierNoteAsMid.ID);
		selectedNotes.insert(laterNoteAsMid.ID);

		pushHistory("Connect holds", std::move(prev));
	}

	void ScoreContext::splitHoldInSelection()
	{
		if (selectedNotes.size() != 1)
			return;

		Score prev = score;

		Note& note = score.notes[*selectedNotes.begin()];
		if (note.getType() != NoteType::HoldMid)
			return;

		HoldNote& hold = score.holdNotes[note.parentID];

		int pos = findHoldStep(hold, note.ID);
		if (pos == -1)
			return;

		Note holdStart = score.notes.at(hold.start.ID);

		Note newSlideEnd = Note(NoteType::HoldEnd, note.tick, note.lane, note.width);
		newSlideEnd.ID = Note::getNextID();
		newSlideEnd.parentID = hold.start.ID;
		newSlideEnd.critical = note.critical;
		newSlideEnd.layer = holdStart.layer;

		Note newSlideStart = Note(NoteType::Hold, note.tick, note.lane, note.width);
		newSlideStart.ID = Note::getNextID();
		newSlideStart.critical = holdStart.critical;
		newSlideStart.layer = holdStart.layer;

		HoldNote newHold;
		newHold.end = hold.end;

		Note& slideEnd = score.notes.at(hold.end);
		slideEnd.parentID = newSlideStart.ID;

		hold.end = newSlideEnd.ID;
		newHold.start = { newSlideStart.ID, HoldStepType::Normal, hold.steps[pos].ease };
		newHold.startType = hold.startType;
		newHold.endType = hold.endType;
		newHold.fadeType = hold.fadeType;
		newHold.guideColor = hold.guideColor;

		// Backwards loop to avoid incorrect indices after removal
		for (int i = hold.steps.size() - 1; i > pos; i--)
		{
			HoldStep& step = hold.steps[i];
			Note& stepNote = score.notes.at(step.ID);
			stepNote.parentID = newSlideStart.ID;
			newHold.steps.push_back(step);
			hold.steps.erase(hold.steps.begin() + i);
		}

		hold.steps.pop_back();
		score.notes.erase(note.ID);

		sortHoldSteps(score, hold);
		sortHoldSteps(score, newHold);
		selectedNotes.clear();
		selectedHiSpeedChanges.clear();
		selectedNotes.insert(newSlideStart.ID);
		selectedNotes.insert(newSlideEnd.ID);

		score.notes[newSlideEnd.ID] = newSlideEnd;
		score.notes[newSlideStart.ID] = newSlideStart;
		score.holdNotes[newSlideStart.ID] = newHold;
		pushHistory("Split hold", std::move(prev));
	}

	void ScoreContext::repeatMidsInSelection()
	{

		int selectedTickNum = 0;
		for (const auto& noteId : selectedNotes)
		{
			auto& note = score.notes.at(noteId);
			if (note.hasEase())
			{
				selectedTickNum += 1;
			}
		}
		if (selectedTickNum < 3)
		{
			return;
		}

		Score prev = score;

		Note& note = score.notes[*selectedNotes.begin()];
		if (!(note.getType() == NoteType::HoldMid || note.getType() == NoteType::Hold))
			return;

		int holdIndex;

		if (note.getType() == NoteType::HoldMid)
		{
			holdIndex = note.parentID;
		}
		else
		{
			holdIndex = *selectedNotes.begin();
		}

		HoldNote& hold = score.holdNotes[holdIndex];

		std::vector<int> sortedSelection;

		for (const auto& noteId : selectedNotes)
		{
			auto& note = score.notes.at(noteId);
			if (note.hasEase())
			{
				sortedSelection.push_back(noteId);
			}
		}
		std::sort(sortedSelection.begin(), sortedSelection.end(),
		          [this](int a, int b) { return score.notes[a].tick < score.notes[b].tick; });

		Note& patternStart = score.notes.at(sortedSelection.front());
		Note& patternEnd = score.notes.at(sortedSelection.back());

		// TODO: Check this in ScoreEditorTimeline too (Otherwise it will become so unfriendly)
		/* if (patternStart.width != patternEnd.width) */
		/* 	return; */

		Note& holdStart = score.notes.at(hold.start.ID);
		Note& holdEnd = score.notes.at(hold.end);

		// score.notes.at(hold.start.ID).tick = 0;
		// score.notes.at(hold.end).flick = FlickType::Default;

		int patternHeight = patternEnd.tick - patternStart.tick;

		int iterations = std::floor((holdEnd.tick - holdStart.tick) / patternHeight);

		int startPos = findHoldStep(hold, patternStart.ID);
		int endPos = findHoldStep(hold, patternEnd.ID);

		if (startPos == -1)
		{
			hold.steps[endPos].ease = hold.start.ease;
		}
		else
		{
			hold.steps[endPos].ease = hold.steps[startPos].ease;
		}

		float minLane = MIN_LANE - workingData.laneExtension;
		float maxLane = MAX_LANE + workingData.laneExtension + 1;

		for (int j = 1; j < sortedSelection.size(); j++)
		{
			Note& currentRep = score.notes.at(sortedSelection[j]);
			int jPos = findHoldStep(hold, currentRep.ID);

			for (int i = 1; i < iterations; i++)
			{
				float lane = std::clamp(currentRep.lane + i * (patternEnd.lane - patternStart.lane),
				                        minLane, maxLane - currentRep.width);

				if (j == sortedSelection.size() - 1 && i == iterations - 1)
				{
					holdEnd.tick = currentRep.tick + patternHeight * i;
					holdEnd.lane = lane;
					holdEnd.width = currentRep.width;
					continue;
				}

				Note nextMid = Note(NoteType::HoldMid, currentRep.tick + patternHeight * i, lane,
				                    currentRep.width);

				nextMid.critical = patternStart.critical;

				nextMid.parentID = hold.start.ID;
				nextMid.layer = currentRep.layer;

				nextMid.ID = Note::getNextID();
				score.notes[nextMid.ID] = nextMid;

				HoldStepType type = jPos == -1 ? hold.steps[0].type : hold.steps[jPos].type;

				int temp = jPos;

				if (j == sortedSelection.size() - 1)
				{
					jPos = findHoldStep(hold, score.notes.at(sortedSelection[0]).ID);
				}

				EaseType ease = jPos == -1 ? hold.start.ease : hold.steps[jPos].ease;

				jPos = temp;

				hold.steps.push_back({ nextMid.ID, type, ease });
			}
		}

		sortHoldSteps(score, hold);

		pushHistory("Repeat hold mids", std::move(prev));
	}

	void ScoreContext::convertHoldToTraces(int division, bool deleteOrigin) {
		// Prepare history
		Score prev = score;

		// beats-per-measure hardcoded to 4
		int interval = TICKS_PER_BEAT * 4 / division;

		// Here, `slide` refers to a normal hold note or a guide note
		for (int targetSlideId : selectedNotes) {
			if (!score.notes.count(targetSlideId)) continue;
			if (score.notes.at(targetSlideId).getType() != NoteType::Hold) continue;

			const HoldNote& target = score.holdNotes.at(targetSlideId);
			const Note& holdStart = score.notes.at(targetSlideId);
			int endTick = score.notes.at(target.end).tick;

			int connectorTailIndex = -1;
			EaseType connectorType(EaseType::Linear);
			const Note* connectorHead = &score.notes.at(targetSlideId);
			const Note* connectorTail = connectorHead;
			bool critical = connectorHead->critical ||
							(target.isGuide() && target.guideColor == GuideColor::Yellow);

			// Find the connector head and tail for each trace note
			for (int tick = connectorHead->tick; tick <= endTick; tick += interval) {
				// Do not create trace notes if they will overlap with the hold start or end
				if (!deleteOrigin) {
					if (tick == holdStart.tick && target.startType == HoldNoteType::Normal) continue;
					if (tick == endTick && target.endType == HoldNoteType::Normal) continue;
				}

				// Update connector endpoints if current time goes beyond them
				if (tick > connectorTail->tick || connectorTailIndex == -1) {
					// By default, the new connector head is the old connector tail
					connectorHead = connectorTail;
					connectorType = target[connectorTailIndex].ease;
					for (connectorTailIndex++; connectorTailIndex < target.steps.size(); connectorTailIndex++) {
						if (target[connectorTailIndex].type != HoldStepType::Skip) {
							const Note& potentialTail = score.notes.at(target.id_at(connectorTailIndex));
							// If the current tick is late enough, it is the new connector tail
							if (potentialTail.tick >= tick) break;
							// Otherwise, this is a connector head later than the previous one
							connectorHead = &potentialTail;
							connectorType = target[connectorTailIndex].ease;
						}
					}
					// Note that connectorTail might be the slide end
					connectorTail = &score.notes.at(target.id_at(connectorTailIndex));
				}

				// Calculate the trace's position and width
				float t = (float)(tick - connectorHead->tick) / (connectorTail->tick - connectorHead->tick);
				auto easeFunc = getEaseFunction(connectorType);
				float left = easeFunc(connectorHead->lane, connectorTail->lane, t);
				float right = easeFunc(connectorHead->lane+connectorHead->width, connectorTail->lane+connectorTail->width, t);
				// Spawn a trace note
				Note newNote(NoteType::Tap, tick, left, right - left);
				newNote.ID = Note::getNextID();
				newNote.critical = critical;
				newNote.friction = true;
				newNote.layer = score.notes.at(targetSlideId).layer;

				score.notes.emplace(newNote.ID, newNote);
				Note::getNextID();
			}

			// Delete origin slide
			if (deleteOrigin) {
				score.notes.erase(targetSlideId);
				score.notes.erase(target.end);
				for (const HoldStep& step : target.steps) score.notes.erase(step.ID);
				score.holdNotes.erase(targetSlideId);
			}
		}

		selectedNotes.clear();
		pushHistory("Convert slides into traces", std::move(prev));
	}

	void ScoreContext::lerpHiSpeeds(int division, EaseType ease)
	{
		if (selectedHiSpeedChanges.size() < 2)
			return;

		Score prev = score;

		std::vector<int> sortedSelection;
		sortedSelection.insert(sortedSelection.end(), selectedHiSpeedChanges.begin(),
		                       selectedHiSpeedChanges.end());
		std::sort(sortedSelection.begin(), sortedSelection.end(), [this](int a, int b)
		          { return score.hiSpeedChanges[a].tick < score.hiSpeedChanges[b].tick; });

		for (int i = 0; i < sortedSelection.size() - 1; i++)
		{
			auto& first = score.hiSpeedChanges[sortedSelection[i]];
			auto& second = score.hiSpeedChanges[sortedSelection[i + 1]];

			int currentDivision = TICKS_PER_BEAT / (division / 4);

			int firstDivisionTick = first.tick - first.tick % currentDivision + currentDivision;
			for (int tick = firstDivisionTick; tick < second.tick; tick += currentDivision)
			{
				float t = ((float)tick - (float)first.tick) /
				          ((float)second.tick - (float)first.tick); // inverse lerp
				float speed = getEaseFunction(ease)((float)first.speed, (float)second.speed, t);
				// remapping the current tick to the speed

				id_t id = getNextHiSpeedID();
				score.hiSpeedChanges[id] = { id, tick, speed, selectedLayer };
			}
		}

		pushHistory("Lerp hispeeds", std::move(prev));
	}

	void ScoreContext::convertHoldToGuide(GuideColor color)
	{
		if (selectedNotes.empty())
			return;

		Score prev = score;
		bool edit = false;

		for (int id : selectedNotes)
		{
			if (!score.notes.count(id))
				continue;

			Note& note = score.notes.at(id);
			if (note.getType() == NoteType::Hold || note.getType() == NoteType::HoldEnd)
			{
				HoldNote& hold =
				    score.holdNotes.at(note.getType() == NoteType::Hold ? note.ID : note.parentID);
				if (!hold.isGuide())
				{
					hold.startType = HoldNoteType::Guide;
					hold.endType = HoldNoteType::Guide;
					hold.guideColor = color;
					edit = true;
				}
			}
		}

		if (edit)
			pushHistory("Convert hold to guide", std::move(prev));
	}

	void ScoreContext::convertGuideToHold()
	{
		if (selectedNotes.empty())
			return;

		Score prev = score;
		bool edit = false;

		for (int id : selectedNotes)
		{
			if (!score.notes.count(id))
				continue;

			Note& note = score.notes.at(id);
			if (note.getType() == NoteType::Hold || note.getType() == NoteType::HoldEnd)
			{
				HoldNote& hold =
				    score.holdNotes.at(note.getType() == NoteType::Hold ? note.ID : note.parentID);
				if (hold.isGuide())
				{
					hold.startType = HoldNoteType::Normal;
					hold.endType = HoldNoteType::Normal;
					edit = true;
				}
			}
		}

		if (edit)
			pushHistory("Convert guide to hold", std::move(prev));
	}
}
