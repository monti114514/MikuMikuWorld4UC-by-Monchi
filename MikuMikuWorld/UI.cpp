#include "UI.h"
#include "ImGui/ColorContrast.h"
#include "Typography.h"
#include "Utilities.h"
#include "Colors.h"
#include "Tempo.h"
#include "ResourceManager.h"
#include "TimelineMode.h"
#include <string>
#include <algorithm>
#include <GLFW/glfw3.h>

#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>

#include <Windows.h>
#include <dwmapi.h>

#undef min
#undef max

namespace MikuMikuWorld
{
	const ImVec2 UI::_btnNormal{ 24, 24 };
	const ImVec2 UI::_btnSmall{ 19, 19 };
	const ImVec2 UI::_toolbarBtnSize{ 22, 22 };
	const ImVec2 UI::_toolbarBtnImgSize{ 19, 19 };

	ImVec2 UI::btnNormal{ UI::_btnNormal };
	ImVec2 UI::btnSmall{ UI::_btnSmall };
	ImVec2 UI::toolbarBtnSize{ UI::_toolbarBtnSize };
	ImVec2 UI::toolbarBtnImgSize{ UI::_toolbarBtnImgSize };
	char UI::idStr[256];

	std::vector<ImVec4> UI::accentColors{
		ImVec4{ 0.2f, 0.2f, 0.2f, 1.00f }, // User
		ImVec4{ 0.16f, 0.44f, 0.75f, 1.00f }, // Original MMW
		ImVec4{ 0.51f, 0.80f, 0.82f, 1.00f }, // Chart Cyanvas
		ImVec4{ 0.45f, 0.29f, 0.75f, 1.00f }, // UntiltedCharts
		ImVec4{ 0.90f, 0.72f, 0.60f, 1.00f }, // Minori's Color (Monchi)
		ImVec4{ 0.30f, 0.31f, 0.86f, 1.00f }, // Light Music
		ImVec4{ 0.40f, 0.69f, 0.15f, 1.00f }, // Idol
		ImVec4{ 0.76f, 0.05f, 0.32f, 1.00f }, // Street
		ImVec4{ 0.81f, 0.45f, 0.06f, 1.00f }, // Theme Park
		ImVec4{ 0.50f, 0.25f, 0.55f, 1.00f }, // School Refusal
	};

	const char* UI::labelID(const char* label)
	{
		strcpy(idStr, "##");
		strcpy(idStr + 2, label);
		return idStr;
	}

	bool UI::transparentButton(const char* txt, ImVec2 size, bool repeat, bool enabled)
	{
		ImGui::PushItemFlag(ImGuiItemFlags_Disabled, !enabled);
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1 - (0.5f * !enabled));
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

		bool pressed = ImGui::ButtonEx(txt, size, (repeat ? ImGuiButtonFlags_Repeat : 0));

		ImGui::PopStyleColor();
		ImGui::PopStyleVar();
		ImGui::PopItemFlag();

