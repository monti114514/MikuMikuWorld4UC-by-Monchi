#pragma once
#include "../../ApplicationConfiguration.h"
#include "../../Constants.h"
#include <algorithm>
#include <climits>
#include <variant>

namespace MikuMikuWorld::Preferences
{
	using P = EditorPreferences;
	enum class Page { General, Timeline, Preview, Keys };
	enum class Control { Toggle, Pixels, Minutes, Count, Multiplier, Limit, Percent, Opacity, Time, Speed,
	                     Language, Theme, Profile, File, HeightMode };
	using Field = std::variant<bool P::*, int P::*, float P::*, std::string P::*, BaseTheme P::*>;

	struct Setting
	{
		Page page;
		const char* section;
		const char* id; // Stable key persisted in pinnedQuickSettings.
		const char* label;
		Field field;
		Control control = Control::Toggle;
		bool P::* dependency = nullptr;
		bool invert = false;
		bool enabled(const P& p) const { return !dependency || (p.*dependency != invert); }
	};

	inline const Setting settings[] = {
		{ Page::General, "prefs_environment", "language", "prefs_language",
		  &P::language, Control::Language },
		{ Page::General, "prefs_environment", "vsync", "vsync",
		  &P::vsync },

		{ Page::General, "prefs_sound", "masterVolume", "volume_master",
		  &P::masterVolume, Control::Percent },
		{ Page::General, "prefs_sound", "bgmVolume", "volume_bgm",
		  &P::bgmVolume, Control::Percent },
		{ Page::General, "prefs_sound", "seVolume", "volume_se",
		  &P::seVolume, Control::Percent },
		{ Page::General, "prefs_sound", "notesSe", "notes_se",
		  &P::seProfileIndex, Control::Profile },

		{ Page::General, "auto_save", "autoSaveEnabled", "prefs_autosave_toggle",
		  &P::autoSaveEnabled },
		{ Page::General, "auto_save", "autoSaveInterval", "prefs_interval",
		  &P::autoSaveInterval, Control::Minutes, &P::autoSaveEnabled },
		{ Page::General, "auto_save", "autoSaveMaxCount", "prefs_files",
		  &P::autoSaveMaxCount, Control::Count, &P::autoSaveEnabled },

		{ Page::General, "theme", "baseTheme", "base_theme",
		  &P::baseTheme, Control::Theme },

		{ Page::Timeline, "prefs_lanes", "timelineWidth", "prefs_width",
		  &P::timelineWidth, Control::Pixels },
		{ Page::Timeline, "prefs_lanes", "matchNotesSizeToTimeline", "notes_height",
		  &P::matchNotesSizeToTimeline, Control::HeightMode },
		{ Page::Timeline, "prefs_lanes", "notesHeight", "prefs_height",
		  &P::notesHeight, Control::Pixels, &P::matchNotesSizeToTimeline, true },

		{ Page::Timeline, "prefs_hispeed", "drawHiSpeedAutomation", "draw_hispeed_automation",
		  &P::drawHiSpeedAutomation },
		{ Page::Timeline, "prefs_hispeed", "hiSpeedGraphLimit", "prefs_limit",
		  &P::hiSpeedGraphLimit, Control::Limit, &P::drawHiSpeedAutomation },
		{ Page::Timeline, "prefs_hispeed", "hiSpeedGraphBgOpacity", "prefs_graph_opacity",
		  &P::hiSpeedGraphBgOpacity, Control::Percent, &P::drawHiSpeedAutomation },

		{ Page::Timeline, "scrolling", "scrollSpeedNormal", "scroll_speed_normal",
		  &P::scrollSpeedNormal, Control::Multiplier },
		{ Page::Timeline, "scrolling", "scrollSpeedShift", "prefs_shift",
		  &P::scrollSpeedShift, Control::Multiplier },
		{ Page::Timeline, "scrolling", "useSmoothScrolling", "use_smooth_scroll",
		  &P::useSmoothScrolling },
		{ Page::Timeline, "scrolling", "smoothScrollingTime", "prefs_duration",
		  &P::smoothScrollingTime, Control::Time, &P::useSmoothScrolling },
		{ Page::Timeline, "scrolling", "followCursorInPlayback", "prefs_follow",
		  &P::followCursorInPlayback },
		{ Page::Timeline, "scrolling", "cursorPositionThreshold", "prefs_cursor",
		  &P::cursorPositionThreshold, Control::Percent },

		{ Page::Timeline, "prefs_playback", "returnToLastTick", "prefs_pause",
		  &P::returnToLastSelectedTickOnPause },
		{ Page::Timeline, "prefs_playback", "drawWaveform", "draw_waveform",
		  &P::drawWaveform },
		{ Page::Timeline, "prefs_playback", "showTickInProperties", "prefs_tick",
		  &P::showTickInProperties },

		{ Page::Timeline, "background", "drawBackground", "prefs_show_background",
		  &P::drawBackground },
		{ Page::Timeline, "background", "backgroundImage", "background_image",
		  &P::backgroundImage, Control::File, &P::drawBackground },
		{ Page::Timeline, "background", "backgroundBrightness", "background_brightnes",
		  &P::backgroundBrightness, Control::Percent, &P::drawBackground },
		{ Page::Timeline, "background", "laneOpacity", "lanes_opacity",
		  &P::laneOpacity, Control::Percent },

		{ Page::Preview, "visuals", "previewDrawToolbar", "preview_draw_toolbar",
		  &P::pvDrawToolbar },
		{ Page::Preview, "visuals", "previewNoteSpeed", "notes_speed",
		  &P::pvNoteSpeed, Control::Speed },
		{ Page::Preview, "visuals", "previewStageCover", "stage_cover",
		  &P::pvStageCover, Control::Percent },
		{ Page::Preview, "visuals", "previewMirrorScore", "mirror_score",
		  &P::pvMirrorScore },
		{ Page::Preview, "visuals", "previewSimultaneousLine", "simultaneous_lines",
		  &P::pvSimultaneousLine },

		{ Page::Preview, "prefs_alpha", "previewHoldAlpha", "holds_alpha",
		  &P::pvHoldAlpha, Control::Opacity },
		{ Page::Preview, "prefs_alpha", "previewGuideAlpha", "guides_alpha",
		  &P::pvGuideAlpha, Control::Opacity },

		{ Page::Preview, "background", "previewDrawBackground", "prefs_show_background",
		  &P::pvDrawBackground },
		{ Page::Preview, "background", "previewBackgroundImage", "background_image",
		  &P::pvBackgroundImage, Control::File, &P::pvDrawBackground },
		{ Page::Preview, "background", "previewBackgroundBrightness", "background_brightnes",
		  &P::pvBackgroundBrightness, Control::Percent, &P::pvDrawBackground },
		{ Page::Preview, "background", "previewStageOpacity", "stage_opacity",
		  &P::pvStageOpacity, Control::Percent },
	};

