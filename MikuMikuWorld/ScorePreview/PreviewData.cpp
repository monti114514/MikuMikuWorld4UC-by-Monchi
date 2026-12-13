#include <cassert>
#include <stdexcept>
#include "PreviewData.h"
#include "PreviewEngine.h"
#include "../Tempo.h"
#include "../ApplicationConfiguration.h"
#include "../Constants.h"
#include <algorithm>

namespace MikuMikuWorld::Engine
{
	void DrawData::updateLayerStates(int tick)
	{
		for (size_t layer = 0; layer < layerStates.size(); ++layer)
		{
			const auto& node = hsCache[layer].nodeAt(tick);
			layerStates[layer].currentStm = node.scaledTimeAt(tick);
			layerStates[layer].hideNotes = node.hideNotes;
		}
	}

	struct DrawingHoldStep
	{
		int tick;
		double time;
		float left;
		float right;
		EaseType ease;
		HoldStepLayer layer{ HoldStepLayer::Top };
	};

	static void addHoldNote(DrawData& drawData, const HoldNote& holdNote, Score const &score);

	bool DrawData::needsRecalculation(const Score& score) const
	{
		// A valid preview can have no drawingNotes (e.g. guides only or hidden layers).
		if (noteSpeed != config.pvNoteSpeed || layerStates.size() != score.layers.size())
			return true;

		for (int layer = 0; layer < static_cast<int>(score.layers.size()); ++layer)
			if (layerStates[layer].forceNoteSpeed != getLayerForceNoteSpeed(score, layer))
				return true;

		return false;
	}

	void DrawData::calculateDrawData(Score const &score)
	{
		this->clear();
		try
		{
			noteSpeed = config.pvNoteSpeed;
			if (score.layers.empty()) return;

			hsCache.reserve(score.layers.size());
			layerStates.reserve(score.layers.size());
			for (int layer = 0; layer < static_cast<int>(score.layers.size()); ++layer)
			{
				hsCache.emplace_back(score, layer);
				const float forceSpeed = getLayerForceNoteSpeed(score, layer);
				layerStates.push_back({ forceSpeed, getNoteDuration(forceSpeed > 0 ? forceSpeed : noteSpeed) });
			}

			std::map<int, std::vector<std::pair<float, int>>> simBuilder;
			
			for (const auto& [id, note] : score.notes)
			{
				if (note.layer >= 0 && note.layer < score.layers.size() && score.layers[note.layer].hidden)
					continue;

				maxTicks = std::max(note.tick, maxTicks);
				NoteType type = note.getType();
				
				if (type == NoteType::HoldMid
					|| (type == NoteType::Hold && score.holdNotes.at(id).startType != HoldNoteType::Normal)
					|| (type == NoteType::HoldEnd && score.holdNotes.at(note.parentID).endType != HoldNoteType::Normal))
					continue;

				const int layer = std::clamp(note.layer, 0, static_cast<int>(hsCache.size()) - 1);
				const double time = accumulateDuration(note.tick, TICKS_PER_BEAT, score.tempoChanges);
				const double target = hsCache[layer].getTargetStm(note.tick, time);
				const Range visualTime{ target - layerStates[layer].noteDuration, target };
				drawingNotes.push_back({ note.ID, visualTime, type, note.dummy, layer });

				simBuilder[note.tick].push_back({ getNoteCenter(note), layer });
			}

			for (const auto& [tick, notesAtTick] : simBuilder)
			{
				if (notesAtTick.size() < 2)
					continue;

				const auto [first, last] = std::minmax_element(
				    notesAtTick.begin(), notesAtTick.end(),
				    [](const auto& a, const auto& b) { return a.first < b.first; });
				const auto& [left, leftLayer] = *first;
				const auto& [right, rightLayer] = *last;
				if (left != right)
					drawingLines.push_back({ tick, left, leftLayer, hsCache[leftLayer].getStm(tick),
					                         right, rightLayer, hsCache[rightLayer].getStm(tick) });
			}

			for (const auto& [id, holdNote] : score.holdNotes)
			{
				addHoldNote(*this, holdNote, score);
			}
		}
		catch (const std::out_of_range&)
		{
			this->clear();
		}
	}

