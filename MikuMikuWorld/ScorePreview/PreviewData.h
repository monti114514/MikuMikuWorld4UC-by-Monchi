#pragma once
#include <random>
#include "../Score.h"
#include "../MathUtils.h"
#include "EffectView.h"

namespace MikuMikuWorld
{
	struct Score;
	struct Note;
	struct ScoreContext;
}

namespace MikuMikuWorld::Engine
{
	struct DrawingNote
	{
		int refID;
		Range visualTime;
		NoteType type;
		bool dummy;
		int layer;
	};

	struct DrawingLine
	{
		int tick;
		float leftLane;
		int leftLayer;
		double leftTime;
		float rightLane;
		int rightLayer;
		double rightTime;
	};

	struct DrawingHoldTick
	{
		int refID;
		float center;
		Range visualTime;
		bool dummy;
		int layer;
	};

	struct DrawingHoldSegment
	{
		int endID;
		EaseType ease;
		bool isGuide;
		GuideColor color;
		bool dummy;
		int layer;
		HoldStepLayer stepLayer{ HoldStepLayer::Top };

		ptrdiff_t tailStepIndex;
		double headTime, tailTime;
		float headLeft, headRight;
		float tailLeft, tailRight;
		float startTime, endTime;
		double activeTime;

		int startTick;
		int endTick;
	};

	struct HiSpeedCacheNode
	{
		int tick;
		double time;
		double stm;
		double secondsPerTick;
		double speed;
		double speedSlope;
		float baseSpeed;
		bool hideNotes;

		double scaledTimeAfter(double seconds) const;
		double scaledTimeAt(int targetTick) const
		{
			return scaledTimeAfter((targetTick - tick) * secondsPerTick);
		}
	};

	struct LayerHiSpeedCache
	{
		LayerHiSpeedCache(const Score& score, int layer);
		const HiSpeedCacheNode& nodeAt(int tick) const;
		double getStm(int tick) const;
		// Note targets use the same accumulated song time as playback and hold endpoints.
		double getTargetStm(int tick, double time) const;

	  private:
		std::vector<HiSpeedCacheNode> nodes;
	};

	struct LayerDrawState
	{
		float forceNoteSpeed;
		float noteDuration;
		double currentStm{};
		bool hideNotes{};
	};

	struct DrawData
	{
		float noteSpeed{};
		int maxTicks{ 1 };
		std::vector<DrawingNote> drawingNotes;
		std::vector<DrawingLine> drawingLines;
		std::vector<DrawingHoldTick> drawingHoldTicks;
		std::vector<DrawingHoldSegment> drawingHoldSegments;

		std::vector<LayerHiSpeedCache> hsCache;
		std::vector<LayerDrawState> layerStates;

		Effect::EffectView effectView;

		void clear();
		bool needsRecalculation(const Score& score) const;
		void calculateDrawData(Score const& score);
		void updateLayerStates(int tick);
	};
}