	inline void resetPage(P& draft, Page page)
	{
		const P defaults;
		for (const auto& item : settings)
			if (item.page == page)
				std::visit([&](auto field) { draft.*field = defaults.*field; }, item.field);
		if (page == Page::General)
		{
			draft.accentColor = defaults.accentColor;
			draft.userColor = defaults.userColor;
		}
		if (page == Page::Keys) draft.input = defaults.input;
	}

	inline bool colorsChanged(const P& draft, const P& saved)
	{
		return draft.accentColor != saved.accentColor || draft.userColor != saved.userColor;
	}

	inline bool bindingChanged(const MultiInputBinding& a, const MultiInputBinding& b)
	{
		return a.count != b.count || !std::equal(a.bindings.begin(), a.bindings.begin() + a.count,
		                                         b.bindings.begin());
	}

	inline bool valueChanged(const Setting& item, const P& draft, const P& saved)
	{
		return std::visit([&](auto field) { return draft.*field != saved.*field; }, item.field);
	}

	inline bool pinned(const P& prefs, const char* id)
	{
		const auto& pins = prefs.pinnedQuickSettings;
		return std::find(pins.begin(), pins.end(), id) != pins.end();
	}

	// Toggling a saved pin back on restores its position instead of moving it to the end.
	inline void togglePin(P& draft, const P& saved, const char* id)
	{
		auto& pins = draft.pinnedQuickSettings;
		auto it = std::find(pins.begin(), pins.end(), id);
		if (it != pins.end()) { pins.erase(it); return; }
		const auto& original = saved.pinnedQuickSettings;
		const auto old = std::find(original.begin(), original.end(), id);
		if (old == original.end()) { pins.emplace_back(id); return; }
		const auto before = std::find_if(pins.begin(), pins.end(), [&](const auto& key) {
			return std::find(original.begin(), original.end(), key) > old;
		});
		pins.emplace(before, id);
	}

	inline std::array<bool, 4> modifiedPages(const P& draft, const P& saved)
	{
		std::array<bool, 4> modified{colorsChanged(draft, saved)};
		const bool pinsChanged = draft.pinnedQuickSettings != saved.pinnedQuickSettings;
		for (const auto& item : settings)
			if (valueChanged(item, draft, saved) || (pinsChanged && pinned(draft, item.id) != pinned(saved, item.id)))
				modified[static_cast<size_t>(item.page)] = true;
		auto a = allBindings(draft.input), b = allBindings(saved.input);
		for (size_t i = 0; i < a.size(); ++i)
			if (bindingChanged(*a[i], *b[i]))
			{
				modified[static_cast<size_t>(Page::Keys)] = true;
				break;
			}
		return modified;
	}

	inline bool changed(const P& draft, const P& saved)
	{
		const auto pages = modifiedPages(draft, saved);
		return std::any_of(pages.begin(), pages.end(), [](bool modified) { return modified; });
	}

	inline const char* conflict(InputConfiguration& input, int action, int slot, const InputBinding& key)
	{
		auto list = allBindings(input);
		for (int i = 0; i < (int)list.size(); ++i)
			for (int j = 0; j < list[i]->count; ++j)
				if ((i != action || j != slot) && list[i]->bindings[j] == key)
					return list[i]->name;
		return nullptr;
	}
}
