// Standalone CPU test. Link the native, SUS, USC and Sonolus serializers
// with the score and IO sources. Run in a disposable working directory.
#include "Score/Serialization/NativeScoreSerializer.h"
#include "Score/Serialization/AutoSave.h"
#include "Score/Serialization/SusSerializer.h"
#include "Score/Serialization/UscSerializer.h"
#include "Score/Serialization/SonolusSerializer.h"
#include "ApplicationConfiguration.h"
#include "IO.h"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string_view>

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

namespace fs = std::filesystem;

static Score makeNativeScore()
{
	Score score;
	score.metadata = { u8"譜面", "artist", "author", "music.wav", "cover.png", -125.5f, 2, 950 };
	score.layers.front().forceNoteSpeed = 10.5f;
	score.waypoints.push_back({ u8"目印", 123456 });
	return score;
}

static void checkNativeFields(const fs::path& dir)
{
	NativeScoreSerializer native;
	for (bool monchi : { true, false })
	{
		auto score = makeNativeScore();
		assert(!native.hasMonchiNativeOnlyData(score));
		if (monchi)
		{
			score.layers.insert(score.layers.begin(), { "folder", 0, false, true, false, true });
			score.layers.back().inFolder = true;
			score.layers.back().hidden = true;
			score.hiSpeedChanges.begin()->second.layer = 1;
			score.audioTrack.explicitEditorTrack = true;
			score.audioTrack.clips.push_back({ 42, "clip.wav", 10, 1200, -75, 50, 100, 0.5f, true, false });
			assert(native.hasMonchiNativeOnlyData(score));
		}
		const auto path = dir / (monchi ? "fields.mchmmws" : "fields.unchmmws");
		native.serialize(score, path.string());
		const auto saved = native.deserialize(path.string());
		assert(saved.metadata.title == score.metadata.title && saved.metadata.artist == "artist");
		assert(saved.metadata.author == "author" && saved.metadata.jacketFile == "cover.png");
		assert(saved.metadata.musicFile == "music.wav" && saved.metadata.musicOffset == -125.5f);
		assert(saved.metadata.laneExtension == 2 && saved.metadata.baseLifePoint == 950);
		assert(saved.waypoints.size() == 1 && saved.waypoints.front().name == u8"目印");
		assert(saved.waypoints.front().tick == 123456);
		assert(saved.layers.size() == score.layers.size() && saved.layers.back().forceNoteSpeed == 10.5f);
		if (monchi)
		{
			assert(saved.layers.front().isFolder && saved.layers.front().isCollapsed);
			assert(saved.layers.back().inFolder && saved.layers.back().hidden);
			assert(saved.audioTrack.explicitEditorTrack && saved.audioTrack.clips.size() == 1);
			const auto& clip = saved.audioTrack.clips.front();
			assert(clip.ID == 42 && clip.sourceFile == "clip.wav");
			assert(clip.sourceStartMs == 10 && clip.sourceEndMs == 1200 && clip.timelineStartMs == -75);
			assert(clip.fadeInMs == 50 && clip.fadeOutMs == 100 && clip.gain == 0.5f);
			assert(clip.locked && !clip.visible);
		}
		fs::remove(path);
	}
}

static void checkAutoSave(const fs::path& dir)
{
	const auto folder = dir / "recovery";
	const auto score = makeNativeScore();
	const auto first = AutoSave::create(score, folder, "2026-12-15-10-00-00");
	const auto second = AutoSave::create(score, folder, "2026-12-15-10-00-00");
	assert(first != second && fs::exists(first));
	const auto newest = AutoSave::create(score, folder, "2026-12-15-10-00-01");
	const auto manual = folder / "manual.mchmmws";
	const auto invalid = folder / "auto_save_2026-12-15-10-00-02.mchmmws";
	const auto subdir = folder / "auto_save_2026-12-15-10-00-03.unchmmws";
	fs::copy_file(first, manual);
	std::ofstream(invalid) << "unrelated file";
	fs::create_directory(subdir);
	AutoSave::prune(folder, -1, newest, first);
	assert(fs::exists(first) && !fs::exists(second) && fs::exists(newest));
	AutoSave::prune(folder, 0, newest, {});
	assert(!fs::exists(first) && fs::exists(newest));
	assert(fs::exists(manual) && fs::exists(invalid) && fs::is_directory(subdir));
	for (const auto& path : { newest, manual, invalid, subdir, folder })
		fs::remove(path);
}

static std::string readBytes(const fs::path& path)
{
	std::ifstream file(path, std::ios::binary);
	file.exceptions(std::ios::badbit | std::ios::failbit);
	return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
}

