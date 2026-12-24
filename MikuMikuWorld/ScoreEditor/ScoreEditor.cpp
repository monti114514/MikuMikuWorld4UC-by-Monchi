#include <corecrt_math.h>
#include "../Application.h"
#include "EditorCommand.h"
#include "Inspector.h"
#include "NotePropertyControls.h"
#include "../ApplicationConfiguration.h"
#include "../Audio/Sound.h"
#include "../AudioTrackUtils.h"
#include "../Constants.h"
#include "../File.h"
#include "../IO.h"
#include "../Rendering/Texture.h"
#include "../Score/Serialization/SUS.h"
#include "../Score/Serialization/NativeScoreSerializer.h"
#include "../Score/Serialization/AutoSave.h"
#include "../UI.h"
#include "../Utilities.h"
#include "PreviewEngine.h"
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <Windows.h>
#include <shobjidl.h>
#include <commctrl.h>
#pragma comment(lib, "comctl32.lib")
#include <filesystem>
#include <fstream>
#include <unordered_map>

namespace MikuMikuWorld
{
	static MultiInputBinding* timelineModeBindings[] = {
		&config.input.timelineSelect,   &config.input.timelineSelectObject,
		&config.input.timelinePickLayer, &config.input.timelineEraser,
		&config.input.timelineTap,
		&config.input.timelineHold,     &config.input.timelineHoldMid,
		&config.input.timelineFlick,    &config.input.timelineCritical,
		&config.input.timelineFriction, &config.input.timelineGuide,
		&config.input.timelineDamage,   &config.input.timelineDummy,
		&config.input.timelineBpm,      &config.input.timelineTimeSignature,
		&config.input.timelineHiSpeed,  nullptr,
		nullptr,
	};
	static_assert(std::size(timelineModeBindings) == std::size(timelineModes));

	void ScoreEditor::restoreScoreHistory(bool undo)
	{
		if (undo ? !context.history.hasUndo() : !context.history.hasRedo())
			return;

		const AudioTrack previousTrack = context.score.audioTrack;
		const auto previousFile = context.workingData.musicFilename;
		const float previousOffset = context.workingData.musicOffset;
		const bool wasEdited = AudioTrackUtils::hasAudioTrackEdits(context.score);
		if (undo)
			context.undo();
		else
			context.redo();

		if (previousFile != context.workingData.musicFilename)
			loadMusic(context.workingData.musicFilename);
		else if (previousOffset != context.workingData.musicOffset ||
		    !AudioTrackUtils::samePlaybackAudio(previousTrack, context.score.audioTrack) ||
		    wasEdited != AudioTrackUtils::hasAudioTrackEdits(context.score))
		{
			Result result = AudioTrackUtils::refreshPlaybackAudio(context);
			if (!result.isOk())
				IO::messageBox(APP_NAME, result.getMessage(), IO::MessageBoxButtons::Ok,
				               IO::MessageBoxIcon::Warning);
		}
	}

	bool modeRequiresNotesTarget(TimelineMode mode)
	{
		switch (mode)
		{
		case TimelineMode::SelectObject:
		case TimelineMode::PickLayer:
		case TimelineMode::Eraser:
		case TimelineMode::InsertTap:
		case TimelineMode::InsertLong:
		case TimelineMode::InsertLongMid:
		case TimelineMode::InsertFlick:
		case TimelineMode::MakeCritical:
		case TimelineMode::MakeFriction:
		case TimelineMode::InsertGuide:
		case TimelineMode::InsertDamage:
		case TimelineMode::MakeDummy:
		case TimelineMode::InsertHiSpeed:
			return true;
		default:
			return false;
		}
	}

