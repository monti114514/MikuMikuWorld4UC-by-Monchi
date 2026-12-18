#pragma once
#include "../../UI.h"
#include "../../Typography.h"
#include <algorithm>

namespace MikuMikuWorld::Preferences::Layout
{
	// A common right edge for values and a separate, permanently reserved action gutter.
	inline float unit() { return Typography::scale(); }
	inline float gutter() { return 36 * unit(); }
	inline float controlsGutter() { return gutter() + ImGui::GetFrameHeight(); }
	inline float rowHeight() { return ImGui::GetFrameHeight() + 8 * unit(); }

	inline ImVec4 tone(ImU32 light, ImU32 dark)
	{
		return ImGui::ColorConvertU32ToFloat4(ImGui::GetStyleColorVec4(ImGuiCol_WindowBg).x > 0.5f
		                                      ? light : dark);
	}

	inline ImVec4 panel() { return tone(IM_COL32(245,246,248,255), IM_COL32(32,33,37,255)); }
	inline ImVec4 body() { return tone(IM_COL32(255,255,255,255), IM_COL32(38,39,43,255)); }
	inline ImVec4 muted() { return tone(IM_COL32(81,88,99,255), IM_COL32(194,197,205,255)); }
	inline ImVec4 hover() { return tone(IM_COL32(233,237,243,255), IM_COL32(50,51,57,255)); }
	inline ImVec4 accent() { return ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab); }
	inline ImVec4 ink() { return ImGui::GetStyleColorVec4(ImGuiCol_Text); }

	struct Style
	{
		Style(float scale)
		{
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {18 * scale, 10 * scale});
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8 * scale, 6 * scale});
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8 * scale, 0});
			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5 * scale);
			ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, scale);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10 * scale);
			ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0);
			ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 9 * scale);
			ImGui::PushStyleColor(ImGuiCol_NavHighlight, ImLerp(accent(), ink(), 0.30f));
			ImGui::PushStyleColor(ImGuiCol_PopupBg, panel());
			ImGui::PushStyleColor(ImGuiCol_ChildBg, body());
			ImGui::PushStyleColor(ImGuiCol_Text, tone(IM_COL32(31,35,43,255), IM_COL32(245,246,249,255)));
			ImGui::PushStyleColor(ImGuiCol_Border, tone(IM_COL32(209,215,224,255), IM_COL32(64,66,73,255)));
			ImGui::PushStyleColor(ImGuiCol_FrameBg, tone(IM_COL32(249,250,252,255), IM_COL32(25,26,29,255)));
			ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, hover());
			ImGui::PushStyleColor(ImGuiCol_Button, body());
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hover());
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImLerp(hover(), ink(), 0.1f));
			ImGui::PushStyleColor(ImGuiCol_Separator, ImGui::GetStyleColorVec4(ImGuiCol_Border));
		}
		~Style() { ImGui::PopStyleColor(11); ImGui::PopStyleVar(8); }
	};

	inline float barHeight() { return ImGui::GetFrameHeight() + 14*unit(); }
	inline float barBottomMargin() { return 16*unit(); }
	inline float barClearance() { return barHeight() + barBottomMargin() + 6*unit(); }

	// Let the last row scroll clear of the floating controls without shrinking the list.
	inline void keepAboveActions()
	{
		const float bottom = ImGui::GetCursorScreenPos().y;
		const float limit = ImGui::GetCurrentWindow()->ClipRect.Max.y - barClearance();
		if (bottom > limit) ImGui::SetScrollY(ImGui::GetScrollY() + bottom - limit);
	}

	inline void section(const char* icon, const char* label, bool first)
	{
		const float s = unit();
		if (!first)
		{
			ImGui::Dummy({0, 9 * s});
			const auto p = ImGui::GetCursorScreenPos();
			ImGui::GetWindowDrawList()->AddLine(p, {p.x + ImGui::GetContentRegionAvail().x, p.y},
			                                    ImGui::GetColorU32(ImGuiCol_Separator));
		}
		auto* heading = Typography::font(Typography::Role::Section);
		const float h = heading->FontSize + (first ? 14 : 22) * s;
		const auto p = ImGui::GetCursorScreenPos();
		const auto clip = ImGui::GetCurrentWindow()->ClipRect;
		const float y = p.y + h - 7 * s - heading->FontSize;
		if (y >= clip.Min.y && y + heading->FontSize <= clip.Max.y)
		{
			auto* list = ImGui::GetWindowDrawList();
			list->AddText({p.x + 5 * s, y + (heading->FontSize - ImGui::GetFontSize()) / 2},
			              ImGui::GetColorU32(muted()), icon);
			list->AddText(heading, heading->FontSize, {p.x + 27 * s, y},
			              ImGui::GetColorU32(ImGuiCol_Text), label);
		}
		ImGui::Dummy({0, h});
	}

	inline bool quietButton(const char* label, ImVec2 size = {}, bool visible = true, bool emphasized = false)
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{});
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImLerp(hover(), ink(), 0.07f));
		ImGui::PushStyleColor(ImGuiCol_Text, !visible ? ImVec4{} : emphasized ? ImLerp(accent(), ink(), 0.28f) : muted());
		bool pressed = ImGui::Button(label, size);
		ImGui::PopStyleColor(3);
		ImGui::PopStyleVar();
		return pressed;
	}

	inline UI::Decision actionBar()
	{
		const float s = unit(), gap = 4*s, pad = 7*s;
		const auto* apply = getString("prefs_accept");
		const auto* discard = getString("prefs_revert");
		const float primary = std::max(84*s, ImGui::CalcTextSize(apply).x + 36*s);
		const float secondary = ImGui::CalcTextSize(discard).x + 32*s;
		const float width = primary + secondary + gap + 2*pad;
		const float height = barHeight();
		const auto size = ImGui::GetWindowSize();
		ImGui::SetCursorPos({std::floor((size.x - width)/2), size.y - barBottomMargin() - height});
		ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, height/2);
		ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, s);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, ImGui::GetFrameHeight()/2);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {pad, pad});
		ImGui::PushStyleColor(ImGuiCol_ChildBg, tone(IM_COL32(255,255,255,255), IM_COL32(23,24,28,255)));
		ImGui::PushStyleColor(ImGuiCol_Border, ImLerp(panel(), ink(), 0.22f));
		UI::Decision action = UI::Decision::Pending;
		if (ImGui::BeginChild("##pending_changes", {width, height}, true,
		                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
		{
			UI::windowShadow();
			if (quietButton(discard, {secondary, ImGui::GetFrameHeight()})) action = UI::Decision::Discard;
			ImGui::SameLine(0, gap);
			if (UI::primaryButton(apply, {primary, ImGui::GetFrameHeight()})) action = UI::Decision::Accept;
		}
		ImGui::EndChild();
		ImGui::PopStyleColor(2);
		ImGui::PopStyleVar(4);
		return action;
	}

	struct Category
	{
		const char* label;
		const char* icon;
	};

	// Leave the cursor at the top of the content column, next to the category rail.
	inline bool categoryRail(const Category* items, int count, int& selected)
	{
		const float s = unit();
		const float width = std::clamp(ImGui::GetContentRegionAvail().x * 0.23f, 144*s, 184*s);
		const float height = ImGui::GetContentRegionAvail().y;
		const auto start = ImGui::GetCursorScreenPos();
		bool changed = false;
		ImGui::BeginChild("##categories", {width, height});
		ImGui::Dummy({0, 6*s});
		for (int i = 0; i < count; ++i)
		{
			if (i == 1)
			{
				ImGui::Dummy({0, 8*s});
				ImGui::Separator();
				ImGui::Dummy({0, 8*s});
			}
			const bool active = selected == i;
			ImGui::PushID(i);
			const auto bg = active ? accent() : ImVec4{};
			ImGui::PushStyleColor(ImGuiCol_Button, bg);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active ? bg : hover());
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, active ? bg : hover());
			ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
			if (ImGui::Button("##category", {-1, rowHeight()}) && !active)
			{
				selected = i;
				changed = true;
			}
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(3);
			auto lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
			const auto color = active ? UI::contrastText(bg) : muted();
			auto* draw = ImGui::GetWindowDrawList();
			draw->AddText({lo.x + 10*s, lo.y + (hi.y-lo.y-ImGui::GetFontSize())/2},
			              ImGui::GetColorU32(color), items[i].icon);
			lo.x += 34*s;
			hi.x -= 5*s;
			Typography::Scope font(active ? Typography::Role::Emphasis : Typography::Role::Body);
			ImGui::PushStyleColor(ImGuiCol_Text, color);
			const char* label = getString(items[i].label);
			ImGui::RenderTextClipped(lo, hi, label, nullptr, nullptr, {0, 0.5f});
			ImGui::PopStyleColor();
			if (ImGui::CalcTextSize(label).x > hi.x - lo.x) UI::tooltip(label);
			ImGui::PopID();
		}
		ImGui::EndChild();
		const float x = start.x + width + 10*s;
		ImGui::GetWindowDrawList()->AddLine({x, start.y}, {x, start.y + height}, ImGui::GetColorU32(ImGuiCol_Border));
		ImGui::SameLine(0, 20*s);
		return changed;
	}

	// Suppress half-visible labels while still submitting controls for keyboard navigation.
	struct RowClip
	{
		bool cropped;
		RowClip(float height, bool enabled)
		{
			const auto clip = ImGui::GetCurrentWindow()->ClipRect;
			const float top = ImGui::GetCursorScreenPos().y, bottom = top + height;
			const float padding = (rowHeight() - ImGui::GetFrameHeight()) / 2;
			cropped = enabled && height <= clip.GetHeight() &&
			          ((top < clip.Min.y - padding && bottom > clip.Min.y) ||
			           (bottom > clip.Max.y + padding && top < clip.Max.y));
			if (cropped) ImGui::PushClipRect(clip.Max, clip.Max, true);
		}
		~RowClip() { if (cropped) ImGui::PopClipRect(); }
	};

	struct Row
	{
		ImVec2 start = ImGui::GetCursorScreenPos();
		float width = ImGui::GetContentRegionAvail().x;
		float height;
		bool hovered;

		explicit Row(float h = rowHeight(), bool selected = false) : height(h)
		{
			const ImVec2 end{start.x + width, start.y + height};
			hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
			          ImGui::IsMouseHoveringRect(start, end);
			if (hovered || selected)
				ImGui::GetWindowDrawList()->AddRectFilled(start, end, ImGui::GetColorU32(hover()), 5 * unit());
		}

		void at(float x, float y = 0) const
		{
			ImGui::SetCursorScreenPos({start.x + x, start.y + (rowHeight() - ImGui::GetFrameHeight()) / 2 + y});
		}

		bool restoreButton() const
		{
			const float frame = ImGui::GetFrameHeight();
			at(width - controlsGutter() + 3*unit());
			const bool visible = hovered || ImGui::GetID(ICON_FA_UNDO) == ImGui::GetFocusID();
			const bool pressed = quietButton(ICON_FA_UNDO, {frame, frame}, visible, true);
			UI::tooltip(getString("prefs_restore"));
			return pressed;
		}

		void finish() const
		{
			ImGui::SetCursorScreenPos(start);
			ImGui::Dummy({width, height});
		}
	};
}
