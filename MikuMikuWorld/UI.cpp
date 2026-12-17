#include "UI.h"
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
		auto linear = [](float x) {
			return x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f);
		};
		const float luminance = 0.2126f * linear(background.x) + 0.7152f * linear(background.y)
		                        + 0.0722f * linear(background.z);
		return luminance > 0.179f ? ImVec4{0, 0, 0, 1} : ImVec4{1, 1, 1, 1};
	}

	bool UI::primaryButton(const char* label, ImVec2 size)
	{
		const auto color = ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab);
		const auto ink = contrastText(color);
		ImGui::PushStyleColor(ImGuiCol_Button, color);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImLerp(color, ink, 0.07f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImLerp(color, ink, 0.13f));
		ImGui::PushStyleColor(ImGuiCol_Text, ink);
		const bool clicked = ImGui::Button(label, size);
		ImGui::PopStyleColor(4);
		return clicked;
	}

	bool UI::toggleSwitch(const char* id, bool& value)
	{
		const float h = ImGui::GetFontSize() * 1.125f;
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
		if (clicked) value = !value;

		const ImVec2 start(origin.x, origin.y + (row - h) * 0.5f);
		const ImVec2 end(start.x + w, start.y + h);
		const auto track = ImGui::GetStyleColorVec4(value ? ImGuiCol_SliderGrab : ImGuiCol_FrameBg);
		auto* draw = ImGui::GetWindowDrawList();
		draw->AddRectFilled(start, end, ImGui::GetColorU32(track), h / 2);
		draw->AddRect(start, end, ImGui::GetColorU32(ImGuiCol_Text, ImGui::IsItemHovered() ? 0.8f : 0.32f), h / 2);
		draw->AddCircleFilled({ value ? end.x - h / 2 : start.x + h / 2, start.y + h / 2 },
		                      h * 0.33f, ImGui::GetColorU32(contrastText(track)));
		return clicked;
	}

	bool UI::sectionTab(const char* label, bool selected, float width)
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{});
		const bool clicked = ImGui::Button(label, {width, ImGui::GetFrameHeight() * 1.36f});
		ImGui::PopStyleColor();
		ImGui::PopStyleVar();
		if (selected)
		{
			const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
			const auto bar = ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab),
			                        ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.26f);
			auto* draw = ImGui::GetWindowDrawList();
			draw->AddRectFilled({a.x, b.y - ImGui::GetFontSize() * 0.2f}, b, ImGui::GetColorU32(bar));
			const auto size = ImGui::CalcTextSize(label);
			if (size.x <= width)
			{
				const int first = draw->VtxBuffer.Size;
				draw->AddText({a.x + (width - size.x) / 2, a.y + (b.y - a.y - size.y) / 2},
				              ImGui::GetColorU32(ImGuiCol_Text, 0.65f), label);
				for (int i = first; i < draw->VtxBuffer.Size; ++i) draw->VtxBuffer[i].pos.x += 0.65f;
			}
		}
		return clicked;
	}

	// Keep the unit inside the field's outline but outside the editable text.
	bool UI::numberField(const char* id, ImGuiDataType type, void* value, const char* format,
	                     const char* unit, float width)
	{
		const bool editing = ImGui::GetActiveID() == ImGui::GetID(id);
		ImGui::SetNextItemWidth(width);
		if (!editing) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{});
		const bool changed = ImGui::InputScalar(id, type, value, nullptr, nullptr, format,
		                                       ImGuiInputTextFlags_AutoSelectAll);
		if (!editing)
		{
			ImGui::PopStyleColor();
			char text[64];
			ImGui::DataTypeFormatString(text, sizeof(text), type, value, format);
			auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
			const float padding = ImGui::GetStyle().FramePadding.x;
			a.x += padding;
			b.x -= padding;
			const float suffix = *unit ? ImGui::CalcTextSize(unit).x + padding * 0.6f : 0;
			if (ImGui::CalcTextSize(text).x + suffix <= b.x - a.x)
			{
				ImGui::PushStyleColor(ImGuiCol_Text, ImLerp(ImGui::GetStyleColorVec4(ImGuiCol_Text),
				                                            ImGui::GetStyleColorVec4(ImGuiCol_FrameBg), 0.20f));
				ImGui::RenderTextClipped(a, b, unit, nullptr, nullptr, {1, 0.5f});
				ImGui::PopStyleColor();
				b.x -= suffix;
			}
			else tooltip(text);
			ImGui::RenderTextClipped(a, b, text, nullptr, nullptr, {1, 0.5f});
		}
		return changed;
	}

	void UI::beginPropertyColumns() { ImGui::Columns(2); }

	void UI::endPropertyColumns() { ImGui::Columns(1); }

	void UI::propertyLabel(const char* label)
	{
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
		return addIntProperty(label, val, "%d", lowerBound, higherBound);
	}

	bool UI::addIntProperty(const char* label, int& val, const char* format, int lowerBound,
	                        int higherBound)
	{
		propertyLabel(label);

		int step = 1;
		bool edited =
		    ImGui::InputScalar(labelID(label), ImGuiDataType_S32, &val, &step, &step, format);
		if (edited && lowerBound != higherBound)
			val = std::clamp(val, lowerBound, higherBound);
		ImGui::NextColumn();

		return edited;
	}

	bool UI::addFloatProperty(const char* label, float& val, const char* format, float lowerBound,
	                          float higherBound)
	{
		propertyLabel(label);

		bool edited = ImGui::InputFloat(labelID(label), &val, 1.0f, 10.f, format);
		if (edited && lowerBound != higherBound)
			val = std::clamp(val, lowerBound, higherBound);
		ImGui::NextColumn();

		return edited;
	}

	bool UI::addDoubleProperty(const char* label, double& val, const char* format,
	                           double lowerBound, double higherBound, double step)
	{
		propertyLabel(label);

		bool edited = ImGui::InputDouble(labelID(label), &val, step, 10.0, format);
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

		float controlWidth =
		    (ImGui::GetContentRegionAvail().x / 2.0f) - (ImGui::CalcTextSize("/").x);
		bool edit = false;

		ImGui::SetNextItemWidth(controlWidth);
		if (ImGui::BeginCombo("##ts_num", std::to_string(numerator).c_str()))
		{
			for (int i = 1; i <= 32; ++i)
			{
				if (ImGui::Selectable(std::to_string(i).c_str()))
				{
					edit = numerator != i;
					numerator = i;
				}
			}

			ImGui::EndCombo();
		}

		ImGui::SameLine();
		ImGui::Text("/");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(controlWidth);

		if (ImGui::BeginCombo("##ts_denom", std::to_string(denominator).c_str()))
		{
			for (int i = 0; i < sizeof(timeSignatureDenominators) / sizeof(int); ++i)
			{
				if (ImGui::Selectable(std::to_string(timeSignatureDenominators[i]).c_str()))
				{
					edit = denominator != timeSignatureDenominators[i];
					denominator = timeSignatureDenominators[i];
				}
			}

			ImGui::EndCombo();
		}

		ImGui::NextColumn();
		return edit;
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

		bool activated = ImGui::Button(icon, UI::toolbarBtnSize);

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