static void checkPairedExport(const fs::path& dir)
{
	const auto chartPath = dir / "level.json.gz";
	const auto audioPath = dir / "audio.wav";
	std::ofstream(chartPath) << "old-chart";
	for (bool existing : { false, true })
	{
		if (existing)
			std::ofstream(audioPath) << "old-audio";
		std::ifstream lock(chartPath);
		assert(lock);
		IO::StagedFile chart(chartPath), audio(audioPath, true);
		assert(audio.path().extension() == ".wav");
		std::ofstream(chart.path()) << "new-chart";
		std::ofstream(audio.path()) << "new-audio";
		bool failed = false;
		try { chart.commitWith(audio, existing); }
		catch (const fs::filesystem_error&) { failed = true; }
		assert(failed && audio.path().empty());
		assert(readBytes(chartPath) == "old-chart");
		assert(existing ? readBytes(audioPath) == "old-audio" : !fs::exists(audioPath));
	}
	IO::StagedFile chart(chartPath), audio(audioPath, true);
	std::ofstream(chart.path()) << "new-chart";
	std::ofstream(audio.path()) << "new-audio";
	chart.commitWith(audio, true);
	assert(readBytes(chartPath) == "new-chart" && readBytes(audioPath) == "new-audio");
	fs::remove(chartPath);
	fs::remove(audioPath);
}

static bool checkIoFailures(const fs::path& dir)
{
	bool passed = true;
	auto check = [&](bool ok, const char* operation, const fs::path& path) {
		std::cout << (ok ? "PASS " : "FAIL ") << operation << " " << path.filename().string() << '\n';
		passed &= ok;
	};
	auto rejected = [](auto operation) {
		try
		{
			operation();
			return false;
		}
		catch (const std::exception&)
		{
			return true;
		}
	};

	NativeScoreSerializer native;
	for (const auto* name : { "original.mchmmws", "original.unchmmws" })
	{
		const auto path = dir / name;
		auto score = makeNativeScore();
		native.serialize(score, path.string());
		const auto bytes = readBytes(path);
		const auto header = bytes.find('\0') + 1 + sizeof(uint32_t);
		for (size_t length : { size_t(1), header, header + 28, bytes.size() - 1 })
		{
			std::ofstream(path, std::ios::binary).write(bytes.data(), length);
			assert(rejected([&] { native.deserialize(path.string()); }));
		}
		// Reject an out-of-file address and an impossible count before allocating.
		auto corrupt = bytes;
		corrupt.replace(header, 4, 4, '\xff');
		std::ofstream(path, std::ios::binary) << corrupt;
		assert(rejected([&] { native.deserialize(path.string()); }));
		corrupt = bytes;
		uint32_t taps{};
		std::memcpy(&taps, bytes.data() + header + 8, sizeof(taps));
		corrupt.replace(taps, 4, 4, '\xff');
		std::ofstream(path, std::ios::binary) << corrupt;
		assert(rejected([&] { native.deserialize(path.string()); }));
		std::ofstream(path, std::ios::binary) << bytes;
		// The last four bytes are the waypoint tick.
		fs::resize_file(path, fs::file_size(path) - sizeof(uint32_t));
		const bool truncatedRejected = rejected([&] {
			const auto partial = native.deserialize(path.string());
			if (!partial.waypoints.empty())
				std::cout << "Loaded incomplete waypoint at tick " << partial.waypoints.back().tick << '\n';
		});
		check(truncatedRejected, "reject truncated input", path);

		native.serialize(score, path.string());
		const auto before = readBytes(path);
		auto changed = score;
		changed.metadata.title = "Changed";
		assert(rejected([&] { native.save(changed, path.string(), false); }));
		{
			std::ifstream lock(path, std::ios::binary);
			assert(lock);
			assert(rejected([&] { native.serialize(changed, path.string()); }));
		}
		assert(readBytes(path) == before);
		// Inject a missing hold head to exercise an exception during serialization.
		score.holdNotes[1].start.ID = 1;
		const bool failed = rejected([&] { native.serialize(score, path.string()); });
		const bool preserved = fs::exists(path) && readBytes(path) == before;
		if (!failed || !preserved)
			std::cout << "Save rejected=" << failed << ", original intact=" << preserved << '\n';
		check(failed && preserved, "preserve failed overwrite", path);
		fs::remove(path);
	}

	const auto blocker = dir / "regular-file";
	std::ofstream(blocker) << "not a directory";
	assert(fs::is_regular_file(blocker));
	auto checkExternal = [&](ScoreSerializer& serializer, const char* name) {
		const auto control = dir / name;
		const Score score;
		serializer.serialize(score, control.string());
		assert(fs::file_size(control) > 0);
		fs::remove(control);
		const auto path = blocker / name;
		check(rejected([&] { serializer.serialize(score, path.string()); }), "reject failed export", path);
		check(rejected([&] { serializer.deserialize(path.string()); }), "reject missing input", path);
	};
	SusSerializer sus;
	UscSerializer usc;
	SonolusSerializer sonolus(std::make_unique<PySekaiEngine>());
	checkExternal(sus, "chart.sus");
	checkExternal(usc, "chart.usc");
	checkExternal(sonolus, "chart.json.gz");
	fs::remove(blocker);

	// SUS supplies 36 channels. The controller can only display std::exception errors.
	Score dense;
	const auto densePath = dir / "overlap.sus";
	for (int i = 0; i < 37; ++i)
	{
		Note head(NoteType::Hold, 480 + i, 2, 1);
		Note tail(NoteType::HoldEnd, 960 + i, 2, 1);
		head.ID = tail.parentID = Note::getNextID();
		tail.ID = Note::getNextID();
		dense.notes[head.ID] = head;
		dense.notes[tail.ID] = tail;
		auto& hold = dense.holdNotes[head.ID];
		hold.start.ID = head.ID;
		hold.end = tail.ID;
		if (i == 35)
		{
			assert(!sus.getCompatibilityReport(dense).hasErrors());
			sus.serialize(dense, densePath.string());
			assert(fs::file_size(densePath) > 0);
			fs::remove(densePath);
		}
	}
	bool reported = false;
	try
	{
		reported = rejected([&] { sus.serialize(dense, densePath.string()); });
	}
	catch (const char* message)
	{
		std::cout << "Unhandled by controller: " << message << '\n';
	}
	check(reported, "report exhausted SUS channels", densePath);
	assert(sus.getCompatibilityReport(dense).hasErrors());
	auto& one = dense.holdNotes.begin()->second;
	one.startType = HoldNoteType::Guide;
	assert(!sus.getCompatibilityReport(dense).hasErrors());
	for (auto& [_, hold] : dense.holdNotes)
		hold.startType = HoldNoteType::Guide;
	assert(sus.getCompatibilityReport(dense).hasErrors());
	dense.notes.at(one.start.ID).tick = 1440;
	dense.notes.at(one.end).tick = 1920;
	assert(!sus.getCompatibilityReport(dense).hasErrors());
	sus.serialize(dense, densePath.string());
	fs::remove(densePath);
	return passed;
}

