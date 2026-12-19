#include "ApplicationConfiguration.h"
#include "IO.h"
#include "File.h"
#include "JsonIO.h"
#include <algorithm>
#include <filesystem>
#include <fstream>

using namespace nlohmann;

namespace MikuMikuWorld
{
	ApplicationConfiguration config{};
	constexpr const char* CONFIG_VERSION{ "1.11.0" };

	ApplicationConfiguration::ApplicationConfiguration() : version{ CONFIG_VERSION }
	{
		recentFiles.reserve(maxRecentFilesEntries);
		restoreDefault();
	}

	void ApplicationConfiguration::removeRecentFile(const std::string& filename)
	{
		const auto key = IO::File::normalizedPath(filename);
		recentFiles.erase(std::remove_if(recentFiles.begin(), recentFiles.end(), [&](const auto& path) {
			return IO::File::normalizedPath(path) == key;
		}), recentFiles.end());
	}

	void ApplicationConfiguration::read(const std::string& filename) try
	{
		restoreDefault();
		preserveConfigFile = false;
		recentFiles.clear();

		std::wstring wFilename = IO::mbToWideStr(filename);
		if (!std::filesystem::exists(wFilename))
			return;

		std::ifstream configFile(wFilename);
		if (!configFile)
			throw std::runtime_error("Cannot open configuration file.");
		configFile.exceptions(std::ios::badbit);
		json configJson = json::parse(configFile);
		if (!configJson.is_object())
			throw std::runtime_error("Expected a configuration object.");
		configFile.close();

		version = jsonIO::tryGetValue<std::string>(configJson, "version", version);
		language = jsonIO::tryGetValue<std::string>(configJson, "language", language);
		debugEnabled = jsonIO::tryGetValue<bool>(configJson, "debug", debugEnabled);

		if (jsonIO::keyExists(configJson, "file"))
		{
			minifyOutput =
			    jsonIO::tryGetValue<bool>(configJson["file"], "minify_output", minifyOutput);
			defaultExportFormat =
			    jsonIO::tryGetValue<int>(configJson["file"], "export_format", defaultExportFormat);
		}

		if (jsonIO::keyExists(configJson, "window"))
		{
			const json& window = configJson["window"];

			maximized = jsonIO::tryGetValue<bool>(window, "maximized", maximized);
			vsync = jsonIO::tryGetValue<bool>(window, "vsync", vsync);
			showFPS = jsonIO::tryGetValue<bool>(window, "show_fps", showFPS);
			showTools = jsonIO::tryGetValue<bool>(window, "show_tools", true);
			showToolProperties = jsonIO::tryGetValue<bool>(window, "show_placement_settings", true);
			showPinnedSettings = jsonIO::tryGetValue<bool>(window, "show_pinned_settings", true);

			windowPos = jsonIO::tryGetValue(window, "position", windowPos);
			if (windowPos.x <= 0)
				windowPos.x = 150;
			if (windowPos.y <= 0)
				windowPos.y = 100;

			windowSize = jsonIO::tryGetValue(window, "size", windowSize);
			settingsPos = jsonIO::tryGetValue(window, "settings_pos", settingsPos);
			settingsSize = jsonIO::tryGetValue(window, "settings_size", settingsSize);
			if (windowSize.x <= 0 || windowSize.y <= 0)
			{
				windowSize.x = 1000;
				windowSize.y = 800;
			}
		}

		if (jsonIO::keyExists(configJson, "timeline"))
		{
			timelineWidth =
			    jsonIO::tryGetValue<int>(configJson["timeline"], "lane_width", timelineWidth);
			notesHeight =
			    jsonIO::tryGetValue<int>(configJson["timeline"], "notes_height", notesHeight);
			matchNotesSizeToTimeline = jsonIO::tryGetValue<bool>(
			    configJson["timeline"], "match_notes_size_to_timeline", matchNotesSizeToTimeline);

			division =
			    jsonIO::tryGetValue<int>(configJson["timeline"], "division", division);
			zoom =
			    jsonIO::tryGetValue<float>(configJson["timeline"], "zoom", zoom);
			laneOpacity =
			    jsonIO::tryGetValue<float>(configJson["timeline"], "lane_opacity", laneOpacity);
			backgroundBrightness = jsonIO::tryGetValue<float>(
			    configJson["timeline"], "background_brightness", backgroundBrightness);
			drawBackground =
			    jsonIO::tryGetValue<bool>(configJson["timeline"], "draw_background", drawBackground);
			backgroundImage = jsonIO::tryGetValue<std::string>(
			    configJson["timeline"], "background_image", backgroundImage);

			useSmoothScrolling = jsonIO::tryGetValue<bool>(
			    configJson["timeline"], "smooth_scrolling_enable", useSmoothScrolling);
			smoothScrollingTime = jsonIO::tryGetValue<float>(
			    configJson["timeline"], "smooth_scrolling_time", smoothScrollingTime);
			scrollSpeedNormal = jsonIO::tryGetValue<float>(
			    configJson["timeline"], "scroll_speed_normal", scrollSpeedNormal);
			scrollSpeedShift = jsonIO::tryGetValue<float>(
			    configJson["timeline"], "scroll_speed_fast", scrollSpeedShift);

			drawWaveform =
			    jsonIO::tryGetValue<bool>(configJson["timeline"], "draw_waveform", drawWaveform);

			drawHiSpeedAutomation = jsonIO::tryGetValue<bool>(
			    configJson["timeline"], "draw_hispeed_automation", drawHiSpeedAutomation);
			hiSpeedGraphLimit = jsonIO::tryGetValue<float>(
			    configJson["timeline"], "hispeed_graph_limit", hiSpeedGraphLimit);
			hiSpeedGraphBgOpacity = jsonIO::tryGetValue<float>(
			    configJson["timeline"], "hispeed_graph_bg_opacity", hiSpeedGraphBgOpacity);

			returnToLastSelectedTickOnPause = jsonIO::tryGetValue<bool>(
			    configJson["timeline"], "return_to_last_tick_on_pause",
			    returnToLastSelectedTickOnPause);
			followCursorInPlayback = jsonIO::tryGetValue<bool>(
			    configJson["timeline"], "follow_cursor_in_playback", followCursorInPlayback);
			cursorPositionThreshold = jsonIO::tryGetValue<float>(
			    configJson["timeline"], "cursor_position_threshold", cursorPositionThreshold);

			showTickInProperties = jsonIO::tryGetValue<bool>(
			    configJson["timeline"], "show_tick_in_properties", showTickInProperties);
		}

		// Older files stored the shared background only under timeline.
		pvDrawBackground = drawBackground;
		pvBackgroundImage = backgroundImage;
		if (jsonIO::keyExists(configJson, "preview"))
		{
			pvDrawBackground = jsonIO::tryGetValue<bool>(
			    configJson["preview"], "draw_background", pvDrawBackground);
			pvBackgroundImage = jsonIO::tryGetValue<std::string>(
			    configJson["preview"], "background_image", pvBackgroundImage);
			pvNoteSpeed =
			    jsonIO::tryGetValue<float>(configJson["preview"], "note_speed", pvNoteSpeed);
			pvMirrorScore =
			    jsonIO::tryGetValue<bool>(configJson["preview"], "mirror_score", pvMirrorScore);
			pvDrawToolbar =
			    jsonIO::tryGetValue<bool>(configJson["preview"], "draw_toolbar", pvDrawToolbar);
			pvBackgroundBrightness = jsonIO::tryGetValue<float>(
			    configJson["preview"], "background_brightness", pvBackgroundBrightness);
			pvStageOpacity =
			    jsonIO::tryGetValue<float>(configJson["preview"], "stage_opacity", pvStageOpacity);
			pvStageCover =
			    jsonIO::tryGetValue<float>(configJson["preview"], "stage_cover", pvStageCover);
			pvEffectsProfile =
			    jsonIO::tryGetValue<int>(configJson["preview"], "effects_profile", pvEffectsProfile);
			pvFlickAnimation =
			    jsonIO::tryGetValue<bool>(configJson["preview"], "flick_animation", pvFlickAnimation);
			pvHoldAnimation =
			    jsonIO::tryGetValue<bool>(configJson["preview"], "hold_animation", pvHoldAnimation);
			pvSimultaneousLine = jsonIO::tryGetValue<bool>(
			    configJson["preview"], "simultaneous_line", pvSimultaneousLine);
			pvHoldAlpha =
			    jsonIO::tryGetValue<float>(configJson["preview"], "hold_alpha", pvHoldAlpha);
			pvGuideAlpha =
			    jsonIO::tryGetValue<float>(configJson["preview"], "guide_alpha", pvGuideAlpha);
		}

		if (jsonIO::keyExists(configJson, "theme"))
		{
			accentColor =
			    jsonIO::tryGetValue<int>(configJson["theme"], "accent_color", accentColor);
			userColor =
			    jsonIO::tryGetValue(configJson["theme"], "user_color", userColor);
			baseTheme = (BaseTheme)jsonIO::tryGetValue<int>(
			    configJson["theme"], "base_theme", static_cast<int>(baseTheme));
		}

		if (jsonIO::keyExists(configJson, "save"))
		{
			autoSaveEnabled = jsonIO::tryGetValue<bool>(
			    configJson["save"], "auto_save_enabled", autoSaveEnabled);
			autoSaveInterval = jsonIO::tryGetValue<int>(
			    configJson["save"], "auto_save_interval", autoSaveInterval);
			autoSaveMaxCount = jsonIO::tryGetValue<int>(
			    configJson["save"], "auto_save_max_count", autoSaveMaxCount);
			autoSaveInterval = std::max(1, autoSaveInterval);
			autoSaveMaxCount = std::max(1, autoSaveMaxCount);
		}

		if (jsonIO::keyExists(configJson, "audio"))
		{
			seProfileIndex =
			    jsonIO::tryGetValue<int>(configJson["audio"], "se_profile", seProfileIndex);
			masterVolume = std::clamp(
			    jsonIO::tryGetValue<float>(configJson["audio"], "master_volume", masterVolume),
			    0.0f, 1.0f);
			bgmVolume = std::clamp(
			    jsonIO::tryGetValue<float>(configJson["audio"], "bgm_volume", bgmVolume),
			    0.0f, 1.0f);
			seVolume = std::clamp(
			    jsonIO::tryGetValue<float>(configJson["audio"], "se_volume", seVolume),
			    0.0f, 1.0f);
		}

		if (jsonIO::keyExists(configJson, "pinnedQuickSettings") &&
		    configJson["pinnedQuickSettings"].is_array())
		{
			pinnedQuickSettings.clear();
			for (const auto& setting : configJson["pinnedQuickSettings"])
			{
				if (!setting.is_string())
					continue;

				std::string settingId = setting.get<std::string>();
				if (std::find(pinnedQuickSettings.begin(), pinnedQuickSettings.end(),
				              settingId) == pinnedQuickSettings.end())
					pinnedQuickSettings.push_back(settingId);
			}
		}

		if (jsonIO::keyExists(configJson, "gallery"))
		{
			const json& galleryJson = configJson["gallery"];
			gallery = GalleryConfiguration{};

			if (galleryJson.contains("charts") && galleryJson["charts"].is_object())
			{
				for (auto& [filepath, data] : galleryJson["charts"].items())
				{
					gallery.charts[filepath] = {
						data.value("isFavorite", false),
						data.value("folder", "-")
					};
				}
			}

			if (galleryJson.contains("folders") && galleryJson["folders"].is_array())
			{
				for (const auto& folder : galleryJson["folders"])
				{
					if (folder.is_string())
						gallery.folders.push_back(folder.get<std::string>());
				}
			}

			if (galleryJson.contains("searchPaths") && galleryJson["searchPaths"].is_array())
			{
				for (const auto& path : galleryJson["searchPaths"])
				{
					if (path.is_string())
						gallery.searchPaths.push_back(path.get<std::string>());
				}
			}

			gallery.isSearchPathsOpen =
			    jsonIO::tryGetValue<bool>(galleryJson, "isSearchPathsOpen", gallery.isSearchPathsOpen);
		}

		if (jsonIO::keyExists(configJson, "input") &&
		    jsonIO::keyExists(configJson["input"], "bindings"))
		{
			auto bindings = allBindings(input);
			for (auto& [key, value] : configJson["input"]["bindings"].items())
			{
				for (size_t i = 0; i < bindings.size(); ++i)
				{
					if (bindings[i]->name == key)
					{
						int keysCount = std::min(value.size(), bindings[i]->bindings.size());
						for (int k = 0; k < keysCount; ++k)
							bindings[i]->bindings[k] = FromSerializedString(value[k]);

						bindings[i]->count = keysCount;
					}
				}
			}
		}

		if (jsonIO::arrayHasData(configJson, "recent_files"))
		{
			const json& recentFilesJson = configJson["recent_files"];
			const size_t count = std::min(recentFilesJson.size(), maxRecentFilesEntries);
			recentFiles.insert(recentFiles.end(), recentFilesJson.begin(),
			                   recentFilesJson.begin() + count);
		}
	}

