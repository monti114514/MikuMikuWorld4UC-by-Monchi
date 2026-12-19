#pragma once

#include "imgui.h"
#include <cmath>

namespace ImGui
{
	// Pick the higher contrast of black or white using relative sRGB luminance.
	inline ImVec4 ContrastText(ImVec4 background)
	{
		auto linear = [](float x) {
			return x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f);
		};
		const float luminance = 0.2126f * linear(background.x) + 0.7152f * linear(background.y)
		                        + 0.0722f * linear(background.z);
		return luminance > 0.179f ? ImVec4{0, 0, 0, 1} : ImVec4{1, 1, 1, 1};
	}
}