int main()
{
	assert(!IO::startsWith("", "prefix") && !IO::endsWith("a", "ba"));
	assert(ScoreSerializeController::toSerializeFormat("chart.MCHMMWS") == SerializeFormat::MonchiNativeFormat);
	assert(ScoreSerializeController::toSerializeFormat("chart.JSON.Gz") == SerializeFormat::LvlDataFormat);
	assert(ScoreSerializeController::toSerializeFormat("s") == SerializeFormat::FormatCount);
	for (const auto& info : scoreFormats())
	{
		assert(findScoreFormat(info.format) == &info);
		assert(ScoreSerializeController::toSerializeFormat(info.defaultExtension) == info.format);
		if (info.alternateExtension)
			assert(ScoreSerializeController::toSerializeFormat(info.alternateExtension) == info.format);
		assert(info.create(true) && info.create(false));
		assert(info.showInExport == (info.format == SerializeFormat::SusFormat ||
		                             info.format == SerializeFormat::LvlDataFormat));
	}
	assert(ScoreSerializeController::getFormatDefaultExtension(SerializeFormat::NativeFormat) == "mchmmws");
	assert(ScoreSerializeController::getFormatDefaultExtension(SerializeFormat::LvlDataFormat) == "json.gz");
	assert(!findScoreFormat(static_cast<SerializeFormat>(-1)));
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
	checkNativeFields(dir);
	checkAutoSave(dir);
	checkPairedExport(dir);
	const bool passed = checkIoFailures(dir);
	assert(fs::is_empty(dir));
	// Base MMWS v1 predates the address table and all extension sections.
	const auto legacy = dir / "legacy.mmws";
	std::ofstream(legacy, std::ios::binary) << std::string("MMWS\0\1\0\0\0", 9)
	                                       << std::string(24, '\0');
	assert(native.deserialize(legacy.string()).layers.size() == 1);
	fs::remove(legacy);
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
	return passed ? 0 : 1;
}
