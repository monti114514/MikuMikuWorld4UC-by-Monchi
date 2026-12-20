#include "ScoreEditorWindows.h"
#include "SettingsLayout.h"
#include "../../Application.h"
#include "../../Audio/Sound.h"
#include "../../File.h"
#include "../../UI.h"
#include "ScoreContext.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace MikuMikuWorld
{
	using namespace Preferences;

	namespace
	{
		constexpr const char* tabs[] = {"general", "timeline", "preview", "prefs_keys"};


		void syncAudio(ScoreContext& context, const P& p)
		{
			auto& audio = context.audio;
			if (audio.getMasterVolume() != p.masterVolume) audio.setMasterVolume(p.masterVolume);
			if (audio.getMusicVolume() != p.bgmVolume) audio.setMusicVolume(p.bgmVolume);
			if (audio.getSoundEffectsVolume() != p.seVolume) audio.setSoundEffectsVolume(p.seVolume);
		}

		void drawLanguage(P& p, float width)
		{
			auto it = Localization::languages.find(p.language);
			const char* current = it == Localization::languages.end() ? getString("auto")
			                       : it->second->getString("language_name");
			ImGui::SetNextItemWidth(width);
			if (ImGui::BeginCombo("##language", current))
			{
				if (ImGui::Selectable(getString("auto"), p.language == "auto")) p.language = "auto";
				for (const auto& [code, language] : Localization::languages)
					if (ImGui::Selectable(language->getString("language_name"), code == p.language))
						p.language = code;
				ImGui::EndCombo();
			}
		}

		void drawColors(P& p)
		{
			const auto& saved = config.appliedPreferences();
			const float scale = Layout::unit();
			const float gap = 5 * scale;
			const float available = ImGui::GetContentRegionAvail().x - Layout::controlsGutter();
			const auto label = getString("accent_color");
			const int count = static_cast<int>(UI::accentColors.size());
			const float side = std::min(30*scale, (available - count*gap) / count);
			const float paletteWidth = count * (side + gap);
			const float offset = paletteWidth + ImGui::CalcTextSize(label).x + 24*scale > available
			                     ? Layout::rowHeight() : 0;
			Layout::RowClip clip(Layout::rowHeight() + offset, !ImGui::IsPopupOpen("##custom_color"));
			Layout::Row row(Layout::rowHeight() + offset);
			row.at(6 * scale);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(label);
			const float x = available - paletteWidth;
			for (int i = 1; i <= count; ++i)
			{
				const int index = i % count; // The editable swatch comes last.
				const auto color = index ? UI::accentColors[index] : p.userColor.toImVec4();
				row.at(x + (i-1)*(side+gap) + (index ? 0 : gap), offset + (ImGui::GetFrameHeight()-side)/2);
				ImGui::PushID(i);
				const bool pressed = UI::colorSwatch("##sample", color, p.accentColor == index, side);
				if (!index && p.accentColor != 0)
				{
					auto pos = ImGui::GetItemRectMin();
					ImGui::GetWindowDrawList()->AddText({pos.x + (side - ImGui::CalcTextSize("+").x)/2,
					                                     pos.y + (side - ImGui::GetFontSize())/2},
					                                    ImGui::GetColorU32(UI::contrastText(color)), "+");
				}
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s#%02X%02X%02X", index ? "" : getString("prefs_custom"),
					                  IM_F32_TO_INT8_SAT(color.x), IM_F32_TO_INT8_SAT(color.y), IM_F32_TO_INT8_SAT(color.z));
				ImGui::PopID();
				if (pressed)
				{
					if (index) p.accentColor = index;
					else ImGui::OpenPopup("##custom_color");
				}
			}
			if (colorsChanged(p, saved) && row.restoreButton())
			{
				p.accentColor = saved.accentColor;
				p.userColor = saved.userColor;
			}
			if (ImGui::BeginPopup("##custom_color"))
			{
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
				{
					Typography::Scope heading(Typography::Role::Emphasis);
					ImGui::TextUnformatted(getString("custom_color"));
				}
				ImGui::Spacing();
				ImGui::SetNextItemWidth(232 * scale);
				float rgb[] = {p.userColor.r, p.userColor.g, p.userColor.b};
				if (ImGui::ColorPicker3("##rgb", rgb, ImGuiColorEditFlags_NoSidePreview |
				        ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_DisplayHex))
				{
					p.userColor = Color(rgb[0], rgb[1], rgb[2]);
					p.accentColor = 0;
				}
				if (ImGui::Button(getString("prefs_done"), {-1, 0}))
				{
					p.accentColor = 0;
					ImGui::CloseCurrentPopup();
				}
				ImGui::PopStyleVar();
				ImGui::EndPopup();
			}
			row.finish();
		}

		void drawChoices(P& p, bool theme, float width, ScoreContext& context)
		{
			const float s = Layout::unit(), gap = ImGui::GetStyle().ItemSpacing.x;
			const float frame = ImGui::GetFrameHeight();
			const int count = theme ? (int)BaseTheme::BASE_THEME_MAX : (int)Audio::soundEffectsProfileCount;
			auto label = [&](int i) { return theme ? getString(baseThemes[i]) : Audio::soundEffectsProfileNames[i]; };
			float longest = 0;
			for (int i = 0; i < count; ++i) longest = std::max(longest, ImGui::CalcTextSize(label(i)).x);
			const float extra = (count - 1)*gap + (theme ? 0 : frame + gap);
			const float button = std::min(longest + (theme ? 58 : 36)*s, (width - extra) / count);
			ImGui::SetCursorPosX(ImGui::GetCursorPosX() + width - count * button - extra);
			for (int i = 0; i < count; ++i)
			{
				if (i) ImGui::SameLine();
				const bool selected = (theme ? (int)p.baseTheme : p.seProfileIndex) == i;
				const float value = (BaseTheme)i == BaseTheme::DARK ? 0.12f : 0.96f;
				const ImVec4 sample{value,value,value,1};
				ImGui::PushID(i);
				if (UI::radioChoice(label(i), selected, button, theme ? &sample : nullptr))
				{
					if (theme) p.baseTheme = (BaseTheme)i;
					else p.seProfileIndex = i;
				}
				ImGui::PopID();
			}
			if (!theme)
			{
				ImGui::SameLine();
				if (Layout::quietButton(ICON_FA_VOLUME_UP, {frame, frame}))
					context.audio.playOneShotSound(SE_PERFECT, p.seProfileIndex);
				UI::tooltip(getString("prefs_listen"));
			}
		}

		constexpr float stepperWidth = 124.f;

		// Adjacent sliders share their end point, even when only the speed has buttons.
		float numberWidth(const Setting& item, bool compact)
		{
			switch (item.control)
			{
			case Control::Pixels:
			case Control::Minutes:
			case Control::Speed: return stepperWidth;
			case Control::Count: return compact ? 80.f : stepperWidth;
			case Control::Percent:
			case Control::Opacity:
				if (compact) return 62.f;
				return item.page == Page::Preview ? stepperWidth : 88.f;
			default: return 88.f;
			}
		}

		void drawNumber(P& p, const Setting& item, float width, bool compact)
		{
			const float scale = Layout::unit();
			const auto kind = item.control;
			const bool percent = kind == Control::Percent || kind == Control::Opacity;
			const bool slider = kind != Control::Multiplier;
			const char* unit = percent ? "%" : kind == Control::Time ? "ms" : kind == Control::Speed ? "" : u8"\u00D7";
			const char* format = percent ? "%.0f" : kind == Control::Time ? "%g"
			                     : kind == Control::Speed ? "%.2f" : "%.1f";
			const float lo = kind == Control::Opacity || kind == Control::Time ? 10.0f
			                 : percent ? 0.0f : slider ? 1.0f : 0.1f;
			const float hi = percent ? 100.0f : kind == Control::Time ? 150.0f
			                 : kind == Control::Limit ? 10.0f : kind == Control::Speed ? 12.0f : FLT_MAX;
			float& target = p.*std::get<float P::*>(item.field);
			const float factor = percent ? 100.0f : 1.0f;
			float value = target * factor;
			const float field = std::min(width, numberWidth(item, compact) * scale);
			bool changed = false;
			if (slider && width > field + 64 * scale)
			{
				changed = UI::slider("##bar", value, lo, hi, width - field - ImGui::GetStyle().ItemSpacing.x,
				                     kind == Control::Time ? "%.0f" : format);
				ImGui::SameLine();
			}
			else ImGui::SetCursorPosX(ImGui::GetCursorPosX() + width - field);
			changed |= kind == Control::Speed ? UI::noteSpeedStepper(value, field)
			    : UI::numberField("##number", ImGuiDataType_Float, &value, format, unit, field);
			if (changed && std::isfinite(value)) target = std::clamp(value, lo, hi) / factor;
		}

		void drawControl(ScoreContext& context, P& p, const Setting& item, float width, bool& backgroundChanged, bool compact)
		{
			const float frame = ImGui::GetFrameHeight();
			const float scale = Layout::unit();
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			const float x = ImGui::GetCursorPosX();
			switch (item.control)
			{
			case Control::Toggle:
				ImGui::SetCursorPosX(x + std::max(0.f, width - 18 * 1.85f * scale));
				UI::toggleSwitch("##switch", p.*std::get<bool P::*>(item.field));
				break;
			case Control::HeightMode:
				UI::segmentedChoice(getString("prefs_match_lane"), getString("prefs_manual"),
				                    p.matchNotesSizeToTimeline, width);
				break;
			case Control::Pixels:
			case Control::Minutes:
			case Control::Count:
			{
				auto member = std::get<int P::*>(item.field);
				const bool pixels = item.control == Control::Pixels;
				const bool height = member == &P::notesHeight;
				int value = height && p.matchNotesSizeToTimeline ? p.timelineWidth : p.*member;
				const float field = std::min(width, numberWidth(item, compact) * scale);
				ImGui::SetCursorPosX(x + width - field);
				if (item.control == Control::Count)
				{
					if (UI::numberField("##number", ImGuiDataType_S32, &value, "%d", getString("prefs_file_unit"), field))
						p.*member = std::max(1, value);
					break;
				}
				const int lo = !pixels ? 1 : height ? MIN_NOTES_HEIGHT : MIN_LANE_WIDTH;
				const int hi = !pixels ? INT_MAX : height ? MAX_NOTES_HEIGHT : MAX_LANE_WIDTH;
				if (UI::integerStepper("##number", value, lo, hi, field, pixels ? "px" : getString("prefs_minutes")))
					p.*member = value;
				break;
			}
			case Control::Language:
				ImGui::SetCursorPosX(x + std::max(0.f, width - 198 * scale));
				drawLanguage(p, std::min(width, 198 * scale));
				break;
			case Control::Theme:
			case Control::Profile:
				drawChoices(p, item.control == Control::Theme, width, context);
				break;
			case Control::File:
			{
				auto& path = p.*std::get<std::string P::*>(item.field);
				const bool timeline = item.page == Page::Timeline;
				ImGui::SetNextItemWidth(std::max(1.f, width - frame - gap));
				ImGui::InputTextWithHint("##path", getString("prefs_default_image"), &path);
				if (timeline && ImGui::IsItemDeactivatedAfterEdit()) backgroundChanged = true;
				ImGui::SameLine();
				if (ImGui::Button("...", {frame, frame}))
				{
					IO::FileDialog file{};
					file.title = getString("background_image");
					file.filters = { IO::imageFilter, IO::allFilter };
					file.parentWindowHandle = Application::windowState.windowHandle;
					if (file.openFile() == IO::FileDialogResult::OK)
					{
						path = file.outputFilename;
						if (timeline) backgroundChanged = true;
					}
				}
				break;
			}
			default:
				drawNumber(p, item, width, compact);
			}
		}

		void drawRow(ScoreContext& context, P& p, const Setting& item, bool quick, bool& backgroundChanged)
		{
			const float scale = Layout::unit();
			const float frame = ImGui::GetFrameHeight();
			const float width = ImGui::GetContentRegionAvail().x;
			const float indent = item.dependency && !quick ? 24 * scale : 6 * scale;
			const float right = width - (quick ? 0 : Layout::controlsGutter());
			const bool compactPercent = quick && (item.control == Control::Percent || item.control == Control::Opacity);
			const float controlWidth = std::min(272 * scale, right * (compactPercent ? 0.66f : quick ? 0.52f : 0.445f));
			const bool shift = !quick && item.field == Field{&P::scrollSpeedShift};
			const char* key = item.label;
			if (shift) key = "scroll_speed_normal";
			if (quick && item.control == Control::Limit) key = "hispeed_graph_limit";
			if (quick && item.control == Control::Percent && item.dependency == &P::drawHiSpeedAutomation)
				key = "hispeed_graph_bg_opacity";
			if (quick && item.field == Field{&P::notesHeight}) key = "notes_height";
			if (quick && item.control == Control::HeightMode) key = "prefs_height_mode";
			if (quick && item.field == Field{&P::pvBackgroundBrightness}) key = "prefs_preview_brightness";
			const bool prefix = quick && (item.control == Control::File ||
			                              item.field == Field{&P::drawBackground} || item.field == Field{&P::pvDrawBackground});
			const std::string caption = prefix ? std::string(getString(tabs[(int)item.page])) + u8" \u00B7 " + getString(key)
			                                   : getString(key);
			const auto label = caption.c_str();
			const float labelWidth = ImGui::CalcTextSize(label).x + (shift ? 54 * scale : 0);
			const bool simple = item.control == Control::Toggle || item.control == Control::Count ||
			                    item.control == Control::Pixels || item.control == Control::Minutes ||
			                    item.control == Control::Multiplier;
			const float needed = simple ? (item.control == Control::Toggle ? 38 : numberWidth(item, quick)) * scale : controlWidth;
			const float minimum = item.control == Control::HeightMode
			    ? 2 * std::max(ImGui::CalcTextSize(getString("prefs_match_lane")).x,
			                   ImGui::CalcTextSize(getString("prefs_manual")).x) + 16 * scale
			    : item.control == Control::Profile ? 194 * scale
			    : std::max(compactPercent ? 128.f : 168.f, numberWidth(item, quick) + 65) * scale;
			const bool stack = labelWidth + indent + needed + 12 * scale > right ||
			                   (!simple && controlWidth < minimum);
			const float field = stack ? std::min(right, std::max(272 * scale, minimum)) : simple ? needed : controlWidth;
			const float offset = stack ? Layout::rowHeight() : 0;
			ImGui::PushID(item.id);
			Layout::RowClip clip(Layout::rowHeight() + offset, !quick);
			Layout::Row row(Layout::rowHeight() + offset);
			if (item.dependency && !quick)
			{
				const float x = row.start.x + 11 * scale;
				ImGui::GetWindowDrawList()->AddLine({x, row.start.y}, {x, row.start.y + row.height},
				                                    ImGui::GetColorU32(ImGuiCol_Border), 2 * scale);
			}

			ImGui::BeginDisabled(!item.enabled(p));
			row.at(indent);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(label);
			if (item.control == Control::Toggle && ImGui::IsItemClicked())
			{
				auto& flag = p.*std::get<bool P::*>(item.field);
				flag = !flag;
			}
			if (shift)
			{
				ImGui::SameLine();
				Typography::Scope caption(Typography::Role::Caption);
				const auto a = ImGui::GetCursorScreenPos();
				const float y = a.y + (frame - 20 * scale) / 2;
				const ImVec2 lo{a.x, y}, hi{a.x + ImGui::CalcTextSize("Shift").x + 12 * scale, y + 20 * scale};
				auto* draw = ImGui::GetWindowDrawList();
				draw->AddRectFilled(lo, hi, ImGui::GetColorU32(Layout::panel()), 4 * scale);
				draw->AddRect(lo, hi, ImGui::GetColorU32(ImGuiCol_Border), 4 * scale);
				ImGui::RenderTextClipped(lo, hi, "Shift", nullptr, nullptr, {0.5f, 0.5f});
			}
			row.at(right - field, offset);
			drawControl(context, p, item, field, backgroundChanged, quick);
			ImGui::EndDisabled();

			if (!quick)
			{
				const auto& saved = config.appliedPreferences();
				const bool isPinned = pinned(p, item.id);
				const bool pinChanged = isPinned != pinned(saved, item.id);
				if ((valueChanged(item, p, saved) || pinChanged) && row.restoreButton())
				{
					std::visit([&](auto member) { p.*member = saved.*member; }, item.field);
					if (pinChanged) togglePin(p, saved, item.id);
				}
				const bool show = isPinned || row.hovered || ImGui::GetID("###pin") == ImGui::GetFocusID();
				row.at(width - frame - 2 * scale);
				if (Layout::quietButton(ICON_FA_THUMBTACK "###pin", {frame, frame}, show, isPinned))
					togglePin(p, saved, item.id);
				UI::tooltip(getString(isPinned ? "unpin_quick_setting" : "pin_quick_setting"));
			}
			row.finish();
			ImGui::PopID();
		}

		void drawResetSection(P& draft, Page& target, bool showHeading)
		{
			constexpr const char* popup = "###reset_preferences";
			const float scale = Layout::unit();
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			if (showHeading) Layout::section(ICON_FA_UNDO, getString("prefs_reset_section"), false);
			else ImGui::Dummy({0, 6 * scale});
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
			ImGui::Indent(6 * scale);
			const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
			for (int i = 0; i < IM_ARRAYSIZE(tabs); ++i)
			{
				const auto label = std::string(getString(tabs[i])) + u8"\u2026";
				const float width = std::max(72 * scale, ImGui::CalcTextSize(label.c_str()).x + 24 * scale);
				if (i && ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + gap + width <= right)
					ImGui::SameLine();
				if (ImGui::Button(label.c_str(), {width, 0}))
				{
					target = static_cast<Page>(i);
					ImGui::OpenPopup(popup);
				}
			}
			ImGui::Unindent(6 * scale);
			ImGui::Dummy({0, 6 * scale});
			ImGui::PopStyleVar();
			if (ImGui::IsPopupOpen(popup))
			{
				const auto title = IO::formatString(getString("prefs_reset_prompt"), getString(tabs[(int)target]));
				if (UI::confirmation(popup, title.c_str(), getString("prefs_reset_note"), getString("cancel"),
				                     getString("prefs_reset_action")) == UI::Decision::Accept)
					resetPage(draft, target);
			}
		}
	}

	void SettingsWindow::drawPinned(ScoreContext& context, bool& backgroundChangePending)
	{
		bool shown = false;
		for (const auto& id : config.pinnedQuickSettings)
			for (const auto& item : settings)
				if (id == item.id)
				{
					const auto master = config.masterVolume, bgm = config.bgmVolume, se = config.seVolume;
					drawRow(context, config, item, true, backgroundChangePending);
					if (master != config.masterVolume || bgm != config.bgmVolume || se != config.seVolume)
						syncAudio(context, config);
					if (item.field == Field{&P::vsync} && config.vsync != Application::windowState.vsync)
					{
						Application::windowState.vsync = config.vsync;
						glfwSwapInterval(config.vsync ? 1 : 0);
					}
					shown = true;
					break;
				}
		if (!shown) ImGui::TextWrapped("%s", getString("no_pinned_settings"));
	}

	void SettingsWindow::drawPage(ScoreContext& context, bool barVisible)
	{
		const auto& saved = config.appliedPreferences();
		if (page == Page::Keys) { updateKeyConfig(barVisible); return; }
		Layout::Category groups[std::size(settings) + 2]{{"prefs_all", ICON_FA_TH_LARGE}};
		int count = 1;
		for (const auto& item : settings)
		{
			if (item.page != page || !std::strcmp(item.section, groups[count - 1].label)) continue;
			const std::string_view section = item.section;
			const char* icon = ICON_FA_SLIDERS_H;
			if (section == "prefs_environment") icon = ICON_FA_DESKTOP;
			if (section == "prefs_sound") icon = ICON_FA_VOLUME_UP;
			if (section == "auto_save") icon = ICON_FA_SAVE;
			if (section == "theme") icon = ICON_FA_PALETTE;
			if (section == "prefs_lanes") icon = ICON_FA_COLUMNS;
			if (section == "prefs_hispeed") icon = ICON_FA_CHART_LINE;
			if (section == "scrolling") icon = ICON_FA_ARROWS_ALT_V;
			if (section == "prefs_playback") icon = ICON_FA_PLAY;
			if (section == "background") icon = ICON_FA_IMAGE;
			if (section == "visuals") icon = ICON_FA_EYE;
			groups[count++] = {item.section, icon};
		}
		if (page == Page::General) groups[count++] = {"prefs_reset_section", ICON_FA_UNDO};

		int& category = categories[(int)page];
		const bool wide = ImGui::GetContentRegionAvail().x >= 780 * Layout::unit();
		const bool selected = wide && Layout::categoryRail(groups, count, category);
		const int filter = wide ? category : 0;
		ImGui::BeginChild("##options");
		if (selected) ImGui::SetScrollY(0);
		int group = 0;
		bool unused = false;
		for (const auto& item : settings)
		{
			if (item.page != page) continue;
			if (std::strcmp(groups[group].label, item.section))
			{
				++group;
				if (!filter) Layout::section(groups[group].icon, getString(item.section), group == 1);
			}
			if (filter && filter != group) continue;
			drawRow(context, config, item, false, unused);
			if (!barVisible && (valueChanged(item, config, saved) || pinned(config, item.id) != pinned(saved, item.id)))
				Layout::keepAboveActions();
			if (item.control == Control::Theme)
			{
				drawColors(config);
				if (!barVisible && colorsChanged(config, saved)) Layout::keepAboveActions();
			}
		}
		if (page == Page::General && (!filter || filter == count - 1))
			drawResetSection(config, resetTarget, !filter);
		ImGui::Dummy({0, barVisible ? Layout::barClearance() : 8 * Layout::unit()});
		ImGui::EndChild();
	}

	void SettingsWindow::resolveChanges(bool apply, bool close)
	{
		config.resolvePreferencesEdit(apply, close);
		stopListening();
		requestClose = false;
		if (!close) return;
		active = false;
		if (!hadKeyboardNav) ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
		ImGui::CloseCurrentPopup();
	}

	void SettingsWindow::update(ScoreContext& context)
	{
		constexpr const char* window = "###settings";
		constexpr const char* confirm = "###apply_preferences";
		if (open && !active)
		{
			config.beginPreferencesEdit();
			hadNestedPopup = draggingTitle = false;
			active = true;
			hadKeyboardNav = (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) != 0;
			ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
			ImGui::OpenPopup(window);
		}
		open = false;
		if (!active) return;

		const auto previousImage = config.backgroundImage;
		auto syncLiveSettings = [&] {
			if (previousImage != config.backgroundImage) isBackgroundChangePending = true;
			if (Application::windowState.vsync != config.vsync)
			{
				Application::windowState.vsync = config.vsync;
				glfwSwapInterval(config.vsync ? 1 : 0);
			}
			syncAudio(context, config);
		};

		auto* viewport = ImGui::GetMainViewport();
		const auto base = viewport->WorkPos;
		const float scale = Layout::unit();
		const float w = std::max(1.f, viewport->WorkSize.x);
		const float h = std::max(1.f, viewport->WorkSize.y);
		const ImVec2 minimum{std::min(w, 480 * scale), std::min(h, 355 * scale)};
		const ImVec2 size{
			std::clamp((config.settingsSize.x > 0 ? config.settingsSize.x : 750) * scale, minimum.x, w),
			std::clamp((config.settingsSize.y > 0 ? config.settingsSize.y : 610) * scale, minimum.y, h)
		};
		const ImVec2 pos{
			base.x + (config.settingsPos.x < 0 ? (w - size.x) / 2 : std::min(config.settingsPos.x * scale, w - size.x)),
			base.y + (config.settingsPos.y < 0 ? (h - size.y) / 2 : std::min(config.settingsPos.y * scale, h - size.y))
		};
		ImGui::SetNextWindowViewport(viewport->ID);
		auto& io = ImGui::GetIO();
		if (draggingTitle && ImGui::IsMouseDragging(ImGuiMouseButton_Left) && ImGui::IsMousePosValid())
			ImGui::SetNextWindowPos({std::clamp(io.MousePos.x - titleGrab.x, base.x, base.x + w - size.x),
			                         std::clamp(io.MousePos.y - titleGrab.y, base.y, base.y + h - size.y)});
		else
			ImGui::SetNextWindowPos(pos, ImGuiCond_Appearing);
		ImGui::SetNextWindowSize(size, ImGuiCond_Appearing);
		ImGui::SetNextWindowSizeConstraints(minimum, {w, h});
		Layout::Style style(scale);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
		for (auto color : {ImGuiCol_ResizeGrip, ImGuiCol_ResizeGripHovered, ImGuiCol_ResizeGripActive})
			ImGui::PushStyleColor(color, ImVec4{});
		const bool visible = ImGui::BeginPopupModal(window, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
		        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings);
		ImGui::PopStyleColor(3);
		ImGui::PopStyleVar();
		if (!visible)
		{
			if (!ImGui::IsPopupOpen(window) && active)
			{
				config.resolvePreferencesEdit(false, true);
				syncLiveSettings();
				if (!hadKeyboardNav) ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
				stopListening();
				active = requestClose = false;
			}
			return;
		}

		const auto actual = ImGui::GetWindowSize();
		auto origin = ImGui::GetWindowPos();
		const auto original = origin;
		origin.x = std::clamp(origin.x, base.x, base.x + std::max(0.f, w - actual.x));
		origin.y = std::clamp(origin.y, base.y, base.y + std::max(0.f, h - actual.y));
		if (origin.x != original.x || origin.y != original.y) ImGui::SetWindowPos(origin);
		UI::windowShadow();
		config.settingsPos = {(origin.x - base.x) / scale, (origin.y - base.y) / scale};
		config.settingsSize = {actual.x / scale, actual.y / scale};

		const bool nested = GImGui->OpenPopupStack.Size > GImGui->BeginPopupStack.Size;
		const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		const bool outside = !ImGui::IsMouseHoveringRect(origin, {origin.x + actual.x, origin.y + actual.y}, false);
		// ImGui can dismiss a combo or color picker in NewFrame, before this window handles the same input.
		if (!nested && !hadNestedPopup && !ImGui::IsWindowAppearing())
		{
			if (outside && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemActive())
			{
				if (listeningAction >= 0) stopListening();
				else requestClose = true;
			}
			if (escape && listeningAction < 0 && !ImGui::GetIO().WantTextInput) requestClose = true;
		}

		const float frame = ImGui::GetFrameHeight();
		const float gap = ImGui::GetStyle().ItemSpacing.x;
		const float margin = 18 * scale;
		const float width = actual.x - 2 * margin;
		// NoTitleBar disables ImGui's title-only move policy, so opt in just this strip.
		ImGui::SetCursorPos({4 * scale, 3 * scale});
		ImGui::InvisibleButton("##move", {actual.x - margin - frame - gap - 4*scale, frame + 9*scale});
		draggingTitle = ImGui::IsItemActive() && !nested;
		if (ImGui::IsItemActivated())
			titleGrab = {io.MousePos.x - origin.x, io.MousePos.y - origin.y};
		const ImVec2 start{origin.x + margin, origin.y + 8*scale};
		auto* draw = ImGui::GetWindowDrawList();
		draw->AddText({start.x + scale * 4, start.y + 6 * scale}, ImGui::GetColorU32(Layout::muted()),
		              ICON_FA_SLIDERS_H);
		auto* title = Typography::font(Typography::Role::Title);
		const ImVec2 titlePos{start.x + 26 * scale, start.y + (frame - title->FontSize) / 2};
		draw->AddText(title, title->FontSize, titlePos, ImGui::GetColorU32(ImGuiCol_Text), getString("settings"));

		ImGui::SetCursorPos({actual.x - frame - margin, 8*scale});
		if (Layout::quietButton(ICON_FA_TIMES, {frame, frame})) requestClose = true;
		UI::tooltip(getString("prefs_close"));

		ImGui::SetCursorPos({margin - 6 * scale, frame + 12 * scale});
		const auto modified = modifiedPages(config, config.appliedPreferences());
		const bool barVisible = std::any_of(modified.begin(), modified.end(), [](bool v) { return v; });
		float total = 0;
		float tabWidths[IM_ARRAYSIZE(tabs)]{};
		auto* emphasis = Typography::font(Typography::Role::Emphasis);
		for (int i = 0; i < IM_ARRAYSIZE(tabs); ++i)
		{
			const auto label = getString(tabs[i]);
			const float strong = emphasis->CalcTextSizeA(emphasis->FontSize, FLT_MAX, 0, label).x;
			tabWidths[i] = std::max(strong, ImGui::CalcTextSize(label).x) + 26 * scale;
			total += tabWidths[i];
		}
		const float fit = std::min(1.f, (width - gap * 3) / total);
		for (int i = 0; i < IM_ARRAYSIZE(tabs); ++i)
		{
			const char* label = getString(tabs[i]);
			if (i) ImGui::SameLine();
			const float tabWidth = tabWidths[i] * fit;
			if (UI::sectionTab(label, page == (Page)i, tabWidth, modified[i]))
			{
				page = (Page)i;
				stopListening();
			}
			if (tabWidths[i] - 26 * scale + gap * 2 > tabWidth) UI::tooltip(label);
		}
		ImGui::Separator();
		const float border = ImGui::GetStyle().WindowBorderSize;
		draw->AddRectFilled({origin.x + border, ImGui::GetCursorScreenPos().y},
		                    {origin.x + actual.x - border, origin.y + actual.y - border},
		                    ImGui::GetColorU32(Layout::body()), 10*scale,
		                    ImDrawFlags_RoundCornersBottom);
		// The content background can extend all the way down to the resize grip.
		const ImVec2 corner{origin.x + actual.x - 5*scale, origin.y + actual.y - 5*scale};
		const bool resizing = ImGui::GetMouseCursor() == ImGuiMouseCursor_ResizeNWSE;
		const auto grip = ImGui::GetColorU32(ImGuiCol_Text, resizing ? 0.9f : 0.42f);
		for (float length : {5*scale, 9*scale})
			draw->AddLine({corner.x - length, corner.y}, {corner.x, corner.y - length}, grip, scale);
		const float content = std::min(actual.x, (page == Page::Keys ? 860 : 960) * scale);
		ImGui::SetCursorPosX(std::floor((actual.x - content) / 2));
		ImGui::PushID((int)page);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {margin, 6 * scale});
		if (ImGui::BeginChild("##settings_body", {content, 0}, false,
		                      ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoScrollbar |
		                      ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground))
			drawPage(context, barVisible);
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopID();

		const bool dirty = changed(config, config.appliedPreferences());
		if (dirty)
		{
			const float textWidth = title->CalcTextSizeA(title->FontSize, FLT_MAX, 0, getString("settings")).x;
			const ImVec2 dot{titlePos.x + textWidth + 10 * scale, start.y + frame / 2};
			draw->AddCircleFilled(dot, 3 * scale, ImGui::GetColorU32(ImLerp(Layout::accent(), Layout::ink(), 0.25f)));
			if (!nested && ImGui::IsMouseHoveringRect(titlePos, {dot.x + gap, start.y + frame}))
				ImGui::SetTooltip("%s", getString("prefs_dirty"));
		}

		if (barVisible && dirty)
		{
			const auto action = Layout::actionBar();
			if (action == UI::Decision::Accept || action == UI::Decision::Discard)
				resolveChanges(action == UI::Decision::Accept, false);
		}

		if (requestClose && !nested)
		{
			requestClose = false;
			stopListening();
			if (dirty) ImGui::OpenPopup(confirm);
			else resolveChanges(false, true);
		}
		const auto decision = UI::confirmation(confirm, getString("prefs_confirm"), getString("prefs_confirm_note"),
		                                        getString("prefs_continue"), getString("prefs_apply"),
		                                        getString("prefs_discard"));
		hadNestedPopup = GImGui->OpenPopupStack.Size > GImGui->BeginPopupStack.Size;
		if (decision == UI::Decision::Accept || decision == UI::Decision::Discard)
			resolveChanges(decision == UI::Decision::Accept, true);
		syncLiveSettings();
		ImGui::EndPopup();
	}
}