	std::string getLowerExtension(const std::string& filename)
	{
		std::string extension = IO::File::getFileExtension(filename);
		std::transform(extension.begin(), extension.end(), extension.begin(),
		               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return extension;
	}

	std::string replaceExtension(std::string filename, const char* extension)
	{
		const size_t slash = filename.find_last_of("\\/");
		const size_t dot = filename.find_last_of('.');
		if (dot != std::string::npos && (slash == std::string::npos || dot > slash))
			filename.erase(dot);
		filename += extension;
		return filename;
	}

	const char* getNativeExtensionForFilter(uint32_t filterIndex)
	{
		switch (filterIndex)
		{
		case 1:
			return UC_MMWS_EXTENSION;
		case 2:
			return CC_MMWS_EXTENSION;
		case 3:
			return MMWS_EXTENSION;
		default:
			return MCH_MMWS_EXTENSION;
		}
	}

	std::string ensureNativeSaveExtension(const std::string& filename, uint32_t filterIndex)
	{
		const std::string extension = getLowerExtension(filename);
		if (extension == MCH_MMWS_EXTENSION || extension == UC_MMWS_EXTENSION ||
		    extension == CC_MMWS_EXTENSION || extension == MMWS_EXTENSION)
			return filename;

		return filename + getNativeExtensionForFilter(filterIndex);
	}

	NativeScoreFormat getNativeFormatForFilename(const std::string& filename)
	{
		return getLowerExtension(filename) == UC_MMWS_EXTENSION ? NativeScoreFormat::UntitledCharts
		                                                        : NativeScoreFormat::Monchi;
	}

	enum class SaveChoice { KeepAll, Compatible, Cancel };

	SaveChoice chooseSaveFormat()
	{
		const auto title = IO::mbToWideStr(getString("save_compat_title"));
		const auto detail = IO::mbToWideStr(getString("save_compat_detail"));
		const auto native = IO::mbToWideStr(getString("save_native_full"));
		const auto compatible = IO::mbToWideStr(getString("save_uc_lossy"));
		const auto cancel = IO::mbToWideStr(getString("cancel"));
		const TASKDIALOG_BUTTON choices[] = {
			{ IDYES, native.c_str() }, { IDNO, compatible.c_str() }, { IDCANCEL, cancel.c_str() }
		};
		TASKDIALOGCONFIG dialog{};
		dialog.cbSize = sizeof(dialog);
		dialog.hwndParent = static_cast<HWND>(Application::windowState.windowHandle);
		dialog.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
		dialog.pszMainIcon = TD_WARNING_ICON;
		dialog.pszMainInstruction = title.c_str();
		dialog.pszContent = detail.c_str();
		dialog.cButtons = ARRAYSIZE(choices);
		dialog.pButtons = choices;
		dialog.nDefaultButton = IDYES;
		int choice = IDCANCEL;
		if (FAILED(TaskDialogIndirect(&dialog, &choice, nullptr, nullptr)))
		{
			IO::messageBox(APP_NAME, getString("save_compat_detail"), IO::MessageBoxButtons::Ok,
			               IO::MessageBoxIcon::Warning, dialog.hwndParent);
			return SaveChoice::Cancel;
		}
		if (choice == IDYES) return SaveChoice::KeepAll;
		if (choice == IDNO) return SaveChoice::Compatible;
		return SaveChoice::Cancel;
	}


	ScoreEditor::ScoreEditor()
	{
		renderer = std::make_unique<Renderer>();

		context.audio.initializeAudioEngine();
		context.audio.setMasterVolume(config.masterVolume);
		context.audio.setMusicVolume(config.bgmVolume);
		context.audio.setSoundEffectsVolume(config.seVolume);
		context.audio.loadSoundEffects();
		context.audio.setSoundEffectsProfileIndex(config.seProfileIndex);
		previewWindow.loadNoteEffects(context.scorePreviewDrawData.effectView);

		timeline.setDivision(config.division);
		timeline.setZoom(config.zoom);

		autoSavePath = Application::getAppDir() + "auto_save";
		autoSaveTimer.reset();

		if (!Application::windowState.afterUpdate)
			updateCheck = std::async(std::launch::async, AppUpdate::check);
	}

	void ScoreEditor::launchPendingUpdate()
	{
		if (!updateRequested) return;
		const bool japanese = config.language == "ja" ||
		                      (config.language == "auto" && Utilities::getSystemLocale() == "ja");
		if (!AppUpdate::launch(updateAvailableDialog.release, japanese))
			IO::messageBox(APP_NAME, getString("update_launch_failed"), IO::MessageBoxButtons::Ok,
			               IO::MessageBoxIcon::Error, Application::windowState.windowHandle);
	}

	void ScoreEditor::writeSettings()
	{
		config.masterVolume = context.audio.getMasterVolume();
		config.bgmVolume = context.audio.getMusicVolume();
		config.seVolume = context.audio.getSoundEffectsVolume();

		config.division = timeline.getDivision();
		config.zoom = timeline.getZoom();
	}

	void ScoreEditor::uninitialize()
	{
		context.audio.uninitializeAudioEngine();
	}

	struct ScoreEditor::Commands
	{
		using Command = EditorCommand<ScoreEditor>;
		inline static const Command create{ "new", config.input.create, [](ScoreEditor&) {
			Application::windowState.resetting = true;
		} };
		inline static const Command open{ "open", config.input.open, [](ScoreEditor&) {
			Application::windowState.resetting = true;
			Application::windowState.shouldPickScore = true;
		} };
		inline static const Command save{ "save", config.input.save, [](ScoreEditor& e) {
			e.trySave(e.context.workingData.filename);
		} };
		inline static const Command saveAs{ "save_as", config.input.saveAs, [](ScoreEditor& e) { e.saveAs(); } };
		inline static const Command exportScore{ "export_score", config.input.exportScore, [](ScoreEditor& e) { e.exportScore(); } };
		inline static const Command settings{ "settings", config.input.openSettings, [](ScoreEditor& e) { e.settingsWindow.open = true; } };
		inline static const Command help{ "help", config.input.openHelp, [](ScoreEditor& e) { e.help(); } };
		inline static const Command undo{ "undo", config.input.undo, [](ScoreEditor& e) { e.restoreScoreHistory(true); },
		                                  [](const ScoreEditor& e) { return e.context.history.hasUndo(); } };
		inline static const Command redo{ "redo", config.input.redo, [](ScoreEditor& e) { e.restoreScoreHistory(false); },
		                                  [](const ScoreEditor& e) { return e.context.history.hasRedo(); } };
		inline static const Command playback{ "toggle_playback", config.input.togglePlayback, [](ScoreEditor& e) {
			e.timeline.setPlaying(e.context, !e.timeline.isPlaying());
		} };
		inline static const Command stop{ "stop", config.input.stop, [](ScoreEditor& e) { e.timeline.stop(e.context); } };
		inline static const Command previous{ "previous_tick", config.input.previousTick,
			[](ScoreEditor& e) { e.timeline.previousTick(e.context); },
			[](const ScoreEditor& e) { return e.context.currentTick > 0 && !e.timeline.isPlaying(); } };
		inline static const Command next{ "next_tick", config.input.nextTick,
			[](ScoreEditor& e) { e.timeline.nextTick(e.context); },
			[](const ScoreEditor& e) { return !e.timeline.isPlaying(); } };
	};

	void ScoreEditor::changeTimelineMode(TimelineMode mode)
	{
		if (modeRequiresNotesTarget(mode))
		{
			context.timelineEditTarget = TimelineEditTarget::Notes;
			context.selectedAudioClip = static_cast<id_t>(-1);
		}
		context.selection.acrossLayers = mode == TimelineMode::SelectObject;
		tools.activate(mode);
		timeline.changeMode(mode, tools.current());
	}

	void ScoreEditor::update()
	{
		context.history.finishInactiveEdit(ImGui::GetActiveID());

		galleryWindow.update(openedScorePath);

		if (galleryWindow.pendingCreateNew) {
			Application::windowState.resetting = true;
			galleryWindow.pendingCreateNew = false;
		}

		if (!galleryWindow.pendingLoadScore.empty()) {
			openRecentScore(galleryWindow.pendingLoadScore);
			galleryWindow.pendingLoadScore.clear();
			galleryWindow.open = false;
		}

		if (galleryWindow.open) return;


		drawMenubar();
		drawToolbar();
		if (config.showTools)
		{
			const auto requested = tools.draw(timeline.getMode(), timelineModeBindings);
			if (requested != TimelineMode::TimelineModeMax)
				changeTimelineMode(requested);
		}

		if (!ImGui::GetIO().WantCaptureKeyboard)
		{
			for (const auto* command : { &Commands::create, &Commands::open, &Commands::settings, &Commands::help,
			                             &Commands::save, &Commands::saveAs, &Commands::exportScore,
			                             &Commands::playback, &Commands::stop })
				command->shortcut(*this);
			Commands::previous.shortcut(*this, true);
			Commands::next.shortcut(*this, true);
			for (const auto* command : { &ChartCommands::selectAll, &ChartCommands::erase, &ChartCommands::cut,
			                             &ChartCommands::copy, &ChartCommands::paste, &ChartCommands::flipPaste })
				command->shortcut(context);
			if (ImGui::IsAnyPressed(config.input.cancelPaste))
				context.cancelPaste();
			ChartCommands::duplicate.shortcut(context);
			ChartCommands::flipDuplicate.shortcut(context);
			ChartCommands::flip.shortcut(context);
			Commands::undo.shortcut(*this);
			Commands::redo.shortcut(*this);
			if (ImGui::IsAnyPressed(config.input.zoomOut, true))
				timeline.setZoom(timeline.getZoom() - 0.25f);
			if (ImGui::IsAnyPressed(config.input.zoomIn, true))
				timeline.setZoom(timeline.getZoom() + 0.25f);
			if (ImGui::IsAnyPressed(config.input.decreaseNoteSize, true))
				tools.current().noteWidth = std::max(MIN_NOTE_WIDTH, tools.current().noteWidth - 1);
			if (ImGui::IsAnyPressed(config.input.increaseNoteSize, true))
				tools.current().noteWidth = std::min(MAX_NOTE_WIDTH, tools.current().noteWidth + 1);
			if (ImGui::IsAnyPressed(config.input.shrinkDown))
				context.shrinkSelection(Direction::Down);
			if (ImGui::IsAnyPressed(config.input.shrinkUp))
				context.shrinkSelection(Direction::Up);
			if (ImGui::IsAnyPressed(config.input.compressSelection))
				context.compressSelection();
			if (ImGui::IsAnyPressed(config.input.connectHolds))
				context.connectHoldsInSelection();
			if (ImGui::IsAnyPressed(config.input.splitHold))
				context.splitHoldInSelection();
			if (ImGui::IsAnyPressed(config.input.lerpHiSpeeds))
				context.lerpHiSpeeds(timeline.getDivision(), EaseType::Linear);

			for (int i = 0; i < (int)TimelineMode::TimelineModeMax; ++i)
				if (timelineModeBindings[i] && ImGui::IsAnyPressed(*timelineModeBindings[i]))
					changeTimelineMode(static_cast<TimelineMode>(i));
		}

		settingsWindow.update(context);
		timeline.laneWidth = config.timelineWidth;
		timeline.notesHeight =
		    config.matchNotesSizeToTimeline ? config.timelineWidth : config.notesHeight;

		if (config.backgroundBrightness != timeline.background.getBrightness())
			timeline.background.setBrightness(config.backgroundBrightness);

		if (settingsWindow.isBackgroundChangePending)
		{
			static const std::string defaultBackgroundPath =
			    Application::getAppDir() + "res\\textures\\default.png";
			timeline.background.load(config.backgroundImage.empty() ? defaultBackgroundPath
			                                                        : config.backgroundImage);
			settingsWindow.isBackgroundChangePending = false;
		}

		if (config.seProfileIndex != context.audio.getSoundEffectsProfileIndex())
		{
			context.audio.stopSoundEffects(false);
			context.audio.setSoundEffectsProfileIndex(config.seProfileIndex);
		}

		if (propertiesWindow.isPendingLoadMusic)
		{
			loadMusic(propertiesWindow.pendingLoadMusicFilename);
			propertiesWindow.pendingLoadMusicFilename.clear();
			propertiesWindow.isPendingLoadMusic = false;
		}

		const auto& applied = config.appliedPreferences();
		if (applied.autoSaveEnabled && autoSaveTimer.elapsedMinutes() >= applied.autoSaveInterval)
		{
			autoSave();
			autoSaveTimer.reset();
		}

		if (recentFileNotFoundDialog.update() == DialogResult::Yes)
		{
			if (isArrayIndexInBounds(recentFileNotFoundDialog.removeIndex, config.recentFiles))
				config.recentFiles.erase(config.recentFiles.begin() +
				                         recentFileNotFoundDialog.removeIndex);
		}

		aboutDialog.update();
		serializeWindow.update(*this, context, timeline);
		if (updateCheck.valid() && updateCheck.wait_for(std::chrono::seconds(0)) == std::future_status::ready &&
		    !serializeWindow.isBusy() && !Application::windowState.closing && !Application::windowState.resetting &&
		    !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
		{
			updateAvailableDialog.release = updateCheck.get();
			updateAvailableDialog.open = !updateAvailableDialog.release.tag.empty();
		}
		if (updateAvailableDialog.update() == DialogResult::Yes)
		{
			updateRequested = true;
			Application::windowState.closing = true;
		}

		ImGui::PushStyleColor(ImGuiCol_WindowBg, Inspector::Layout::body());
		ImGui::PushStyleColor(ImGuiCol_FrameBg, Inspector::Layout::tone(IM_COL32(245,245,245,255), IM_COL32(25,25,25,255)));
		ImGui::Begin(IMGUI_TITLE(ICON_FA_MUSIC, "notes_timeline"), NULL,
		             ImGuiWindowFlags_Static | ImGuiWindowFlags_NoScrollbar |
		                 ImGuiWindowFlags_NoScrollWithMouse);
		timeline.update(context, tools.current(), renderer.get());
		ImGui::End();

		// Let the preview fill the pane without changing the overlay controls' padding.
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{});
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
		const bool previewVisible = ImGui::Begin(IMGUI_TITLE(ICON_FA_DESKTOP, "score_preview"), nullptr,
		    ImGuiWindowFlags_Static | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		ImGui::PopStyleVar(2);
		if (previewVisible)
		{
			previewWindow.update(context, renderer.get());
			previewWindow.updateUI(timeline, context);
		}
		ImGui::End();

		if (config.debugEnabled)
		{
			debugWindow.update(context, timeline);
		}

		{
			Inspector::Style style;
			if (style.begin(IMGUI_TITLE(ICON_FA_FILE_ALT, "chart_properties")))
				propertiesWindow.update(context);
			ImGui::End();

			{
				NoteUI::Window notes(style);
				if (notes.visible) notePropertiesWindow.update(context, timeline.getDivision());
			}

			// Use the tab's hover action and Window menu instead of a second close
			// button permanently occupying the right edge of the dock.
			ImGuiWindowClass inspectorClass;
			inspectorClass.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoCloseButton;
			if (config.showToolProperties)
			{
				ImGui::SetNextWindowClass(&inspectorClass);
				// Keep the old window ID so saved layouts retain their placement dock.
				const auto title = IO::formatString("%s %s###quick_settings", ICON_FA_SLIDERS_H, getString("tool_properties"));
				if (style.begin(title.c_str(), &config.showToolProperties))
					tools.drawProperties(context);
				ImGui::End();
			}
			if (config.showPinnedSettings)
			{
				ImGui::SetNextWindowClass(&inspectorClass);
				if (style.begin(IMGUI_TITLE(ICON_FA_THUMBTACK, "pinned_settings"), &config.showPinnedSettings))
					SettingsWindow::drawPinned(context, settingsWindow.isBackgroundChangePending);
				ImGui::End();
			}
		}

		if (ImGui::Begin(IMGUI_TITLE(ICON_FA_DRAFTING_COMPASS, "presets"), NULL,
		                 ImGuiWindowFlags_Static))
		{
			presetsWindow.update(context, presetManager);
		}
		ImGui::End();

		if (ImGui::Begin(IMGUI_TITLE(ICON_FA_LAYER_GROUP, "layers"), NULL, ImGuiWindowFlags_Static))
		{
			layersWindow.update(context);
		}
		ImGui::End();

		if (ImGui::Begin(IMGUI_TITLE(ICON_FA_LOCATION_ARROW, "waypoints"), NULL,
		                 ImGuiWindowFlags_Static))
		{
			waypointsWindow.update(context);
		}
		ImGui::End();
		ImGui::PopStyleColor(2);

		#ifdef DEBUG
			if (showImGuiDemoWindow)
				ImGui::ShowDemoWindow(&showImGuiDemoWindow);
		#endif
	}

	void ScoreEditor::openRecentScore(const std::string& filename)
	{
		// Re-selecting the chart in the gallery should preserve edits and history.
		if (IO::File::sameFile(filename, openedScorePath))
			return;

		Application::windowState.shouldPickScore = false;
		Application::pendingLoadScoreFile = filename;
		Application::windowState.resetting = true;
	}

	void ScoreEditor::recordOpenedScore(const std::string& entry)
	{
		openedScorePath = entry;
		if (entry.empty())
			return;
		const auto normalizedEntry = IO::File::normalizedPath(entry);
		const size_t filenamePos = normalizedEntry.find_last_of('/');
		const std::string filename =
		    filenamePos == std::string::npos ? normalizedEntry : normalizedEntry.substr(filenamePos + 1);

		if (normalizedEntry.find("/auto_save/") != std::string::npos ||
		    filename.rfind("auto_save_", 0) == 0)
			return;

		config.removeRecentFile(entry);
		config.recentFiles.insert(config.recentFiles.begin(), entry);

		while (config.recentFiles.size() > maxRecentFilesEntries)
			config.recentFiles.pop_back();
	}

	void ScoreEditor::create()
	{
		timeline.setPlaying(context, false);

		context.score = {};
		context.scorePreviewDrawData.clear();
		context.selectedLayer = 0;
		context.workingData = {};
		openedScorePath.clear();
		context.history.clear();
		context.scoreStats.reset();
		context.audio.disposeMusic();
		context.waveformL.clear();
		context.waveformR.clear();
		context.sourceWaveformL.clear();
		context.sourceWaveformR.clear();
		context.clearSelection();

		UI::setWindowTitle(windowUntitled);
	}

	void ScoreEditor::loadScore(std::string filename, const std::string& music)
	{
		if (!IO::File::exists(filename))
			return;

		timeline.setPlaying(context, false);
		serializeWindow.deserialize(filename, music);
	}

	void ScoreEditor::loadMusic(std::string filename)
	{
		const bool changingSource = filename != context.workingData.musicFilename;
		std::unique_ptr<Score> previous;
		Result result = context.audio.loadMusic(filename);
		if (result.isOk() || filename.empty())
		{
			if (changingSource)
			{
				previous = std::make_unique<Score>(context.score);
				context.score.metadata.musicFile = filename;
				context.score.audioTrack = AudioTrack{};
				context.workingData.musicOffset = 0.0f;
				context.score.metadata.musicOffset = 0.0f;
			}
			context.workingData.musicFilename = filename;
		}
		else
		{
			std::string errorMessage = IO::formatString(
			    "%s\n%s: %s\n%s: %s", getString("error_load_music_file"), getString("music_file"),
			    filename.c_str(), getString("error"), result.getMessage().c_str());

			IO::messageBox(APP_NAME, errorMessage, IO::MessageBoxButtons::Ok,
			               IO::MessageBoxIcon::Error);
			if (changingSource)
			{
				AudioTrackUtils::refreshPlaybackAudio(context);
				return;
			}
		}

		context.sourceWaveformL.generateMipChainsFromSampleBuffer(context.audio.musicBuffer, 0);
		context.sourceWaveformR.generateMipChainsFromSampleBuffer(context.audio.musicBuffer, 1);

		const float sourceLengthMs =
		    context.audio.musicBuffer.isValid()
		        ? (static_cast<float>(context.audio.musicBuffer.frameCount) /
		           context.audio.musicBuffer.sampleRate) *
		              1000.0f
		        : 0.0f;
		if (!filename.empty())
			AudioTrackUtils::ensureDefaultAudioTrack(context.score, filename,
			                                         context.workingData.musicOffset, sourceLengthMs);
		if (previous)
		{
			context.clearSelection();
			context.pushHistory("Change music", std::move(*previous));
		}

		Result refreshResult = AudioTrackUtils::refreshPlaybackAudio(context);
		if (!refreshResult.isOk())
			IO::messageBox(APP_NAME, refreshResult.getMessage(), IO::MessageBoxButtons::Ok,
			               IO::MessageBoxIcon::Warning);
		timeline.setPlaying(context, false);
	}

	void ScoreEditor::open()
	{
		IO::FileDialog fileDialog{};
		fileDialog.parentWindowHandle = Application::windowState.windowHandle;
		fileDialog.title = "Open Score File";
		fileDialog.filters = { IO::combineFilters("All Supported Files",
			                                      { IO::mmwsFilter, IO::susFilter, IO::uscFilter,
			                                        IO::lvlDatFilter }),
			                   IO::mmwsFilter,
			                   IO::susFilter,
			                   IO::uscFilter,
			                   IO::lvlDatFilter,
			                   IO::allFilter };

		if (fileDialog.openFile() == IO::FileDialogResult::OK)
			loadScore(fileDialog.outputFilename);
	}

	bool ScoreEditor::trySave(std::string filename)
	{
		if (filename.empty())
			return saveAs();
		else
			return save(filename, filename);
	}

	bool ScoreEditor::save(std::string filename, const std::string& requestedPath)
	{
		try
		{
			std::string extension = getLowerExtension(filename);
			if (extension != MCH_MMWS_EXTENSION && extension != UC_MMWS_EXTENSION)
			{
				filename = replaceExtension(filename, MCH_MMWS_EXTENSION);
				extension = MCH_MMWS_EXTENSION;
			}

			if (extension == UC_MMWS_EXTENSION &&
			    NativeScoreSerializer::hasMonchiNativeOnlyData(context.score))
			{
				const auto result = chooseSaveFormat();
				if (result == SaveChoice::Cancel)
					return false;
				if (result == SaveChoice::KeepAll)
				{
					filename = replaceExtension(filename, MCH_MMWS_EXTENSION);
					extension = MCH_MMWS_EXTENSION;
				}
			}

			const bool exists = std::filesystem::exists(std::filesystem::u8path(filename));
			if (exists && IO::File::normalizedPath(filename) != IO::File::normalizedPath(requestedPath) &&
			    IO::messageBox(APP_NAME, std::string(getString("confirm_replace_file")) + "\n" + filename,
			                   IO::MessageBoxButtons::YesNo, IO::MessageBoxIcon::Warning,
			                   Application::windowState.windowHandle) != IO::MessageBoxResult::Yes)
				return false;

			context.score.metadata = context.workingData.toScoreMetadata();
			NativeScoreSerializer(getNativeFormatForFilename(filename)).save(context.score, filename, exists);

			context.workingData.filename = filename;
			recordOpenedScore(filename);
			galleryWindow.invalidateRecentItem(filename);
			UI::setWindowTitle(IO::File::getFilename(filename));
			context.history.markSaved();
		}
		catch (const std::exception& err)
		{
			IO::messageBox(APP_NAME,
			               IO::formatString("%s\n%s: %s", getString("error_save_score_file"),
			                                getString("error"), err.what()),
			               IO::MessageBoxButtons::Ok, IO::MessageBoxIcon::Error);
			return false;
		}

		return true;
	}

	bool ScoreEditor::saveAs()
	{
		IO::FileDialog fileDialog{};
		fileDialog.title = "Save Chart";
		fileDialog.filters = { IO::mchMmwsFilter, IO::ucMmwsFilter };
		fileDialog.filterIndex =
		    getLowerExtension(context.workingData.filename) == UC_MMWS_EXTENSION ? 1 : 0;
		fileDialog.parentWindowHandle = Application::windowState.windowHandle;
		fileDialog.inputFilename =
		    IO::File::getFilenameWithoutExtension(context.workingData.filename);

		if (fileDialog.saveFile() == IO::FileDialogResult::OK)
		{
			return save(ensureNativeSaveExtension(fileDialog.outputFilename, fileDialog.filterIndex),
			            fileDialog.outputFilename);
		}

		return false;
	}

	void ScoreEditor::exportScore()
	{
		SerializeFormat format = static_cast<SerializeFormat>(config.defaultExportFormat);
		if (ScoreSerializeController::isValidFormat(format))
		{
			IO::FileDialog fileDialog{};
			fileDialog.title = "Export Chart";
			fileDialog.filters = { ScoreSerializeController::getFormatFilter(format) };
			fileDialog.defaultExtension =
			    ScoreSerializeController::getFormatDefaultExtension(format);
			fileDialog.parentWindowHandle = Application::windowState.windowHandle;

			if (fileDialog.saveFile() == IO::FileDialogResult::OK)
				serializeWindow.serialize(context, fileDialog.outputFilename);
		}
		else
		{
			serializeWindow.serialize(context);
		}
	}

	void ScoreEditor::drawMenubar()
	{
		ImGui::BeginMainMenuBar();
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 2));

		if (ImGui::BeginMenu(getString("file")))
		{
			Commands::create.menu(*this);
			Commands::open.menu(*this);
			if (ImGui::MenuItem(getString("file_open_gallery")))
			{
				galleryWindow.open = true;
			}
			if (ImGui::BeginMenu(getString("open_recent")))
			{
				for (size_t index = 0; index < config.recentFiles.size(); index++)
				{
					const std::string& entry = config.recentFiles[index];
					if (ImGui::MenuItem(entry.c_str()))
					{
						if (IO::File::exists(entry))
						{
							openRecentScore(entry);
						}
						else
						{
							recentFileNotFoundDialog.removeFilename = entry;
							recentFileNotFoundDialog.removeIndex = index;
							recentFileNotFoundDialog.open = true;
						}
					}
				}

				ImGui::Separator();
				if (ImGui::MenuItem(getString("clear"), nullptr, false,
				                    !config.recentFiles.empty()))
					config.recentFiles.clear();

				ImGui::EndMenu();
			}

			ImGui::Separator();
			Commands::save.menu(*this);
			Commands::saveAs.menu(*this);
			Commands::exportScore.menu(*this);

			ImGui::Separator();
			if (ImGui::MenuItem(getString("exit"),
			                    ToShortcutString(ImGuiKey_F4, ImGuiModFlags_Alt)))
				Application::windowState.closing = true;

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(getString("edit")))
		{
			Commands::undo.menu(*this);
			Commands::redo.menu(*this);
			ImGui::Separator();
			ChartCommands::erase.menu(context);
			ChartCommands::cut.menu(context);
			ChartCommands::copy.menu(context);
			ChartCommands::paste.menu(context);
			ChartCommands::duplicate.menu(context);
			ImGui::Separator();
			ChartCommands::selectAll.menu(context);
			ImGui::Separator();
			Commands::settings.menu(*this);

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(getString("view")))
		{
			ImGui::MenuItem(getString("show_step_outlines"), NULL, &timeline.drawHoldStepOutlines);
			ImGui::MenuItem(getString("cursor_auto_scroll"), NULL, &config.followCursorInPlayback);
			ImGui::MenuItem(getString("return_to_last_tick"), NULL,
			                &config.returnToLastSelectedTickOnPause);
			ImGui::MenuItem(getString("draw_waveform"), NULL, &config.drawWaveform);

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(getString("tools")))
		{

			if (ImGui::MenuItem(getString("tools_straighten_3d")))
			{
				straightenHold3D();
			}
			
			ImGui::EndMenu();
		}

		if (config.debugEnabled)
		{
			if (ImGui::BeginMenu(getString("debug")))
			{
#ifdef DEBUG
				ImGui::MenuItem("ImGui Demo Window", NULL, &showImGuiDemoWindow);
#endif

				if (ImGui::MenuItem("Auto Save"))
					autoSave();

				int cleanup = 0;
				if (ImGui::MenuItem("Delete Old Auto Save (1)"))
					cleanup = 1;
				if (ImGui::MenuItem("Delete Old Auto Save (Max)"))
					cleanup = config.autoSaveMaxCount;
				if (cleanup > 0)
				{
					try
					{
						AutoSave::prune(std::filesystem::u8path(autoSavePath), 1, {},
						                std::filesystem::u8path(context.workingData.filename), cleanup);
					}
					catch (const std::exception& error)
					{
						IO::messageBox(APP_NAME, error.what(), IO::MessageBoxButtons::Ok, IO::MessageBoxIcon::Error);
					}
				}

				bool audioRunning = context.audio.isEngineStarted();
				if (ImGui::MenuItem(audioRunning ? "Stop Audio" : "Start Audio",
				                    audioRunning ? ICON_FA_VOLUME_UP : ICON_FA_VOLUME_MUTE))
				{
					if (audioRunning)
						context.audio.stopEngine();
					else
						context.audio.startEngine();
				}

				ImGui::EndMenu();
			}
		}

		if (ImGui::BeginMenu(getString("window")))
		{
			ImGui::MenuItem(getString("tools"), nullptr, &config.showTools);
			ImGui::MenuItem(getString("tool_properties"), nullptr, &config.showToolProperties);
			ImGui::MenuItem(getString("pinned_settings"), nullptr, &config.showPinnedSettings);
			if (ImGui::MenuItem(getString("reset_workspace")))
			{
				config.showTools = config.showToolProperties = config.showPinnedSettings = true;
				config.resetWorkspaceRequested = true;
			}
			ImGui::Separator();
			if (ImGui::MenuItem(getString("vsync"), NULL, &config.vsync))
				glfwSwapInterval(config.vsync);

			ImGui::MenuItem(getString("show_fps"), NULL, &config.showFPS);

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(getString("help")))
		{
			Commands::help.menu(*this);

			if (ImGui::MenuItem(getString("about")))
				aboutDialog.open = true;

			ImGui::EndMenu();
		}

		if (config.showFPS)
		{
			std::string fps = IO::formatString("%.3fms (%.1fFPS)", ImGui::GetIO().DeltaTime * 1000,
			                                   ImGui::GetIO().Framerate);
			ImGui::SetCursorPosX(ImGui::GetWindowSize().x - ImGui::CalcTextSize(fps.c_str()).x -
			                     ImGui::GetStyle().WindowPadding.x);
			ImGui::Text(fps.c_str());
		}

		ImGui::PopStyleVar();
		ImGui::EndMainMenuBar();
	}

