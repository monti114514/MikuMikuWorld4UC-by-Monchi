#pragma once
#include "../../Background.h"
#include "../../Constants.h"
#include "../../ImGui/imgui_internal.h"
#include "../../Rendering/Camera.h"
#include "../../Rendering/Framebuffer.h"
#include "../../Rendering/Renderer.h"
#include "ScoreContext.h"
#include "TimelineMode.h"
#include <map>
#include <optional>
#include <set>

namespace MikuMikuWorld
{
	void scrollTimeline(ScoreContext& context, const int tick);
	enum class StepDrawType
	{
		NormalStep,
		SkipStep,
		InvisibleHold,
		InvisibleHoldCritical,
		GuideNeutral,
		GuideRed,
		GuideGreen,
		GuideBlue,
		GuideYellow,
		GuidePurple,
		GuideCyan,
		GuideBlack,
		StepDrawTypeMax
	};

	constexpr std::array<ImU32, (int)StepDrawType::StepDrawTypeMax> stepDrawOutlineColors[] = {
		0xFFAAFFAA, 0xFFFFFFAA, 0xFFCCCCCC, 0xFFCCCCCC, 0xFFCCCCCC, 0xFFCCCCCC,
		0xFFCCCCCC, 0xFFCCCCCC, 0xFFCCCCCC, 0xFFCCCCCC, 0xFFCCCCCC, 0xFFCCCCCC
	};

	constexpr std::array<ImU32, (int)StepDrawType::StepDrawTypeMax> stepDrawFillColors[] = {
		0x00FFFFFF, 0x00FFFFFF, 0xFF66B622, 0xFF15A0C9, 0xFFEDEDED, 0xFF7B73D6,
		0xFF9DD673, 0xFFD67B73, 0xFF73CED6, 0xFFCD73D6, 0xFFD6AC73, 0xFF000000
	};

	class StepDrawData
	{
	  public:
		int tick{};
		float lane{};
		float width{};
		StepDrawType type{};

		int layer = -1;

		StepDrawData() {}
		StepDrawData(int _tick, float _lane, float _width, StepDrawType _type, int layer = -1)
		    : tick{ _tick }, lane{ _lane }, width{ _width }, type{ _type }, layer{ layer }
		{
		}

		StepDrawData(const Note& n, StepDrawType _type, int layer = -1)
		    : tick{ n.tick }, lane{ n.lane }, width{ n.width }, type{ _type }, layer{ layer }
		{
		}

		inline constexpr ImU32 getFillColor() const { return stepDrawFillColors->at((int)type); }
		inline constexpr ImU32 getOutlineColor() const
		{
			return stepDrawOutlineColors->at((int)type);
		}
	};

	class ScoreEditorTimeline
	{
	  private:
		int noteCutoffX = 30;
		int noteSliceWidth = 90;
		int noteOffsetX = 5;
		int notesSliceSize = 18;
		int holdCutoffX = 33;
		int holdSliceWidth = 10;
		int holdSliceSize = 5;

		TimelineMode currentMode{ TimelineMode::Select };
		float laneOffset{};
		float maxOffset = 10000;
		float minOffset{};
		float offset{};
		float visualOffset{};
		float scrollStartY{};
		float zoom = 1.0f;

		static constexpr float unitHeight = 0.15f;
		static constexpr float scrollUnit = 50;
		static constexpr float minZoom = 0.25f;
		static constexpr float maxZoom = 1920.0f;
		static constexpr double waveformSecondsPerPixel = 0.005;
		static constexpr float noteControlWidth = 12;

		static constexpr float minPlaybackSpeed = 0.25f;
		static constexpr float maxPlaybackSpeed = 1.00f;

		int hoverLane{};
		int hoverTick{};
		id_t hoveringNote{-1};
		id_t holdingNote{};
		int holdLane{};
		int holdTick{};
		int lastSelectedTick{};
		int division = 8;
		SnapMode snapMode = SnapMode::Relative;

