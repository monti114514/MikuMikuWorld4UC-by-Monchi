#pragma once
#include "IO.h"
#include "IconsFontAwesome5.h"
#include "ImGui/imgui.h"
#include "ImGui/imgui_internal.h"
#include "ImGui/imgui_stdlib.h"
#include "Localization.h"
#include "NoteTypes.h"
#include <vector>
#include <charconv>
#include <functional>
#include <cmath>
#include <type_traits>

#define APP_NAME "MikuMikuWorld for UntitledCharts by Monchi"

#define IMGUI_TITLE(icon, title)                                                                   \
	IO::formatString("%s %s###%s", icon, getString(title), title).c_str()
#define MODAL_TITLE(title)                                                                         \
	IO::formatString("%s - %s###%s", APP_NAME, getString(title), title).c_str()

namespace MikuMikuWorld
{
	constexpr const char* windowUntitled = "Untitled";

	constexpr float primaryLineThickness = 0.250f;
	constexpr float secondaryLineThickness = 0.150f;
	constexpr float tertiaryLineThickness = 0.100f;
	constexpr float toolTipDelay = 0.5f;

	constexpr ImGuiWindowFlags ImGuiWindowFlags_Static = ImGuiWindowFlags_NoCollapse;
	constexpr ImGuiWindowFlags ImGuiWindowFlags_Toolbar =
	    ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove |
	    ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
	    ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoTitleBar;

	enum class ColorDisplay : uint8_t
	{
		RGB,
		HSV,
		HEX
	};

	enum class BaseTheme : uint8_t
	{
		DARK,
		LIGHT,
		BASE_THEME_MAX
	};

	constexpr const char* colorDisplayStr[]{ "RGB", "HSV", "Hex" };

	constexpr const char* baseThemes[]{ "theme_dark", "theme_light" };

	class UI
	{
	  private:
		static char idStr[256];
		static const ImVec2 _btnNormal;
		static const ImVec2 _btnSmall;
		static const ImVec2 _toolbarBtnSize;
		static const ImVec2 _toolbarBtnImgSize;

	  public:
		static ImVec2 btnNormal;
		static ImVec2 btnSmall;
		static ImVec2 toolbarBtnSize;
		static ImVec2 toolbarBtnImgSize;
		static std::vector<ImVec4> accentColors;

		static bool transparentButton(const char* txt, ImVec2 size = btnNormal, bool repeat = false,
		                              bool enabled = true);
		static void toolbarLabel(const char* text, ImVec2 size);
		static bool transparentButton2(const char* txt, ImVec2 pos, ImVec2 size);
		static bool coloredButton(const char* txt, ImVec2 pos, ImVec2 size, ImU32 col,
		                          bool enabled = true);
		static bool isAnyPopupOpen();
		static ImVec4 contrastText(ImVec4 background);
		static bool primaryButton(const char* label, ImVec2 size = {});
		static bool toggleSwitch(const char* id, bool& value);
		static bool sectionTab(const char* label, bool selected, float width, bool modified = false);
		static bool slider(const char* id, float& value, float lo, float hi, float width, const char* format);
		static bool radioChoice(const char* label, bool selected, float width, const ImVec4* sample = nullptr);
		static bool colorSwatch(const char* id, ImVec4 color, bool selected, float side);
		static bool segmentedChoice(const char* first, const char* second, bool& firstSelected, float width);
		enum class Decision { Pending, Back, Discard, Accept };
		static Decision confirmation(const char* id, const char* title, const char* message,
		                             const char* back, const char* accept, const char* discard = nullptr);
		static void windowShadow();
		static bool numberField(const char* id, ImGuiDataType type, void* value,
		                        const char* format, const char* unit, float width, float dragSpeed = 0,
		                        float alignX = 1.f);
		// Draw the preview after an arrowless BeginCombo/EndCombo pair.
		static void comboPreview(const char* text, bool open, const char* compactText = nullptr);
		enum class StepperStyle { Outlined, Filled };
		// Return the relative button action separately from edits to the center field.
		static int stepper(const char* id, float width, bool canDecrease, bool canIncrease,
		                   const std::function<void(float)>& drawValue,
		                   const char* hint = nullptr, StepperStyle style = StepperStyle::Outlined);
		static bool integerStepper(const char* id, int& value, int minimum, int maximum, float width,
		                           const char* unit = "", StepperStyle style = StepperStyle::Outlined);
		static bool noteSpeedStepper(float& value, float width);
		static bool hiSpeedStepper(float& value, float width, StepperStyle style = StepperStyle::Outlined);
		static void beginPropertyColumns();
		static void endPropertyColumns();
		static void propertyLabel(const char* label);
		static bool addIntProperty(const char* label, int& val, int lowerBound = 0,
		                           int higherBound = 0);
		static bool addFloatProperty(const char* label, float& val, const char* format,
		                             float lowerBound = 0.0f, float higherBound = 0.0f);