	void DrawData::clear()
	{
		drawingLines.clear();
		drawingNotes.clear();
		drawingHoldTicks.clear();
		drawingHoldSegments.clear();
		hsCache.clear();
		layerStates.clear();

		noteSpeed = 0;
		maxTicks = 1;
	}

	void addHoldNote(DrawData &drawData, const HoldNote &holdNote, Score const &score)
	{
		const Note& startNote = score.notes.at(holdNote.start.ID);
		const Note& endNote = score.notes.at(holdNote.end);

		if (startNote.layer >= 0 && startNote.layer < score.layers.size() && score.layers[startNote.layer].hidden)
			return;

		const int layer = std::clamp(startNote.layer, 0, static_cast<int>(drawData.hsCache.size()) - 1);
		const auto& timing = drawData.hsCache[layer];
		const float noteDuration = drawData.layerStates[layer].noteDuration;
		float activeTime = accumulateDuration(startNote.tick, TICKS_PER_BEAT, score.tempoChanges);
		float startTime = activeTime;
		DrawingHoldStep head = {
			startNote.tick,
			timing.getTargetStm(startNote.tick, activeTime),
			Engine::laneToLeft(startNote.lane),
			Engine::laneToLeft(startNote.lane) + startNote.width,
			holdNote.start.ease,
			holdNote.start.layer
		};
		
		for (ptrdiff_t headIdx = -1, tailIdx = 0, stepSz = holdNote.steps.size(); headIdx < stepSz; ++tailIdx)
		{
			if (tailIdx < stepSz && holdNote.steps[tailIdx].type == HoldStepType::Skip)
				continue;
			HoldStep tailStep = tailIdx == stepSz ? HoldStep{ holdNote.end, HoldStepType::Hidden } : holdNote.steps[tailIdx];
			const Note& tailNote = score.notes.at(tailStep.ID);
			auto easeFunction = getEaseFunction(head.ease);
			const float endTime = accumulateDuration(tailNote.tick, TICKS_PER_BEAT, score.tempoChanges);
			DrawingHoldStep tail = {
				tailNote.tick,
				timing.getTargetStm(tailNote.tick, endTime),
				Engine::laneToLeft(tailNote.lane),
				Engine::laneToLeft(tailNote.lane) + tailNote.width,
				tailStep.ease,
				tailStep.layer
			};
			
			drawData.drawingHoldSegments.push_back(DrawingHoldSegment {
				holdNote.end, 
				head.ease,
				holdNote.isGuide(),
				holdNote.guideColor,
				holdNote.dummy,
				layer,
				head.layer,
				tailIdx,
				head.time, tail.time,
				head.left, head.right,
				tail.left, tail.right,
				startTime, endTime,
				activeTime,
				head.tick, tail.tick
			});
			startTime = endTime;
			
			while ((headIdx + 1) < tailIdx)
			{
				const HoldStep& skipStep = holdNote.steps[headIdx + 1];
				assert(skipStep.type == HoldStepType::Skip);
				const Note& skipNote = score.notes.at(skipStep.ID);
				if (skipNote.tick > tail.tick)
					break;
				const double time = accumulateDuration(skipNote.tick, TICKS_PER_BEAT, score.tempoChanges);
				const double tickTime = timing.getTargetStm(skipNote.tick, time);
				double tick_t = unlerpD(head.tick, tail.tick, skipNote.tick);
				float skipLeft = easeFunction(head.left, tail.left, tick_t);
				float skipRight = easeFunction(head.right, tail.right, tick_t);
				
				drawData.drawingHoldTicks.push_back(DrawingHoldTick{
					skipStep.ID,
					skipLeft + (skipRight - skipLeft) / 2,
					Range{tickTime - noteDuration, tickTime},
					holdNote.dummy,
					startNote.layer
				});
				++headIdx;
			}
			if (tailStep.type != HoldStepType::Hidden)
			{
				drawData.drawingHoldTicks.push_back(DrawingHoldTick{
					tailNote.ID,
					getNoteCenter(tailNote),
					{tail.time - noteDuration, tail.time},
					holdNote.dummy,
					startNote.layer
				});
			}
			head = tail;
			++headIdx;
		}
	}
}
