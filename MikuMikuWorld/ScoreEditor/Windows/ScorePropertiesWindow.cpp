#include "ScoreEditorWindows.h"
#include "Inspector.h"
#include "../../Application.h"
#include "../../AudioTrackUtils.h"
#include "../../File.h"
#include "ScoreContext.h"

namespace MikuMikuWorld
{
	namespace
	{
		using namespace Inspector;

		void drawStats(const ScoreStats& stats)
		{
			const float s = unit();
			const float width = ImGui::GetContentRegionAvail().x;
			const int columns = width >= 220*s ? 2 : 1;
			const float column = width/columns;
			const auto origin = ImGui::GetCursorScreenPos();
			auto* draw = ImGui::GetWindowDrawList();
			auto total = [&](int i, const char* key, int count) {
				const auto pos = origin + ImVec2{width/2*i + 4*s, 3*s};
				ImGui::SetCursorScreenPos(pos);
				ImGui::TextColored(Layout::muted(), "%s", getString(key));
				ImGui::SetCursorScreenPos(pos + ImVec2{0, 21*s});
				Typography::Scope title(Typography::Role::Title);
				ImGui::Text("%d", count);
			};
			total(0, "inspector_total", stats.getTotal());
			total(1, "combo", stats.getCombo());
			ImGui::SetCursorScreenPos(origin);
			ImGui::Dummy({width, 55*s});
			divider();

			const float height = 52*s;
			auto stat = [&](int index, TimelineMode mode, const char* key, int count) {
				const auto start = ImGui::GetCursorScreenPos();
				const auto pos = start + ImVec2{(index%columns)*column, 0};
				const auto end = pos + ImVec2{column,height};
				const auto label = getString(key);
				statIcon(mode, pos + ImVec2{23*s,height/2}, 28*s);
				const auto text = pos + ImVec2{46*s,5*s};
				{
					Typography::Scope captionFont(Typography::Role::Caption);
					ImGui::PushStyleColor(ImGuiCol_Text, Layout::muted());
					ImGui::RenderTextEllipsis(draw, text, end, end.x-3*s, end.x-3*s, label, nullptr, nullptr);
					if (ImGui::CalcTextSize(label).x > column-49*s && ImGui::IsWindowHovered() &&
					    ImGui::IsMouseHoveringRect(pos, end))
						ImGui::SetTooltip("%s", label);
					ImGui::PopStyleColor();
				}
				{
					Typography::Scope numberFont(Typography::Role::Section);
					const auto value = std::to_string(count);
					ImGui::RenderTextClipped(text+ImVec2{0,18*s}, end, value.c_str(), nullptr, nullptr);
				}
				if ((index+1)%columns == 0) ImGui::Dummy({width,height});
			};
			stat(0, TimelineMode::InsertTap, "taps", stats.getTaps());
			stat(1, TimelineMode::InsertFlick, "flicks", stats.getFlicks());
			stat(2, TimelineMode::InsertLong, "holds", stats.getHolds());
			stat(3, TimelineMode::InsertLongMid, "steps", stats.getSteps());
			stat(4, TimelineMode::MakeFriction, "traces", stats.getTraces());
			stat(5, TimelineMode::InsertGuide, "guides", stats.getGuides());
			{
				Typography::Scope captionFont(Typography::Role::Caption);
				caption(getString("inspector_stats_hint"));
			}
			divider();
			const auto pos = ImGui::GetCursorScreenPos();
			statIcon(TimelineMode::InsertHiSpeed, pos+ImVec2{23*s,16*s}, 28*s);
			const auto count = std::to_string(stats.getHiSpeeds());
			const auto end = pos+ImVec2{width-4*s,32*s};
			ImGui::RenderTextClipped(pos+ImVec2{46*s,0}, end-ImVec2{ImGui::CalcTextSize(count.c_str()).x+4*s,0},
			                         getString("hispeeds"), nullptr, nullptr, {0,0.5f});
			ImGui::RenderTextClipped(pos, end, count.c_str(), nullptr, nullptr, {1,0.5f});
			ImGui::Dummy({width,32*s});
		}

