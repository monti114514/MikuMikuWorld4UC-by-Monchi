#include "ScoreEditorWindows.h"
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
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(getString("accent_color"));
			const float side = ImGui::GetFrameHeight();
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			const float start = ImGui::GetCursorPosX();
			const float width = ImGui::GetContentRegionAvail().x;
			for (int i = 0; i < (int)UI::accentColors.size(); ++i)
			{
				if (i && ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + gap + side < start + width)
					ImGui::SameLine();
				const auto color = i == 0 ? p.userColor.toImVec4() : UI::accentColors[i];
				ImGui::PushID(i);
				if (ImGui::ColorButton("##sample", color, ImGuiColorEditFlags_NoDragDrop, {side, side}))
					p.accentColor = i;
				if (p.accentColor == i)
				{
					const auto pos = ImGui::GetItemRectMin();
					ImGui::RenderCheckMark(ImGui::GetWindowDrawList(), {pos.x + side * 0.2f, pos.y + side * 0.2f},
					                       ImGui::GetColorU32(UI::contrastText(color)), side * 0.60f);
				}
				ImGui::PopID();
			}
			float rgb[] = {p.userColor.r, p.userColor.g, p.userColor.b};
			ImGui::SetNextItemWidth(width * 0.58f);
			if (ImGui::ColorEdit3(getString("custom_color"), rgb, ImGuiColorEditFlags_NoAlpha))
			{
				p.userColor = Color(rgb[0], rgb[1], rgb[2]);
				p.accentColor = 0;
			}
		}

		void drawNumber(P& p, const Setting& item, float width)
		{
			const float font = ImGui::GetFontSize();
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
			const float field = std::min(width, 6.0f * font);
			bool changed = false;
			if (slider && width > field + 4 * font)
			{
				ImGui::SetNextItemWidth(width - field - ImGui::GetStyle().ItemSpacing.x);
				changed = ImGui::SliderFloat("##bar", &value, lo, hi, "", ImGuiSliderFlags_AlwaysClamp);
				if (changed)
				{
					const float scale = kind == Control::Speed ? 100.f : kind == Control::Limit ? 10.f : 1.f;
					value = std::round(value * scale) / scale;
				}
				ImGui::SameLine();
			}
			else ImGui::SetCursorPosX(ImGui::GetCursorPosX() + width - field);
			changed |= UI::numberField("##number", ImGuiDataType_Float, &value, format, unit, field);
			if (changed && std::isfinite(value)) target = std::clamp(value, lo, hi) / factor;
		}

		void drawControl(P& p, const Setting& item, float width, bool& backgroundChanged)
		{
			const float frame = ImGui::GetFrameHeight();
			const float font = ImGui::GetFontSize();
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			const float x = ImGui::GetCursorPosX();
			switch (item.control)
			{
			case Control::Toggle:
				ImGui::SetCursorPosX(x + std::max(0.f, width - 2.5f * font));
				UI::toggleSwitch("##switch", p.*std::get<bool P::*>(item.field));
				break;
			case Control::Pixels:
			case Control::Count:
			{
				auto member = std::get<int P::*>(item.field);
				const bool pixels = item.control == Control::Pixels;
				const bool height = member == &P::notesHeight;
				int value = height && p.matchNotesSizeToTimeline ? p.timelineWidth : p.*member;
				const float field = std::min(width, (pixels ? 6.f : 8.f) * font);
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
				drawLanguage(p, width);
				break;
			case Control::Theme:
			case Control::Profile:
			{
				const bool theme = item.control == Control::Theme;
				const int count = theme ? (int)BaseTheme::BASE_THEME_MAX : (int)Audio::soundEffectsProfileCount;
				for (int i = 0; i < count; ++i)
				{
					const auto text = theme ? getString(baseThemes[i]) : Audio::soundEffectsProfileNames[i];
					if (i && ImGui::GetItemRectMax().x + gap + frame + ImGui::CalcTextSize(text).x <
					             ImGui::GetWindowPos().x + x + width)
						ImGui::SameLine();
					else ImGui::SetCursorPosX(x);
					if (ImGui::RadioButton(text, (theme ? (int)p.baseTheme : p.seProfileIndex) == i))
					{
						if (theme) p.baseTheme = (BaseTheme)i;
						else p.seProfileIndex = i;
					}
				}
				break;
			}
			case Control::File:
			{
				ImGui::SetNextItemWidth(std::max(1.f, width - frame - gap));
				ImGui::InputTextWithHint("##path", getString("default"), &p.backgroundImage);
				if (ImGui::IsItemDeactivatedAfterEdit()) backgroundChanged = true;
				ImGui::SameLine();
				if (ImGui::Button("...", {frame, frame}))
				{
					IO::FileDialog file{};
					file.title = getString("background_image");
					file.filters = { IO::imageFilter, IO::allFilter };
					file.parentWindowHandle = Application::windowState.windowHandle;
					if (file.openFile() == IO::FileDialogResult::OK)
					{
						p.backgroundImage = file.outputFilename;
						backgroundChanged = true;
					}
				}
				break;
			}
			default:
				drawNumber(p, item, width);
			}
		}

		void drawRow(P& p, const Setting& item, bool quick, bool editPins, bool& backgroundChanged)
		{
			const float font = ImGui::GetFontSize();
			const float frame = ImGui::GetFrameHeight();
			const float width = ImGui::GetContentRegionAvail().x;
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			const float left = ImGui::GetCursorPosX();
			const float end = left + width;
			const float controlsEnd = end - (quick ? 0 : frame + gap);
			const bool stack = width < font * (quick ? 17.f : 27.f) ||
			    (quick && (item.control == Control::Profile || item.control == Control::Theme) && width < font * 26);
			const float split = stack ? left : left + width * (quick ? 0.49f : 0.52f);
			const float indent = item.dependency && !quick ? font * 1.4f : 0;
			const ImVec2 start = ImGui::GetCursorScreenPos();
			const bool enabled = item.enabled(p);

			ImGui::PushID(item.id);
			ImGui::BeginGroup();
			if (indent)
				ImGui::GetWindowDrawList()->AddLine({start.x + indent / 3, start.y - 2},
				                                 {start.x + indent / 3, start.y + frame + 2},
				                                 ImGui::GetColorU32(ImGuiCol_Text, 0.22f), 1.5f);
			ImGui::BeginDisabled(!enabled);
			ImGui::SetCursorPosX(left + indent);
			ImGui::AlignTextToFramePadding();
			ImGui::PushTextWrapPos(stack ? controlsEnd : split - gap);
			ImGui::TextUnformatted(getString(quick && item.control == Control::Limit ? "hispeed_graph_limit"
			                                 : quick && item.dependency == &P::drawHiSpeedAutomation
			                                 ? "hispeed_graph_bg_opacity" : item.label));
			ImGui::PopTextWrapPos();
			if (!stack) ImGui::SameLine(split);
			else ImGui::SetCursorPosX(left);
			drawControl(p, item, std::max(1.f, controlsEnd - split), backgroundChanged);
			ImGui::EndDisabled();
			ImGui::EndGroup();

			if (!quick)
			{
				auto& pins = p.pinnedQuickSettings;
				auto it = std::find(pins.begin(), pins.end(), item.id);
				const bool pinned = it != pins.end();
				const ImVec2 bottom(start.x + width, ImGui::GetItemRectMax().y);
				const bool show = pinned || editPins || ImGui::IsMouseHoveringRect(start, bottom) ||
				                  ImGui::IsItemFocused() || ImGui::GetID("###pin") == ImGui::GetFocusID();
				const float nextY = ImGui::GetCursorPosY();
				ImGui::SetCursorScreenPos({start.x + width - frame, start.y});
				ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{});
				if (!show) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.0f);
				if (pinned) ImGui::PushStyleColor(ImGuiCol_Text, ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab),
				                                                   ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.25f));
				if (ImGui::Button(ICON_FA_THUMBTACK "###pin", {frame, frame}))
				{
					if (pinned) pins.erase(it);
					else pins.emplace_back(item.id);
				}
				if (pinned) ImGui::PopStyleColor();
				if (!show) ImGui::PopStyleVar();
				ImGui::PopStyleColor();
				UI::tooltip(getString(pinned ? "unpin_quick_setting" : "pin_quick_setting"));
				ImGui::SetCursorPosY(nextY);
			}
			ImGui::PopID();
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
					drawRow(config, item, true, false, backgroundChangePending);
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
				if (section) { ImGui::Spacing(); ImGui::Separator(); }
				section = item.section;
				ImGui::Spacing();
				ImGui::TextColored(ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_Text),
				                          ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab), 0.32f),
				                   "%s", getString(section));
			}
			drawRow(draft, item, false, editPins, unused);
			if (item.control == Control::Theme) drawColors(draft);
		}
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
		active = requestClose = editPins = false;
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
			active = true;
			hadKeyboardNav = (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) != 0;
			ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
			ImGui::OpenPopup(window);
		}
		open = false;
		if (!active) return;

		auto* viewport = ImGui::GetMainViewport();
		const auto base = viewport->WorkPos;
		const float scale = std::max(0.5f, viewport->DpiScale);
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
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {16 * scale, 10 * scale});
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {7 * scale, 5 * scale});
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {7 * scale, 5 * scale});
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5 * scale);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 9 * scale);

		if (!ImGui::BeginPopupModal(window, nullptr, ImGuiWindowFlags_NoTitleBar |
		        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::PopStyleVar(5);
			if (!ImGui::IsPopupOpen(window) && active)
			{
				syncAudio(context, config);
				if (!hadKeyboardNav) ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
				stopListening();
				active = requestClose = editPins = false;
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
		if (!nested && !ImGui::IsWindowAppearing())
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
		const float width = ImGui::GetContentRegionAvail().x;
		const char* pins = getString(editPins ? "prefs_pins_done" : "prefs_edit_pins");
		const float pinWidth = page == Page::Keys ? 0 : ImGui::CalcTextSize(pins).x + gap * 4 + frame;
		const float titleWidth = std::max(frame, width - pinWidth - frame - gap);
		const auto start = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##move", {titleWidth, frame});
		if (ImGui::IsItemClicked()) ImGui::StartMouseMovingWindow(ImGui::GetCurrentWindow());
		auto* draw = ImGui::GetWindowDrawList();
		const std::string title = std::string(ICON_FA_COG "  ") + getString("settings");
		const float y = start.y + ImGui::GetStyle().FramePadding.y;
		draw->AddText({start.x, y}, ImGui::GetColorU32(ImGuiCol_Text), title.c_str());
		if (changed(draft, config))
		{
			const float tx = ImGui::CalcTextSize(title.c_str()).x + 2 * gap;
			if (tx + ImGui::CalcTextSize(getString("prefs_dirty")).x < titleWidth)
				draw->AddText({start.x + tx, y}, ImGui::GetColorU32(ImGuiCol_Text, 0.75f), getString("prefs_dirty"));
		}
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{});
		if (page != Page::Keys)
		{
			ImGui::SameLine();
			const std::string caption = std::string(ICON_FA_THUMBTACK "  ") + pins;
			if (ImGui::Button(caption.c_str(), {pinWidth - gap, frame})) editPins = !editPins;
		}
		ImGui::SameLine();
		if (ImGui::Button(ICON_FA_TIMES, {frame, frame})) requestClose = true;
		UI::tooltip(getString("prefs_close"));
		ImGui::PopStyleColor();

		const char* tabs[] = {"general", "timeline", "preview", "key_config"};
		for (int i = 0; i < 4; ++i)
		{
			if (i) ImGui::SameLine();
			if (UI::sectionTab(getString(tabs[i]), page == (Page)i, (width - 3 * gap) / 4))
			{
				page = (Page)i;
				stopListening();
			}
		}
		ImGui::Separator();
		const float footer = frame + 2 * ImGui::GetStyle().ItemSpacing.y + 2;
		ImGui::PushID((int)page);
		if (ImGui::BeginChild("##settings_body", {0, -footer}))
			drawPage(context);
		ImGui::EndChild();
		ImGui::PopID();
		ImGui::Separator();

		const std::string reset = std::string(ICON_FA_UNDO "  ") + getString("prefs_reset_tab");
		if (ImGui::Button(reset.c_str()))
		{
			resetPage(draft, page);
			stopListening();
			syncAudio(context, draft);
		}
		const auto* applyText = getString("prefs_apply");
		const auto* cancelText = getString("cancel");
		const float padding = ImGui::GetStyle().FramePadding.x * 2;
		const float actionWidth = ImGui::CalcTextSize(applyText).x + ImGui::CalcTextSize(cancelText).x + padding * 2 + gap;
		ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - actionWidth);
		bool discard = ImGui::Button(cancelText);
		ImGui::SameLine();
		const bool dirty = changed(draft, config);
		ImGui::BeginDisabled(!dirty);
		bool apply = UI::primaryButton(applyText);
		ImGui::EndDisabled();

		if (requestClose && !nested)
		{
			requestClose = false;
			stopListening();
			if (!dirty) discard = true;
			else ImGui::OpenPopup(confirm);
		}
		if (ImGui::BeginPopupModal(confirm, nullptr, ImGuiWindowFlags_AlwaysAutoResize |
		                         ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::TextUnformatted(getString("prefs_confirm"));
			ImGui::Spacing();
			const bool back = ImGui::Button(getString("prefs_continue")) || (escape && !ImGui::IsWindowAppearing());
			ImGui::SameLine();
			discard = ImGui::Button(getString("prefs_discard"));
			ImGui::SameLine();
			apply = UI::primaryButton(applyText);
			if (back || discard || apply) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if (discard || apply) finish(context, apply);
		ImGui::EndPopup();
		ImGui::PopStyleVar(5);
	}
}