	void ScoreEditor::drawToolbar()
	{
		ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImVec2 toolbarSize{ viewport->WorkSize.x,
			                UI::toolbarBtnSize.y + ImGui::GetStyle().WindowPadding.y + 5 };

		// keep toolbar on top in main viewport
		ImGui::SetNextWindowViewport(viewport->ID);
		ImGui::SetNextWindowPos(viewport->WorkPos);
		ImGui::SetNextWindowSize(toolbarSize, ImGuiCond_Always);

		// toolbar style
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.0f, 0.0f, 0.0f, 0.0f });
		ImGui::PushStyleColor(ImGuiCol_Separator, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));
		ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::GetStyleColorVec4(ImGuiCol_MenuBarBg));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		ImGui::Begin("##app_toolbar", NULL, ImGuiWindowFlags_Toolbar);

		Commands::create.button(*this, ICON_FA_FILE);
		Commands::open.button(*this, ICON_FA_FOLDER_OPEN);
		Commands::save.button(*this, ICON_FA_SAVE);
		Commands::exportScore.button(*this, ICON_FA_FILE_EXPORT);
		UI::toolbarSeparator();
		ChartCommands::cut.button(context, ICON_FA_CUT);
		ChartCommands::copy.button(context, ICON_FA_COPY);
		ChartCommands::paste.button(context, ICON_FA_PASTE);
		ChartCommands::duplicate.button(context, ICON_FA_CLONE);
		UI::toolbarSeparator();
		Commands::undo.button(*this, ICON_FA_UNDO);
		Commands::redo.button(*this, ICON_FA_REDO);
		UI::toolbarSeparator();
		Commands::playback.button(*this, timeline.isPlaying() ? ICON_FA_PAUSE : ICON_FA_PLAY);
		Commands::stop.button(*this, ICON_FA_STOP);
		Commands::previous.button(*this, ICON_FA_BACKWARD);
		Commands::next.button(*this, ICON_FA_FORWARD);

		ImGui::SameLine();
		if (UI::transparentButton(ICON_FA_MINUS, UI::toolbarBtnSize, false,
		                          timeline.getPlaybackSpeed() > 0.25f))
			timeline.setPlaybackSpeed(context, timeline.getPlaybackSpeed() - 0.25f);

		ImGui::SameLine();
		const float toolbarPlaybackSpeed = timeline.getPlaybackSpeed();
		const std::string playbackSpeedText =
		    std::abs(toolbarPlaybackSpeed - std::round(toolbarPlaybackSpeed)) < 0.001f
		        ? IO::formatString("%.1f", toolbarPlaybackSpeed)
		        : IO::formatString("%.2f", toolbarPlaybackSpeed);
		UI::toolbarLabel(IO::formatString("%sx%s", ICON_FA_PLAY,
		                                  playbackSpeedText.c_str())
		                     .c_str(),
		                 ImVec2(ImGui::CalcTextSize(ICON_FA_PLAY "x0.25").x + 8.0f,
		                        UI::toolbarBtnSize.y));

		ImGui::SameLine();
		if (UI::transparentButton(ICON_FA_PLUS, UI::toolbarBtnSize, false,
		                          timeline.getPlaybackSpeed() < 1.0f))
			timeline.setPlaybackSpeed(context, timeline.getPlaybackSpeed() + 0.25f);

		ImGui::PopStyleColor(3);
		ImGui::PopStyleVar(2);
		ImGui::End();
	}

	void ScoreEditor::help()
	{
		ShellExecuteW(0, 0, L"https://sekai-guide.tootiejin.com/getting-started/usage-guide-mmw4cc", 0, 0, SW_SHOW);
	}

	void ScoreEditor::autoSave() try
	{
		const auto directory = std::filesystem::u8path(autoSavePath);
		context.score.metadata = context.workingData.toScoreMetadata();
		const auto newest = AutoSave::create(context.score, directory, Utilities::getCurrentDateTime());
		AutoSave::prune(directory, config.appliedPreferences().autoSaveMaxCount, newest,
		                std::filesystem::u8path(context.workingData.filename));
	}
	catch (const std::exception& err)
	{
		IO::messageBox(APP_NAME,
		               IO::formatString("%s\n%s", getString("error_save_score_file"), err.what()),
		               IO::MessageBoxButtons::Ok, IO::MessageBoxIcon::Error);
	}

	void ScoreEditor::straightenHold3D()
	{
		if (!context.hasSelection()) return;

		Score prevScore = context.score;

		bool changed = false;
		std::unordered_set<int> selected = context.selectedNotes;

		const Engine::PreviewTempoMap timing(context.score.tempoChanges);
		std::unordered_map<int, Engine::LayerHiSpeedCache> timingByLayer;
		auto scaledTime = [&](int tick, int layer)
		{
			const auto& scroll = timingByLayer.try_emplace(layer, context.score, layer, timing).first->second;
			return scroll.scaledTimeAt(timing.timeAt(tick));
		};

		int nextNoteID = 1;
		for (const auto& pair : context.score.notes)
		{
			if (pair.first >= nextNoteID) nextNoteID = pair.first + 1;
		}

		for (int id : selected)
		{
			if (context.score.notes.find(id) == context.score.notes.end()) continue;
			Note& note = context.score.notes.at(id);

			if (note.getType() == NoteType::Hold && context.score.holdNotes.find(id) != context.score.holdNotes.end())
			{
				HoldNote& hold = context.score.holdNotes.at(id);
				if (context.score.notes.find(hold.end) == context.score.notes.end()) continue;
				Note& endNote = context.score.notes.at(hold.end);

				int tickStart = note.tick;
				int tickEnd = endNote.tick;
				if (tickStart >= tickEnd) continue;

				for (const auto& step : hold.steps)
				{
					context.score.notes.erase(step.ID);
				}
				hold.steps.clear();

				double stm0 = scaledTime(tickStart, note.layer);
				double stm1 = scaledTime(tickEnd, endNote.layer);

				float noteDuration = Engine::getNoteDuration(
				    Engine::getLayerEffectiveNoteSpeed(context.score, note.layer, config.pvNoteSpeed));

				double y1 = std::pow(1.06, 45.0 * (stm0 - stm1) / noteDuration);

				if (std::abs(1.0 / y1 - 1.0) < 1e-6) continue;

				double laneStart = note.lane;
				double laneEnd = endNote.lane;
				double rightStart = note.lane + note.width;
				double rightEnd = endNote.lane + endNote.width;

				double BLane = (laneEnd - laneStart) / (1.0 / y1 - 1.0);
				double ALane = laneStart - BLane;

				double BRight = (rightEnd - rightStart) / (1.0 / y1 - 1.0);
				double ARight = rightStart - BRight;

				int division = timeline.getDivision();

				int resolution = (division > 0) ? (int)(TICKS_PER_BEAT / (division / 4.0f)) : 120;
				if (resolution < 10) resolution = 10;

				for (int t = tickStart + resolution; t < tickEnd; t += resolution)
				{
					double stm_mid = scaledTime(t, note.layer);
					double y_mid = std::pow(1.06, 45.0 * (stm0 - stm_mid) / noteDuration);
					
					float lane_mid = (float)(ALane + BLane / y_mid);
					float right_mid = (float)(ARight + BRight / y_mid);
					float width_mid = right_mid - lane_mid;

					Note stepNote(NoteType::HoldMid);
					stepNote.tick = t;
					stepNote.lane = lane_mid;
					stepNote.width = std::max(0.1f, width_mid);
					stepNote.parentID = hold.start.ID;
					stepNote.layer = note.layer;

					stepNote.ID = nextNoteID++;
					
					context.score.notes[stepNote.ID] = stepNote;

					HoldStep step;
					step.ID = stepNote.ID;
					step.type = HoldStepType::Hidden;
					step.ease = EaseType::Linear;
					hold.steps.push_back(step);
				}
				changed = true;
			}
		}

		if (changed)
			context.pushHistory("3D Straighten", std::move(prevScore));
	}
}

