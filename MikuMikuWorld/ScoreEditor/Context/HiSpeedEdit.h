#pragma once
#include "../../Score.h"

namespace MikuMikuWorld
{
	// Each flag records an explicit edit, including choosing the first value in a mixed selection.
	struct HiSpeedEdit
	{
		bool speed{}, skips{}, ease{}, hideNotes{};

		bool changed() const { return speed || skips || ease || hideNotes; }

		void apply(HiSpeedChange& target, const HiSpeedChange& input) const
		{
			if (speed) target.speed = input.speed;
			if (skips) target.skips = input.skips;
			if (ease) target.ease = input.ease;
			if (hideNotes) target.hideNotes = input.hideNotes;
		}
	};
}
