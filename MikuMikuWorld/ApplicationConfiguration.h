#pragma once
#include "UI.h"
#include "json.hpp"
#include "MathUtils.h"
#include "InputBinding.h"
#include <unordered_map>
#include <optional>

namespace MikuMikuWorld
{
	struct InputConfiguration
	{
		MultiInputBinding togglePlayback = { "toggle_playback",
			                                 { ImGuiKey_Space, ImGuiModFlags_None } };
		MultiInputBinding stop = { "stop", { ImGuiKey_Backspace } };
		MultiInputBinding decreaseNoteSize = { "decrease_note_size", {} };
		MultiInputBinding increaseNoteSize = { "increase_note_size", {} };
		MultiInputBinding shrinkDown = { "shrink_down", {} };
		MultiInputBinding shrinkUp = { "shrink_up", {} };
		MultiInputBinding compressSelection = { "compress_selection", {} };
		MultiInputBinding connectHolds = { "connect_holds", {} };
		MultiInputBinding splitHold = { "split_hold", {} };
		MultiInputBinding lerpHiSpeeds = { "lerp_hispeeds", {} };
		MultiInputBinding openHelp = { "help", { ImGuiKey_F1 } };
		MultiInputBinding openSettings = { "settings", { ImGuiKey_Comma, ImGuiModFlags_Ctrl } };
		MultiInputBinding deleteSelection = { "delete", { ImGuiKey_Delete } };
		MultiInputBinding copySelection = { "copy", { ImGuiKey_C, ImGuiModFlags_Ctrl } };
		MultiInputBinding cutSelection = { "cut", { ImGuiKey_X, ImGuiModFlags_Ctrl } };
		MultiInputBinding paste = { "paste", { ImGuiKey_V, ImGuiModFlags_Ctrl } };
		MultiInputBinding flipPaste = { "flip_paste",
			                            { ImGuiKey_V, ImGuiModFlags_Ctrl | ImGuiModFlags_Shift } };
		MultiInputBinding duplicate = { "duplicate", { ImGuiKey_D, ImGuiModFlags_Ctrl } };
		MultiInputBinding flipDuplicate = {
			"flip_duplicate", { ImGuiKey_D, ImGuiModFlags_Ctrl | ImGuiModFlags_Shift }
		};
		MultiInputBinding flip = { "flip", { ImGuiKey_F, ImGuiModFlags_Ctrl } };
		MultiInputBinding cancelPaste = { "cancel_paste", { ImGuiKey_Escape } };
		MultiInputBinding previousTick = { "previous_tick", { ImGuiKey_DownArrow } };
		MultiInputBinding nextTick = { "next_tick", { ImGuiKey_UpArrow } };
		MultiInputBinding create = { "new_chart", { ImGuiKey_N, ImGuiModFlags_Ctrl } };
		MultiInputBinding open = { "open", { ImGuiKey_O, ImGuiModFlags_Ctrl } };
		MultiInputBinding save = { "save", { ImGuiKey_S, ImGuiModFlags_Ctrl } };
		MultiInputBinding saveAs = { "save_as",
			                         { ImGuiKey_S, ImGuiModFlags_Ctrl | ImGuiModFlags_Shift } };
		MultiInputBinding exportScore = { "export_score", { ImGuiKey_E, ImGuiModFlags_Ctrl } };
		MultiInputBinding selectAll = { "select_all", { ImGuiKey_A, ImGuiModFlags_Ctrl } };
		MultiInputBinding undo = { "undo", { ImGuiKey_Z, ImGuiModFlags_Ctrl } };
		MultiInputBinding redo = { "redo", { ImGuiKey_Y, ImGuiModFlags_Ctrl } };
		MultiInputBinding zoomOut = { "zoom_out", {} };
		MultiInputBinding zoomIn = { "zoom_in", {} };

