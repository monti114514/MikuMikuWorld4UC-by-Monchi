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
		constexpr auto modalFlags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar |
		                            ImGuiWindowFlags_NoSavedSettings;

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
			const float scale = Layout::unit();
			const float gap = 6 * scale;
			const float available = ImGui::GetContentRegionAvail().x - Layout::gutter();
			const auto label = getString("accent_color");
			const int samples = static_cast<int>(UI::accentColors.size()) - 1;
			const auto custom = getString("prefs_custom");
			const float customWidth = ImGui::CalcTextSize(custom).x + 36 * scale;
			const float side = std::clamp((available - customWidth - 150 * scale) / samples - gap,
			                              18 * scale, 24 * scale);
			const float paletteWidth = samples * (side + gap) + customWidth;
			const bool wrap = paletteWidth + ImGui::CalcTextSize(label).x + 24 * scale > available;
			const float offset = wrap ? Layout::rowHeight() : 0;
			Layout::Row row(Layout::rowHeight() + offset);
			row.at(6 * scale);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(label);
			const float x = std::max(0.f, available - paletteWidth);
			for (int i = 1; i <= samples; ++i)
			{
				row.at(x + (i - 1) * (side + gap), offset + (ImGui::GetFrameHeight() - side) / 2);
				const auto color = UI::accentColors[i];
				ImGui::PushID(i);
				if (ImGui::ColorButton("##sample", color, ImGuiColorEditFlags_NoDragDrop, {side, side}))
					p.accentColor = i;
				if (p.accentColor == i)
				{
					const auto pos = ImGui::GetItemRectMin();
					ImGui::RenderCheckMark(ImGui::GetWindowDrawList(), {pos.x + side * 0.18f, pos.y + side * 0.18f},
					                       ImGui::GetColorU32(UI::contrastText(color)), side * 0.64f);
				}
				ImGui::PopID();
			}

			row.at(available - customWidth, offset);
			const bool selected = p.accentColor == 0;
			const auto caption = std::string(selected ? ICON_FA_CHECK " " : ICON_FA_PALETTE " ") + custom;
			if (selected) ImGui::PushStyleColor(ImGuiCol_Border, Layout::accent());
			if (ImGui::Button(caption.c_str(), {customWidth, 0}))
				ImGui::OpenPopup("##custom_color");
			if (selected) ImGui::PopStyleColor();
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

		void drawChoices(P& p, bool theme, float width)
		{
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			const int count = theme ? (int)BaseTheme::BASE_THEME_MAX : (int)Audio::soundEffectsProfileCount;
			auto label = [&](int index) {
				return theme ? getString(baseThemes[index]) : Audio::soundEffectsProfileNames[index];
			};
			float longest = 0;
			for (int i = 0; i < count; ++i)
				longest = std::max(longest, ImGui::CalcTextSize(label(i)).x);
			const float button = std::min(longest + 40 * Layout::unit(), (width - (count - 1) * gap) / count);
			const float start = ImGui::GetCursorPosX() + width - count * button - (count - 1) * gap;
			for (int i = 0; i < count; ++i)
			{
				if (i) ImGui::SameLine();
				else ImGui::SetCursorPosX(start);
				const bool selected = (theme ? (int)p.baseTheme : p.seProfileIndex) == i;
				ImGui::PushID(i);
				if (selected)
				{
					ImGui::PushStyleColor(ImGuiCol_Border, ImLerp(Layout::accent(), Layout::ink(), 0.22f));
					ImGui::PushStyleColor(ImGuiCol_Button, ImLerp(Layout::body(), Layout::accent(), 0.15f));
				}
				const bool tick = selected && ImGui::CalcTextSize(label(i)).x + 32 * Layout::unit() <= button;
				const auto caption = std::string(tick ? ICON_FA_CHECK " " : "") + label(i);
				if (ImGui::Button(caption.c_str(), {button, 0}))
				{
					if (theme) p.baseTheme = (BaseTheme)i;
					else p.seProfileIndex = i;
				}
				if (selected) ImGui::PopStyleColor(2);
				UI::tooltip(label(i));
				ImGui::PopID();
			}
		}

		// The standard slider still handles dragging, keyboard stepping and focus.
		bool drawSlider(float& value, float lo, float hi, float width, const char* format)
		{
			ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
			for (auto col : {ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive,
			                 ImGuiCol_SliderGrab, ImGuiCol_SliderGrabActive, ImGuiCol_Text})
				ImGui::PushStyleColor(col, ImVec4{});
			ImGui::SetNextItemWidth(width);
			const bool edited = ImGui::SliderFloat("##bar", &value, lo, hi, format,
			                                      ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp);
			ImGui::PopStyleColor(6);
			ImGui::PopStyleVar();

			const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
			const float scale = Layout::unit();
			const float y = std::floor((a.y + b.y) / 2);
			const float x0 = a.x + 7 * scale, x1 = b.x - 7 * scale;
			const float x = ImLerp(x0, x1, std::clamp((value - lo) / (hi - lo), 0.f, 1.f));
			auto* draw = ImGui::GetWindowDrawList();
			const auto color = ImGui::GetColorU32(Layout::accent());
			draw->AddLine({x0,y}, {x1,y}, ImGui::GetColorU32(ImGuiCol_Text, 0.26f), 4 * scale);
			draw->AddLine({x0,y}, {x,y}, color, 4 * scale);
			draw->AddCircleFilled({x,y}, (ImGui::IsItemActive() || ImGui::IsItemHovered() ? 8 : 7) * scale, color);
			return edited;
		}

		void drawNumber(P& p, const Setting& item, float width)
		{
			const float scale = Layout::unit();
			const auto kind = item.control;
			const bool percent = kind == Control::Percent || kind == Control::Opacity;
			const bool slider = kind != Control::Multiplier;
			const char* unit = percent ? "%" : kind == Control::Time ? "ms" : kind == Control::Speed ? "" : "x";
			const char* format = percent ? "%.0f" : kind == Control::Time ? "%g"
			                     : kind == Control::Speed ? "%.2f" : "%.1f";
			const float lo = kind == Control::Opacity || kind == Control::Time ? 10.0f
			                 : percent ? 0.0f : slider ? 1.0f : 0.1f;
			const float hi = percent ? 100.0f : kind == Control::Time ? 150.0f
			                 : kind == Control::Limit ? 10.0f : kind == Control::Speed ? 12.0f : FLT_MAX;
			float& target = p.*std::get<float P::*>(item.field);
			const float factor = percent ? 100.0f : 1.0f;
			float value = target * factor;
			const float field = std::min(width, 88 * scale);
			bool changed = false;
			if (slider && width > field + 64 * scale)
			{
				changed = drawSlider(value, lo, hi, width - field - ImGui::GetStyle().ItemSpacing.x,
				                     kind == Control::Time ? "%.0f" : format);
				ImGui::SameLine();
			}
			else ImGui::SetCursorPosX(ImGui::GetCursorPosX() + width - field);
			changed |= UI::numberField("##number", ImGuiDataType_Float, &value, format, unit, field);
			if (changed && std::isfinite(value)) target = std::clamp(value, lo, hi) / factor;
		}

		void drawControl(P& p, const Setting& item, float width, bool& backgroundChanged)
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
			case Control::Pixels:
			case Control::Count:
			{
				auto member = std::get<int P::*>(item.field);
				const bool pixels = item.control == Control::Pixels;
				const bool height = member == &P::notesHeight;
				int value = height && p.matchNotesSizeToTimeline ? p.timelineWidth : p.*member;
				const float field = std::min(width, 88 * scale);
				ImGui::SetCursorPosX(x + width - field);
				if (UI::numberField("##number", ImGuiDataType_S32, &value, "%d", pixels ? "px" : "", field))
				{
					const int lo = !pixels ? 1 : height ? MIN_NOTES_HEIGHT : MIN_LANE_WIDTH;
					const int hi = !pixels ? INT_MAX : height ? MAX_NOTES_HEIGHT : MAX_LANE_WIDTH;
					p.*member = std::clamp(value, lo, hi);
				}
				break;
			}
			case Control::Language:
				ImGui::SetCursorPosX(x + std::max(0.f, width - 198 * scale));
				drawLanguage(p, std::min(width, 198 * scale));
				break;
			case Control::Theme:
			case Control::Profile:
				drawChoices(p, item.control == Control::Theme, width);
				break;
			case Control::File:
			{
				auto& path = p.*std::get<std::string P::*>(item.field);
				const bool timeline = item.page == Page::Timeline;
				ImGui::SetNextItemWidth(std::max(1.f, width - frame - gap));
				ImGui::InputTextWithHint("##path", getString("default"), &path);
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
				drawNumber(p, item, width);
			}
		}

		void drawRow(P& p, const Setting& item, bool quick, bool& backgroundChanged)
		{
			const float scale = Layout::unit();
			const float frame = ImGui::GetFrameHeight();
			const float width = ImGui::GetContentRegionAvail().x;
			const float indent = item.dependency && !quick ? 24 * scale : 6 * scale;
			const float right = width - (quick ? 0 : Layout::gutter());
			const float controlWidth = std::min(272 * scale, right * (quick ? 0.52f : 0.445f));
			const bool shift = !quick && item.field == Field{&P::scrollSpeedShift};
			const char* key = item.label;
			if (shift) key = "scroll_speed_normal";
			if (quick && item.control == Control::Limit) key = "hispeed_graph_limit";
			if (quick && item.control == Control::Percent && item.dependency == &P::drawHiSpeedAutomation)
				key = "hispeed_graph_bg_opacity";
			if (quick && item.control == Control::Count)
				key = item.field == Field{&P::autoSaveInterval} ? "auto_save_interval" : "auto_save_count";
			if (quick && item.field == Field{&P::pvBackgroundBrightness}) key = "prefs_preview_brightness";
			const bool prefix = quick && (item.control == Control::File || item.label == std::string_view("prefs_show_background"));
			const std::string caption = prefix ? std::string(getString(tabs[(int)item.page])) + " · " + getString(key)
			                                   : getString(key);
			const auto label = caption.c_str();
			const float labelWidth = ImGui::CalcTextSize(label).x + (shift ? 54 * scale : 0);
			const bool simple = item.control == Control::Toggle || item.control == Control::Count ||
			                    item.control == Control::Pixels || item.control == Control::Multiplier;
			const float needed = simple ? (item.control == Control::Toggle ? 38 : 88) * scale : controlWidth;
			const bool stack = labelWidth + indent + needed + 12 * scale > right ||
			                   (!simple && controlWidth < 168 * scale);
			const float field = stack ? right : simple ? needed : controlWidth;
			const float offset = stack ? Layout::rowHeight() : 0;
			ImGui::PushID(item.id);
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
			drawControl(p, item, field, backgroundChanged);
			ImGui::EndDisabled();

			if (!quick)
			{
				auto& pins = p.pinnedQuickSettings;
				auto it = std::find(pins.begin(), pins.end(), item.id);
				const bool pinned = it != pins.end();
				const bool show = pinned || row.hovered ||
				                  ImGui::GetID("###pin") == ImGui::GetFocusID();
				row.at(width - frame - 2 * scale);
				if (Layout::quietButton(ICON_FA_THUMBTACK "###pin", {frame, frame}, show, pinned))
				{
					if (pinned) pins.erase(it);
					else pins.emplace_back(item.id);
				}
				UI::tooltip(getString(pinned ? "unpin_quick_setting" : "pin_quick_setting"));
			}
			row.finish();
			ImGui::PopID();
		}

		void drawResetSection(P& draft, Page& target)
		{
			constexpr const char* popup = "###reset_preferences";
			const float scale = Layout::unit();
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			Layout::section(ICON_FA_UNDO, getString("prefs_reset_section"), false);
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
			ImGui::Indent(6 * scale);
			const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
			for (int i = 0; i < IM_ARRAYSIZE(tabs); ++i)
			{
				const auto label = std::string(getString(tabs[i])) + "…";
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
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {18 * scale, 18 * scale});
			if (ImGui::BeginPopupModal(popup, nullptr, modalFlags))
			{
				{
					Typography::Scope heading(Typography::Role::Section);
					ImGui::Text(getString("prefs_reset_prompt"), getString(tabs[static_cast<int>(target)]));
				}
				ImGui::TextColored(Layout::muted(), "%s", getString("prefs_reset_note"));
				ImGui::Spacing();
				if (ImGui::Button(getString("cancel")) ||
				    (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsWindowAppearing()))
					ImGui::CloseCurrentPopup();
				ImGui::SameLine();
				if (UI::primaryButton(getString("prefs_reset_action")))
				{
					resetPage(draft, target);
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndPopup();
			}
			ImGui::PopStyleVar(2);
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
					drawRow(config, item, true, backgroundChangePending);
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
		if (!shown) ImGui::TextDisabled("%s", getString("no_pinned_settings"));
	}

	void SettingsWindow::drawPage(ScoreContext& context)
	{
		if (page == Page::Keys) { updateKeyConfig(); return; }
		const char* section = nullptr;
		bool unused = false;
		for (const auto& item : settings)
		{
			if (item.page != page) continue;
			if (!section || std::strcmp(section, item.section))
			{
				const char* icon = ICON_FA_SLIDERS_H;
				if (!std::strcmp(item.section, "prefs_environment")) icon = ICON_FA_DESKTOP;
				if (!std::strcmp(item.section, "prefs_sound")) icon = ICON_FA_VOLUME_UP;
				if (!std::strcmp(item.section, "auto_save")) icon = ICON_FA_SAVE;
				if (!std::strcmp(item.section, "theme")) icon = ICON_FA_PALETTE;
				if (!std::strcmp(item.section, "prefs_lanes")) icon = ICON_FA_COLUMNS;
				if (!std::strcmp(item.section, "prefs_hispeed")) icon = ICON_FA_CHART_LINE;
				if (!std::strcmp(item.section, "scrolling")) icon = ICON_FA_ARROWS_ALT_V;
				if (!std::strcmp(item.section, "prefs_playback")) icon = ICON_FA_PLAY;
				if (!std::strcmp(item.section, "background")) icon = ICON_FA_IMAGE;
				if (!std::strcmp(item.section, "visuals")) icon = ICON_FA_EYE;
				Layout::section(icon, getString(item.section), !section);
				section = item.section;
			}
			drawRow(draft, item, false, unused);
			if (item.control == Control::Theme) drawColors(draft);
		}
		if (page == Page::General) drawResetSection(draft, resetTarget);
		syncAudio(context, draft);
	}

	void SettingsWindow::finish(ScoreContext& context, bool apply)
	{
		if (apply)
		{
			if (draft.backgroundImage != config.backgroundImage) isBackgroundChangePending = true;
			if (draft.vsync != Application::windowState.vsync)
			{
				Application::windowState.vsync = draft.vsync;
				glfwSwapInterval(draft.vsync ? 1 : 0);
			}
			static_cast<P&>(config) = draft;
		}
		syncAudio(context, config);
		stopListening();
		active = requestClose = false;
		if (!hadKeyboardNav) ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
		ImGui::CloseCurrentPopup();
	}

	void SettingsWindow::update(ScoreContext& context)
	{
		constexpr const char* window = "###settings";
		constexpr const char* confirm = "###apply_preferences";
		if (open && !active)
		{
			draft = config;
			hadNestedPopup = false;
			active = true;
			hadKeyboardNav = (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) != 0;
			ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
			ImGui::OpenPopup(window);
		}
		open = false;
		if (!active) return;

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
		ImGui::SetNextWindowPos(pos, ImGuiCond_Appearing);
		ImGui::SetNextWindowSize(size, ImGuiCond_Appearing);
		ImGui::SetNextWindowSizeConstraints(minimum, {w, h});
		Layout::Style style(scale);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
		const bool visible = ImGui::BeginPopupModal(window, nullptr, ImGuiWindowFlags_NoTitleBar |
		        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings);
		ImGui::PopStyleVar();
		if (!visible)
		{
			if (!ImGui::IsPopupOpen(window) && active)
			{
				syncAudio(context, config);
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
		const float titleWidth = std::max(frame, width - frame - gap);
		ImGui::SetCursorPos({margin, 8 * scale});
		const auto start = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##move", {titleWidth, frame});
		if (ImGui::IsItemClicked()) ImGui::StartMouseMovingWindow(ImGui::GetCurrentWindow());
		auto* draw = ImGui::GetWindowDrawList();
		draw->AddText({start.x + scale * 4, start.y + 6 * scale}, ImGui::GetColorU32(Layout::muted()),
		              ICON_FA_SLIDERS_H);
		auto* title = Typography::font(Typography::Role::Title);
		const ImVec2 titlePos{start.x + 26 * scale, start.y + (frame - title->FontSize) / 2};
		draw->AddText(title, title->FontSize, titlePos, ImGui::GetColorU32(ImGuiCol_Text), getString("settings"));

		ImGui::SameLine();
		if (Layout::quietButton(ICON_FA_TIMES, {frame, frame})) requestClose = true;
		UI::tooltip(getString("prefs_close"));

		ImGui::SetCursorPos({margin - 6 * scale, frame + 12 * scale});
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
			if (UI::sectionTab(label, page == (Page)i, tabWidth))
			{
				page = (Page)i;
				stopListening();
			}
			if (tabWidths[i] - 26 * scale + gap * 2 > tabWidth) UI::tooltip(label);
		}
		ImGui::Separator();
		const float footer = frame + 24 * scale;
		ImGui::PushID((int)page);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {margin, 6 * scale});
		if (ImGui::BeginChild("##settings_body", {0, -footer}, false, ImGuiWindowFlags_AlwaysUseWindowPadding))
			drawPage(context);
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopID();
		ImGui::Separator();

		const float footerY = actual.y - frame - 12 * scale;
		const bool dirty = changed(draft, config);
		const auto* applyText = getString("prefs_apply");
		const auto* cancelText = getString("cancel");
		const auto* closeText = getString("prefs_close_only");
		const float padding = ImGui::GetStyle().FramePadding.x * 2;
		const float actionWidth = dirty ? ImGui::CalcTextSize(applyText).x + ImGui::CalcTextSize(cancelText).x
		                                 + padding * 2 + gap : ImGui::CalcTextSize(closeText).x + 4 * gap;
		if (dirty)
		{
			const float textWidth = title->CalcTextSizeA(title->FontSize, FLT_MAX, 0, getString("settings")).x;
			const ImVec2 dot{titlePos.x + textWidth + 10 * scale, start.y + frame / 2};
			draw->AddCircleFilled(dot, 3 * scale, ImGui::GetColorU32(ImLerp(Layout::accent(), Layout::ink(), 0.25f)));
			if (!nested && ImGui::IsMouseHoveringRect(titlePos, {dot.x + gap, start.y + frame}))
				ImGui::SetTooltip("%s", getString("prefs_dirty"));
		}

		ImGui::SetCursorPos({actual.x - actionWidth - margin, footerY});
		bool apply = false, discard = false;
		if (dirty)
		{
			discard = ImGui::Button(cancelText);
			ImGui::SameLine();
			apply = UI::primaryButton(applyText);
		}
		else discard = ImGui::Button(closeText, {actionWidth, frame});

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {margin, margin});
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
		if (requestClose && !nested)
		{
			requestClose = false;
			stopListening();
			if (!dirty) discard = true;
			else ImGui::OpenPopup(confirm);
		}
		if (ImGui::BeginPopupModal(confirm, nullptr, modalFlags))
		{
			{
				Typography::Scope heading(Typography::Role::Section);
				ImGui::TextUnformatted(getString("prefs_confirm"));
			}
			ImGui::Spacing();
			const bool back = ImGui::Button(getString("prefs_continue")) || (escape && !ImGui::IsWindowAppearing());
			ImGui::SameLine();
			discard = ImGui::Button(getString("prefs_discard"));
			ImGui::SameLine();
			apply = UI::primaryButton(applyText);
			if (back || discard || apply) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		ImGui::PopStyleVar(2);
		hadNestedPopup = GImGui->OpenPopupStack.Size > GImGui->BeginPopupStack.Size;
		if (discard || apply) finish(context, apply);
		ImGui::EndPopup();
	}
}
