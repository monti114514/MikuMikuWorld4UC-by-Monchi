// Standalone CPU test. Link the native, SUS, USC and Sonolus serializers
// with the score and IO sources. Run in a disposable working directory.
#include "Score/Serialization/NativeScoreSerializer.h"
#include "Score/Serialization/SusSerializer.h"
#include "Score/Serialization/UscSerializer.h"
#include "Score/Serialization/SonolusSerializer.h"
#include "ApplicationConfiguration.h"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>

namespace MikuMikuWorld
{
	ApplicationConfiguration::ApplicationConfiguration() {}
	ApplicationConfiguration config;
}

ImU32 ImGui::ColorConvertFloat4ToU32(const ImVec4&) { return 0; }

using namespace MikuMikuWorld;

static void checkChanges(const Score& score)
{
	auto changes = score.orderedHiSpeedChanges(0);
	assert(changes.size() == 3);
	assert(changes[0].tick == 123 && changes[0].speed == 1.0f);
	assert(changes[1].tick == 123 && changes[1].speed == 10000.0f);
	assert(changes[2].tick == 124 && changes[2].speed == 0.0f);
	assert(score.layers.size() == 3);
	assert(score.orderedHiSpeedChanges(1).empty());
	assert(score.orderedHiSpeedChanges(2).size() == 1);
	assert(findHighSpeedChange(123, score.hiSpeedChanges, 0) == changes[1].ID);
}

int main()
{
	NativeScoreSerializer native;
	SusSerializer sus;
	PySekaiEngine engine;
	Score score;
	score.layers = { { "first" }, { "empty" }, { "last" } };
	score.hiSpeedChanges.clear();
	auto add = [&](int tick, float value, int layer) {
		auto id = getNextHiSpeedID();
		score.hiSpeedChanges[id] = { id, tick, value, layer };
	};
	add(124, 0, 0);
	add(123, 1, 0);
	add(123, 10000, 0);
	add(31, 2, 2);
	const auto dir = std::filesystem::path("roundtrip-" +
	    std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	if (!std::filesystem::create_directory(dir))
		return 1;
	const auto file = (dir / "chart.mchmmws").string();
	const auto susFile = (dir / "chart.sus").string();
	// An inaccessible path must never be reported as a successful save or load.
	for (bool writing : { true, false })
	{
		bool failed = false;
		try
		{
			if (writing)
				native.serialize(score, dir.string());
			else
				native.deserialize(dir.string());
		}
		catch (const std::runtime_error&)
		{
			failed = true;
		}
		assert(failed);
	}
	for (int i = 0; i < 8; ++i)
	{
		score.hiSpeedChanges.rehash(17 + i * 20);
		native.serialize(score, file);
		score = native.deserialize(file);
		checkChanges(score);
		checkChanges(engine.deserialize(engine.serialize(score)));
		checkChanges(UscSerializer::uscToScore(UscSerializer::scoreToUsc(score)));
		sus.serialize(score, susFile);
		checkChanges(sus.deserialize(susFile));
	}
	score.hiSpeedChanges.clear();
	native.serialize(score, file);
	assert(native.deserialize(file).hiSpeedChanges.empty());

	// Older MMW files omit lane_offset and side_lane. A trailing comma
	// in a #TIL group must not create a phantom change at tick zero.
	std::ofstream(susFile) << "#TITLE \"test\"\n#ARTIST \"\"\n#DESIGNER \"\"\n"
	                        "#00002: 4\n#TIL00: \"1'0:2, \"\n#HISPEED 00\n"
	                        "#00012: 11\n#001320: 1121\n";
	auto imported = sus.deserialize(susFile);
	assert(imported.hiSpeedChanges.size() == 1);
	assert(imported.notes.size() == 3 && imported.holdNotes.size() == 1);
	for (const auto& [id, note] : imported.notes)
		assert(note.lane == 0);
	sus.serialize(imported, susFile);
	assert(sus.deserialize(susFile).notes.size() == 3);
	std::filesystem::remove(file);
	std::filesystem::remove(susFile);
	std::filesystem::remove(dir);
}