		return pressed;
	}

	void UI::toolbarLabel(const char* text, ImVec2 size)
	{
		const ImVec2 textSize = ImGui::CalcTextSize(text);
		if (size.x <= 0.0f)
			size.x = textSize.x;
		if (size.y <= 0.0f)
			size.y = textSize.y;

		ImGui::Dummy(size);
		const ImVec2 min = ImGui::GetItemRectMin();
		const ImVec2 max = ImGui::GetItemRectMax();
		const ImVec2 textPos{
			min.x + std::max(0.0f, (max.x - min.x - textSize.x) * 0.5f),
			min.y + std::max(0.0f, (max.y - min.y - textSize.y) * 0.5f)
		};
		ImGui::GetWindowDrawList()->AddText(textPos, ImGui::GetColorU32(ImGuiCol_Text), text);
	}

	bool UI::transparentButton2(const char* txt, ImVec2 pos, ImVec2 size)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.6f, 0.6f, 0.6f, 0.4f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.3f, 0.3f, 0.3f, 0.4f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);

		ImGui::SetCursorScreenPos(pos);
		bool pressed = ImGui::Button(labelID(txt), size);

		ImGui::PopStyleColor(3);
		ImGui::PopStyleVar();
		return pressed;
	}

	bool UI::coloredButton(const char* txt, ImVec2 pos, ImVec2 size, ImU32 col, bool enabled)
	{
		ImVec4 col4 = ImGui::ColorConvertU32ToFloat4(col);
		ImVec4 colh = generateHighlightColor(col4);
		ImGui::PushItemFlag(ImGuiItemFlags_Disabled, !enabled);
		ImGui::PushStyleColor(ImGuiCol_Button, col4);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colh);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, colh);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.15f, 0.15f, 0.15f, 1.0));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 2.0f);

		ImGui::SetCursorScreenPos(pos);
		ImVec2 sz = size;
		if (sz.x <= 0)
			sz.x = std::max(ImGui::CalcTextSize(txt).x + 5.0f, 30.0f);

		if (sz.y <= 0)
			sz.y = ImGui::GetFrameHeightWithSpacing();

		sz += ImGui::GetStyle().FramePadding;

		bool pressed = ImGui::Button(txt, sz);

		ImGui::PopStyleColor(4);
		ImGui::PopStyleVar(1);
		ImGui::PopItemFlag();
		return pressed;
	}

	bool UI::isAnyPopupOpen()
	{
		return ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
	}

	ImVec4 UI::contrastText(ImVec4 background)
	{
		return ImGui::ContrastText(background);
	}

	bool UI::primaryButton(const char* label, ImVec2 size)
	{
		const auto color = ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab);
		const auto ink = contrastText(color);
		ImGui::PushStyleColor(ImGuiCol_Button, color);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImLerp(color, ink, 0.07f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImLerp(color, ink, 0.13f));
		ImGui::PushStyleColor(ImGuiCol_Text, ink);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
		const bool clicked = ImGui::Button(label, size);
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(4);
		return clicked;
	}

	bool UI::toggleSwitch(const char* id, bool& value)
	{
		const bool mixed = (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_MixedValue) != 0;
		const float h = 18 * Typography::scale();
		const float w = h * 1.85f;
		const float row = ImGui::GetFrameHeight();
		const auto origin = ImGui::GetCursorScreenPos();
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{});
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{});
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{});
		const bool clicked = ImGui::Button(id, { w, row });
		ImGui::PopStyleColor(3);
		ImGui::PopStyleVar();
		if (clicked) value = mixed || !value;

		const ImVec2 start(origin.x, origin.y + (row - h) * 0.5f);
		const ImVec2 end(start.x + w, start.y + h);
		const auto& frame = ImGui::GetStyleColorVec4(ImGuiCol_FrameBg);
		const auto& text = ImGui::GetStyleColorVec4(ImGuiCol_Text);
		const bool on = value && !mixed;
		const auto track = on ? ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab) : ImLerp(frame, text, 0.22f);
		const auto thumb = on ? contrastText(track) : ImLerp(frame, text, 0.84f);
		const float outline = ImGui::IsItemHovered() ? 0.8f : (on ? 0.32f : 0.48f);
		auto* draw = ImGui::GetWindowDrawList();
		draw->AddRectFilled(start, end, ImGui::GetColorU32(track), h / 2);
		draw->AddRect(start, end, ImGui::GetColorU32(ImGuiCol_Text, outline), h / 2);
		if (mixed)
		{
			const auto center = (start+end)*0.5f;
			const ImVec2 extent{h*0.31f, h*0.065f};
			draw->AddRectFilled(center-extent, center+extent, ImGui::GetColorU32(text), extent.y);
		}
		else
			draw->AddCircleFilled({ on ? end.x - h / 2 : start.x + h / 2, start.y + h / 2 },
			                      h * 0.33f, ImGui::GetColorU32(thumb));
		return clicked;
	}

	bool UI::sectionTab(const char* label, bool selected, float width, bool modified)
	{
		Typography::Scope face(selected ? Typography::Role::Emphasis : Typography::Role::Body);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{});
		const bool clicked = ImGui::Button(label, {width, ImGui::GetFrameHeight() + 10 * Typography::scale()});
		ImGui::PopStyleColor();
		ImGui::PopStyleVar();
		if (modified)
		{
			const auto b = ImGui::GetItemRectMax();
			ImGui::GetWindowDrawList()->AddCircleFilled({b.x - 6*Typography::scale(), ImGui::GetItemRectMin().y + 10*Typography::scale()},
			    2.5f * Typography::scale(), ImGui::GetColorU32(ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab),
			                                                         ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.25f)));
		}
		if (selected)
		{
			const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
			const auto bar = ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab),
			                        ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.26f);
			auto* draw = ImGui::GetWindowDrawList();
			draw->AddRectFilled({a.x, b.y - 3 * Typography::scale()}, b, ImGui::GetColorU32(bar));
		}
		return clicked;
	}

	// Leave dragging, keyboard stepping, navigation and focus to ImGui.
	bool UI::slider(const char* id, float& value, float lo, float hi, float width, const char* format)
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
		for (auto col : {ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive,
		                 ImGuiCol_SliderGrab, ImGuiCol_SliderGrabActive, ImGuiCol_Text})
			ImGui::PushStyleColor(col, ImVec4{});
		ImGui::SetNextItemWidth(width);
		const bool edited = ImGui::SliderFloat(id, &value, lo, hi, format,
		                                      ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp);
		ImGui::PopStyleColor(6);
		ImGui::PopStyleVar();
		if (!ImGui::IsItemVisible()) return edited;

		const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
		const float s = Typography::scale();
		const float y = std::floor((a.y + b.y) / 2);
		const float inset = std::min(width / 2, 2.f + ImGui::GetStyle().GrabMinSize / 2);
		const float x0 = a.x + inset, x1 = b.x - inset;
		const float x = ImLerp(x0, x1, std::clamp((value - lo) / (hi - lo), 0.f, 1.f));
		auto* draw = ImGui::GetWindowDrawList();
		auto color = ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab);
		const auto ink = ImGui::GetStyleColorVec4(ImGuiCol_Text);
		if (contrastText(color).x == contrastText(ImGui::GetStyleColorVec4(ImGuiCol_ChildBg)).x)
			color = ImLerp(color, ink, 0.28f);
		// ImDrawList::AddRectFilled limits the radius to less than half the height.
		// Explicit semicircles keep even a four-pixel track fully rounded.
		auto track = [&](float end, ImU32 fill) {
			draw->PathArcTo({x0, y}, 2*s, IM_PI * 0.5f, IM_PI * 1.5f, 8);
			draw->PathArcTo({end, y}, 2*s, -IM_PI * 0.5f, IM_PI * 0.5f, 8);
			draw->PathFillConvex(fill);
		};
		track(x1, ImGui::GetColorU32(ImGuiCol_Text, 0.25f));
		if (x > x0) track(x, ImGui::GetColorU32(color));
		if (ImGui::IsItemActive())
			draw->AddCircleFilled({x,y}, 13 * s, ImGui::GetColorU32(ImGuiCol_SliderGrab, 0.22f));
		draw->AddCircleFilled({x,y}, (ImGui::IsItemActive() || ImGui::IsItemHovered() ? 8 : 7) * s,
		                      ImGui::GetColorU32(color));
		return edited;
	}

	// Transparent buttons keep keyboard activation and the full label hit area.
	static bool choiceButton(const char* id, ImVec2 size)
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{});
		const bool pressed = ImGui::Button(id, size);
		ImGui::PopStyleColor();
		ImGui::PopStyleVar();
		return pressed;
	}

	bool UI::radioChoice(const char* label, bool selected, float width, const ImVec4* sample)
	{
		const bool pressed = choiceButton("##option", {width, ImGui::GetFrameHeight()});
		if (!ImGui::IsItemVisible()) return pressed;
		auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
		const float s = Typography::scale();
		const ImVec2 center{a.x + 14 * s, (a.y + b.y) / 2};
		const auto ink = ImGui::GetStyleColorVec4(ImGuiCol_Text);
		const auto ring = selected ? ImGui::GetColorU32(ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab), ink, 0.25f))
		                           : ImGui::GetColorU32(ImGuiCol_Text, 0.55f);
		auto* draw = ImGui::GetWindowDrawList();
		draw->AddCircle(center, 6.5f * s, ring, 24, 1.5f * s);
		if (selected) draw->AddCircleFilled(center, 3.5f * s, ring);
		a.x += 27 * s;
		if (sample && b.x - a.x >= ImGui::CalcTextSize(label).x + 22 * s)
		{
			const ImVec2 lo{a.x, center.y - 7*s}, hi{a.x + 16*s, center.y + 7*s};
			draw->AddRectFilled(lo, hi, ImGui::GetColorU32(*sample), 3*s);
			draw->AddRect(lo, hi, ImGui::GetColorU32(ImGuiCol_Text, 0.4f), 3*s);
			draw->AddLine({lo.x + 2*s, lo.y + 5*s}, {hi.x - 2*s, lo.y + 5*s},
			              ImGui::GetColorU32(contrastText(*sample)), s);
			a.x += 22 * s;
		}
		ImGui::RenderTextClipped(a, b, label, nullptr, nullptr, {0, 0.5f});
		if (ImGui::CalcTextSize(label).x > b.x - a.x) tooltip(label);
		return pressed;
	}

	bool UI::segmentedChoice(const char* first, const char* second, bool& firstSelected, float width)
	{
		const float s = Typography::scale();
		auto* draw = ImGui::GetWindowDrawList();
		auto a = ImGui::GetCursorScreenPos();
		draw->AddRectFilled(a, {a.x + width, a.y + ImGui::GetFrameHeight()},
		                    ImGui::GetColorU32(ImGuiCol_FrameBg), 7*s);
		bool changed = false;
		for (int i = 0; i < 2; ++i)
		{
			if (i) ImGui::SameLine(0, 0);
			const char* label = i ? second : first;
			if (choiceButton(i ? "##second" : "##first", {width / 2, ImGui::GetFrameHeight()}) &&
			    firstSelected != (i == 0))
			{
				firstSelected = !firstSelected;
				changed = true;
			}
			auto lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
			const bool selected = firstSelected == (i == 0);
			if (selected)
			{
				const auto color = ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab);
				ImGui::PushStyleColor(ImGuiCol_Text, contrastText(color));
				draw->AddRectFilled({lo.x+2*s,lo.y+2*s}, {hi.x-2*s,hi.y-2*s}, ImGui::GetColorU32(color), 5*s);
			}
			ImGui::RenderTextClipped(lo, hi, label, nullptr, nullptr, {0.5f, 0.5f});
			if (selected) ImGui::PopStyleColor();
			if (ImGui::CalcTextSize(label).x + 6*s > hi.x - lo.x) tooltip(label);
		}
		return changed;
	}

	bool UI::colorSwatch(const char* id, ImVec4 color, bool selected, float side)
	{
		const bool pressed = choiceButton(id, {side, side});
		if (!ImGui::IsItemVisible()) return pressed;
		const auto a = ImGui::GetItemRectMin();
		const float r = side / 2;
		const ImVec2 center{a.x + r, a.y + r};
		auto* draw = ImGui::GetWindowDrawList();
		draw->AddCircleFilled(center, r * 0.72f, ImGui::GetColorU32(color));
		draw->AddCircle(center, r * 0.72f, ImGui::GetColorU32(ImGuiCol_Text, 0.22f));
		if (selected)
		{
			draw->AddCircle(center, r * 0.95f, ImGui::GetColorU32(ImGuiCol_Text), 32, 1.75f * Typography::scale());
			ImGui::RenderCheckMark(draw, {center.x - r * 0.44f, center.y - r * 0.44f},
			                       ImGui::GetColorU32(contrastText(color)), r * 0.88f);
		}
		return pressed;
	}

	void UI::windowShadow()
	{
		auto* window = ImGui::GetCurrentWindow();
		if (window->ViewportOwned) return;
		auto* draw = window->DrawList;
		const auto a = window->Pos;
		const auto b = window->Rect().Max;
		const float s = Typography::scale();
		draw->PushClipRectFullScreen();
		for (int i = 1; i <= 14; ++i)
		{
			const float spread = s * i;
			draw->AddRect({a.x - spread, a.y - spread * 0.65f}, {b.x + spread, b.y + spread * 1.35f},
			              IM_COL32(0, 0, 0, (15 - i) * 2), window->WindowRounding + spread, 0, 1.5f * s);
		}
		draw->PopClipRect();
	}

	UI::Decision UI::confirmation(const char* id, const char* title, const char* message,
	                              const char* back, const char* accept, const char* discard)
	{
		if (!ImGui::IsPopupOpen(id)) return Decision::Pending;
		const float s = Typography::scale(), margin = 20*s, gap = 10*s;
		// A native secondary viewport forces square corners and has its own OS z-order.
		// Keep the modal and its input barrier in the host window.
		auto* viewport = ImGui::GetWindowViewport();
		const float width = std::min(460*s, viewport->WorkSize.x - 12*s);
		ImGui::SetNextWindowViewport(viewport->ID);
		ImGui::SetNextWindowPos(ImGui::GetCurrentWindow()->RootWindow->Rect().GetCenter(),
		                        ImGuiCond_Appearing, {0.5f, 0.5f});
		ImGui::SetNextWindowSize({width, 0});
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {margin, margin});
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10*s);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5*s);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
		Decision result = Decision::Pending;
		if (ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_AlwaysAutoResize |
		                          ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking |
		                          ImGuiWindowFlags_NoSavedSettings))
		{
			windowShadow();
			ImGui::PushTextWrapPos(0);
			{
				Typography::Scope heading(Typography::Role::Section);
				ImGui::TextUnformatted(title);
			}
			ImGui::TextColored(ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_Text),
			                          ImGui::GetStyleColorVec4(ImGuiCol_PopupBg), 0.22f), "%s", message);
			ImGui::PopTextWrapPos();
			ImGui::Spacing();
			ImGui::Separator();
			const auto buttonWidth = [](const char* label) {
				return ImGui::CalcTextSize(label).x + 2*ImGui::GetStyle().FramePadding.x;
			};
			const float right = buttonWidth(accept) + (discard ? buttonWidth(discard) + gap : 0.f);
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{});
			ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
			if (ImGui::Button(back) || (!ImGui::IsWindowAppearing() && ImGui::IsKeyPressed(ImGuiKey_Escape, false)))
				result = Decision::Back;
			if (buttonWidth(back) + gap + right <= width - margin * 2) ImGui::SameLine();
			if (right <= width - margin * 2) ImGui::SetCursorPosX(width - margin - right);
			if (discard)
			{
				const bool light = ImGui::GetStyleColorVec4(ImGuiCol_Text).x < 0.5f;
				ImGui::PushStyleColor(ImGuiCol_Text, light ? IM_COL32(168,46,38,255) : IM_COL32(255,155,145,255));
				if (ImGui::Button(discard)) result = Decision::Discard;
				ImGui::PopStyleColor();
				if (right <= width - margin * 2) ImGui::SameLine();
			}
			ImGui::PopStyleVar();
			ImGui::PopStyleColor();
			if (primaryButton(accept)) result = Decision::Accept;
			if (result != Decision::Pending) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		ImGui::PopStyleVar(4);
		return result;
	}

	// Keep the unit inside the field's outline but outside the editable text.
	bool UI::numberField(const char* id, ImGuiDataType type, void* value, const char* format,
	                     const char* unit, float width, float dragSpeed, float alignX)
	{
		const auto field = ImGui::GetID(id);
		const bool editing = dragSpeed > 0 ? ImGui::TempInputIsActive(field) : ImGui::GetActiveID() == field;
		ImGui::SetNextItemWidth(width);
		if (!editing) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{});
		const bool changed = dragSpeed > 0
		    ? ImGui::DragScalar(id, type, value, dragSpeed, nullptr, nullptr, format)
		    : ImGui::InputScalar(id, type, value, nullptr, nullptr, format, ImGuiInputTextFlags_AutoSelectAll);
		if (!editing)
		{
			ImGui::PopStyleColor();
			char text[64];
			ImGui::DataTypeFormatString(text, sizeof(text), type, value, format);
			auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
			const float padding = ImGui::GetStyle().FramePadding.x;
			a.x += padding;
			b.x -= padding;
			auto* caption = Typography::font(Typography::Role::Caption);
			const float suffix = *unit ? caption->CalcTextSizeA(caption->FontSize, FLT_MAX, 0, unit).x + padding * 0.6f : 0;
			const float total = ImGui::CalcTextSize(text).x + suffix;
			if (total <= b.x - a.x)
			{
				// Align the value and its suffix as one label, including in wide steppers.
				a.x += (b.x - a.x - total) * alignX;
				b.x = a.x + total;
				ImGui::PushStyleColor(ImGuiCol_Text, ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_Text),
				                                            ImGui::GetStyleColorVec4(ImGuiCol_FrameBg), 0.20f));
				Typography::Scope face(Typography::Role::Caption);
				ImGui::RenderTextClipped(a, b, unit, nullptr, nullptr, {1, 0.5f});
				ImGui::PopStyleColor();
				b.x -= suffix;
			}
			else if (!*unit && alignX == 0.5f)
			{
				// A clipped last digit can look like a different position. Use the
				// caption face for tight steppers, then explicitly mark any overflow.
				const float inset = 2 * Typography::scale();
				a.x = ImGui::GetItemRectMin().x + inset;
				b.x = ImGui::GetItemRectMax().x - inset;
				Typography::Scope font(total <= b.x - a.x ? Typography::Role::Body : Typography::Role::Caption);
				if (ImGui::CalcTextSize(text).x > b.x - a.x)
				{
					a.y += (b.y - a.y - ImGui::GetFontSize()) * 0.5f;
					ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), a, b, b.x, b.x, text, nullptr, nullptr);
					tooltip(text);
				}
				else ImGui::RenderTextClipped(a, b, text, nullptr, nullptr, {alignX, 0.5f});
				return changed;
			}
			else tooltip(text);
			ImGui::RenderTextClipped(a, b, text, nullptr, nullptr, {alignX, 0.5f});
		}
		return changed;
	}

	void UI::comboPreview(const char* text, bool open, const char* compactText)
	{
		if (!ImGui::IsItemVisible()) return;
		const float s = Typography::scale();
		const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
		const bool compact = b.x-a.x < 100*s;
		const auto ink = ImGui::GetStyleColorVec4(ImGuiCol_Text);
		const auto accent = ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab), ink, 0.34f);
		auto* draw = ImGui::GetWindowDrawList();
		if (open)
			draw->AddRect(a, b, ImGui::GetColorU32(accent), ImGui::GetStyle().FrameRounding, 0, 1.5f*s);

		const auto start = a + ImVec2{(compact ? 6 : 9)*s, (b.y-a.y-ImGui::GetFontSize())*0.5f};
		const float right = b.x-(compact ? 20 : 24)*s;
		const bool clipped = ImGui::CalcTextSize(text).x > right-start.x;
		const auto preview = clipped && compactText ? compactText : text;
		ImGui::RenderTextEllipsis(draw, start, {right,b.y}, right, right, preview, preview+strlen(preview), nullptr);
		if (clipped) tooltip(text);

		const ImVec2 center{b.x-(compact ? 11 : 13)*s, (a.y+b.y)*0.5f};
		const float dy = (open ? -2.f : 2.f)*s;
		const ImVec2 points[] = {center+ImVec2{-4*s,-dy}, center+ImVec2{0,dy}, center+ImVec2{4*s,-dy}};
		const auto color = open ? ImGui::GetColorU32(accent) : ImGui::GetColorU32(ImGuiCol_Text, 0.76f);
		draw->AddPolyline(points, 3, color, 0, 1.7f*s);
	}

	int UI::stepper(const char* id, float width, bool canDecrease, bool canIncrease,
	                const std::function<void(float)>& drawValue, const char* hint, StepperStyle style)
	{
		const bool filled = style == StepperStyle::Filled;
		const float s = Typography::scale();
		const float h = ImGui::GetFrameHeight();
		const float button = std::min(h, std::max(1.f, width * (filled ? 0.20f : 0.25f)));
		const auto start = ImGui::GetCursorScreenPos();
		const auto end = start + ImVec2{width, h};
		const float rounding = ImGui::GetStyle().FrameRounding;
		const auto edge = ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_FrameBg),
		                         ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.20f);
		auto* draw = ImGui::GetWindowDrawList();
		draw->AddRectFilled(start, end, ImGui::GetColorU32(ImGuiCol_FrameBg), rounding);

		ImGui::PushID(id);
		ImGui::BeginGroup();
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
		ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4{});
		if (!filled) ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
		int direction = 0;
		auto stepButton = [&](int delta, bool enabled) {
			const char* icon = delta < 0 ? ICON_FA_MINUS : ICON_FA_PLUS;
			if (filled)
			{
				ImGui::BeginDisabled(!enabled);
				ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{});
				if (ImGui::ButtonEx(delta < 0 ? "##minus" : "##plus", {button, h}, ImGuiButtonFlags_Repeat))
					direction = delta;
				ImGui::PopStyleColor();
				const auto center = ImGui::GetItemRectMin() + ImGui::GetItemRectSize()*0.5f;
				const auto color = ImGui::GetColorU32(ImGuiCol_Text, ImGui::IsItemHovered() ? 1.f : 0.73f);
				const float r = std::min(button*0.25f, 5*s);
				draw->AddLine(center-ImVec2{r,0}, center+ImVec2{r,0}, color, 1.5f*s);
				if (delta > 0) draw->AddLine(center-ImVec2{0,r}, center+ImVec2{0,r}, color, 1.5f*s);
				ImGui::EndDisabled();
			}
			else if (transparentButton(icon, {button, h}, true,
			                           enabled && !(ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled)))
				direction = delta;
			if (hint) tooltip(hint);
		};
		stepButton(-1, canDecrease);
		ImGui::SameLine(0, 0);
		if (filled) ImGui::PushFont(Typography::font(Typography::Role::Emphasis));
		drawValue(std::max(1.f, width - 2*button));
		const bool editing = ImGui::IsItemActive();
		if (filled) ImGui::PopFont();
		const auto divider = ImGui::GetColorU32(edge);
		if (!filled)
			for (float x : {start.x + button, end.x - button})
				draw->AddLine({x, start.y + h*0.25f}, {x, end.y - h*0.25f}, divider);
		ImGui::SameLine(0, 0);
		stepButton(1, canIncrease);
		ImGui::PopStyleColor(filled ? 1 : 2);
		ImGui::PopStyleVar();
		ImGui::EndGroup();
		ImGui::PopID();
		if (editing || !filled)
			draw->AddRect(start, end, editing ? ImGui::GetColorU32(ImGuiCol_SliderGrab) : divider,
			              rounding, 0, filled ? 1.5f*s : 1.f);
		return direction;
	}

	bool UI::integerStepper(const char* id, int& value, int minimum, int maximum, float width,
	                        const char* unit, StepperStyle style)
	{
		int next = value;
		bool typed = false;
		const int step = stepper(id, width, value > minimum, value < maximum, [&](float w) {
			typed = numberField("##value", ImGuiDataType_S32, &next, "%d", unit, w, 0.f, 0.5f);
		}, nullptr, style);
		if (!step && !typed) return false;
		if (step) next = value + step;
		next = std::clamp(next, minimum, maximum);
		if (next == value) return false;
		value = next;
		return true;
	}

	bool UI::noteSpeedStepper(float& value, float width)
	{
		float next = value;
		bool typed = false;
		const int step = stepper("##noteSpeed", width, value > 1.f, value < 12.f, [&](float w) {
			typed = numberField("##value", ImGuiDataType_Float, &next, "%.2f", "", w, 0.f, 0.5f);
		}, u8"\u00B10.1");
		if (!step && !typed) return false;
		// Preserve the hundredths from manual input when moving in tenths.
		if (step) next = (std::round(value * 100.f) + step * 10.f) / 100.f;
		if (!std::isfinite(next)) return false;
		next = std::clamp(next, 1.f, 12.f);
		if (next == value) return false;
		value = next;
		return true;
	}

	bool UI::hiSpeedStepper(float& value, float width, StepperStyle style)
	{
		float next = value;
		const int step = stepper("##hiSpeed", width, true, true, [&](float w) {
			numberField("##value", ImGuiDataType_Float, &next, "%g", u8"\u00D7", w, 0.f, 0.5f);
		}, u8"\u00B10.25\u00D7", style);
		if (step) next = value + step * HI_SPEED_STEP;
		if (!std::isfinite(next) || next == value) return false;
		value = next;
		return true;
	}

	void UI::beginPropertyColumns() { ImGui::Columns(2); }

	void UI::endPropertyColumns() { ImGui::Columns(1); }

	void UI::propertyLabel(const char* label)
	{
		ImGui::AlignTextToFramePadding();
		ImGui::Text("%s", label);
		ImGui::NextColumn();
		ImGui::SetNextItemWidth(-1);
	}

	void UI::addStringProperty(const char* label, std::string& val)
	{
		propertyLabel(label);

		ImGui::InputText(labelID(label), &val);
		ImGui::NextColumn();
	}

	bool UI::addIntProperty(const char* label, int& val, int lowerBound, int higherBound)
	{
		propertyLabel(label);
		bool edited = numberField(labelID(label), ImGuiDataType_S32, &val, "%d", "", ImGui::GetContentRegionAvail().x);
		if (edited && lowerBound != higherBound)
			val = std::clamp(val, lowerBound, higherBound);
		ImGui::NextColumn();

		return edited;
	}

	bool UI::addFloatProperty(const char* label, float& val, const char* format, float lowerBound,
	                          float higherBound)
	{
		propertyLabel(label);

		bool edited = numberField(labelID(label), ImGuiDataType_Float, &val, format, "", ImGui::GetContentRegionAvail().x);
		if (edited && lowerBound != higherBound)
			val = std::clamp(val, lowerBound, higherBound);
		ImGui::NextColumn();

		return edited;
	}

	void UI::addDragFloatProperty(const char* label, float& val, const char* format)
	{
		propertyLabel(label);

		ImGui::DragFloat(labelID(label), &val, 1.0f, 0.0f, 0.0f, format,
		                 ImGuiSliderFlags_NoRoundToFormat);
		ImGui::NextColumn();
	}

	void UI::addSliderProperty(const char* label, int& val, int min, int max, const char* format)
	{
		propertyLabel(label);

		ImGui::SliderInt(labelID(label), &val, min, max, format, ImGuiSliderFlags_AlwaysClamp);
		ImGui::NextColumn();
	}

	void UI::addSliderProperty(const char* label, float& val, float min, float max,
	                           const char* format)
	{
		propertyLabel(label);

		ImGui::SliderFloat(labelID(label), &val, min, max, format, ImGuiSliderFlags_AlwaysClamp);
		ImGui::NextColumn();
	}

	void UI::addPercentSliderProperty(const char* label, float& val)
	{
		propertyLabel(label);

		float scaled = val * 100;
		ImGui::SliderFloat(labelID(label), &scaled, 0, 100, "%.0f%%", ImGuiSliderFlags_AlwaysClamp);
		ImGui::NextColumn();

		val = scaled / 100.0f;
	}

	int UI::addFileProperty(const char* label, std::string& val)
	{
		propertyLabel(label);

		int result = 0;

		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - UI::btnSmall.x -
		                        ImGui::GetStyle().ItemSpacing.x);
		if (ImGui::InputTextWithHint(labelID(label), "n/a", &val,
		                             ImGuiInputTextFlags_EnterReturnsTrue))
			result = 1;
		ImGui::SameLine();

		ImGui::PushID(label);
		if (ImGui::Button("...", UI::btnSmall))
			result = 2;

		ImGui::PopID();
		ImGui::NextColumn();

		return result;
	}

	bool UI::addFractionProperty(const char* label, int& numerator, int& denominator)
	{
		propertyLabel(label);

		const char* id = labelID(label);
		std::string idNumerator{ id };
		std::string idDenominator{ id };
		idNumerator.append("_numerator");
		idDenominator.append("_denominator");

		float controlWidth =
		    (ImGui::GetContentRegionAvail().x / 2.0f) - (ImGui::CalcTextSize("/").x);
		bool edit = false;

		ImGui::SetNextItemWidth(controlWidth);
		ImGui::InputInt(idNumerator.c_str(), &numerator, 0, 0);

		edit |= ImGui::IsItemDeactivatedAfterEdit();

		ImGui::SameLine();
		ImGui::Text("/");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(controlWidth);
		ImGui::InputInt(idDenominator.c_str(), &denominator, 0, 0);

		edit |= ImGui::IsItemDeactivatedAfterEdit();
		ImGui::NextColumn();

		return edit;
	}

	bool UI::addCheckboxProperty(const char* label, bool& val, bool mixed)
	{
		propertyLabel(label);

		if (mixed) ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, true);
		bool checked = !mixed && val;
		bool edited = ImGui::Checkbox(labelID(label), &checked);
		if (mixed) ImGui::PopItemFlag();
		if (edited) val = checked;
		ImGui::NextColumn();

		return edited;
	}

	void UI::addMultilineString(const char* label, std::string& val)
	{
		propertyLabel(label);

		ImGui::InputTextMultiline(labelID(label), &val, ImVec2(-1, 50));
		ImGui::NextColumn();
	}

	void UI::tooltip(const char* label)
	{
		if (ImGui::IsItemHovered() && GImGui->HoveredIdTimer > 0.5f)
		{
			float txtWidth = ImGui::CalcTextSize(label).x + (ImGui::GetStyle().WindowPadding.x * 2);
			ImGui::SetNextWindowSize(ImVec2(std::min(txtWidth, 250.0f), -1));
			ImGui::BeginTooltipEx(ImGuiTooltipFlags_OverridePreviousTooltip,
			                      ImGuiWindowFlags_NoResize);
			ImGui::TextWrapped("%s", label);
			ImGui::EndTooltip();
		}
	}

	bool UI::divisionSelect(const char* label, int& value, const int* items, size_t count)
	{
		const char* id = labelID(label);
		ImGui::PushID(id);

		bool act = false;
		ImGui::SetNextItemWidth(100);
		// very low float value used to disable dragging
		if (ImGui::DragInt("##custom_input", &value, 0.00000001f, 0, 0,
		                   getString("division_affix")))
		{
			value = std::clamp(value, 4, 1920);
			act = true;
		}
		// enable right-click
		ImGui::OpenPopupOnItemClick("combobox");
		ImVec2 pos = ImGui::GetItemRectMin();
		ImVec2 size = ImGui::GetItemRectSize();

		bool hovered = ImGui::IsItemHovered();
		ImGui::SameLine(0, 0);
		if (ImGui::ArrowButton("##open_combo", ImGuiDir_Down))
			ImGui::OpenPopup("combobox");
		hovered = hovered || ImGui::IsItemHovered();

		if (hovered)
		{
			const float wheel = ImGui::GetIO().MouseWheel;
			if (wheel != 0.0f && count > 0)
			{
				int index = 0;
				for (int i = 0; i < count; ++i)
				{
					if (items[i] == value)
					{
						index = i;
						break;
					}
				}

				index += wheel < 0.0f ? 1 : -1;
				index = std::clamp(index, 0, static_cast<int>(count) - 1);
				if (value != items[index])
				{
					value = items[index];
					act = true;
				}
			}
		}

		// enable right-click
		ImGui::OpenPopupOnItemClick("combobox");
		size.x += ImGui::GetItemRectSize().x;
		size.y += size.y * 6;
		pos.y -= size.y;
		ImGui::SetNextWindowPos(pos);
		ImGui::SetNextWindowSize(size);
		if (ImGui::BeginPopup("combobox", ImGuiWindowFlags_NoMove))
		{
			for (int i = 0; i < count; ++i)
			{
				if (ImGui::Selectable(Utilities::getDivisionString(items[i]).c_str(),
				                      value == items[i]))
				{
					value = items[i];
					act = true;
				}
			}

			ImGui::EndPopup();
		}

		ImGui::PopID();
		return act;
	}

	bool UI::inlineSelect(const char* label, int& value, const char* const* items, size_t count)
	{
		const char* id = labelID(label);
		ImGui::PushID(id);

		std::string curr = getString(items[value]);
		if (!curr.size())
			curr = items[value];
		bool act = false;
		const bool comboOpen = ImGui::BeginCombo(id, curr.c_str());
		const bool comboHovered = ImGui::IsItemHovered();
		if (comboOpen)
		{
			for (int i = 0; i < count; ++i)
			{
				const bool selected = value == i;
				std::string str = getString(items[i]);
				if (!str.size())
					str = items[i];

				if (ImGui::Selectable(str.c_str(), selected))
				{
					value = i;
					act = true;
				}
			}

			ImGui::EndCombo();
		}

		if (comboHovered)
		{
			const float wheel = ImGui::GetIO().MouseWheel;
			if (wheel != 0.0f && count > 0)
			{
				int next = value + (wheel < 0.0f ? 1 : -1);
				next = std::clamp(next, 0, static_cast<int>(count) - 1);
				if (next != value)
				{
					value = next;
					act = true;
				}
			}
		}

		ImGui::PopID();
		return act;
	}

	bool UI::zoomControl(const char* label, float& value, float min, float max, float width)
	{
		ImGui::PushButtonRepeat(true);

		bool act = false;
		if (UI::transparentButton(ICON_FA_SEARCH_MINUS, UI::btnSmall, true, value > min))
		{
			value -= 0.25f;
			act = true;
		}

		ImGui::SameLine();
		ImGui::SetNextItemWidth(width);

		act |= ImGui::SliderFloat(labelID(label), &value, min, max, "%.2fx");
		ImGui::SameLine();

		if (UI::transparentButton(ICON_FA_SEARCH_PLUS, UI::btnSmall, true, value < max))
		{
			value += 0.25f;
			act = true;
		}
		ImGui::PopButtonRepeat();

		return act;
	}

	bool UI::timeSignatureSelect(int& numerator, int& denominator)
	{
		propertyLabel(getString("time_signature"));
		const float available = ImGui::GetContentRegionAvail().x;
		const float width = std::min(available, 164 * Typography::scale());
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + available - width);
		bool edit = timeSignatureFields(numerator, denominator, width);
		ImGui::NextColumn();
		return edit;
	}

	bool UI::timeSignatureFields(int& numerator, int& denominator, float width, StepperStyle style)
	{
		const float h = ImGui::GetFrameHeight();
		const float gap = 6 * Typography::scale();
		const float available = width - ImGui::CalcTextSize("/").x - 2 * gap;
		const float comboWidth = std::min(available * 0.4f, h + ImGui::CalcTextSize("64").x + 2 * ImGui::GetStyle().FramePadding.x);
		bool changed = integerStepper("##ts_num", numerator, MIN_TIME_SIGNATURE,
		                              MAX_TIME_SIGNATURE_NUMERATOR, std::max(1.f, available - comboWidth), "", style);
		ImGui::SameLine(0, gap);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("/");
		ImGui::SameLine(0, gap);
		ImGui::SetNextItemWidth(std::max(1.f, comboWidth));
		const bool filled = style == StepperStyle::Filled;
		const auto preview = std::to_string(denominator);
		const bool open = ImGui::BeginCombo("##ts_denom", filled ? nullptr : preview.c_str(),
		                                    filled ? ImGuiComboFlags_NoArrowButton : ImGuiComboFlags_None);
		if (open)
		{
			for (int item : timeSignatureDenominators)
			{
				const bool selected = item == denominator;
				if (ImGui::Selectable(std::to_string(item).c_str(), selected) && !selected)
				{
					denominator = item;
					changed = true;
				}
				if (selected) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		if (filled) comboPreview(preview.c_str(), open);
		return changed;
	}

	void UI::setWindowTitle(std::string title)
	{
		GLFWwindow* window = glfwGetCurrentContext();
		if (!window)
			return;

		glfwSetWindowTitle(window, IO::formatString("%s - %s", APP_NAME, title.c_str()).c_str());
	}

	void UI::setDarkMode(bool enabled)
	{
		GLFWwindow* window = glfwGetCurrentContext();
		if (!window)
			return;

		HWND hwnd = glfwGetWin32Window(window);
		BOOL isDarkMode = enabled;
		::DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &isDarkMode,
		                        sizeof(isDarkMode));
	}

	void UI::updateBtnSizesDpiScaling(float scale)
	{
		btnNormal = _btnNormal * scale;
		btnSmall = _btnSmall * scale;
		toolbarBtnSize = _toolbarBtnSize * scale;
		toolbarBtnImgSize = _toolbarBtnImgSize * scale;
	}

	bool UI::toolbarButton(const char* icon, const char* label, const char* shortcut, bool enabled,
	                       bool selected)
	{
		if (!enabled)
		{
			ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1 - (0.5f * true));
		}

		if (selected)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_TabActive]);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
			                      ImGui::GetStyle().Colors[ImGuiCol_TabActive]);
		}

		if (selected) ImGui::PushStyleColor(ImGuiCol_Text, contrastText(ImGui::GetStyleColorVec4(ImGuiCol_TabActive)));
		bool activated = ImGui::Button(icon, UI::toolbarBtnSize);
		if (selected) ImGui::PopStyleColor();

		std::string tooltipLabel = label;
		if (shortcut && strlen(shortcut))
			tooltipLabel.append(" (").append(shortcut).append(")");

		if (tooltipLabel.size())
			tooltip(tooltipLabel.c_str());

		if (selected)
			ImGui::PopStyleColor(2);

		if (!enabled)
		{
			ImGui::PopItemFlag();
			ImGui::PopStyleVar();
		}

		ImGui::SameLine();

		return activated;
	}

	bool UI::toolbarImageButton(const char* img, const char* label, const char* shortcut,
	                            bool enabled, bool selected)
	{
		std::string lblId;
		lblId.append("##").append(img).append(label);

		int texIndex = ResourceManager::getTexture(img);
		if (texIndex == -1)
		{
			// fallback to regular toolbar button
			return toolbarButton(img, label, shortcut, enabled, selected);
		}

		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ 2, 2 });
		if (!enabled)
		{
			ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1 - (0.5f * true));
		}

		if (selected)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_TabActive]);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
			                      ImGui::GetStyle().Colors[ImGuiCol_TabActive]);
		}

		bool activated =
		    ImGui::ImageButton(lblId.c_str(), (void*)ResourceManager::textures[texIndex].getID(),
		                       UI::toolbarBtnImgSize);

		std::string tooltipLabel = label;
		if (shortcut && strlen(shortcut))
			tooltipLabel.append(" (").append(shortcut).append(")");

		if (tooltipLabel.size())
			tooltip(tooltipLabel.c_str());

		if (selected)
			ImGui::PopStyleColor(2);

		if (!enabled)
		{
			ImGui::PopItemFlag();
			ImGui::PopStyleVar();
		}

		ImGui::PopStyleVar();
		ImGui::SameLine();

		return activated;
	}

	void UI::toolbarSeparator()
	{
		ImGui::SameLine();
		ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
		ImGui::SameLine();
	}

	void UI::beginNextItemDisabled()
	{
		ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);
	}

	void UI::endNextItemDisabled()
	{
		ImGui::PopStyleVar();
		ImGui::PopItemFlag();
	}
}