		static void addStringProperty(const char* label, std::string& val);
		static void addSliderProperty(const char* label, int& val, int min, int max,
		                              const char* format);
		static void addSliderProperty(const char* label, float& val, float min, float max,
		                              const char* format);
		static void addDragFloatProperty(const char* label, float& val, const char* format);
		static void addPercentSliderProperty(const char* label, float& val);
		static bool addFractionProperty(const char* label, int& numerator, int& denominator);
		static bool addCheckboxProperty(const char* label, bool& val, bool mixed = false);
		static int addFileProperty(const char* label, std::string& val);
		static void addMultilineString(const char* label, std::string& val);
		static void tooltip(const char* label);
		static const char* labelID(const char* label);
		static bool divisionSelect(const char* label, int& value, const int* items, size_t count);
		static bool inlineSelect(const char* label, int& value, const char* const* items,
		                         size_t count);
		static bool zoomControl(const char* label, float& value, float min, float max, float width);
		static bool timeSignatureSelect(int& numerator, int& denominator);
		static bool timeSignatureFields(int& numerator, int& denominator, float width,
		                                StepperStyle style = StepperStyle::Outlined);
		static bool toolbarButton(const char* icon, const char* label, const char* shortcut,
		                          bool enabled = true, bool selected = false);
		static bool toolbarImageButton(const char* img, const char* label, const char* shortcut,
		                               bool enabled = true, bool selected = false);
		static void toolbarSeparator();
		static void beginNextItemDisabled();
		static void endNextItemDisabled();

		static void setWindowTitle(std::string title);
		static void setDarkMode(bool enabled);
		static void updateBtnSizesDpiScaling(float scale);

		template <typename T> static void addReadOnlyProperty(const char* label, T val)
		{
			propertyLabel(label);
			ImGui::Text(std::to_string(val).c_str());
			ImGui::NextColumn();
		}

		static void addReadOnlyProperty(const char* label, const char* val)
		{
			propertyLabel(label);
			ImGui::Text(val);
			ImGui::NextColumn();
		}

		inline static void addReadOnlyProperty(const char* label, const std::string& val)
		{
			addReadOnlyProperty(label, val.c_str());
		}

		// A heterogeneous selection has no representative value to step from.
		template <typename T>
		static bool addMixedNumberProperty(const char* label, T& value)
		{
			propertyLabel(label);
			char text[64]{};
			bool changed = ImGui::InputTextWithHint(labelID(label), getString("mixed_values"),
			                                       text, sizeof(text), ImGuiInputTextFlags_CharsDecimal);
			ImGui::NextColumn();
			if (!changed || !*text) return false;
			T parsed{};
			auto end = text + strlen(text);
			auto result = std::from_chars(text, end, parsed);
			if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(parsed)) return false;
			value = parsed;
			return true;
		}

		template <typename T>
		static bool addSelectProperty(const char* label, T& value, const char* const* items,
		                              int count, bool mixed = false,
		                              int first = std::is_same_v<T, FlickType> ? (int)FlickType::Default : 0)
		{
			propertyLabel(label);
			bool edited = false;
			const int index = static_cast<int>(value);
			const char* preview = mixed ? getString("mixed_values")
			    : index >= 0 && index < count ? getString(items[index]) : "";
			if (ImGui::BeginCombo(labelID(label), preview))
			{
				for (int i = first; i < count; ++i)
				{
					if (ImGui::Selectable(getString(items[i]), !mixed && index == i))
					{
						value = static_cast<T>(i);
						edited = true;
					}
				}
				ImGui::EndCombo();
			}
			ImGui::NextColumn();
			return edited;
		}

		static bool addFlickSelectPropertyWithNone(const char* label, FlickType& value,
		                                          const char* const* items, int count, bool mixed = false)
		{
			return addSelectProperty(label, value, items, count, mixed, (int)FlickType::None);
		}
	};
}
