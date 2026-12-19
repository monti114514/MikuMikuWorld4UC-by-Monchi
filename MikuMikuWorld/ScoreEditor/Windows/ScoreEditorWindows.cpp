#include "ScoreEditorWindows.h"
#include "Inspector.h"
#include "../../Utilities.h"

namespace MikuMikuWorld
{
	namespace
	{
		namespace Layout = Inspector::Layout;
		constexpr float columnWidths[] = {48, 86, 122};

		int columnCount(float width)
		{
			return width >= 118*Layout::unit() ? 3 : width >= 82*Layout::unit() ? 2 : 1;
		}

		// Mark the edge that actually resizes this dock. Keep both the splitter
		// and the tab draggable by only cycling columns on a stationary click.
		void paletteSplitter(ImGuiWindow* window, int columns)
		{
			auto* node = window->DockNode;
			if (!node || !node->ParentNode || node->ParentNode->SplitAxis != ImGuiAxis_X ||
			    node->Windows.Size != 1)
				return;

			auto* left = node->ParentNode->ChildNodes[0];
			auto* right = node->ParentNode->ChildNodes[1];
			auto* sibling = left == node ? right : left;
			if (!sibling->IsVisible) return;
			const ImRect split({left->Pos.x + left->Size.x, left->Pos.y},
			                   {right->Pos.x, right->Pos.y + right->Size.y});
			if (split.Contains(ImGui::GetMousePos()) && ImGui::GetCurrentContext()->HoveredWindow == node->HostWindow)
			{
				const ImVec2 half{1.5f, 15*Layout::unit()};
				auto* draw = ImGui::GetWindowDrawList();
				draw->PushClipRect(split.Min, split.Max, false);
				draw->AddRectFilled(split.GetCenter()-half, split.GetCenter()+half,
				                    ImGui::GetColorU32(ImGuiCol_Text, 0.5f), half.x);
				draw->PopClipRect();
			}

			UI::tooltip(getString("tool_columns"));
			if (!ImGui::IsMouseReleased(ImGuiMouseButton_Left)) return;
			const auto& io = ImGui::GetIO();
			const auto& tab = window->DockTabItemRect;
			const auto clicked = [&](const ImRect& r) { return r.Contains(io.MouseClickedPos[0]) && r.Contains(io.MousePos); };
			auto* hovered = ImGui::GetCurrentContext()->HoveredWindow;
			if ((hovered != window && hovered != node->HostWindow) || (!clicked(tab) && !clicked(split)) ||
			    io.MouseDragMaxDistanceSqr[0] >= io.MouseDragThreshold * io.MouseDragThreshold ||
			    ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
				return;

			const float space = node->Size.x + sibling->Size.x;
			const float target = columnWidths[columns % std::size(columnWidths)] * Layout::unit();
			const float minimum = ImGui::GetStyle().WindowMinSize.x;
			if (space < 2*minimum) return;
			node->SizeRef.x = std::min(target, space - minimum);
			sibling->SizeRef.x = space - node->SizeRef.x;
			ImGui::MarkIniSettingsDirty();
		}

		void symbol(const char* glyph, ImVec2 center)
		{
			Typography::Scope font(Typography::Role::ToolIcon);
			const auto start = center - ImGui::CalcTextSize(glyph)*0.5f;
			ImGui::GetWindowDrawList()->AddText({std::floor(start.x), std::floor(start.y)},
			                                    ImGui::GetColorU32(ImGuiCol_Text), glyph);
		}

		void paletteIcon(TimelineMode mode, const EditArgs& edit, ImVec2 center, float side)
		{
			switch (mode)
			{
			case TimelineMode::SelectObject: symbol(ICON_FA_OBJECT_GROUP, center); break;
			case TimelineMode::PickLayer: symbol(ICON_FA_LAYER_GROUP, center); break;
			case TimelineMode::Eraser: symbol(ICON_FA_ERASER, center); break;
			default: Inspector::toolIcon(Inspector::toolTexture(mode, edit), center, side); break;
			}
		}

		bool choiceButton(const char* key, bool active, float width)
		{
			const auto bg = ImGui::GetStyleColorVec4(ImGuiCol_FrameBg);
			const auto accent = Layout::accent();
			ImGui::PushStyleColor(ImGuiCol_Button, active ? ImLerp(bg, accent, 0.24f) : bg);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active ? ImLerp(bg, accent, 0.36f) : Layout::hover());
			ImGui::PushID(key);
			const bool clicked = ImGui::Button("##choice", {width, 27*Layout::unit()});
			ImGui::PopID();
			ImGui::PopStyleColor(2);
			if (active)
				ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
				    ImGui::GetColorU32(ImLerp(accent, Layout::ink(), 0.18f)), ImGui::GetStyle().FrameRounding, 0, 1.3f*Layout::unit());
			return clicked;
		}