		MultiInputBinding timelineSelect = { "timeline_select",
			                                 { ImGuiKey_1 },
			                                 { ImGuiKey_Keypad1 } };
		MultiInputBinding timelineSelectObject = { "timeline_select_object", {} };
		MultiInputBinding timelinePickLayer = { "timeline_pick_layer", {} };
		MultiInputBinding timelineEraser = { "timeline_eraser", {} };
		MultiInputBinding timelineTap = { "timeline_tap", { ImGuiKey_2 }, { ImGuiKey_Keypad2 } };
		MultiInputBinding timelineHold = { "timeline_hold", { ImGuiKey_3 }, { ImGuiKey_Keypad3 } };
		MultiInputBinding timelineHoldMid = { "timeline_hold_step",
			                                  { ImGuiKey_4 },
			                                  { ImGuiKey_Keypad4 } };
		MultiInputBinding timelineFlick = { "timeline_flick",
			                                { ImGuiKey_5 },
			                                { ImGuiKey_Keypad5 } };
		MultiInputBinding timelineCritical = { "timeline_critical",
			                                   { ImGuiKey_6 },
			                                   { ImGuiKey_Keypad6 } };
		MultiInputBinding timelineFriction = { "timeline_trace",
			                                   { ImGuiKey_7 },
			                                   { ImGuiKey_Keypad7 } };
		MultiInputBinding timelineGuide = { "timeline_guide", {} };
		MultiInputBinding timelineDamage = { "timeline_damage", {} };
		MultiInputBinding timelineDummy = { "timeline_dummy", {} };
		MultiInputBinding timelineBpm = { "timeline_bpm", { ImGuiKey_8 }, { ImGuiKey_Keypad8 } };
		MultiInputBinding timelineTimeSignature = { "timeline_time_signature",
			                                        { ImGuiKey_9 },
			                                        { ImGuiKey_Keypad9 } };
		MultiInputBinding timelineHiSpeed = { "timeline_hi_speed",
			                                  { ImGuiKey_0 },
			                                  { ImGuiKey_Keypad0 } };
	};

	constexpr size_t maxRecentFilesEntries = 10;

	struct GalleryChartState
	{
		bool isFavorite = false;
		std::string folder = "-";
	};

	struct GalleryConfiguration
	{
		std::vector<std::string> searchPaths;
		std::vector<std::string> folders;
		std::unordered_map<std::string, GalleryChartState> charts;
		bool isSearchPathsOpen = true;
	};

	// Only these values participate in settings preview and rollback.
	struct EditorPreferences
	{
		bool vsync = true;
		BaseTheme baseTheme = static_cast<BaseTheme>(0);
		std::string language = "auto";
		int accentColor = 1;
		Color userColor = Color(0.2f, 0.2f, 0.2f, 1.0f);
		int timelineWidth = 26;
		int notesHeight = 26;
		bool matchNotesSizeToTimeline = true;
		float laneOpacity = 0.6f;
		float backgroundBrightness = 0.5f;
		bool drawBackground = true;
		std::string backgroundImage = "";
		bool useSmoothScrolling = true;
		float smoothScrollingTime = 40.0f;
		float cursorPositionThreshold = 0.5f;
		float scrollSpeedNormal = 3.0f;
		float scrollSpeedShift = 10.0f;
		bool returnToLastSelectedTickOnPause = false;
		bool followCursorInPlayback = true;
		bool drawWaveform = true;
		bool showTickInProperties = true;
		bool drawHiSpeedAutomation = true;
		float hiSpeedGraphLimit = 5.0f;
		float hiSpeedGraphBgOpacity = 0.50f;
		bool autoSaveEnabled = true;
		int autoSaveInterval = 1;
		int autoSaveMaxCount = 60;
		float masterVolume = 0.5f;
		float bgmVolume = 1.0f;
		float seVolume = 1.0f;
		int seProfileIndex = 0;
		std::vector<std::string> pinnedQuickSettings = { "masterVolume", "bgmVolume", "seVolume" };
		float pvNoteSpeed = 10.0f;
		float pvStageOpacity = 1.0f;
		float pvStageCover = 0.0f;
		bool pvSimultaneousLine = true;
		bool pvMirrorScore = false;
		bool pvHoldAnimation = true;
		float pvHoldAlpha = 0.8f;
		float pvGuideAlpha = 0.7f;
		bool pvFlickAnimation = true;
		int pvEffectsProfile = 0;
		bool pvDrawToolbar = true;
		bool pvDrawBackground = true;
		std::string pvBackgroundImage;
		float pvBackgroundBrightness = 0.5f;
		InputConfiguration input;
	};

