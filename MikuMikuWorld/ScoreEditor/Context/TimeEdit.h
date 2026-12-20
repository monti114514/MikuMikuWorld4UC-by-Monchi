#pragma once
#include "../../Constants.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <optional>

namespace MikuMikuWorld
{
	// The score has one integer time axis. Only typed values can align a group.
	struct TimeEdit
	{
		int delta{};
		std::optional<int> absolute;

		int apply(int tick) const { return absolute ? *absolute : tick + delta; }

		static int beatStep(int division)
		{
			// Custom divisions may not divide a whole note into exact ticks.
			return std::max(1, (int)std::round(4.0 * TICKS_PER_BEAT / std::max(1, division)));
		}

		static std::optional<int> fromInput(double value, bool ticks)
		{
			const double next = ticks ? value : std::round(value * TICKS_PER_BEAT);
			if (!std::isfinite(next) || value < 0 || next > INT_MAX || next != std::floor(next))
				return std::nullopt;
			return (int)next;
		}
	};
}