		void selectionModes(SelectionOptions& options, float available)
		{
			const float s = Layout::unit();
			const float gap = 3*s;
			constexpr const char* keys[] = {"selection_new", "selection_add", "selection_remove", "selection_toggle"};
			constexpr const char* marks[] = {"", ICON_FA_PLUS, ICON_FA_MINUS, ICON_FA_EXCHANGE_ALT};
			const float width = std::max(1.f, std::floor((available - gap*3)/4));
			for (int i = 0; i < 4; ++i)
			{
				if (i) ImGui::SameLine(0, gap);
				const auto mode = static_cast<SelectionMode>(i);
				if (choiceButton(keys[i], options.mode == mode, width)) options.mode = mode;
				const auto center = (ImGui::GetItemRectMin()+ImGui::GetItemRectMax())*0.5f;
				const auto color = ImGui::GetColorU32(ImGuiCol_Text);
				const ImVec2 a = center - ImVec2{i ? 14*s : 7*s, 6*s};
				ImGui::GetWindowDrawList()->AddRect(a, a+ImVec2{13*s, 12*s}, color, 2*s, 0, 1.4f*s);
				if (i)
				{
					ImGui::GetWindowDrawList()->AddText(center+ImVec2{2*s,-ImGui::GetFontSize()/2}, color, marks[i]);
				}
				UI::tooltip(getString(keys[i]));
			}
			bool rect = options.shape == SelectionShape::Rectangle;
			const auto rectangle = std::string(ICON_FA_VECTOR_SQUARE "  ") + getString("selection_rectangle");
			const auto lasso = std::string(ICON_FA_DRAW_POLYGON "  ") + getString("selection_lasso");
			if (UI::segmentedChoice(rectangle.c_str(), lasso.c_str(), rect, available))
				options.shape = rect ? SelectionShape::Rectangle : SelectionShape::Lasso;
		}

