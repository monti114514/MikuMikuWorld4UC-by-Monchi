#include "ScoreEditorWindows.h"
#include "Inspector.h"
#include <cmath>

namespace MikuMikuWorld
{
	namespace
	{
		namespace Layout = Inspector::Layout;

		void modeIcon(SelectionMode mode, ImVec2 center, ImU32 ink, ImU32 background)
		{
			auto* draw = ImGui::GetWindowDrawList();
			const float s = Layout::unit();
			auto p = [&](float x, float y) {
				return ImVec2{std::round(center.x + x*s), std::round(center.y + y*s)};
			};
			if (mode == SelectionMode::Replace)
			{
				draw->AddRectFilled(p(-7,-7), p(7,7), ink, 2*s);
				return;
			}

			// The front tile and its cut-out sign form one glyph with the back tile.
			draw->AddRectFilled(p(-9,-8), p(3,4), ink, 2*s);
			draw->AddRectFilled(p(-5,-5), p(10,10), background, 2*s);
			draw->AddRectFilled(p(-4,-4), p(9,9), ink, 2*s);
			if (mode == SelectionMode::Toggle)
			{
				draw->AddRectFilled(p(-2,0), p(5,1.5f), background);
				draw->AddTriangleFilled(p(4,-2), p(7,0.5f), p(4,3), background);
				draw->AddRectFilled(p(0,4), p(7,5.5f), background);
				draw->AddTriangleFilled(p(1,2), p(-2,4.5f), p(1,7), background);
			}
			else
			{
				draw->AddRectFilled(p(-2,1.5f), p(7,3.5f), background);
				if (mode == SelectionMode::Add)
					draw->AddRectFilled(p(1.5f,-2), p(3.5f,7), background);
			}
		}

		void shapeIcon(SelectionShape shape, ImVec2 center, ImU32 ink, ImU32)
		{
			auto* draw = ImGui::GetWindowDrawList();
			const float s = Layout::unit();
			auto dash = [&](ImVec2 a, ImVec2 b) {
				draw->AddLine(center + a*s, center + b*s, ink, 1.6f*s);
			};
			if (shape == SelectionShape::Rectangle)
			{
				for (float sign : {-1.f, 1.f})
				{
					for (float x : {-9.f, -2.f, 5.f}) dash({x, sign*7}, {x+4, sign*7});
					for (float y : {-7.f, -1.5f, 4.f}) dash({sign*9, y}, {sign*9, y+3});
				}
				return;
			}

			// A soft, asymmetric loop keeps the freehand tool distinct at small sizes.
			auto loop = [](float t) {
				const float a = t * 2 * IM_PI;
				return ImVec2{9*std::cos(a) + 1.5f*std::sin(2*a), 7*std::sin(a) - 2*std::cos(a)};
			};
			for (int i = 0; i < 9; ++i)
				dash(loop(i/9.f), loop((i+0.64f)/9.f));
		}

		template<class T, size_t N>
		void iconRow(const char* label, float labelWidth, T& value, const char* const (&keys)[N],
		             void (*paint)(T, ImVec2, ImU32, ImU32))
		{
			const float s = Layout::unit();
			// Both rows move below their labels at the same dock width.
			const float extra = labelWidth - ImGui::CalcTextSize(getString(label)).x;
			const float room = (ImGui::GetContentRegionAvail().x - labelWidth)/s - 12;
			Inspector::Field field(label, std::clamp(room, 108.f, 124.f), 108 + extra/s);
			const auto start = ImGui::GetCursorScreenPos();
			const auto base = ImGui::GetStyleColorVec4(ImGuiCol_FrameBg);
			const auto accent = Layout::accent();
			const float h = ImGui::GetFrameHeight();
			auto* draw = ImGui::GetWindowDrawList();
			draw->AddRectFilled(start, start + ImVec2{field.width,h}, ImGui::GetColorU32(base), 6*s);
			ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
			for (auto col : {ImGuiCol_Button, ImGuiCol_ButtonHovered, ImGuiCol_ButtonActive})
				ImGui::PushStyleColor(col, ImVec4{});
			for (int i = 0; i < N; ++i)
			{
				const auto option = static_cast<T>(i);
				if (i) ImGui::SameLine(0, 0);
				const float w = std::floor(field.width*(i+1)/N) - std::floor(field.width*i/N);
				ImGui::PushID(keys[i]);
				if (ImGui::Button("##option", {std::max(w, 1.f), h})) value = option;
				ImGui::PopID();
				const bool active = option == value;
				const auto bg = active ? accent : ImGui::IsItemHovered() ? Layout::hover() : base;
				const auto ink = active ? UI::contrastText(bg) : Layout::muted();
				const auto lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
				if (active || ImGui::IsItemHovered())
					draw->AddRectFilled(lo, hi, ImGui::GetColorU32(bg), 5*s);
				paint(option, (lo+hi)*0.5f, ImGui::GetColorU32(ink), ImGui::GetColorU32(bg));
				UI::tooltip(getString(keys[i]));
			}
			ImGui::PopStyleColor(3);
			ImGui::PopStyleVar();
		}

		struct TargetGroup
		{
			const char* preset;
			std::vector<TargetKind> kinds;
			TargetMask mask;

			TargetGroup(const char* key, std::initializer_list<TargetKind> items) : preset(key), kinds(items)
			{
				for (auto kind : kinds) mask.set(static_cast<size_t>(kind));
			}
		};