		bool mouseInTimeline{ false };
		bool isHoveringNote{ false };
		bool isHoldingNote{ false };
		bool isMovingNote{ false };
		bool insertingHold{ false };
		bool insertingFever{ false };
		int feverDragStartTick{ -1 };
		int feverDragEndTick{ -1 };
		enum class AudioDragMode : uint8_t
		{
			None,
			Move,
			RangeSelect,
			TrimStart,
			TrimEnd,
			FadeIn,
			FadeOut
		};
		AudioDragMode audioDragMode{ AudioDragMode::None };
		id_t draggingAudioClip{ static_cast<id_t>(-1) };
		AudioClip audioDragStartClip{};
		Score audioDragStartScore{};
		float audioDragStartTimelineMs{};
		id_t audioRangeClip{ static_cast<id_t>(-1) };
		float audioRangeStartMs{};
		float audioRangeEndMs{};
		id_t audioContextMenuClip{ static_cast<id_t>(-1) };
		bool audioContextMenuHasRange{ false };
		float audioContextMenuRangeStartMs{};
		float audioContextMenuRangeEndMs{};
		bool suppressTimelineContextMenu{ false };

		float time{};
		float timeLastFrame{};
		float playStartTime{};
		float songPos{};
		float songPosLastFrame{};
		float playbackSpeed{ 1.0f };
		bool playing{ false };

		Camera camera;
		std::unique_ptr<Framebuffer> framebuffer;
		ImVec2 size;
		ImVec2 position;
		ImVec2 prevPos;
		ImVec2 prevSize;
		ImRect boundaries;

		ImVec2 ctrlMousePos;
		ImVec2 mousePos;
		struct ObjectHit
		{
			ChartObject object;
			ImRect rect;
		};
		std::vector<ObjectHit> hits;
		std::vector<ChartObject> candidates;
		std::optional<ChartObject> pendingSingle;
		std::optional<id_t> menuNote;
		std::vector<ImVec2> selectionPath;
		std::set<ChartObject> stroke;
		std::vector<ImRect> highlights;
		SelectionMode gestureMode{};
		bool erasing{};
		bool brushInside{};
		ImVec2 lastBrush{};
		id_t draggingNodeID{-1};
		bool nodeWasDragged{};
		Score prevScoreForDrag;
		float dragAccumulatedSpeed{};
		void updatePointer(ScoreContext& context, EditArgs& edit);
		void drawPointerOverlay(const ScoreContext& context);
		void pressObject(ScoreContext& context, ChartObject item, SelectionMode mode, bool allowDrag);
		void cancelGesture();
		void matchMenu(ScoreContext& context);
		bool isHoldingMetaEvent{ false };
		bool isMovingMetaEvent{ false };
		SelectedMetaEvent holdingMetaEvent{};
		std::set<SelectedMetaEvent> metaEventDragSelection;
		Score metaEventDragStartScore;
		int metaEventDragStartTick{};
		int metaEventDragStartMeasure{};

		Score prevUpdateScore;

		struct InputNotes
		{
			Note tap;
			Note holdStart;
			Note holdEnd;
			Note holdStep;
			Note damage;
		} inputNotes{ Note(NoteType::Tap), Note(NoteType::Hold), Note(NoteType::HoldEnd),
			          Note(NoteType::HoldMid), Note(NoteType::Damage) };

		struct NoteTransform
		{
			int tick{};

			float lane{}, width{};

			static NoteTransform fromNote(const Note& note)
			{
				return NoteTransform{ note.tick, note.lane, note.width };
			}

			bool isSame(const Note& note) const
			{
				return tick == note.tick && lane == note.lane && width == note.width;
			}

		} noteTransformOrigin;

		std::vector<StepDrawData> drawSteps;
		std::unordered_set<std::string> playingNoteSounds;
		struct TimedNote
		{
			float time;
			id_t id;
		};
		std::vector<TimedNote> soundSchedule;
		uint64_t soundRevision{};
		void rebuildSoundSchedule(const ScoreContext& context);
		static constexpr float audioOffsetCorrection = 0.02f;
		static constexpr float audioLookAhead = 0.05f;

		void updateScrollbar();
		void updateScrollingPosition();
		ImRect getFeverDisplayRect(const ScoreContext& context) const;
		ImRect getHiSpeedDisplayRect(const ScoreContext& context) const;
		bool isMouseInFeverDisplayLane(const ScoreContext& context) const;
		int getSnapStepTicks() const;
		void drawLeftMetaEventClusters(ScoreContext& context);
		void openMetaEventEditor(ScoreContext& context, const SelectedMetaEvent& event);
		void updateMetaEventDrag(ScoreContext& context);

