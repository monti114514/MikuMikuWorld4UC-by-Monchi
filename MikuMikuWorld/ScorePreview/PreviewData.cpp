#include <queue>
#include <stdexcept>
#include "PreviewData.h"
#include "PreviewEngine.h"
#include "../Tempo.h"
#include "../ApplicationConfiguration.h"
#include "../Constants.h"
#include "../ResourceManager.h"
#include "ScoreContext.h"
#include <algorithm>

namespace MikuMikuWorld::Engine
{
	double LayerHiSpeedCache::getStm(int tick) const
	{
		if (nodes.empty()) return 0.0;
		auto it = std::upper_bound(nodes.begin(), nodes.end(), tick, [](int t, const HiSpeedCacheNode& node) {
			return t < node.tick;
		});
		if (it != nodes.begin()) --it;
		const double deltaTime = (tick - it->tick) * it->secondsPerTick;
		return it->stm + deltaTime * it->speed + 0.5 * it->speedSlope * deltaTime * deltaTime;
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
		if (noteSpeed != config.pvNoteSpeed || layerForceNoteSpeeds.size() != score.layers.size())
			return true;

		for (int layer = 0; layer < static_cast<int>(score.layers.size()); ++layer)
			if (layerForceNoteSpeeds[layer] != getLayerForceNoteSpeed(score, layer))
				return true;

		return false;
	}

	void DrawData::calculateDrawData(Score const &score)
	{
		this->clear();
		try
		{
			hsCache.resize(score.layers.size());
			layerForceNoteSpeeds.resize(score.layers.size());
			for (int layer = 0; layer < score.layers.size(); ++layer)
			{
				const float layerForceNoteSpeed = getLayerForceNoteSpeed(score, layer);
				layerForceNoteSpeeds[layer] = layerForceNoteSpeed;
				std::vector<HiSpeedChange> hsList;
				for (const auto& [id, hs] : score.hiSpeedChanges)
					if (hs.layer == layer) hsList.push_back(hs);
				
				std::sort(hsList.begin(), hsList.end(), [](const HiSpeedChange& a, const HiSpeedChange& b) {
					return a.tick < b.tick;
				});

				std::vector<int> boundaries;
				boundaries.push_back(0);
				for (const auto& tempo : score.tempoChanges) boundaries.push_back(tempo.tick);
				for (const auto& hs : hsList) boundaries.push_back(hs.tick);
				std::sort(boundaries.begin(), boundaries.end());
				boundaries.erase(std::unique(boundaries.begin(), boundaries.end()), boundaries.end());

				for (int tick : boundaries)
				{
					double stm = accumulateScaledDuration(tick, TICKS_PER_BEAT, score.tempoChanges, score.hiSpeedChanges, layer);
					double time = accumulateDuration(tick, TICKS_PER_BEAT, score.tempoChanges);
					
					double bpm = 120.0;
					for (auto it = score.tempoChanges.rbegin(); it != score.tempoChanges.rend(); ++it)
						if (it->tick <= tick) { bpm = it->bpm; break; }

					double speed = 1.0;
					double speedSlope = 0.0;
					const HiSpeedChange* activeHiSpeed = nullptr;
					const HiSpeedChange* nextHiSpeed = nullptr;
					for (const HiSpeedChange& hs : hsList)
					{
						if (hs.tick <= tick)
						{
							activeHiSpeed = &hs;
							continue;
						}
						nextHiSpeed = &hs;
						break;
					}

					if (activeHiSpeed != nullptr)
					{
						speed = activeHiSpeed->speed;
						if (activeHiSpeed->ease == HiSpeedEaseType::Linear && nextHiSpeed != nullptr)
						{
							const double activeTime =
							    accumulateDuration(activeHiSpeed->tick, TICKS_PER_BEAT,
							                       score.tempoChanges);
							const double nextTime =
							    accumulateDuration(nextHiSpeed->tick, TICKS_PER_BEAT,
							                       score.tempoChanges);
							const double timeDiff = nextTime - activeTime;
							if (timeDiff > 1e-6)
							{
								speedSlope = (nextHiSpeed->speed - activeHiSpeed->speed) / timeDiff;
								speed = activeHiSpeed->speed + speedSlope * (time - activeTime);
							}
						}
					}

					const double secondsPerTick = (60.0 / bpm) / TICKS_PER_BEAT;
					hsCache[layer].nodes.push_back(
					    { tick, time, stm, secondsPerTick, speed, speedSlope });
				}
			}

			this->noteSpeed = config.pvNoteSpeed;

			// =========================================================================

			// =========================================================================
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
				if (type == NoteType::HoldMid)
					continue;
					
				auto visual_tm = getNoteVisualTime(note, score, noteSpeed);
				drawingNotes.push_back(DrawingNote{note.ID, visual_tm, type, note.dummy, note.layer});

				float center = getNoteCenter(note);
				simBuilder[note.tick].push_back({center, note.layer});
			}

			// =========================================================================

			// =========================================================================
			for (const auto& [line_tick, notesAtTick] : simBuilder)
			{

				if (notesAtTick.size() > 1)
				{

					auto minmax = std::minmax_element(notesAtTick.begin(), notesAtTick.end(), [](const auto& a, const auto& b) {
						return a.first < b.first;
					});
					

					if (minmax.first->first != minmax.second->first)
					{
						drawingLines.push_back(DrawingLine{
							line_tick,           // leftTick
							minmax.first->first, // leftLane
							minmax.first->second,// leftLayer

							line_tick,            // rightTick
							minmax.second->first, // rightLane
							minmax.second->second // rightLayer
						});
					}
				}
			}

			for (const auto& [id, holdNote] : score.holdNotes)
			{
				addHoldNote(*this, holdNote, score);
			}
		}
		catch(const std::out_of_range& ex)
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
		layerForceNoteSpeeds.clear();

