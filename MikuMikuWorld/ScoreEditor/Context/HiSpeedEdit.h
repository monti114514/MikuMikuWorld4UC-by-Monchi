#pragma once
#include "../../Score.h"

namespace MikuMikuWorld
{
	// Each flag records an explicit edit, including choosing the first value in a mixed selection.
	struct HiSpeedEdit
	{
		bool speed{}, skips{}, ease{}, hideNotes{};
		float speedDelta{};

		bool changed() const { return speed || speedDelta != 0 || skips || ease || hideNotes; }

		void apply(HiSpeedChange& target, const HiSpeedChange& input) const
		{
			if (speed) target.speed = input.speed;
			else if (speedDelta != 0) target.speed += speedDelta;
			if (skips) target.skips = input.skips;
			if (ease) target.ease = input.ease;
			if (hideNotes) target.hideNotes = input.hideNotes;
		}
	};
}
