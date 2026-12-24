#include "Inspector.h"
#include "ScoreContext.h"
#include "../../MathUtils.h"
#include "../../ResourceManager.h"

namespace MikuMikuWorld::Inspector
{
	Style::Style()
	{
		const float s = unit();
		ImGui::PushStyleColor(ImGuiCol_WindowBg, Layout::body());
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {10*s, 6*s});
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {6*s, 3*s});
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6*s, 0});
	}

	Style::~Style()
	{
		ImGui::PopStyleVar(3);
		ImGui::PopStyleColor();
	}

	bool Style::begin(const char* title, bool* open) const
	{
		// Begin reserves the dock title height using FramePadding. Match the
		// dock host here and keep the roomier padding for controls only.
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, titlePadding);
		const bool visible = ImGui::Begin(title, open, ImGuiWindowFlags_Static);
		ImGui::PopStyleVar();
		return visible;
	}

	void prepareTabStrip()
	{
		const auto area = ImGui::GetCurrentWindow()->InnerRect;
		ImGui::SetCursorScreenPos({ImGui::GetCursorScreenPos().x, area.Min.y});
		const float bottom = area.Min.y + ImGui::GetFrameHeight() + 10*unit();
		auto* draw = ImGui::GetWindowDrawList();
		draw->PushClipRect(area.Min, area.Max, false);
		draw->AddRectFilled(area.Min, {area.Max.x, bottom}, ImGui::GetColorU32(Layout::panel()));
		draw->PopClipRect();
	}

	void divider()
	{
		ImGui::Dummy({0, 5*unit()});
		ImGui::Separator();
		ImGui::Dummy({0, 5*unit()});
	}

	void heading(const char* icon, const char* key)
	{
		Layout::section(icon, getString(key), true);
	}

	void caption(const char* text)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, Layout::muted());
		ImGui::TextWrapped("%s", text);
		ImGui::PopStyleColor();
	}

	Field::Field(const char* key, float preferred, float minimum)
	    : row([](const char* key, float minimum) {
		    const float needed = ImGui::CalcTextSize(getString(key)).x + (minimum + 12)*unit();
		    return Layout::rowHeight() * (needed > ImGui::GetContentRegionAvail().x ? 2 : 1);
	      }(key, minimum))
	{
		ImGui::PushID(key);
		const bool stack = row.height > Layout::rowHeight();
		const float pad = 3*unit();
		auto label = getString(key);
		const float room = std::max(1.f, row.width - 2*pad);
		width = stack ? room : std::min(room - ImGui::CalcTextSize(label).x - 6*unit(),
		    preferred ? preferred*unit() : std::clamp(room*0.57f, minimum*unit(), 240*unit()));
		row.at(pad);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(label);
		row.at(row.width - pad - width, stack ? Layout::rowHeight() : 0);
	}

	Field::~Field()
	{
		row.finish();
		ImGui::PopID();
	}

	void mixedValueHint()
	{
		if (ImGui::IsItemActive() || !ImGui::IsItemVisible()) return;
		Typography::Scope caption(Typography::Role::Caption);
		const auto hint = getString("mixed_values");
		const float width = ImGui::GetItemRectSize().x - 4 * unit();
		const bool compact = ImGui::CalcTextSize(hint).x > width;
		const char* text = compact ? getString("mixed_values_short") : hint;
		if (compact && ImGui::CalcTextSize(text).x > width) text = "...";
		ImGui::PushStyleColor(ImGuiCol_Text, Layout::muted());
		ImGui::RenderTextClipped(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
		                         text, nullptr, nullptr, {0.5f, 0.5f});
		ImGui::PopStyleColor();
		if (compact) UI::tooltip(hint);
	}

	bool number(const char* key, int& value, int lo, int hi, const char* suffix)
	{
		Field field(key, 96);
		int next = value;
		if (!UI::numberField("##value", ImGuiDataType_S32, &next, "%d", suffix, field.width)) return false;
		next = std::clamp(next, lo, hi);
		if (value == next) return false;
		value = next;
		return true;
	}

	bool number(const char* key, float& value, const char* format, const char* suffix)
	{
		Field field(key, 108);
		float next = value;
		if (!UI::numberField("##value", ImGuiDataType_Float, &next, format, suffix, field.width)
		    || !std::isfinite(next) || next == value) return false;
		value = next;
		return true;
	}

	bool toggle(const char* key, bool& value, bool mixed)
	{
		Field field(key, 34, 34);
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.f, field.width - 34*unit()));
		if (!mixed) return UI::toggleSwitch("##toggle", value);
		ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, true);
		const bool changed = UI::toggleSwitch("##toggle", value);
		ImGui::PopItemFlag();
		UI::tooltip(getString("mixed_values"));
		return changed;
	}

	bool skillLevel(int& value, UI::StepperStyle style)
	{
		Field field("skill_level", 96, 84);
		return UI::integerStepper("##level", value, 1, 4, field.width, "", style);
	}

	bool hiSpeed(float& value, float* mixedDelta, UI::StepperStyle style)
	{
		Field field("hi_speed_speed", 124, 102);
		if (!mixedDelta) return UI::hiSpeedStepper(value, field.width, style);
		bool edited = false;
		const int direction = UI::stepper("##hiSpeed", field.width, true, true, [&](float w) {
			edited = mixedInput("##value", value, w);
		}, u8"\u00B10.25\u00D7", style);
		*mixedDelta = direction * HI_SPEED_STEP;
		return edited;
	}

	bool timeSignature(int& numerator, int& denominator, UI::StepperStyle style)
	{
		Field field("time_signature", 164, 148);
		return UI::timeSignatureFields(numerator, denominator, field.width, style);
	}

	// Choices use the whole next line so their hit targets don't shrink with a long label.
	static float choiceLabel(const char* key, const Layout::Row& row)
	{
		const float pad = 3*unit();
		ImGui::SetCursorScreenPos(row.start + ImVec2{pad, 4*unit()});
		ImGui::TextUnformatted(getString(key));
		return std::max(1.f, row.width - 2*pad);
	}

	bool guidePalette(GuideColor& color)
	{
		static constexpr ImU32 colors[] = {
			IM_COL32(168,174,185,255), IM_COL32(236,82,97,255), IM_COL32(69,198,138,255),
			IM_COL32(82,139,246,255), IM_COL32(251,210,84,255), IM_COL32(171,119,240,255),
			IM_COL32(63,213,229,255), IM_COL32(18,18,20,255)
		};
		constexpr int count = (int)GuideColor::GuideColorCount;
		static_assert(std::size(colors) == count);
		const float labelHeight = ImGui::GetFontSize()+5*unit();
		Layout::Row row(labelHeight + Layout::rowHeight());
		const float span = choiceLabel("guide_color", row);
		const float cell = std::min(span/count, ImGui::GetFrameHeight());
		const float step = std::min(span/count, 33*unit());
		ImGui::PushID("guide_color");
		bool changed = false;
		for (int i = 0; i < count; ++i)
		{
			row.at(3*unit() + i*step, labelHeight);
			ImGui::PushID(i);
			if (UI::colorSwatch("##swatch", ImGui::ColorConvertU32ToFloat4(colors[i]),
			                    (int)color == i, std::max(1.f, cell-unit())) && (int)color != i)
			{
				color = static_cast<GuideColor>(i);
				changed = true;
			}
			UI::tooltip(getString(guideColorsForString[i]));
			ImGui::PopID();
		}
		ImGui::PopID();
		row.finish();
		return changed;
	}

	std::string toolTexture(TimelineMode mode, const EditArgs& edit)
	{
		std::string name = std::string("timeline_") + timelineModes[(int)mode];
		if (mode == TimelineMode::InsertFlick)
			name.append("_").append(flickTypes[(int)edit.flickType]);
		else if (mode == TimelineMode::InsertLongMid)
			name.append("_").append(stepTypes[(int)edit.stepType]);
		else if (mode == TimelineMode::InsertGuide)
			name.append("_").append(guideColors[(int)edit.colorType]).append("_").append(fadeTypes[(int)edit.fadeType]+5);
		return name;
	}

	void toolIcon(const std::string& name, ImVec2 center, float side)
	{
		int index = ResourceManager::getTexture(name);
		if (index < 0) return;
		const auto& tex = ResourceManager::textures[index];
		const ImVec2 half{side/2, side/2};
		if (tex.getID()) ImGui::GetWindowDrawList()->AddImage((ImTextureID)(intptr_t)tex.getID(),
		    center-half, center+half, {0,0}, {1,1}, ImGui::GetColorU32(ImVec4{1,1,1,1}));
	}

	static void curveIcon(int value, ImVec2 center, float side)
	{
		const auto ease = getEaseFunction(static_cast<EaseType>(value));
		auto* draw = ImGui::GetWindowDrawList();
		for (int i = 0; i <= 16; ++i)
		{
			const auto t = i/16.f;
			draw->PathLineTo({center.x + side*(t-0.5f), center.y + side*(0.5f-ease(0.f,1.f,t))*0.65f});
		}
		draw->PathStroke(ImGui::GetColorU32(ImLerp(Layout::accent(), Layout::ink(), 0.42f)), 0, 1.6f*unit());
	}

	static void choiceImage(ChoiceArt art, const char* item, int index, ImVec2 center, float side)
	{
		auto symbol = [&](const char* icon) {
			const ImVec2 half{side/2, side/2};
			ImGui::RenderTextClipped(center-half, center+half, icon, nullptr, nullptr, {0.5f,0.5f});
		};
		switch (art)
		{
		case ChoiceArt::Flick:
			if (!index) symbol(ICON_FA_BAN);
			else toolIcon(std::string("timeline_flick_") + flickTypes[index], center, side);
			break;
		case ChoiceArt::Curve:
			curveIcon(index, center, side*0.8f);
			break;
		case ChoiceArt::Speed:
			if (!index) symbol(ICON_FA_MINUS);
			else curveIcon((int)EaseType::Linear, center, side*0.8f);
			break;
		case ChoiceArt::Step:
			toolIcon(std::string("timeline_hold_step_") + stepTypes[index], center, side);
			break;
		case ChoiceArt::Endpoint:
			if (std::string_view(item) == "hidden") symbol(ICON_FA_EYE_SLASH);
			else toolIcon(std::string_view(item) == "trace" ? "timeline_trace" : "timeline_hold", center, side);
			break;
		case ChoiceArt::Fade:
			toolIcon(std::string("timeline_guide_green_") + (fadeTypes[index]+5), center, side);
			break;
		}
	}

	static bool imageChoices(const char* key, int& value, const char* const* items, int count,
	                         bool mixed, int first, ChoiceArt art)
	{
		const float s = unit(), gap = 3*s, pad = 3*s, h = ImGui::GetFrameHeight();
		const bool flick = art == ChoiceArt::Flick;
		const bool showNone = flick && first == (int)FlickType::None;
		const int columns = flick ? 3 + (int)showNone : count - first;
		const float offset = ImGui::GetFontSize() + 5*s;
		const float block = flick ? h*2 + gap : h;
		Layout::Row row(block + offset + 8*s);
		const float room = choiceLabel(key, row);
		const float cell = std::clamp((room + gap)/columns - gap, 1.f, 52*s);
		const float left = pad;
		bool changed = false;
		ImGui::PushID(key);
		auto button = [&](int index, int column, float y) {
			const bool active = !mixed && value == index;
			row.at(left + (cell+gap)*column, offset + y);
			const auto base = ImGui::GetStyleColorVec4(ImGuiCol_FrameBg);
			ImGui::PushStyleColor(ImGuiCol_Button, active ? ImLerp(base, Layout::accent(), 0.24f) : base);
			ImGui::PushID(index);
			if (ImGui::Button("##choice", {cell,h}) && !active)
			{
				value = index;
				changed = true;
			}
			ImGui::PopID();
			ImGui::PopStyleColor();
			if (ImGui::IsItemVisible())
			{
				const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
				if (active)
					ImGui::GetWindowDrawList()->AddRect(a, b, ImGui::GetColorU32(ImLerp(Layout::accent(), Layout::ink(), 0.2f)),
					                                     ImGui::GetStyle().FrameRounding, 0, 1.5f*s);
				choiceImage(art, items[index], index, (a+b)*0.5f, std::min(cell, h)-2*s);
			}
			UI::tooltip(getString(items[index]));
		};
		if (flick)
		{
			// The directional grid follows the arrows rather than the storage order.
			constexpr FlickType directions[] = {FlickType::Left, FlickType::Default, FlickType::Right,
			                                    FlickType::DownLeft, FlickType::Down, FlickType::DownRight};
			if (showNone) button((int)FlickType::None, 0, (h+gap)/2);
			for (int i = 0; i < (int)std::size(directions); ++i)
				button((int)directions[i], (int)showNone + i%3, (h+gap)*(i/3));
		}
		else
			for (int i = first; i < count; ++i) button(i, i-first, 0);
		ImGui::PopID();
		row.finish();
		return changed;
	}

	bool choice(const char* key, int& value, const char* const* items, int count,
	            bool mixed, int first, ChoiceArt art)
	{
		if (art != ChoiceArt::Text && ImGui::GetContentRegionAvail().x >= 128*unit())
			return imageChoices(key, value, items, count, mixed, first, art);

		Field field(key);
		const auto preview = mixed ? getString("mixed_values")
		                    : value >= first && value < count ? getString(items[value]) : "";
		ImGui::SetNextItemWidth(field.width);
		bool changed = false;
		if (ImGui::BeginCombo("##choice", preview))
		{
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6*unit(), 4*unit()});
			for (int i = first; i < count; ++i)
			{
				ImGui::PushID(i);
				const bool selected = !mixed && value == i;
				if (ImGui::Selectable(getString(items[i]), selected) && !selected)
				{
					value = i;
					changed = true;
				}
				if (selected) ImGui::SetItemDefaultFocus();
				ImGui::PopID();
			}
			ImGui::PopStyleVar();
			ImGui::EndCombo();
		}
		else if (ImGui::CalcTextSize(preview).x + ImGui::GetFrameHeight() + 10*unit() > field.width)
			UI::tooltip(preview);
		return changed;
	}
}