		void drawWaveform(ScoreContext& context);
		void drawAudioTrack(ScoreContext& context);
		void drawAudioClipWaveform(ScoreContext& context, const AudioClip& clip, const ImRect& rect,
		                           ImU32 leftColor, ImU32 rightColor);
		void updateAudioTrackEditing(ScoreContext& context);
		ImRect getAudioClipRect(ScoreContext& context, const AudioClip& clip) const;
		float getMouseTimelineMs(const ScoreContext& context, bool snap) const;
		float getTimelineMsAtScreenY(const ScoreContext& context, float screenY) const;
		float getScreenYFromTimelineMs(const ScoreContext& context, float timelineMs) const;
		float snapTimelineMs(const ScoreContext& context, float timelineMs, bool roundDown) const;
		bool hasAudioRangeSelection(id_t clipId) const;
		bool splitAudioClipAt(ScoreContext& context, id_t clipId, float timelineMs);
		bool splitAudioClipRange(ScoreContext& context, id_t clipId, float startMs, float endMs);
		bool cutAudioClipRange(ScoreContext& context, id_t clipId, float startMs, float endMs);
		void drawHiSpeedGraph(ScoreContext& context);

		void drawHoldCurve(const Note& n1, const Note& n2, EaseType ease, bool isGuide,
		                   bool isDummy, Renderer* renderer, const Color& tint,
		                   const int offsetTick = 0, const int offsetLane = 0,
		                   const float startAlpha = 1, const float endAlpha = 1,
		                   const GuideColor guideColor = GuideColor::Green,
		                   const int selectedLayer = -1);
		void drawHoldNote(const std::unordered_map<id_t, Note>& notes, const HoldNote& note,
		                  Renderer* renderer, const Color& tint, const int selectedLayer = -1,
		                  const int offsetTicks = 0, const int offsetLane = 0);
		void drawHoldMid(Note& note, HoldStepType type, Renderer* renderer, const Color& tint,
		                 const bool selectedLayer = true);
		void drawOutline(const StepDrawData& data, const int selectedLayer = -1);
		void drawFlickArrow(const Note& note, Renderer* renderer, const Color& tint,
		                    const int offsetTick = 0, const int offsetLane = 0,
		                    const bool selectedLayer = true);
		void drawDummyCrossMark(const Note& note, Renderer* renderer, const Color& tint,
		                        const int offsetTick = 0, const int offsetLane = 0,
		                        const bool selectedLayer = true);

		void drawNote(const Note& note, Renderer* renderer, const Color& tint,
		              const int offsetTick = 0, const int offsetLane = 0,
		              const bool selectedLayer = true);
		void drawCcNote(const Note& note, Renderer* renderer, const Color& tint,
		                const int offsetTick = 0, const int offsetLane = 0,
		                const bool selectedLayer = true);
		bool noteControl(ScoreContext& context, const Note& note, const ImVec2& pos,
		                 const ImVec2& sz, const char* id, ImGuiMouseCursor cursor);
		bool bpmControl(const ScoreContext& context, const Tempo& tempo);
		bool bpmControl(const ScoreContext& context, float bpm, int tick, bool enabled);
		bool timeSignatureControl(const ScoreContext& context, int numerator, int denominator,
		                          int tick, bool enabled);
		bool skillControl(const ScoreContext& context, const SkillTrigger& skill);
		bool skillControl(const ScoreContext& context, int tick, SkillEffect effect, int level,
		                  bool enabled);
		bool skillControl(const ScoreContext& context, int tick, bool enabled);
		bool feverControl(ScoreContext& context, const Fever& fever);
		bool feverRangeControl(ScoreContext& context, int startTick, int endTick,
		                       bool enabled);
		bool feverControl(ScoreContext& context, int tick, bool start, bool enabled);
		bool hiSpeedControl(const ScoreContext& context, const HiSpeedChange& hiSpeed);
		bool hiSpeedControl(const ScoreContext& context, int tick, float speed, int layer,
		                    float skip, HiSpeedEaseType ease, bool hideNotes,
		                    bool selected = false, ImRect* hitRect = nullptr);
		bool waypointControl(const ScoreContext& context, const Waypoint& waypoint);
		bool waypointControl(const ScoreContext& context, std::string name, int tick);