	struct ApplicationConfiguration : EditorPreferences
	{
		std::string version;

		// session state
		Vector2 windowPos;
		Vector2 windowSize;
		Vector2 settingsPos{ -1, -1 };
		Vector2 settingsSize{};
		bool maximized;
		bool showFPS;
		bool showTools{true};
		bool showToolProperties{true};
		bool showPinnedSettings{true};
		bool resetWorkspaceRequested{};
		int division;
		float zoom;

		// settings
		bool minifyOutput;
		int defaultExportFormat;
		bool debugEnabled;
		GalleryConfiguration gallery;

		std::vector<std::string> recentFiles;

		ApplicationConfiguration();

		void removeRecentFile(const std::string& filename);
		void read(const std::string& filename);
		void write(const std::string& filename);
		void restoreDefault();

		// Renderers use the live values. File writes and irreversible operations
		// use the last applied preferences until the user accepts the preview.
		const EditorPreferences& appliedPreferences() const
		{
			return applied ? *applied : static_cast<const EditorPreferences&>(*this);
		}
		void beginPreferencesEdit() { applied.emplace(static_cast<const EditorPreferences&>(*this)); }
		void resolvePreferencesEdit(bool accept, bool close)
		{
			if (!applied) return;
			if (!accept) static_cast<EditorPreferences&>(*this) = *applied;
			else if (!close) *applied = static_cast<const EditorPreferences&>(*this);
			if (close) applied.reset();
		}

	private:
		std::optional<EditorPreferences> applied;
		bool preserveConfigFile{};
	};

	extern ApplicationConfiguration config;

	template<typename Input>
	inline auto allBindings(Input& input)
	{
		std::array list{
			&input.create,
			&input.open,
			&input.save,
			&input.saveAs,
			&input.exportScore,
			&input.undo,
			&input.redo,

			&input.cutSelection,
			&input.copySelection,
			&input.paste,
			&input.flipPaste,
			&input.duplicate,
			&input.flipDuplicate,
			&input.flip,
			&input.cancelPaste,
			&input.deleteSelection,
			&input.shrinkDown,
			&input.shrinkUp,
			&input.compressSelection,
			&input.connectHolds,
			&input.splitHold,
			&input.lerpHiSpeeds,
			&input.selectAll,

			&input.togglePlayback,
			&input.stop,
			&input.previousTick,
			&input.nextTick,
			&input.decreaseNoteSize,
			&input.increaseNoteSize,
			&input.zoomOut,
			&input.zoomIn,

			&input.timelineSelect,
			&input.timelineSelectObject,
			&input.timelinePickLayer,
			&input.timelineEraser,
			&input.timelineTap,
			&input.timelineHold,
			&input.timelineHoldMid,
			&input.timelineFlick,
			&input.timelineCritical,
			&input.timelineFriction,
			&input.timelineGuide,
			&input.timelineDamage,
			&input.timelineDummy,
			&input.timelineBpm,
			&input.timelineTimeSignature,
			&input.timelineHiSpeed,

			&input.openHelp,
			&input.openSettings,
		};
		static_assert(sizeof(InputConfiguration) == sizeof(MultiInputBinding) * std::tuple_size_v<decltype(list)>,
		              "Update the binding list when changing InputConfiguration");
		return list;
	}
}
