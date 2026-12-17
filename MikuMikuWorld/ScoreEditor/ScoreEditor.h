#pragma once
#include "../Gallery/ChartGalleryWindow.h"
#include "ScoreEditorWindows.h"
#include "../Score/Serialization/ScoreSerializeWindow.h"
#include "ScorePreview.h"
#include <future>

namespace MikuMikuWorld
{
	class ScoreEditor
	{
	  private:
		ScoreContext context{};
		EditArgs edit{};
		std::unique_ptr<Renderer> renderer;
		PresetManager presetManager;

		ScoreEditorTimeline timeline{};
		ScorePreviewWindow previewWindow{};
		ScorePropertiesWindow propertiesWindow{};
		ScoreNotePropertiesWindow notePropertiesWindow{};
		ScoreOptionsWindow optionsWindow{};
		PresetsWindow presetsWindow{};
		DebugWindow debugWindow{};
		LayersWindow layersWindow{};
		WaypointsWindow waypointsWindow{};
		SettingsWindow settingsWindow{};
		ChartGalleryWindow galleryWindow;
		RecentFileNotFoundDialog recentFileNotFoundDialog{};
		AboutDialog aboutDialog{};
		UpdateAvailableDialog updateAvailableDialog{};
		ScoreSerializeWindow serializeWindow{};

		Stopwatch autoSaveTimer;
		std::string autoSavePath;
		// Imported charts have a source path even when they need Save As.
		std::string openedScorePath;
		bool showImGuiDemoWindow;

		bool save(std::string filename, const std::string& requestedPath);
		void openRecentScore(const std::string& filename);
		struct Commands;
		void changeTimelineMode(TimelineMode mode);
		void restoreScoreHistory(bool undo);

		std::future<AppUpdate::Release> updateCheck;
		bool updateRequested{};

	  public:
		ScoreEditor();

		void update();

		void create();
		void open();
		void loadScore(std::string filename, const std::string& music = {});
		void loadMusic(std::string filename);
		void recordOpenedScore(const std::string& entry);
		void exportScore();
		bool saveAs();
		bool trySave(std::string);
		void autoSave();

		void drawMenubar();
		void drawToolbar();
		void help();

		void straightenHold3D();

		inline void loadPresets(std::string path) { presetManager.loadPresets(path); }
		inline void savePresets(std::string path) { presetManager.savePresets(path); }

		void writeSettings();
		const EditorPreferences& appearance() const { return settingsWindow.appearance(); }
		bool closeSettings() { return settingsWindow.interceptClose(); }
		void cancelPendingUpdate() { updateRequested = false; }
		void launchPendingUpdate();
		void uninitialize();
		inline std::string_view getWorkingFilename() const { return context.workingData.filename; }
		bool isUpToDate() const { return context.history.isSaved(); }
	};
}
