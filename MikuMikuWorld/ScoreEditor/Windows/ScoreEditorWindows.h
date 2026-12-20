#pragma once
#include "../../AppUpdate.h"
#include "SettingsModel.h"
#include "../../InputBinding.h"
#include "../../NotesPreset.h"
#include "ScoreEditorTimeline.h"
#include "TimeEdit.h"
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
		bool statistics{};

	  public:
		std::string pendingLoadMusicFilename{};
		bool isPendingLoadMusic{ false };
		void update(ScoreContext& context);
	};

	class ScoreNotePropertiesWindow
	{
		ImGuiID draftSelection{};
		std::string draftBeat, draftTick;
		bool editTicks{};
		TimeEdit editTime(int division, int earliest, int latest, ImGuiID selection = 0, int count = 1);

	  public:
		void update(ScoreContext& context, int currentDivision);
	};

	class ToolPalette
	{
		EditArgs defaults[static_cast<int>(TimelineMode::TimelineModeMax)]{};
		TimelineMode propertyMode{ TimelineMode::Select };
		void drawPointerProperties(SelectionOptions& options) const;

	  public:
		static constexpr const char* windowId = "###tool_palette";
		static ImGuiID dockBeside(ImGuiID timeline);
		EditArgs& current() { return defaults[static_cast<int>(propertyMode)]; }
		void activate(TimelineMode mode);
		TimelineMode draw(TimelineMode active, MultiInputBinding* const* shortcuts);
		void drawProperties(ScoreContext& context);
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
		Preferences::Page page{ Preferences::Page::Timeline };
		Preferences::Page resetTarget{ Preferences::Page::General };
		bool active{}, requestClose{}, hadKeyboardNav{}, hadNestedPopup{};
		bool draggingTitle{};
		ImVec2 titleGrab{};
		int listeningAction = -1, listeningSlot = -1;
		std::string keySearch;
		std::array<int, 4> categories{};
		const char* keyConflict = nullptr;
		int conflictAction = -1;
		bool revealBinding{};

		void updateKeyConfig(bool barVisible);
		void stopListening();
		void drawPage(ScoreContext& context, bool barVisible);
		void resolveChanges(bool apply, bool close);

	public:
		bool open = false;
		bool isBackgroundChangePending = false;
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
