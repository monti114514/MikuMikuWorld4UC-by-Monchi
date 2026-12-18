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
			const auto start = ImGui::GetCursorScreenPos();
			const float width = ImGui::GetContentRegionAvail().x;
			const float height = 58*s;
			auto total = [&](float x, const char* key, int count) {
				ImGui::SetCursorScreenPos(start + ImVec2{x, 4*s});
				ImGui::TextColored(Layout::muted(), "%s", getString(key));
				ImGui::SetCursorScreenPos(start + ImVec2{x, 25*s});
				Typography::Scope title(Typography::Role::Title);
				ImGui::Text("%d", count);
			};
			total(4*s, "inspector_total", stats.getTotal());
			total(width/2 + 4*s, "combo", stats.getCombo());
			ImGui::SetCursorScreenPos(start);
			ImGui::Dummy({width, height});
			divider();

			auto stat = [&](TimelineMode mode, const char* key, int count) {
				const float h = 38*s;
				Layout::Row row(h);
				const char* label = getString(key);
				const auto value = std::to_string(count);
				const float valueWidth = ImGui::CalcTextSize(value.c_str()).x;
				statIcon(mode, row.start + ImVec2{24*s,h/2}, 27*s);
				if (ImGui::CalcTextSize(label).x + 62*s + valueWidth < width)
				{
					ImGui::PushStyleColor(ImGuiCol_Text, Layout::muted());
					ImGui::RenderTextClipped(row.start + ImVec2{50*s,0}, row.start + ImVec2{width,h},
					                         label, nullptr, nullptr, {0,0.5f});
					ImGui::PopStyleColor();
				}
				else if (row.hovered) ImGui::SetTooltip("%s", label);
				Typography::Scope emphasis(Typography::Role::Emphasis);
				ImGui::RenderTextClipped(row.start, row.start + ImVec2{width-6*s,h},
				                         value.c_str(), nullptr, nullptr, {1,0.5f});
				row.finish();
			};
			stat(TimelineMode::InsertTap, "taps", stats.getTaps());
			stat(TimelineMode::InsertFlick, "flicks", stats.getFlicks());
			stat(TimelineMode::InsertLong, "holds", stats.getHolds());
			stat(TimelineMode::InsertLongMid, "steps", stats.getSteps());
			stat(TimelineMode::InsertGuide, "guides", stats.getGuides());
			stat(TimelineMode::MakeFriction, "traces", stats.getTraces());
			stat(TimelineMode::InsertHiSpeed, "hispeeds", stats.getHiSpeeds());
		}

		bool fileRow(const char* key, std::string& path, Jacket* jacket)
		{
			ImGui::PushID(key);
			bool changed = false;
			const float s = unit();
			const auto label = getString("inspector_change");
			const float button = ImGui::CalcTextSize(label).x + 16*s;
			const float side = 34*s;
			Layout::Row row(46*s);
			const float nameWidth = std::max(1.f, row.width - button - side - 18*s);
			const ImVec2 image = row.start + ImVec2{3*s,6*s};
			auto* draw = ImGui::GetWindowDrawList();
			if (jacket && jacket->getTexID())
				draw->AddImageRounded((ImTextureID)(intptr_t)jacket->getTexID(), image,
				                      image+ImVec2{side,side}, {0,0}, {1,1}, IM_COL32_WHITE, 5*s);
			else
			{
				draw->AddRectFilled(image, image+ImVec2{side,side}, ImGui::GetColorU32(ImGuiCol_FrameBg), 5*s);
				ImGui::RenderTextClipped(image, image+ImVec2{side,side}, jacket ? ICON_FA_IMAGE : ICON_FA_MUSIC,
				                         nullptr, nullptr, {0.5f,0.5f});
			}
			ImGui::SetCursorScreenPos(image);
			ImGui::Dummy({side,side});
			if (jacket) jacket->draw();

			const auto pos = row.start + ImVec2{side+9*s,4*s};
			ImGui::SetCursorScreenPos(pos);
			if (ImGui::InvisibleButton("##path", {nameWidth,38*s})) ImGui::OpenPopup("##edit_path");
			if (ImGui::IsItemHovered())
			{
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				ImGui::SetTooltip("%s\n%s", getString("inspector_path"), path.c_str());
			}
			{
				Typography::Scope captionFont(Typography::Role::Caption);
				ImGui::PushStyleColor(ImGuiCol_Text, Layout::muted());
				ImGui::RenderTextClipped(pos, pos+ImVec2{nameWidth,17*s}, getString(key), nullptr, nullptr);
				ImGui::PopStyleColor();
			}
			const auto filename = path.empty() ? std::string(getString("inspector_unset")) : IO::File::getFilename(path);
			ImGui::RenderTextEllipsis(draw, pos+ImVec2{0,17*s}, pos+ImVec2{nameWidth,38*s},
			                          pos.x+nameWidth, pos.x+nameWidth, filename.c_str(), nullptr, nullptr);
			if (ImGui::BeginPopup("##edit_path"))
			{
				ImGui::TextUnformatted(getString("inspector_path"));
				if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
				ImGui::SetNextItemWidth(std::min(380*s, ImGui::GetMainViewport()->WorkSize.x*0.8f));
				std::string input = path;
				if (ImGui::InputText("##file", &input, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
				{
					path = std::move(input);
					changed = true;
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndPopup();
			}
			ImGui::SetCursorScreenPos(row.start + ImVec2{row.width-button-3*s,(row.height-ImGui::GetFrameHeight())/2});
			if (ImGui::Button(label, {button,0}))
			{
				IO::FileDialog dialog{};
				dialog.title = getString(key);
				dialog.filters = {jacket ? IO::imageFilter : IO::audioFilter};
				dialog.parentWindowHandle = Application::windowState.windowHandle;
				if (dialog.openFile() == IO::FileDialogResult::OK)
				{
					path = dialog.outputFilename;
					changed = true;
				}
			}
			row.finish();
			ImGui::PopID();
			return changed;
		}
	}

	void ScorePropertiesWindow::update(ScoreContext& context)
	{
		using namespace Inspector;
		const float tab = std::min(104*unit(), (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x)/2);
		if (UI::sectionTab(getString("inspector_info"), !statistics, tab)) statistics = false;
		ImGui::SameLine();
		if (UI::sectionTab(getString("statistics"), statistics, tab)) statistics = true;
		ImGui::Separator();
		if (ImGui::BeginChild(statistics ? "##stats" : "##details"))
		{
			ImGui::Dummy({0,5*unit()});
			if (statistics) drawStats(context.scoreStats);
			else
			{
				auto& data = context.workingData;
				ImGui::TextUnformatted(getString("title"));
				ImGui::SetNextItemWidth(-1);
				ImGui::InputText("##title", &data.title);
				auto text = [](const char* key, std::string& value) {
					Field field(key);
					ImGui::SetNextItemWidth(field.width);
					ImGui::InputText("##text", &value);
				};
				text("artist", data.artist);
				text("designer", data.designer);
				divider();
				heading(ICON_FA_FOLDER_OPEN, "inspector_files");
				std::string jacketFile = data.jacket.getFilename();
				if (fileRow("jacket", jacketFile, &data.jacket)) data.jacket.load(jacketFile);
				std::string music = data.musicFilename;
				if (fileRow("music_file", music, nullptr) && music != data.musicFilename)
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
				divider();
				if (number("life_point", data.baseLifePoint, 10, 999999))
					context.commitProperties(ImGui::GetActiveID());
				if (number("lane_extension", data.laneExtension, 0, 100, getString("inspector_lanes")))
					context.commitProperties(ImGui::GetActiveID());
				bool locked = context.score.audioTrack.locked;
				if (toggle("audio_lock", locked))
				{
					Score prev = context.score;
					context.score.audioTrack.locked = locked;
					context.pushHistory("Toggle Audio Lock", std::move(prev));
				}
			}
		}
		ImGui::EndChild();
	}
}