		// Browse and manual input share a draft so cancelling never changes the chart.
		bool filePicker(const char* key, std::string& path, std::string& draft, bool jacket, bool warn)
		{
			if (!ImGui::BeginPopup(key)) return false;
			const float s = unit();
			if (ImGui::IsWindowAppearing()) draft = path;
			const float width = std::min(400*s, ImGui::GetMainViewport()->WorkSize.x*0.8f);
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8*s, 8*s});
			heading(jacket ? ICON_FA_IMAGE : ICON_FA_MUSIC, key);
			const auto browse = getString("inspector_browse");
			if (ImGui::Button(browse))
			{
				IO::FileDialog dialog{};
				dialog.title = getString(key);
				dialog.filters = {jacket ? IO::imageFilter : IO::audioFilter};
				dialog.parentWindowHandle = Application::windowState.windowHandle;
				if (dialog.openFile() == IO::FileDialogResult::OK)
					draft = dialog.outputFilename;
			}
			ImGui::SetNextItemWidth(width);
			ImGui::InputTextWithHint("##path", getString("inspector_path"), &draft, ImGuiInputTextFlags_AutoSelectAll);
			const bool different = draft != path;
			if (different && warn)
			{
				ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+width);
				ImGui::TextColored(ImLerp(Layout::accent(), Layout::ink(), 0.6f), "%s", getString("inspector_music_warning"));
				ImGui::PopTextWrapPos();
			}
			const float button = std::min(width/2 - 4*s, 108*s);
			ImGui::SetCursorPosX(ImGui::GetCursorPosX()+width-2*button-8*s);
			if (Layout::quietButton(getString("cancel"), {button,0})) ImGui::CloseCurrentPopup();
			ImGui::SameLine();
			ImGui::BeginDisabled(!different);
			const bool apply = UI::primaryButton(getString("prefs_accept"), {button,0});
			ImGui::EndDisabled();
			if (apply)
			{
				path = draft;
				ImGui::CloseCurrentPopup();
			}
			ImGui::PopStyleVar();
			ImGui::EndPopup();
			return apply;
		}

		void drawMetadata(EditorScoreData& data, std::string& draft)
		{
			const float s = unit();
			const float room = ImGui::GetContentRegionAvail().x - 6*s;
			const bool compact = room < 222*s;
			const float side = std::min(88*s, std::max(1.f, room));
			const auto start = ImGui::GetCursorScreenPos() + ImVec2{3*s,0};
			auto* draw = ImGui::GetWindowDrawList();
			ImGui::SetCursorScreenPos(start);
			ImGui::BeginGroup();
			const auto end = start + ImVec2{side,side};
			if (data.jacket.getTexID())
				draw->AddImageRounded((ImTextureID)(intptr_t)data.jacket.getTexID(), start, end,
				                      {0,0}, {1,1}, IM_COL32_WHITE, 6*s);
			else
			{
				draw->AddRectFilled(start, end, ImGui::GetColorU32(ImGuiCol_FrameBg), 6*s);
				ImGui::RenderTextClipped(start, end, ICON_FA_IMAGE, nullptr, nullptr, {0.5f,0.5f});
			}
			if (ImGui::InvisibleButton("##cover", {side,side})) ImGui::OpenPopup("jacket");
			if (ImGui::IsItemHovered())
			{
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				draw->AddRect(start, end, ImGui::GetColorU32(Layout::accent()), 6*s);
			}
			data.jacket.draw();
			ImGui::Dummy({0, 6*s});
			std::string file = data.jacket.getFilename();
			const auto change = IO::formatString("%s %s", getString("jacket"), ICON_FA_CARET_DOWN);
			if (ImGui::Button(change.c_str(), {side,0})) ImGui::OpenPopup("jacket");
			UI::tooltip(file.empty() ? getString("inspector_change") : file.c_str());
			if (filePicker("jacket", file, draft, true, false)) data.jacket.load(file);
			ImGui::EndGroup();
			if (!compact) ImGui::SameLine(0, 12*s);
			else
			{
				ImGui::Dummy({0, 8*s});
				ImGui::SetCursorPosX(ImGui::GetCursorPosX()+3*s);
			}
			ImGui::BeginGroup();
			auto field = [&](const char* key, std::string& value) {
				ImGui::PushID(key);
				{
					Typography::Scope captionFont(Typography::Role::Caption);
					ImGui::TextColored(Layout::muted(), "%s", getString(key));
				}
				ImGui::Dummy({0, 2*s});
				ImGui::SetNextItemWidth(std::max(1.f, room - (compact ? 0 : side+12*s)));
				ImGui::InputText("##text", &value);
				ImGui::PopID();
			};
			field("title", data.title);
			ImGui::Dummy({0, 5*s});
			field("artist", data.artist);
			ImGui::Dummy({0, 5*s});
			field("designer", data.designer);
			ImGui::EndGroup();
		}

		bool musicRow(const ScoreContext& context, std::string& music, std::string& draft)
		{
			const float s = unit();
			Layout::Row row(44*s);
			const auto label = getString("inspector_change");
			const float button = ImGui::CalcTextSize(label).x + 18*s;
			const auto pos = row.start + ImVec2{3*s,3*s};
			const float right = row.start.x + row.width - button - 10*s;
			const auto filename = music.empty() ? std::string(getString("inspector_unset")) : IO::File::getFilename(music);
			{
				Typography::Scope captionFont(Typography::Role::Caption);
				ImGui::PushStyleColor(ImGuiCol_Text, Layout::muted());
				ImGui::RenderTextClipped(pos, {right,pos.y+17*s}, getString("music_file"), nullptr, nullptr);
				ImGui::PopStyleColor();
			}
			ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), pos+ImVec2{0,17*s}, {right,pos.y+38*s},
			                          right, right, filename.c_str(), nullptr, nullptr);
			if (row.hovered && !music.empty() && ImGui::GetIO().MousePos.x < right)
				ImGui::SetTooltip("%s", music.c_str());
			ImGui::SetCursorScreenPos(row.start + ImVec2{row.width-button-3*s,(row.height-ImGui::GetFrameHeight())/2});
			if (ImGui::Button(label, {button,0})) ImGui::OpenPopup("music_file");
			row.finish();
			if (!ImGui::IsPopupOpen("music_file")) return false;
			const bool warn = context.score.audioTrack.locked || context.workingData.musicOffset != 0 ||
			                  AudioTrackUtils::hasAudioTrackEdits(context.score);
			return filePicker("music_file", music, draft, false, warn);
		}
	}

	void ScorePropertiesWindow::update(ScoreContext& context)
	{
		using namespace Inspector;
		const float tab = std::min(104*unit(), (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x)/2);
		if (UI::sectionTab(getString("inspector_info"), !statistics, tab)) statistics = false;
		ImGui::SameLine();
		if (UI::sectionTab(getString("statistics"), statistics, tab)) statistics = true;
		// The tabs draw their own underline. Give child frames a real inset on
		// both sides so the clip rect can't cut through rounded input borders.
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {4*unit(), 7*unit()});
		const bool visible = ImGui::BeginChild(statistics ? "##stats" : "##details", {}, false,
		                                       ImGuiWindowFlags_AlwaysUseWindowPadding);
		ImGui::PopStyleVar();
		if (visible)
		{
			if (statistics) drawStats(context.scoreStats);
			else
			{
				auto& data = context.workingData;
				drawMetadata(data, fileDraft);
				divider();
				heading(ICON_FA_MUSIC, "inspector_audio");
				std::string music = data.musicFilename;
				if (musicRow(context, music, fileDraft))
				{
					pendingLoadMusicFilename = std::move(music);
					isPendingLoadMusic = true;
				}
				context.commitProperties(ImGui::GetActiveID());
				{
					Field offset("inspector_offset", 118);
					float value = data.musicOffset;
					ImGui::SetNextItemWidth(offset.width);
					if (ImGui::DragFloat("##offset", &value, 1.f, 0.f, 0.f, "%.3f ms") &&
					    std::isfinite(value) && value != data.musicOffset)
					{
						data.musicOffset = value;
						context.commitProperties(ImGui::GetActiveID());
						const auto result = AudioTrackUtils::refreshPlaybackAudio(context);
						if (!result.isOk())
							IO::messageBox(APP_NAME, result.getMessage(), IO::MessageBoxButtons::Ok,
							               IO::MessageBoxIcon::Warning);
					}
				}
				bool locked = context.score.audioTrack.locked;
				if (toggle("audio_lock", locked))
				{
					Score prev = context.score;
					context.score.audioTrack.locked = locked;
					context.pushHistory("Toggle Audio Lock", std::move(prev));
				}
				divider();
				heading(ICON_FA_SLIDERS_H, "inspector_play");
				if (number("life_point", data.baseLifePoint, 10, 999999))
					context.commitProperties(ImGui::GetActiveID());
				if (number("lane_extension", data.laneExtension, 0, 100, getString("inspector_lanes")))
					context.commitProperties(ImGui::GetActiveID());
			}
		}
		ImGui::EndChild();
	}
}
