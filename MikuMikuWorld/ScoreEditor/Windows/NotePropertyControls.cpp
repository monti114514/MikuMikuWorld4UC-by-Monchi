#include "NotePropertyControls.h"

namespace MikuMikuWorld::NoteUI
{
	namespace Layout = Inspector::Layout;
	using Layout::unit;

	static ImVec4 highlight()
	{
		// Keep the user's hue, including pale accents on the light theme.
		return ImLerp(Layout::accent(), Layout::ink(), 0.36f);
	}

	Window::Window(const Inspector::Style& style)
	{
		const float s = unit();
		const auto surface = Layout::tone(IM_COL32(235,238,243,255), IM_COL32(48,51,57,255));
		const auto hover = ImLerp(surface, Layout::ink(), 0.07f);
		ImGui::PushStyleColor(ImGuiCol_WindowBg, Layout::tone(IM_COL32(252,253,255,255), IM_COL32(30,32,36,255)));
		ImGui::PushStyleColor(ImGuiCol_FrameBg, surface);
		ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, hover);
		ImGui::PushStyleColor(ImGuiCol_Button, surface);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hover);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImLerp(surface, highlight(), 0.32f));
		ImGui::PushStyleColor(ImGuiCol_Separator, ImLerp(surface, Layout::ink(), 0.12f));
		ImGui::PushStyleColor(ImGuiCol_Header, ImLerp(surface, Layout::accent(), 0.30f));
		ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImLerp(surface, Layout::accent(), 0.19f));
		ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImLerp(surface, Layout::accent(), 0.4f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {9*s, 6*s});
		visible = style.begin(IMGUI_TITLE(ICON_FA_PEN, "note_properties"));
		ImGui::PopStyleVar();
		// Keep the position controls within reach in the short default dock.
		const bool compact = ImGui::GetWindowHeight() < 540*s;
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {6*s, (compact ? 3 : 5)*s});
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
	}

	Window::~Window()
	{
		ImGui::PopStyleVar(2);
		ImGui::End();
		ImGui::PopStyleColor(10);
	}

	static float fieldOffset(const char* key)
	{
		const float s = unit(), gap = 5*s, minimum = 88*s;
		const float room = ImGui::GetContentRegionAvail().x - 6*s;
		// All position rows switch layouts together, independent of their values.
		float longest = ImGui::CalcTextSize(getString(key)).x;
		for (const char* name : {"width", "lane", "beat", "tick"})
			longest = std::max(longest, ImGui::CalcTextSize(getString(name)).x);
		if (room < longest+gap+minimum) return 0;

		// Include both menus in the same column where they fit. A long
		// translation can stack its own menu without moving the steppers.
		for (const char* name : {"layer", "inspector_se"})
		{
			const float width = ImGui::CalcTextSize(getString(name)).x;
			if (width+gap+minimum <= room) longest = std::max(longest, width);
		}
		const float preferred = std::min({std::round(room*0.38f), room-96*s, 144*s});
		return std::max(longest+gap, preferred);
	}

	Field::Field(const char* key)
	    : offset(fieldOffset(key)),
	      row(Layout::rowHeight() + (offset ? 0 : ImGui::GetFontSize()+3*unit()))
	{
		const float pad = 3*unit();
		width = std::max(1.f, row.width - 2*pad - offset);
		ImGui::PushID(key);
		row.at(pad);
		if (offset) ImGui::AlignTextToFramePadding();
		ImGui::TextColored(ImLerp(Layout::ink(), Layout::body(), 0.14f), "%s", getString(key));
		row.at(pad+offset, row.height-Layout::rowHeight());
	}

	Field::~Field()
	{
		ImGui::PopID();
		row.finish();
	}

	bool combo(const char* key, int& value, bool mixed, int count, const std::function<const char*(int)>& label)
	{
		Field field(key);
		const float s = unit();
		bool changed = false;
		ImGui::SetNextItemWidth(field.width);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6*s, 6*s});
		const bool open = ImGui::BeginCombo("##choice", nullptr, ImGuiComboFlags_NoArrowButton);
		if (open)
		{
			for (int i = 0; i < count; ++i)
			{
				ImGui::PushID(i);
				const bool selected = !mixed && value == i;
				if (ImGui::Selectable(label(i), selected) && !selected)
				{
					value = i;
					changed = true;
				}
				if (selected) ImGui::SetItemDefaultFocus();
				ImGui::PopID();
			}
			ImGui::EndCombo();
		}
		ImGui::PopStyleVar();
		const auto preview = mixed ? getString("mixed_values") : value >= 0 && value < count ? label(value) : "";
		UI::comboPreview(preview, open, mixed ? getString("mixed_values_short") : nullptr);
		return changed;
	}

	static void flickIcon(FlickType direction, ImVec2 center, float size, ImU32 color)
	{
		auto* draw = ImGui::GetWindowDrawList();
		if (direction == FlickType::None)
		{
			draw->AddCircle(center, size*0.44f, color, 0, size*0.11f);
			const ImVec2 diagonal{size*0.3f, -size*0.3f};
			draw->AddLine(center-diagonal, center+diagonal, color, size*0.11f);
			return;
		}

		const bool left = direction == FlickType::Left || direction == FlickType::DownLeft;
		const bool right = direction == FlickType::Right || direction == FlickType::DownRight;
		const bool down = direction == FlickType::Down || direction == FlickType::DownLeft || direction == FlickType::DownRight;
		const float x = left ? -1.f : right ? 1.f : 0.f, y = down ? 1.f : -1.f;
		const ImVec2 tip = center + ImVec2{x,y}*(size*(x ? 0.33f : 0.22f));
		const ImVec2 tail = center - ImVec2{x,y}*(size*0.32f);
		const float thickness = size*0.16f;
		if (left || right) draw->AddLine(tail, tip, color, thickness);
		const ImVec2 arm{size*0.44f, y*size*0.44f};
		const ImVec2 points[] = {left || right ? tip-ImVec2{x*size*0.55f,0} : tip-arm,
		                         tip, left || right ? tip-ImVec2{0,y*size*0.55f} : tip+ImVec2{arm.x,-arm.y}};
		draw->AddPolyline(points, 3, color, 0, thickness);
	}

	bool flick(FlickType& value, bool mixed)
	{
		const float s = unit(), gap = 4*s, pad = 3*s;
		const float room = ImGui::GetContentRegionAvail().x - 2*pad;
		if (room < 108*s)
			return NoteUI::select("flick", value, flickDirectionKeys, mixed);

		const float cell = (room-3*gap)/4;
		const float h = ImGui::GetFrameHeight()+2*s;
		const float top = ImGui::GetFontSize()+10*s;
		const float block = 2*h+gap;
		const auto start = ImGui::GetCursorScreenPos();
		ImGui::SetCursorScreenPos(start+ImVec2{pad,2*s});
		ImGui::TextColored(ImLerp(Layout::ink(), Layout::body(), 0.14f), "%s", getString("flick"));
		if (mixed)
		{
			Typography::Scope caption(Typography::Role::Caption);
			const char* hint = getString("mixed_values");
			if (ImGui::CalcTextSize(hint).x + ImGui::GetItemRectSize().x + gap > room)
				hint = getString("mixed_values_short");
			ImGui::SameLine(0, gap);
			ImGui::TextColored(Layout::muted(), "%s", hint);
		}

		bool changed = false;
		ImGui::PushID("flick");
		auto button = [&](FlickType direction, int column, int row) {
			const bool selected = !mixed && value == direction;
			const auto surface = ImGui::GetStyleColorVec4(ImGuiCol_FrameBg);
			const auto tint = ImLerp(surface, Layout::accent(), 0.26f);
			ImGui::SetCursorScreenPos(start + ImVec2{pad+column*(cell+gap), top+row*(h+gap)});
			ImGui::PushID((int)direction);
			ImGui::PushStyleColor(ImGuiCol_Button, selected ? tint : surface);
			if (selected) ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImLerp(tint, highlight(), 0.14f));
			if (ImGui::Button("##choice", {cell, column ? h : block}) && !selected)
			{
				value = direction;
				changed = true;
			}
			ImGui::PopStyleColor(selected ? 2 : 1);
			ImGui::PopID();
			if (ImGui::IsItemVisible())
			{
				const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
				const auto color = selected ? highlight() : ImGui::IsItemHovered() ? Layout::ink() : Layout::muted();
				if (selected)
					ImGui::GetWindowDrawList()->AddRect(a, b, ImGui::GetColorU32(color),
					                                    ImGui::GetStyle().FrameRounding, 0, 1.6f*s);
				flickIcon(direction, (a+b)*0.5f, std::min(cell-4*s, (column ? 17 : 19)*s), ImGui::GetColorU32(color));
			}
			UI::tooltip(getString(flickDirectionKeys[(int)direction]));
		};
		button(FlickType::None, 0, 0);
		button(FlickType::Left, 1, 0);
		button(FlickType::Default, 2, 0);
		button(FlickType::Right, 3, 0);
		button(FlickType::DownLeft, 1, 1);
		button(FlickType::Down, 2, 1);
		button(FlickType::DownRight, 3, 1);
		ImGui::PopID();
		ImGui::SetCursorScreenPos(start);
		ImGui::Dummy({room+2*pad, top+block+7*s});
		return changed;
	}
}
