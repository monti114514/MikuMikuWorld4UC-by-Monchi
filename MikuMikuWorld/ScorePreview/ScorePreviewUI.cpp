#include "ScorePreview.h"
#include "../ApplicationConfiguration.h"
#include "../Colors.h"
#include "../IO.h"
#include "../Localization.h"
#include "PreviewEngine.h"
#include "../Tempo.h"
#include "../Typography.h"
#include "../UI.h"
#include "../Utilities.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace MikuMikuWorld
{
	void ScorePreviewWindow::updateToolbar(ScoreEditorTimeline &timeline, ScoreContext &context) const
	{
		static float lastHoveredTime = -1;
		constexpr float MAX_NO_HOVER_TIME = 1.5f;
		if (!config.pvDrawToolbar) return;
		const auto& io = ImGui::GetIO();
		const auto bounds = ImGui::GetCurrentWindow()->InnerRect;
		const float s = Typography::scale();
		const float inset = 8*s;
		const float availableHeight = bounds.GetHeight() - 2*inset;
		const float availableWidth = bounds.GetWidth() - getScrollbarWidth() - 2*inset;
		if (availableWidth < 48*s || availableHeight < UI::btnNormal.y) return;
		ImGui::SetNextWindowPos({bounds.Max.x - getScrollbarWidth() - inset, bounds.Min.y + inset},
		                        ImGuiCond_Always, {1, 0});
		ImGui::SetNextWindowSizeConstraints({48*s, 0}, {std::min(120*s, availableWidth), availableHeight});
		// Fit the ten playback rows and five readouts before clipping any controls.
		auto spacing = ImGui::GetStyle().ItemSpacing;
		const float rowsHeight = 10 * UI::btnNormal.y + 5 * ImGui::GetTextLineHeight();
		spacing.y = std::clamp(std::floor((availableHeight - rowsHeight) / 16), 0.f, spacing.y);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, spacing);
		auto easeInCubic = [](float t) { return t * t * t; };
		float childBgAlpha = std::clamp(easeInCubic(unlerp(MAX_NO_HOVER_TIME, 0.f, lastHoveredTime)), 0.25f, 1.f);
		ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 5.f);
		ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetColorU32(ImGuiCol_WindowBg, childBgAlpha));
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.0f, 0.0f, 0.0f, 0.0f });
		
		ImGui::Begin("###preview_toolbar", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar |
		             ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
		             ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_ChildWindow);
		const float toolBarWidth = ImGui::GetWindowWidth();
		float centeredXBtn = toolBarWidth / 2 - UI::btnNormal.x / 2;
		if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) lastHoveredTime = 0;
		else lastHoveredTime = std::min(io.DeltaTime + lastHoveredTime, MAX_NO_HOVER_TIME);

		ImGui::SetCursorPosX(centeredXBtn);
		if (UI::transparentButton(ICON_FA_ANGLE_DOUBLE_UP, UI::btnNormal, true, context.currentTick < context.scorePreviewDrawData.maxTicks + TICKS_PER_BEAT))
		{
			if (timeline.isPlaying()) timeline.setPlaying(context, false);
			context.currentTick = timeline.roundTickDown(context.currentTick, timeline.getDivision()) + (TICKS_PER_BEAT / (timeline.getDivision() / 4));
		}

		ImGui::SetCursorPosX(centeredXBtn);
		if (UI::transparentButton(ICON_FA_ANGLE_UP, UI::btnNormal, true, context.currentTick < context.scorePreviewDrawData.maxTicks + TICKS_PER_BEAT))
		{
			if (timeline.isPlaying()) timeline.setPlaying(context, false);
			context.currentTick++;
		}

		ImGui::SetCursorPosX(centeredXBtn);
		if (UI::transparentButton(ICON_FA_STOP, UI::btnNormal, false)) timeline.stop(context);

		ImGui::SetCursorPosX(centeredXBtn);
		if (UI::transparentButton(timeline.isPlaying() ? ICON_FA_PAUSE : ICON_FA_PLAY, UI::btnNormal)) timeline.setPlaying(context, !timeline.isPlaying());

		ImGui::SetCursorPosX(centeredXBtn);
		if (UI::transparentButton(ICON_FA_ANGLE_DOWN, UI::btnNormal, true, context.currentTick > 0))
		{
			if (timeline.isPlaying()) timeline.setPlaying(context, false);
			context.currentTick--;
		}

		ImGui::SetCursorPosX(centeredXBtn);
		if (UI::transparentButton(ICON_FA_ANGLE_DOUBLE_DOWN, UI::btnNormal, true, context.currentTick > 0))
		{
			if (timeline.isPlaying()) timeline.setPlaying(context, false);
			context.currentTick = std::max(timeline.roundTickDown(context.currentTick, timeline.getDivision()) - (TICKS_PER_BEAT / (timeline.getDivision() / 4)), 0);
		}

		ImGui::SetCursorPosX(centeredXBtn);
		if (UI::transparentButton(isFullWindow() ? ICON_FA_COMPRESS : ICON_FA_EXPAND)) fullWindow = !isFullWindow();

		ImGui::SeparatorEx(ImGuiSeparatorFlags_Horizontal);

		ImGui::SetCursorPosX(centeredXBtn);
		if (UI::transparentButton(ICON_FA_MINUS, UI::btnNormal, false, timeline.getPlaybackSpeed() > 0.25f)) timeline.setPlaybackSpeed(context, timeline.getPlaybackSpeed() - 0.25f);

		const float playbackLabelWidth = ImGui::CalcTextSize(ICON_FA_PLAY "x0.25").x + 8.0f;
		const float playbackSpeed = timeline.getPlaybackSpeed();
		const std::string playbackSpeedText =
		    std::abs(playbackSpeed - std::round(playbackSpeed)) < 0.001f
		        ? IO::formatString("%.1f", playbackSpeed)
		        : IO::formatString("%.2f", playbackSpeed);
		ImGui::SetCursorPosX(toolBarWidth / 2 - playbackLabelWidth / 2);
		UI::toolbarLabel(IO::formatString("%sx%s", ICON_FA_PLAY, playbackSpeedText.c_str()).c_str(),
		                 ImVec2{ playbackLabelWidth, UI::btnNormal.y });

		ImGui::SetCursorPosX(centeredXBtn);
		if (UI::transparentButton(ICON_FA_PLUS, UI::btnNormal, false, timeline.getPlaybackSpeed() < 1.0f)) timeline.setPlaybackSpeed(context, timeline.getPlaybackSpeed() + 0.25f);

		ImGui::SeparatorEx(ImGuiSeparatorFlags_Horizontal);

		const float currentTm = context.scorePreviewDrawData.timing.timeAt(context.currentTick);
		

		const auto& cache = context.scorePreviewDrawData.hsCache;
		const int currentLayer = std::clamp(context.selectedLayer, 0, std::max(0, static_cast<int>(cache.size()) - 1));
		const double currentScaledTm = cache.empty() ? currentTm : cache[currentLayer].scaledTimeAt(currentTm);
		int currentMeasure = accumulateMeasures(context.currentTick, TICKS_PER_BEAT, context.score.timeSignatures);
		const TimeSignature& ts = context.score.timeSignatures[findTimeSignature(currentMeasure, context.score.timeSignatures)];
		const Tempo& tempo = getTempoAt(context.currentTick, context.score.tempoChanges);
		const float speed = cache.empty() ? 1.0f : cache[currentLayer].nodeAtTime(currentTm).baseSpeed;

		char rhythmString[256];
		snprintf(rhythmString, sizeof(rhythmString), "%02d:%02d:%02d|%.2fs|%d/%d|%g BPM|%.2fx",
			static_cast<int>(currentTm / 60), static_cast<int>(std::fmod(currentTm, 60.f)), static_cast<int>(std::fmod(currentTm * 100, 100.f)),
			currentScaledTm,
			ts.numerator, ts.denominator,
			tempo.bpm,
			speed
		);
		char* str = strtok(rhythmString, "|");
		ImGui::SetCursorPosX(toolBarWidth / 2 - ImGui::CalcTextSize(str).x / 2);
		ImGui::Text(str);
		for (auto&& col : {feverColor, timeColor, tempoColor, speedColor})
		{
			str = strtok(NULL, "|");
			ImGui::SetCursorPosX(toolBarWidth / 2 - ImGui::CalcTextSize(str).x / 2);
			ImGui::TextColored(ImColor(col), str);
		}
		ImGui::EndChild();
		ImGui::PopStyleColor(2);
		ImGui::PopStyleVar(2);
	}

	float ScorePreviewWindow::getScrollbarWidth() const { return ImGui::GetStyle().ScrollbarSize + 4*Typography::scale(); }

	void ScorePreviewWindow::updateScrollbar(ScoreEditorTimeline &timeline, ScoreContext &context) const
	{
		const auto bounds = ImGui::GetCurrentWindow()->InnerRect;
		const float s = Typography::scale();
		const float width = getScrollbarWidth();
		const float top = bounds.Min.y + 6*s;
		const float height = bounds.GetHeight() - 12*s;
		const auto& drawData = context.scorePreviewDrawData;
		if (bounds.GetWidth() < width || height < 20*s || drawData.maxTicks <= 0) return;

		// Keep a generous hit target while the image extends underneath the thumb.
		ImGui::SetCursorScreenPos({bounds.Max.x - width, top});
		ImGui::BeginDisabled(timeline.isPlaying());
		ImGui::InvisibleButton("##preview_seek", {width, height}, ImGuiButtonFlags_NoNavFocus);
		const bool active = ImGui::IsItemActive();
		const bool hovered = ImGui::IsItemHovered();
		ImGui::EndDisabled();

		const float duration = drawData.timing.timeAt(drawData.maxTicks);
		const float ratio = duration > 0.f ? Engine::getNoteDuration(config.pvNoteSpeed) / duration : 1.f;
		const float thumb = std::clamp(height * ratio, 20*s, height);
		const float travel = height - thumb;
		float progress = 1.f - std::clamp(float(context.currentTick) / drawData.maxTicks, 0.f, 1.f);
		if (active)
		{
			const float mouse = ImGui::GetIO().MousePos.y - top;
			// A short chart can fit entirely on screen, leaving no thumb travel.
			progress = std::clamp(travel > 0.f ? (mouse - thumb/2) / travel : mouse / height, 0.f, 1.f);
			context.currentTick = (int)std::round((1.f - progress) * drawData.maxTicks);
		}

		const float x = bounds.Max.x - width/2;
		const float y = top + travel * progress;
		const float radius = (hovered || active ? 4.f : 2.5f) * s;
		auto* draw = ImGui::GetWindowDrawList();
		draw->AddRectFilled({x-radius, top}, {x+radius, top+height}, IM_COL32(0,0,0,70), radius);
		draw->AddRectFilled({x-radius, y}, {x+radius, y+thumb},
		                    IM_COL32(255,255,255,active ? 230 : hovered ? 185 : 105), radius);
	}
}
