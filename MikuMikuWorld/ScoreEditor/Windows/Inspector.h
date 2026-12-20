#pragma once
#include "SettingsLayout.h"
#include "TimelineMode.h"
#include "../../Note.h"
#include <climits>
#include <type_traits>

namespace MikuMikuWorld
{
	struct EditArgs;
}

namespace MikuMikuWorld::Inspector
{
	namespace Layout = Preferences::Layout;
	using Layout::unit;
	inline ImVec4 eraseAccent() { return Layout::tone(IM_COL32(178,46,48,255), IM_COL32(255,124,122,255)); }

	struct Style
	{
		const ImVec2 titlePadding = ImGui::GetStyle().FramePadding;
		Layout::Style base{unit()};
		Style();
		~Style();
		bool begin(const char* title, bool* open = nullptr) const;
	};

	void divider();
	void prepareTabStrip();
	void heading(const char* icon, const char* key);
	void caption(const char* text);

	// Keep the value aligned right, moving it below the label in narrow docks.
	class Field
	{
		Layout::Row row;
	public:
		float width;
		explicit Field(const char* key, float preferred = 0, float minimum = 84);
		~Field();
		Field(const Field&) = delete;
		Field& operator=(const Field&) = delete;
	};

	bool number(const char* key, int& value, int lo = INT_MIN, int hi = INT_MAX, const char* suffix = "");
	bool number(const char* key, float& value, const char* format = "%g", const char* suffix = "");
	bool toggle(const char* key, bool& value, bool mixed = false);
	bool skillLevel(int& value);
	bool hiSpeed(float& value, float* mixedDelta = nullptr);
	bool timeSignature(int& numerator, int& denominator);
	bool guidePalette(GuideColor& color);
	enum class ChoiceArt { Text, Curve, Speed, Flick, Step, Endpoint, Fade };

	template<class T>
	constexpr ChoiceArt choiceArt()
	{
		if constexpr (std::is_same_v<T, EaseType>) return ChoiceArt::Curve;
		if constexpr (std::is_same_v<T, HiSpeedEaseType>) return ChoiceArt::Speed;
		if constexpr (std::is_same_v<T, FlickType>) return ChoiceArt::Flick;
		if constexpr (std::is_same_v<T, HoldStepType>) return ChoiceArt::Step;
		if constexpr (std::is_same_v<T, HoldNoteType> || std::is_same_v<T, HoldEndType>) return ChoiceArt::Endpoint;
		if constexpr (std::is_same_v<T, FadeType>) return ChoiceArt::Fade;
		return ChoiceArt::Text;
	}
	bool choice(const char* key, int& value, const char* const* items, int count,
	            bool mixed, int first, ChoiceArt art);

	template<class T, size_t N>
	bool select(const char* key, T& value, const char* const (&items)[N], bool mixed = false, int first = 0, int count = N)
	{
		int index = static_cast<int>(value);
		if (!choice(key, index, items, count, mixed, first, choiceArt<T>())) return false;
		value = static_cast<T>(index);
		return true;
	}

	template<class T>
	bool mixedInput(const char* id, T& value, float width)
	{
		char buffer[64]{};
		ImGui::SetNextItemWidth(width);
		if (!ImGui::InputText(id, buffer, sizeof(buffer), ImGuiInputTextFlags_CharsDecimal))
		{
			if (!ImGui::IsItemActive())
			{
				Typography::Scope caption(Typography::Role::Caption);
				const auto hint = getString("mixed_values");
				const bool compact = ImGui::CalcTextSize(hint).x + 4 * unit() > width;
				ImGui::PushStyleColor(ImGuiCol_Text, Layout::muted());
				ImGui::RenderTextClipped(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
				                         compact ? u8"\u2014" : hint, nullptr, nullptr, {0.5f, 0.5f});
				ImGui::PopStyleColor();
				if (compact) UI::tooltip(hint);
			}
			return false;
		}
		T next{};
		const auto end = buffer + strlen(buffer);
		const auto parsed = std::from_chars(buffer, end, next);
		if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(next)) return false;
		value = next;
		return true;
	}

	std::string toolTexture(TimelineMode mode, const EditArgs& edit);
	void toolIcon(const std::string& texture, ImVec2 center, float side);
	void statIcon(TimelineMode mode, ImVec2 center, float side);
}
