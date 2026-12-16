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
		int tick;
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
		int tick;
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

	class PreviewTempoMap
	{
		struct Section
		{
			float beat, bpm;
			double startTime;

			double timeAtBeat(float targetBeat) const;
		};
		std::vector<Section> sections;

	  public:
		PreviewTempoMap() = default;
		explicit PreviewTempoMap(const std::vector<Tempo>& tempos);
		float timeAt(int tick) const;
	};

	struct HiSpeedCacheNode
	{
		float time;
		double stm;
		float baseSpeed;
		double speedSlope;
		bool hideNotes;

		double scaledTimeAt(float songTime) const;
	};

	struct LayerHiSpeedCache
	{
		LayerHiSpeedCache(const Score& score, int layer, const PreviewTempoMap& timing);
		LayerHiSpeedCache(const Score& score, const std::vector<HiSpeedChange>& changes,
		                  const PreviewTempoMap& timing);
		const HiSpeedCacheNode& nodeAtTime(float songTime) const;
		double scaledTimeAt(float songTime) const;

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

		PreviewTempoMap timing;
		float currentTime{};
		std::vector<LayerHiSpeedCache> hsCache;
		std::vector<LayerDrawState> layerStates;

		Effect::EffectView effectView;

		void clear();
		bool needsRecalculation(const Score& score) const;
		void calculateDrawData(Score const& score);
		void updateLayerStates(int tick);
	};
}