		void drawInputNote(Renderer* renderer);
		void previewInput(const ScoreContext& context, EditArgs& edit, Renderer* renderer);
		int clickLengthTicks(const EditArgs& edit) const;
		void previewFeverInput(ScoreContext& context, int lengthTicks);
		void previewPaste(ScoreContext& context, Renderer* renderer);
		void executeInput(ScoreContext& context, EditArgs& edit);
		void updateFeverInsertion(ScoreContext& context, const EditArgs& edit);
		void commitFeverInsertion(ScoreContext& context, int lengthTicks);
		void eventEditor(ScoreContext& context);

		void insertNote(ScoreContext& context, EditArgs& edit);
		void insertHold(ScoreContext& context, EditArgs& edit);
		void insertHoldStep(ScoreContext& context, EditArgs& edit, int holdId);
		void insertEvent(ScoreContext& context, EditArgs& edit);
		void insertDamage(ScoreContext& context, EditArgs& edit);

		void updateNoteSE(ScoreContext& context);

		void contextMenu(ScoreContext& context);

	  public:
		float laneWidth = 26;
		float notesHeight = 28;
		bool drawHoldStepOutlines = true;
		Background background;

		struct EventEditParams
		{
			EventType type = EventType::None;
			id_t editId = static_cast<id_t>(-1);

			float editBpm = 120.0f;
			int editTimeSignatureNumerator = 4;
			int editTimeSignatureDenominator = 4;

			float editHiSpeed = 1.0f;
			float editHiSpeedSkip = 0.0f;
			HiSpeedEaseType editHiSpeedEase = HiSpeedEaseType::None;
			bool editHiSpeedHideNote = false;

			SkillEffect editSkillEffect = SkillEffect::Score;
			int editSkillLevel = 1;

			int editFeverStartTick = -1;
			int editFeverEndTick = -1;

			std::string editName = "";
		} eventEdit{};

		int snapTickFromPos(double posY) const;
		int positionToTick(double pos) const;
		float tickToPosition(int tick) const;
		float getNoteYPosFromTick(int tick) const;

		int laneFromCenterPosition(const ScoreContext& context, int lane, int width);
		float positionToLane(float pos) const;
		float laneToPosition(float lane) const;

		const inline float getTimelineStartX() const { return position.x + laneOffset; }
		const inline float getTimelineEndX() const
		{
			return getTimelineStartX() + (laneWidth * 12);
		}
		const inline float getTimelineStartX(const ScoreContext& context) const
		{
			return getTimelineStartX() - (laneWidth * context.workingData.laneExtension);
		}
		const inline float getTimelineEndX(const ScoreContext& context) const
		{
			return getTimelineEndX() + (laneWidth * context.workingData.laneExtension);
		}

		constexpr inline float getZoom() const { return zoom; }
		void setZoom(float zoom);

		constexpr inline int getDivision() const { return division; }
		void setDivision(int div) { division = std::clamp(div, 4, 1920); }

		constexpr inline bool isMouseInTimeline() const { return mouseInTimeline; }
		bool isNoteVisible(const Note& note, int offsetTicks = 0) const;

		int findClosestHold(ScoreContext& context, int lane, int tick);
		bool isMouseInHoldPath(const Note& n1, const Note& n2, EaseType ease, float x, float y);
		constexpr inline bool isPlaying() const { return playing; }
		void setPlaying(ScoreContext& context, bool state);
		void stop(ScoreContext& context);
		void calculateMaxOffsetFromScore(const Score& score);

		void update(ScoreContext& context, EditArgs& edit, Renderer* renderer);
		void updateNotes(ScoreContext& context, EditArgs& edit, Renderer* renderer);
		void updateNote(ScoreContext& context, EditArgs& edit, Note& note);
		void updateInputNotes(const ScoreContext& context, EditArgs& edit);
		void debug(ScoreContext& context);

		void previousTick(ScoreContext& context);
		void nextTick(ScoreContext& context);
		int roundTickDown(int tick, int division) const;
		void focusCursor(ScoreContext& context, Direction direction);

		constexpr inline TimelineMode getMode() const { return currentMode; }
		void changeMode(TimelineMode mode, EditArgs& edit);

		constexpr inline float getPlaybackSpeed() const { return playbackSpeed; }
		void setPlaybackSpeed(ScoreContext& context, float speed);

		void scrollTimeline(ScoreContext& context, const int tick);

		ScoreEditorTimeline();
	};
}
