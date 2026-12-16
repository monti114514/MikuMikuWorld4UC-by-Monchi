// Standalone CPU test. Link PreviewData, PreviewEngine, Sprite, Note, MathUtils,
// Tempo and Score with the application's include paths and assertions enabled.
#include "ApplicationConfiguration.h"
#include "PreviewEngine.h"
#include <cassert>

namespace MikuMikuWorld
{
	ApplicationConfiguration::ApplicationConfiguration() {}
	ApplicationConfiguration config;
}

using namespace MikuMikuWorld;
using namespace MikuMikuWorld::Engine;

static void testStoppedGuide()
{
	Score score;
	score.tempoChanges = { { 0, 178 } };
	score.hiSpeedChanges.clear();
	auto change = [&](int tick, float speed) {
		score.hiSpeedChanges[tick] = HiSpeedChange{ tick, tick, speed };
	};
	change(0, 0);
	change(243840, -10000);
	change(243841, 0);
	change(316560, 10000);
	change(316561, -1);
	change(316800, 1);

	Note head(NoteType::Hold, 317027, 12, 1);
	Note tail(NoteType::HoldEnd, 317053, 12, 1);
	head.ID = tail.parentID = 1;
	tail.ID = 2;
	score.notes[head.ID] = head;
	score.notes[tail.ID] = tail;
	auto& hold = score.holdNotes[head.ID];
	hold.start = { head.ID, HoldStepType::Hidden, EaseType::Linear };
	hold.end = tail.ID;
	hold.startType = hold.endType = HoldNoteType::Guide;
	hold.dummy = false;

	config.pvNoteSpeed = 10.5f;
	DrawData data;
	data.calculateDrawData(score);
	assert(data.drawingHoldSegments.size() == 1);
	// NextRUSH+ Web Watch rounds the two one-tick intervals to 45 and 46
	// units of 2^-16 seconds. The opposite speed changes do not cancel.
	const auto& clock = data.timing;
	assert(clock.timeAt(243841) - clock.timeAt(243840) == 45.0f / 65536);
	assert(clock.timeAt(316561) - clock.timeAt(316560) == 46.0f / 65536);
	const auto& segment = data.drawingHoldSegments.front();
	for (int tick : { 226000, 226560, 243839 })
	{
		data.updateLayerStates(tick);
		const auto& state = data.layerStates.front();
		assert(segment.headTime - state.currentStm == 0.1441650390625);
		assert(segment.tailTime - state.currentStm == 0.1624298095703125);
	}
	data.updateLayerStates(head.tick);
	assert(data.layerStates.front().currentStm == segment.headTime);
}

static void testTempoChanges()
{
	// Fractional beats on both sides of BPM changes exercise f32 beat
	// subtraction, f64 accumulation and rounding only at the VM boundary.
	const PreviewTempoMap timing({ { 0, 178 }, { 865, 138.75f }, { 58421, 155.125f }, { 243841, 236.25f } });
	assert(timing.timeAt(865) == 0.6074438095092773f);
	assert(timing.timeAt(58421) == 52.45969772338867f);
	assert(timing.timeAt(243841) == 201.8714599609375f);
	assert(timing.timeAt(310003) == 236.8778076171875f);

	Score score;
	score.tempoChanges = { { 0, 120 }, { 480, 60 } };
	score.hiSpeedChanges.clear();
	score.hiSpeedChanges[1] = { 1, 0, 1, 0, 0, HiSpeedEaseType::Linear, false };
	score.hiSpeedChanges[2] = { 2, 960, 4, 0, -1, HiSpeedEaseType::None, true };
	const PreviewTempoMap clock(score.tempoChanges);
	const LayerHiSpeedCache scroll(score, 0, clock);
	assert(scroll.scaledTimeAt(clock.timeAt(480)) == 0.75);
	assert(scroll.scaledTimeAt(clock.timeAt(720)) == 2.0);
	assert(scroll.scaledTimeAt(clock.timeAt(960)) == 2.75);
	assert(!scroll.nodeAtTime(clock.timeAt(959)).hideNotes);
	assert(scroll.nodeAtTime(clock.timeAt(960)).hideNotes);
}

static void testSimultaneousNotes()
{
	Score score;
	score.tempoChanges = { { 0, 60 } };
	score.layers.push_back({ "reverse" });
	score.hiSpeedChanges.clear();
	score.hiSpeedChanges[0] = { 0, 0, 3, 1 };
	score.hiSpeedChanges[1] = { 1, 0, -2, 1 };
	for (int layer : { 0, 1 })
	{
		Note note(NoteType::Tap, 1, layer * 6.0f, 1);
		note.ID = layer + 1;
		note.layer = layer;
		score.notes[note.ID] = note;
	}

	DrawData data;
	data.calculateDrawData(score);
	data.updateLayerStates(1);
	assert(data.currentTime == 0.0020833f); // LevelData rounds 1/480 to seven decimal places.
	assert(data.drawingNotes.size() == 2);
	for (const auto& note : data.drawingNotes)
	{
		assert(note.tick == score.notes.at(note.refID).tick);
		assert(note.visualTime.max == data.layerStates[note.layer].currentStm);
	}
	assert(data.drawingLines.size() == 1);
	const auto& line = data.drawingLines.front();
	assert(line.leftTime == data.currentTime);
	assert(line.rightTime == -2 * data.currentTime);
}

static void testHoldCurveAccuracy()
{
	// Measure each projected edge against the analytic curve at equal screen Y.
	constexpr double laneWidth = STAGE_TARGET_WIDTH * STAGE_WIDTH_RATIO;
	assert(holdCurveSteps(EaseType::Linear, 0, 1, 1, 0.1) == 1);
	assert(holdCurveSteps(EaseType::Linear, 3, 1, 0.1, 0.101) < 5);
	for (auto type : { EaseType::Linear, EaseType::EaseIn, EaseType::EaseOut,
	                   EaseType::EaseInOut, EaseType::EaseOutIn })
	{
		const auto ease = getEaseFunction(type);
		for (double end : { 0.001, 0.05, 0.5, 1.0 })
		for (double length : { 0.05, 0.6, 1.0 })
		for (double direction : { -1.0, 1.0 })
		{
			auto y = [&](double t) {
				return approachProgress(1 - end * (direction > 0 ? t : 1 - t));
			};
			auto x = [&](double t) {
				return laneWidth * y(t) * ease(-5, 5, static_cast<float>(1 - length + t * length));
			};
			const int steps = holdCurveSteps(type, 10, length, y(0), y(1));
			for (int i = 0; i < steps; ++i)
			{
				const double a = double(i) / steps, b = double(i + 1) / steps;
				for (double r : { 0.25, 0.5, 0.75 })
				{
					const double t = lerpD(a, b, r);
					const double chord = lerpD(x(a), x(b), unlerpD(y(a), y(b), y(t)));
					assert(std::abs(chord - x(t)) < 0.36);
				}
			}
		}
	}
}

int main()
{
	testHoldCurveAccuracy();
	testStoppedGuide();
	testTempoChanges();
	testSimultaneousNotes();
}
