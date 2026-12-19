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
				if (i == 0 && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", getString("inspector_stats_hint"));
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

		bool chooseFile(const char* key, std::string& path, const IO::FileDialogFilter& filter)
		{
			IO::FileDialog dialog{};
			dialog.title = getString(key);
			dialog.filters = {filter};
			dialog.parentWindowHandle = Application::windowState.windowHandle;
			if (dialog.openFile() != IO::FileDialogResult::OK) return false;
			path = std::move(dialog.outputFilename);
			return true;
		}

		void drawMetadata(EditorScoreData& data)
		{
			const float s = unit();
			const float room = std::max(1.f, ImGui::GetContentRegionAvail().x - 6*s);
			const bool compact = room < 218*s;
			const float captionHeight = Typography::font(Typography::Role::Caption)->FontSize;
			const float top = 3*s;
			const float height = 3*(captionHeight+2*s+ImGui::GetFrameHeight()) + 10*s;
			const float side = std::min(compact ? std::min(room,80*s) : room*0.38f, height-top);
			const auto origin = ImGui::GetCursorScreenPos() + ImVec2{3*s,0};
			const auto start = origin + ImVec2{0,top};
			const auto end = start + ImVec2{side,side};
			ImGui::SetCursorScreenPos(start);
			if (ImGui::Button("##jacket", {side,side}))
			{
				std::string file;
				if (chooseFile("jacket", file, IO::imageFilter)) data.jacket.load(file);
			}
			const bool hovered = ImGui::IsItemHovered();
			if (ImGui::IsItemClicked(ImGuiMouseButton_Middle) && !data.jacket.getFilename().empty())
				data.jacket.clear();
			if (ImGui::BeginPopupContextItem("##cover_menu"))
			{
				if (ImGui::MenuItem(getString("clear"), nullptr, false, !data.jacket.getFilename().empty()))
					data.jacket.clear();
				ImGui::EndPopup();
			}
			auto* draw = ImGui::GetWindowDrawList();
			if (data.jacket.getTexID())
				draw->AddImageRounded((ImTextureID)(intptr_t)data.jacket.getTexID(), start, end,
				                      {0,0}, {1,1}, IM_COL32_WHITE, 6*s);
			else
			{
				draw->AddRectFilled(start, end, ImGui::GetColorU32(ImGuiCol_FrameBg), 6*s);
				ImGui::RenderTextClipped(start, end, ICON_FA_IMAGE, nullptr, nullptr, {0.5f,0.5f});
			}
			if (hovered)
			{
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				draw->AddRectFilled(start, end, IM_COL32(0,0,0,130), 6*s);
				ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32_WHITE);
				ImGui::RenderTextClipped(start, end, ICON_FA_FOLDER_OPEN, nullptr, nullptr, {0.5f,0.5f});
				ImGui::PopStyleColor();
				if (!data.jacket.getTexID()) UI::tooltip(getString("jacket"));
			}
			data.jacket.draw();

			// Share the top anchor rather than inheriting the button's text baseline.
			ImGui::SetCursorScreenPos(origin + (compact ? ImVec2{0, top+side+8*s} : ImVec2{side+12*s,0}));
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

		void laneExtension(ScoreContext& context)
		{
			const float s = unit();
			const float h = ImGui::GetFrameHeight();
			const float width = 46*s;
			const auto label = getString("lane_extension");
			const bool stack = ImGui::GetContentRegionAvail().x < ImGui::CalcTextSize(label).x + width + 2*h + 14*s;
			ImGui::PushID("lane_extension");
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(label);
			if (!stack) ImGui::SameLine(0, 8*s);

			auto& value = context.workingData.laneExtension;
			int next = value;
			if (UI::transparentButton(ICON_FA_MINUS, {h,h}, true, value > 0)) --next;
			ImGui::SameLine(0, 2*s);
			UI::numberField("##count", ImGuiDataType_S32, &next, "%d", "", width);
			ImGui::SameLine(0, 2*s);
			if (UI::transparentButton(ICON_FA_PLUS, {h,h}, true, value < 100)) ++next;
			next = std::clamp(next, 0, 100);
			if (value != next)
			{
				value = next;
				context.commitProperties(ImGui::GetActiveID());
			}
			ImGui::PopID();
		}

		bool musicRow(const ScoreContext& context, std::string& music)
		{
			const float s = unit();
			Layout::Row row(44*s);
			ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
			const bool browse = ImGui::Button("##choose_music", {std::max(1.f, row.width), row.height});
			ImGui::PopStyleVar();
			const bool hovered = ImGui::IsItemHovered();
			const auto pos = row.start + ImVec2{3*s,3*s};
			const float right = row.start.x + row.width - 30*s;
			const auto filename = music.empty() ? std::string(getString("inspector_unset")) : IO::File::getFilename(music);
			{
				Typography::Scope captionFont(Typography::Role::Caption);
				ImGui::PushStyleColor(ImGuiCol_Text, Layout::muted());
				ImGui::RenderTextClipped(pos, {right,pos.y+17*s}, getString("music_file"), nullptr, nullptr);
				ImGui::PopStyleColor();
			}
			ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), pos+ImVec2{0,17*s}, {right,pos.y+38*s},
			                          right, right, filename.c_str(), nullptr, nullptr);
			ImGui::PushStyleColor(ImGuiCol_Text, hovered ? Layout::ink() : Layout::muted());
			ImGui::RenderTextClipped({right,row.start.y}, row.start+ImVec2{row.width,row.height},
			                         ICON_FA_FOLDER_OPEN, nullptr, nullptr, {0.5f,0.5f});
			ImGui::PopStyleColor();
			if (hovered)
			{
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				if (!music.empty()) UI::tooltip(music.c_str());
			}
			bool clear = false;
			if (ImGui::BeginPopupContextItem("##music_menu"))
			{
				clear = ImGui::MenuItem(getString("clear"), nullptr, false, !music.empty());
				ImGui::EndPopup();
			}
			row.finish();
			if (clear) music.clear();
			else if (!browse || !chooseFile("music_file", music, IO::audioFilter)) return false;
			if (music == context.workingData.musicFilename) return false;
			const bool warn = context.score.audioTrack.locked || context.workingData.musicOffset != 0 ||
			                  AudioTrackUtils::hasAudioTrackEdits(context.score);
			return !warn || IO::messageBox(getString("music_file"), getString("inspector_music_warning"),
			                                IO::MessageBoxButtons::YesNo, IO::MessageBoxIcon::Warning)
			                    == IO::MessageBoxResult::Yes;
		}
	}

	void ScorePropertiesWindow::drawToolbarControls(ScoreContext& context)
	{
		const auto s = Inspector::unit();
		const float required = ImGui::CalcTextSize(getString("lane_extension")).x + 2*ImGui::GetFrameHeight() + 80*s;
		laneExtensionInToolbar = ImGui::GetContentRegionAvail().x >= required;
		if (laneExtensionInToolbar)
		{
			ImGui::SameLine(0, 16*s);
			laneExtension(context);
		}
	}

	void ScorePropertiesWindow::update(ScoreContext& context)
	{
		using namespace Inspector;
		const float tab = std::min(104*unit(), (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x)/2);
		tabStripBackground();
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
				if (!laneExtensionInToolbar)
				{
					laneExtension(context);
					divider();
				}
				drawMetadata(data);
				divider();
				heading(ICON_FA_MUSIC, "inspector_audio");
				std::string music = data.musicFilename;
				if (musicRow(context, music))
				{
					pendingLoadMusicFilename = std::move(music);
					isPendingLoadMusic = true;
				}
				context.commitProperties(ImGui::GetActiveID());
				{
					Field offset("inspector_offset", 118);
					float value = data.musicOffset;
					if (UI::numberField("##offset", ImGuiDataType_Float, &value, "%.3f", "ms", offset.width, 1.f) &&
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
			}
		}
		ImGui::EndChild();
	}
}