		void targetPicker(TargetMask& mask, bool erase, float available)
		{
			constexpr TimelineMode icons[] = {
				TimelineMode::InsertTap, TimelineMode::InsertFlick, TimelineMode::MakeFriction,
				TimelineMode::InsertLong, TimelineMode::InsertLongMid, TimelineMode::InsertGuide,
				TimelineMode::InsertDamage, TimelineMode::InsertHiSpeed, TimelineMode::InsertBPM,
				TimelineMode::InsertTimeSign, TimelineMode::InsertSkill, TimelineMode::InsertFever,
				TimelineMode::TimelineModeMax
			};
			static_assert(std::size(icons) == std::size(targetKeys));
			const float s = Layout::unit();
			const float gap = 3*s;
			const float actions = ImGui::CalcTextSize(getString("prefs_all")).x + ImGui::CalcTextSize(getString("none")).x + 30*s;
			const auto label = getString(erase ? "eraser_targets" : "selection_targets");
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(label);
			if (ImGui::CalcTextSize(label).x + actions < available)
				ImGui::SameLine(ImGui::GetCursorPosX() + available - actions);
			if (ImGui::Button(getString("prefs_all"))) mask.set();
			ImGui::SameLine(0, gap);
			if (ImGui::Button(getString("none"))) mask.reset();

			const int cols = std::clamp(int((available + gap)/(26*s+gap)), 1, 7);
			const float cell = std::max(1.f, std::floor((available + gap)/cols - gap));
			int col = 0;
			for (size_t i = 0; i < std::size(targetKeys); ++i)
			{
				if (i == static_cast<size_t>(TargetKind::HiSpeed)) col = 0;
				if (col) ImGui::SameLine(0, gap);
				col = (col+1) % cols;
				if (choiceButton(targetKeys[i], mask[i], cell)) mask.flip(i);
				if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) mask.reset().set(i);
				const auto center = (ImGui::GetItemRectMin()+ImGui::GetItemRectMax())*0.5f;
				if (!mask[i]) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);
				if (icons[i] == TimelineMode::TimelineModeMax) symbol(ICON_FA_BOOKMARK, center);
				else paletteIcon(icons[i], EditArgs{}, center, std::min(cell, 24*s));
				if (!mask[i]) ImGui::PopStyleVar();
				if (ImGui::IsItemHovered())
				{
					std::string hint = getString(targetKeys[i]);
					hint += "   ";
					hint += getString("target_solo_hint");
					UI::tooltip(hint.c_str());
				}
			}
		}

		void pointerProperties(ScoreContext& context, TimelineMode mode)
		{
			auto& options = context.selection;
			const float s = Layout::unit();
			const float width = std::min(315*s, ImGui::GetContentRegionAvail().x);
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {4*s, 4*s});
			if (isSelectionTool(mode))
			{
				selectionModes(options, width);
				targetPicker(options.targets, false, width);
			}
			else if (mode == TimelineMode::Eraser) targetPicker(options.eraser, true, width);
			else if (context.selectedLayer >= 0 && context.selectedLayer < context.score.layers.size())
			{
				Inspector::caption(getString("layer"));
				ImGui::TextWrapped("%s", context.score.layers[context.selectedLayer].name.c_str());
			}
			ImGui::PopStyleVar();
		}

		void lengthPicker(int& beats)
		{
			Inspector::Field field("tool_length", 108);
			const auto value = beats ? std::to_string(beats) : getString("snap_mode");
			ImGui::SetNextItemWidth(field.width);
			if (ImGui::BeginCombo("##length", value.c_str()))
			{
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6*Layout::unit(), 4*Layout::unit()});
				for (int length : {0, 1, 2, 3, 4, 8, 16, 32})
				{
					const auto label = length ? std::to_string(length) : getString("snap_mode");
					if (ImGui::Selectable(label.c_str(), length == beats)) beats = length;
					if (length == beats) ImGui::SetItemDefaultFocus();
				}
				ImGui::PopStyleVar();
				ImGui::EndCombo();
			}
		}
	}

	ImGuiID ToolPalette::dockBeside(ImGuiID timeline)
	{
		auto* node = ImGui::DockBuilderGetNode(timeline);
		const float width = columnWidths[0] * Inspector::unit();
		const float available = std::max(node->Size.x, node->SizeRef.x);
		ImGuiID remaining;
		const auto tools = ImGui::DockBuilderSplitNode(timeline, ImGuiDir_Right,
		    width / std::max(available, 2*width), nullptr, &remaining);
		ImGui::DockBuilderGetNode(tools)->SizeRef.x = width;
		ImGui::DockBuilderDockWindow(windowId, tools);
		return remaining;
	}

	void ToolPalette::activate(TimelineMode mode)
	{
		propertyMode = mode;
	}

	TimelineMode ToolPalette::draw(TimelineMode active, MultiInputBinding* const* shortcuts)
	{
		using namespace Inspector;
		const float s = unit();
		const auto* previous = ImGui::FindWindowByName(windowId);
		std::string title = ICON_FA_PEN;
		const auto label = getString("tools");
		if (previous && previous->Size.x >= std::max(82*s, ImGui::CalcTextSize(label).x + 36*s))
			title.append(" ").append(label);
		title.append(windowId);

		ImGuiWindowClass paletteClass;
		if (!previous || columnCount(previous->Size.x) == 1)
			paletteClass.TabItemFlagsOverrideSet = ImGuiTabItemFlags_FillSingle;
		paletteClass.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoCloseButton;
		ImGui::SetNextWindowClass(&paletteClass);
		ImGui::SetNextWindowSize({columnWidths[0]*s, 620*s}, ImGuiCond_FirstUseEver);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {4*s, 5*s});
		ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 5*s);
		ImGui::PushStyleColor(ImGuiCol_WindowBg, Layout::body());
		const bool visible = ImGui::Begin(title.c_str(), nullptr, ImGuiWindowFlags_Static);
		ImGui::PopStyleColor();
		ImGui::PopStyleVar(2);

		auto requested = TimelineMode::TimelineModeMax;
		if (visible)
		{
			const int columns = columnCount(ImGui::GetWindowWidth());
			paletteSplitter(ImGui::GetCurrentWindow(), columns);
			const float gap = 2*s;
			const float available = ImGui::GetContentRegionAvail().x;
			const float cell = std::clamp(std::floor((available+gap)/columns-gap), 1.f, 36*s);
			const float start = ImGui::GetCursorPosX() + std::max(0.f, std::floor((available-(cell+gap)*columns+gap)/2));
			const auto accent = Layout::accent();
			const auto selected = ImLerp(Layout::body(), accent, 0.25f);
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5*s);
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImLerp(Layout::body(), accent, 0.4f));
			ImGui::PushStyleColor(ImGuiCol_Separator, ImLerp(Layout::body(), Layout::ink(), 0.15f));
			int column = 0;
			for (int i = 0; i < std::size(timelineModes); ++i)
			{
				const auto mode = static_cast<TimelineMode>(i);
				if (mode == TimelineMode::InsertTap || mode == TimelineMode::InsertGuide ||
				    mode == TimelineMode::InsertBPM || mode == TimelineMode::InsertSkill)
				{
					ImGui::Dummy({0, 2*s});
					ImGui::Separator();
					ImGui::Dummy({0, 2*s});
					column = 0;
				}
				if (column) ImGui::SameLine(0, gap);
				else ImGui::SetCursorPosX(start);
				column = (column + 1) % columns;

				const bool on = mode == active;
				ImGui::PushID(i);
				ImGui::PushStyleColor(ImGuiCol_Button, on ? selected : ImVec4{});
				ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? ImLerp(selected, accent, 0.12f) : Layout::hover());
				if (ImGui::Button("##tool", {cell, 34*s})) requested = mode;
				ImGui::PopStyleColor(2);
				if (ImGui::IsItemVisible())
				{
					const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
					if (on)
						ImGui::GetWindowDrawList()->AddRect(a, b, ImGui::GetColorU32(ImLerp(accent, Layout::ink(), 0.20f)),
						                                     5*s, 0, 1.5f*s);
					paletteIcon(mode, defaults[i], (a+b)*0.5f, std::min(cell, 26*s));
					if (ImGui::IsItemHovered())
					{
						std::string hint = getString(timelineModes[i]);
						const char* key = shortcuts[i] ? ToShortcutString(*shortcuts[i]) : "";
						if (*key) hint.append("  ").append(key);
						UI::tooltip(hint.c_str());
					}
				}
				ImGui::PopID();
			}
			ImGui::PopStyleColor(2);
			ImGui::PopStyleVar(2);
		}
		ImGui::End();
		return requested;
	}

	void ToolPalette::drawProperties(ScoreContext& context)
	{
		using namespace Inspector;
		auto& edit = current();
		const float s = unit();
		const int index = static_cast<int>(propertyMode);
		ImGui::PushID(index);
		const auto start = ImGui::GetCursorScreenPos();
		ImGui::Dummy({26*s, 30*s});
		paletteIcon(propertyMode, edit, start + ImVec2{13*s, 15*s}, 26*s);
		ImGui::SameLine(0, 6*s);
		{
			Typography::Scope font(Typography::Role::Section);
			ImGui::SetCursorScreenPos(start + ImVec2{32*s, std::floor((30*s-ImGui::GetFontSize())/2)});
			ImGui::TextWrapped("%s", getString(timelineModes[index]));
		}

		if (isPointerTool(propertyMode)) pointerProperties(context, propertyMode);
		else if (propertyMode >= TimelineMode::InsertTap && propertyMode <= TimelineMode::MakeDummy)
		{
			Field width("note_width", 96, 96);
			UI::integerStepper("##width", edit.noteWidth, MIN_NOTE_WIDTH, MAX_NOTE_WIDTH, width.width);
		}

		switch (propertyMode)
		{
		case TimelineMode::InsertTap:
			toggle("critical", edit.critical);
			toggle("trace", edit.trace);
			break;
		case TimelineMode::InsertFlick:
			select("flick", edit.flickType, flickDirectionKeys, false, (int)FlickType::Default);
			toggle("critical", edit.critical);
			break;
		case TimelineMode::MakeCritical:
			toggle("trace", edit.trace);
			break;
		case TimelineMode::MakeFriction:
			toggle("critical", edit.critical);
			break;
		case TimelineMode::InsertLong:
			lengthPicker(edit.lengthBeats);
			toggle("critical", edit.critical);
			select("hold_start_type", edit.holdStartType, holdEndTypes);
			select("hold_end_type", edit.holdEndType, holdEndTypes);
			select("ease_type", edit.easeType, easeTypes);
			break;
		case TimelineMode::InsertLongMid:
			select("step_type", edit.stepType, stepTypes);
			select("ease_type", edit.easeType, easeTypes);
			break;
		case TimelineMode::InsertGuide:
			lengthPicker(edit.lengthBeats);
			guidePalette(edit.colorType);
			select("fade_type", edit.fadeType, fadeTypes);
			select("ease_type", edit.easeType, easeTypes);
			break;
		case TimelineMode::InsertBPM:
			if (number("bpm", edit.bpm))
				edit.bpm = std::clamp(edit.bpm, MIN_BPM, MAX_BPM);
			break;
		case TimelineMode::InsertTimeSign:
			timeSignature(edit.timeSignatureNumerator, edit.timeSignatureDenominator);
			break;
		case TimelineMode::InsertHiSpeed:
			number("hi_speed_speed", edit.hiSpeed, "%g", u8"\u00D7");
			select("hi_speed_ease", edit.hiSpeedEase, hiSpeedEaseNames);
			number("hi_speed_skip_beat", edit.hiSpeedSkip, "%.3f", getString("beat"));
			toggle("hi_speed_hide_notes", edit.hiSpeedHideNotes);
			break;
		case TimelineMode::InsertSkill:
			select("skill_effect", edit.skillEffect, skillEffectTypes);
			number("skill_level", edit.skillLevel, 1, 4);
			break;
		case TimelineMode::InsertFever:
			lengthPicker(edit.lengthBeats);
			break;
		}
		ImGui::PopID();
	}
}
