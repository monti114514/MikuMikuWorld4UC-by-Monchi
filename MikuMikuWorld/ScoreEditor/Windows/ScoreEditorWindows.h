#pragma once
#include "../../AppUpdate.h"
#include "SettingsModel.h"
#include "../../InputBinding.h"
#include "../../NotesPreset.h"
#include "ScoreEditorTimeline.h"
#include "../../Stopwatch.h"

namespace MikuMikuWorld
{
	enum class DialogResult : uint8_t
	{
		None,
		Ok,
		Cancel,
		Yes,
		No,
		Retry
	};

	class ScorePropertiesWindow
	{
	  public:
		std::string pendingLoadMusicFilename{};
		bool isPendingLoadMusic{ false };
		void update(ScoreContext& context);
	};

	class ScoreNotePropertiesWindow
	{
	  public:
		void update(ScoreContext& context, int currentDivision);
	};

	class ScoreOptionsWindow
	{
	  public:
		void update(ScoreContext& context, EditArgs& edit, TimelineMode currentMode,
		            bool& backgroundChangePending);
	};

	class PresetsWindow
	{
	  private:
		ImGuiTextFilter presetFilter;
		std::string presetName{};
		std::string presetDesc{};
		bool dialogOpen = false;

		DialogResult updateCreationDialog();

	  public:
		void update(ScoreContext& context, PresetManager& presetManager);
	};

	class DebugWindow
	{
	  public:
		void update(ScoreContext& context, ScoreEditorTimeline& timeline);
	};

	class SettingsWindow
	{
		EditorPreferences draft;
		Preferences::Page page{ Preferences::Page::Timeline };
		Preferences::Page resetTarget{ Preferences::Page::General };
		bool active{}, requestClose{}, hadKeyboardNav{}, hadNestedPopup{};
		int listeningAction = -1, listeningSlot = -1;
		std::string keySearch;
		std::array<int, 4> categories{};
		const char* keyConflict = nullptr;
		int conflictAction = -1;
		bool revealBinding{};

		void updateKeyConfig(float newFooter);
		void stopListening();
		void drawPage(ScoreContext& context, float newFooter);
		void resolveChanges(ScoreContext& context, bool apply, bool close);

	public:
		bool open = false;
		bool isBackgroundChangePending = false;
		const EditorPreferences& appearance() const
		{
			return active ? draft : static_cast<const EditorPreferences&>(config);
		}
		bool interceptClose()
		{
			if (active) requestClose = true;
			return active;
		}
		void update(ScoreContext& context);
		static void drawPinned(ScoreContext& context, bool& backgroundChangePending);
	};

	class RecentFileNotFoundDialog
	{
	  public:
		std::string removeFilename;
		size_t removeIndex{ 0 };
		bool open{ false };

		DialogResult update();
		inline void close() { ImGui::CloseCurrentPopup(); }
	};

	class UnsavedChangesDialog
	{
	  public:
		bool open = false;
		inline void close()
		{
			ImGui::CloseCurrentPopup();
			open = false;
		}

		DialogResult update();
	};

	class UpdateAvailableDialog
	{
	  public:
		bool open = false;
		AppUpdate::Release release;
		inline void close()
		{
			ImGui::CloseCurrentPopup();
			open = false;
		}

		DialogResult update();
	};

	class AboutDialog
	{
	  public:
		bool open = false;
		DialogResult update();
	};

	class LayersWindow
	{
	  private:
		std::string layerName{};
		bool dialogOpen = false;
		int renameIndex = -1;

		DialogResult updateCreationDialog();

	  public:
		void update(ScoreContext& context);
	};

	class WaypointsWindow
	{
	  public:
		void update(ScoreContext& context);
	};
}