		noteSpeed = 0;
		maxTicks = 1;
	}

	void addHoldNote(DrawData &drawData, const HoldNote &holdNote, Score const &score)
	{
		const Note& startNote = score.notes.at(holdNote.start.ID);
		const Note& endNote = score.notes.at(holdNote.end);

		if (startNote.layer >= 0 && startNote.layer < score.layers.size() && score.layers[startNote.layer].hidden)
			return;

		float noteDuration = getNoteDuration(getLayerEffectiveNoteSpeed(score, startNote.layer, drawData.noteSpeed));
		float activeTime = accumulateDuration(startNote.tick, TICKS_PER_BEAT, score.tempoChanges);
		float startTime = activeTime;
		DrawingHoldStep head = {
			startNote.tick,
			accumulateScaledDuration(startNote.tick, TICKS_PER_BEAT, score.tempoChanges, score.hiSpeedChanges, startNote.layer),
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
			DrawingHoldStep tail = {
				tailNote.tick,
				accumulateScaledDuration(tailNote.tick, TICKS_PER_BEAT, score.tempoChanges, score.hiSpeedChanges, startNote.layer),
				Engine::laneToLeft(tailNote.lane),
				Engine::laneToLeft(tailNote.lane) + tailNote.width,
				tailStep.ease,
				tailStep.layer
			};
			float endTime = accumulateDuration(tailNote.tick, TICKS_PER_BEAT, score.tempoChanges);
			
			drawData.drawingHoldSegments.push_back(DrawingHoldSegment {
				holdNote.end, 
				head.ease,
				holdNote.isGuide(),
				holdNote.guideColor,
				holdNote.dummy,
				startNote.layer,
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
				double tickTime = accumulateScaledDuration(skipNote.tick, TICKS_PER_BEAT, score.tempoChanges, score.hiSpeedChanges, startNote.layer);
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
				double tickTime = accumulateScaledDuration(tailNote.tick, TICKS_PER_BEAT, score.tempoChanges, score.hiSpeedChanges, startNote.layer);
				drawData.drawingHoldTicks.push_back(DrawingHoldTick{
					tailNote.ID,
					getNoteCenter(tailNote),
					{tickTime - noteDuration, tickTime},
					holdNote.dummy,
					startNote.layer
				});
			}
			head = tail;
			++headIdx;
		}
	}
}
