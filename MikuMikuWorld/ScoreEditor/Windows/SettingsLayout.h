#pragma once
#include "../../UI.h"
#include <algorithm>

namespace MikuMikuWorld::Preferences::Layout
{
	// A common right edge for values and a separate, permanently reserved action gutter.
	inline float unit() { return ImGui::GetFontSize() / 16.0f; }
	inline float gutter() { return 36 * unit(); }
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
		~Style() { ImGui::PopStyleColor(10); ImGui::PopStyleVar(8); }
	};

	// Use the same glyph atlas for every language. Add a fractional stroke only for headings.
	inline void headingText(ImVec2 pos, const char* text)
	{
		auto* list = ImGui::GetWindowDrawList();
		list->AddText(pos, ImGui::GetColorU32(ImGuiCol_Text), text);
		const int first = list->VtxBuffer.Size;
		list->AddText(pos, ImGui::GetColorU32(ImGuiCol_Text, 0.82f), text);
		for (int i = first; i < list->VtxBuffer.Size; ++i) list->VtxBuffer[i].pos.x += 0.8f * unit();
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
		const float h = (first ? 32 : 40) * s;
		const auto p = ImGui::GetCursorScreenPos();
		const auto clip = ImGui::GetCurrentWindow()->ClipRect;
		const float y = p.y + h - 24 * s;
		if (y >= clip.Min.y && y + ImGui::GetFontSize() <= clip.Max.y)
		{
			ImGui::GetWindowDrawList()->AddText({p.x + 5 * s, y}, ImGui::GetColorU32(muted()), icon);
			headingText({p.x + 27 * s, y}, label);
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

		float right() const { return width - gutter(); }

		void finish() const
		{
			ImGui::SetCursorScreenPos(start);
			ImGui::Dummy({width, height});
		}
	};
}