		// Keep presets and the detail list in the same order as the tool palette.
		const TargetGroup groups[] = {
			{"target_notes", {TargetKind::Tap, TargetKind::Hold, TargetKind::Step,
			    TargetKind::Flick, TargetKind::Trace, TargetKind::Guide, TargetKind::Damage}},
			{"target_meta", {TargetKind::Bpm, TargetKind::TimeSignature, TargetKind::HiSpeed}},
			{"target_events", {TargetKind::Skill, TargetKind::Fever}},
			{nullptr, {TargetKind::Waypoint}}
		};

		void targetList(TargetMask& mask)
		{
			const float s = Layout::unit();
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {4*s, 0});
			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4*s);
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6*s, 6*s});
			ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, {7*s, 0});
			ImGui::PushStyleColor(ImGuiCol_CheckMark, ImLerp(Layout::accent(), Layout::ink(), 0.32f));
			bool all = mask.all();
			ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, mask.any() && !all);
			if (ImGui::Checkbox(getString("prefs_all"), &all)) mask = all ? ~TargetMask{} : TargetMask{};
			ImGui::PopItemFlag();
			for (const auto& group : groups)
			{
				ImGui::Separator();
				for (auto kind : group.kinds)
				{
					const auto i = static_cast<size_t>(kind);
					ImGui::PushID(static_cast<int>(i));
					bool enabled = mask[i];
					if (ImGui::Checkbox(getString(targetKeys[i]), &enabled)) mask.set(i, enabled);
					if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) mask.reset().set(i);
					UI::tooltip(getString("target_solo_hint"));
					ImGui::PopID();
				}
			}
			ImGui::PopStyleColor();
			ImGui::PopStyleVar(4);
		}

		void targetPicker(TargetMask& mask, bool erase)
		{
			const float s = Layout::unit();
			const float width = ImGui::GetContentRegionAvail().x;
			const auto count = std::to_string(mask.count()) + " / " + std::to_string(mask.size());
			const auto label = getString(erase ? "eraser_targets" : "selection_targets");
			{
				Typography::Scope font(Typography::Role::Emphasis);
				ImGui::TextUnformatted(label);
			}
			const float right = width - ImGui::CalcTextSize(count.c_str()).x - 4*s;
			if (right > ImGui::GetItemRectSize().x + 8*s)
			{
				ImGui::SameLine(ImGui::GetCursorPosX() + right);
				Inspector::caption(count.c_str());
			}

			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6*s, 3*s});
			ImGui::Dummy({0, 1*s});
			auto preset = [&](const char* key, TargetMask filter) {
				ImGui::PushID(key);
				if (UI::radioChoice(getString(key), mask == filter, width)) mask = filter;
				ImGui::PopID();
			};
			preset("prefs_all", ~TargetMask{});
			for (const auto& group : groups)
			{
				if (!group.preset) continue;
				preset(group.preset, group.mask);
				if (ImGui::IsItemHovered())
				{
					std::string names;
					for (auto kind : group.kinds)
					{
						if (!names.empty()) names += "  /  ";
						names += getString(targetKeys[static_cast<size_t>(kind)]);
					}
					UI::tooltip(names.c_str());
				}
			}

			const bool custom = !mask.all() && std::none_of(std::begin(groups), std::end(groups),
			    [&](const auto& group) { return group.preset && mask == group.mask; });
			std::string preview = getString("target_details");
			if (custom)
			{
				const char* summary = getString(mask.none() ? "none" : "target_custom");
				if (mask.count() == 1)
					for (size_t i = 0; i < mask.size(); ++i)
						if (mask[i]) summary = getString(targetKeys[i]);
				preview = std::string(ICON_FA_CHECK "  ") + summary;
				ImGui::PushStyleColor(ImGuiCol_Border, Layout::accent());
			}
			ImGui::Dummy({0, 1*s});
			ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 7*s);
			ImGui::SetNextItemWidth(width);
			ImGui::SetNextWindowSizeConstraints({std::max(width, 176*s), 0}, {FLT_MAX, ImGui::GetWindowViewport()->WorkSize.y * 0.9f});
			if (ImGui::BeginCombo("##details", preview.c_str()))
			{
				targetList(mask);
				ImGui::EndCombo();
			}
			if (custom) ImGui::PopStyleColor();
			ImGui::PopStyleVar(2);
		}
	}

	void ToolPalette::drawPointerProperties(SelectionOptions& options) const
	{
		if (propertyMode == TimelineMode::PickLayer) return;
		if (isSelectionTool(propertyMode))
		{
			constexpr const char* modes[] = {"selection_new", "selection_add", "selection_remove", "selection_toggle"};
			constexpr const char* shapes[] = {"selection_rectangle", "selection_lasso"};
			const float labelWidth = std::max(ImGui::CalcTextSize(getString("selection_mode")).x,
			                                  ImGui::CalcTextSize(getString("selection_shape")).x);
			iconRow("selection_mode", labelWidth, options.mode, modes, modeIcon);
			iconRow("selection_shape", labelWidth, options.shape, shapes, shapeIcon);
			Inspector::divider();
			targetPicker(options.targets, false);
		}
		else if (propertyMode == TimelineMode::Eraser)
		{
			ImGui::PushStyleColor(ImGuiCol_SliderGrab, Inspector::eraseAccent());
			targetPicker(options.eraser, true);
			ImGui::PopStyleColor();
		}
	}
}