	catch (const std::exception& e)
	{
		*this = ApplicationConfiguration{};
		preserveConfigFile = true;
		const auto path = std::filesystem::u8path(filename);
		auto backup = path;
		backup += L".invalid";
		for (int i = 1; std::filesystem::exists(backup); ++i)
			backup = path.wstring() + L".invalid-" + std::to_wstring(i);
		std::error_code ec;
		if (std::filesystem::copy_file(path, backup, ec))
			preserveConfigFile = false;
		const std::string status = preserveConfigFile
		    ? "Configuration saving disabled to preserve the original file."
		    : "Original configuration backed up to " + backup.u8string();
		throw std::runtime_error(std::string(e.what()) + "\n" + status);
	}

	void ApplicationConfiguration::write(const std::string& filename)
	{
		if (preserveConfigFile)
			return;
		json config;
		const auto& prefs = appliedPreferences();

		// update to latest version
		config["version"] = CONFIG_VERSION;
		config["language"] = prefs.language;
		config["debug"] = debugEnabled;
		config["file"]["minify_output"] = minifyOutput;
		config["file"]["export_format"] = defaultExportFormat;
		config["window"]["position"] = { { "x", windowPos.x }, { "y", windowPos.y } };

		config["window"]["size"] = { { "x", windowSize.x }, { "y", windowSize.y } };
		config["window"]["settings_pos"] = { { "x", settingsPos.x }, { "y", settingsPos.y } };
		config["window"]["settings_size"] = { { "x", settingsSize.x }, { "y", settingsSize.y } };

		config["window"]["maximized"] = maximized;
		config["window"]["vsync"] = prefs.vsync;
		config["window"]["show_fps"] = showFPS;
		config["window"]["show_tools"] = showTools;
		config["window"]["show_placement_settings"] = showToolProperties;
		config["window"]["show_pinned_settings"] = showPinnedSettings;

		config["timeline"] = { { "lane_width", prefs.timelineWidth },
			                   { "notes_height", prefs.notesHeight },
			                   { "match_notes_size_to_timeline", prefs.matchNotesSizeToTimeline },
			                   { "division", division },
			                   { "zoom", zoom },
			                   { "lane_opacity", prefs.laneOpacity },
			                   { "background_brightness", prefs.backgroundBrightness },
			                   { "draw_background", prefs.drawBackground },
			                   { "background_image", prefs.backgroundImage },
			                   { "smooth_scrolling_enable", prefs.useSmoothScrolling },
			                   { "smooth_scrolling_time", prefs.smoothScrollingTime },
			                   { "scroll_speed_normal", prefs.scrollSpeedNormal },
			                   { "scroll_speed_fast", prefs.scrollSpeedShift },
			                   { "draw_waveform", prefs.drawWaveform },
			                   { "draw_hispeed_automation", prefs.drawHiSpeedAutomation },
			                   { "hispeed_graph_limit", prefs.hiSpeedGraphLimit },
			                   { "hispeed_graph_bg_opacity", prefs.hiSpeedGraphBgOpacity },
			                   { "return_to_last_tick_on_pause", prefs.returnToLastSelectedTickOnPause },
			                   { "follow_cursor_in_playback", prefs.followCursorInPlayback },
			                   { "cursor_position_threshold", prefs.cursorPositionThreshold },
			                   { "show_tick_in_properties", prefs.showTickInProperties } };

		config["preview"] = {
			{ "draw_background", prefs.pvDrawBackground },
			{ "background_image", prefs.pvBackgroundImage },
			{ "note_speed", prefs.pvNoteSpeed },
			{ "mirror_score", prefs.pvMirrorScore },
			{ "draw_toolbar", prefs.pvDrawToolbar },
			{ "background_brightness", prefs.pvBackgroundBrightness },
			{ "stage_opacity", prefs.pvStageOpacity },
			{ "stage_cover", prefs.pvStageCover },
			{ "effects_profile", prefs.pvEffectsProfile },
			{ "flick_animation", prefs.pvFlickAnimation },
			{ "hold_animation", prefs.pvHoldAnimation },
			{ "simultaneous_line", prefs.pvSimultaneousLine },
			{ "hold_alpha", prefs.pvHoldAlpha },
			{ "guide_alpha", prefs.pvGuideAlpha }
		};

		config["theme"] = { { "accent_color", prefs.accentColor },
			                { "user_color",
			                  { { "r", prefs.userColor.r },
			                    { "g", prefs.userColor.g },
			                    { "b", prefs.userColor.b },
			                    { "a", prefs.userColor.a } } },
			                { "base_theme", static_cast<int>(prefs.baseTheme) } };

		config["save"] = { { "auto_save_enabled", prefs.autoSaveEnabled },
			               { "auto_save_interval", prefs.autoSaveInterval },
			               { "auto_save_max_count", prefs.autoSaveMaxCount } };

		config["audio"] = { { "se_profile", prefs.seProfileIndex },
			                { "master_volume", prefs.masterVolume },
			                { "bgm_volume", prefs.bgmVolume },
			                { "se_volume", prefs.seVolume } };

		config["pinnedQuickSettings"] = prefs.pinnedQuickSettings;

		config["gallery"]["charts"] = json::object();
		for (const auto& [filepath, state] : gallery.charts)
		{
			if (state.isFavorite || state.folder != "-")
			{
				config["gallery"]["charts"][filepath] = {
					{ "isFavorite", state.isFavorite },
					{ "folder", state.folder }
				};
			}
		}
		config["gallery"]["folders"] = gallery.folders;
		config["gallery"]["searchPaths"] = gallery.searchPaths;
		config["gallery"]["isSearchPathsOpen"] = gallery.isSearchPathsOpen;

		json keyBindings;
		for (auto* binding : allBindings(prefs.input))
		{
			json keys;
			for (int k = 0; k < binding->count; ++k)
			{
				if (binding->bindings[k].keyCode != ImGuiKey_None)
					keys.push_back(ToSerializedString(binding->bindings[k]));
			}

			keyBindings[binding->name] = keys;
		}

		config["input"] = { { "bindings", keyBindings } };

		config["recent_files"] = recentFiles;

		IO::writeFile(std::filesystem::u8path(filename), [&](std::ostream& out) {
			out << std::setw(4) << config;
		});
	}

	void ApplicationConfiguration::restoreDefault()
	{
		version = CONFIG_VERSION;

		applied.reset();
		static_cast<EditorPreferences&>(*this) = EditorPreferences{};
		settingsPos = Vector2(-1, -1);
		settingsSize = {};
		windowPos = Vector2(150, 100);
		windowSize = Vector2(1000, 800);
		maximized = false;
		showFPS = false;

		minifyOutput = true;
		defaultExportFormat = -1;

		division = 8;
		zoom = 2.0f;

		gallery = GalleryConfiguration{};

		debugEnabled = false;
	}
}
