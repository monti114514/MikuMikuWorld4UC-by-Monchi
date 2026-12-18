#include "ApplicationConfiguration.h"
#include "ScoreEditor/Windows/SettingsModel.h"
#include "File.h"
#include "NotesPreset.h"
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

ImU32 ImGui::ColorConvertFloat4ToU32(const ImVec4&) { return 0; }
// The persistence tests must never poll a real keyboard or interact with the editor.
ImGuiIO& ImGui::GetIO() { std::abort(); }
bool ImGui::IsKeyDown(ImGuiKey) { std::abort(); }
bool ImGui::IsKeyPressed(ImGuiKey, bool) { std::abort(); }
void MikuMikuWorld::ScoreContext::doPasteData(const nlohmann::json&, bool) { std::abort(); }

using namespace MikuMikuWorld;
namespace fs = std::filesystem;

static std::string contents(const fs::path& path)
{
	std::ifstream in(path, std::ios::binary);
	assert(in);
	return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
}

static void checkRecentFiles(const fs::path& dir)
{
	const auto chart = dir / L"履歴.mchmmws";
	std::ofstream(chart) << "keep";
	const auto absolute = fs::absolute(chart).u8string();
	const auto relative = (dir / "." / chart.filename()).u8string();
	assert(IO::File::sameFile(absolute, relative));
	assert(!IO::File::sameFile(absolute, {}));
	config.recentFiles = { absolute, "other.mchmmws", relative };
	config.removeRecentFile(relative);
	assert(config.recentFiles == std::vector<std::string>{ "other.mchmmws" });
	assert(contents(chart) == "keep");
	assert(fs::remove(chart));
}

static void checkSettingsDraft()
{
	using namespace Preferences;
	EditorPreferences saved;
	saved.autoSaveMaxCount = 17;
	saved.timelineWidth = 37;
	auto draft = saved;
	assert(!changed(draft, saved));
	togglePin(draft, saved, "masterVolume");
	assert(modifiedPages(draft, saved)[(int)Page::General]);
	togglePin(draft, saved, "masterVolume");
	assert(!changed(draft, saved) && draft.pinnedQuickSettings == saved.pinnedQuickSettings);
	draft.pvDrawBackground = false;
	draft.pvBackgroundImage = "different.png";
	assert(modifiedPages(draft, saved)[(int)Page::Preview]);
	resetPage(draft, Page::Timeline);
	assert(!draft.pvDrawBackground && draft.pvBackgroundImage == "different.png");
	resetPage(draft, Page::Preview);
	assert(draft.pvDrawBackground && draft.pvBackgroundImage.empty());
	draft = saved;
	draft.autoSaveMaxCount = 2;
	draft.drawHiSpeedAutomation = false;
	draft.pinnedQuickSettings.push_back("hiSpeedGraphLimit");
	draft.input.save.removeAt(0);
	assert(changed(draft, saved));
	assert(saved.autoSaveMaxCount == 17 && saved.input.save.count == 1);
	assert(saved.pinnedQuickSettings.size() == 3);
	for (const auto& item : settings)
	{
		const std::string id = item.id;
		if (id == "hiSpeedGraphLimit" || id == "hiSpeedGraphBgOpacity")
			assert(!item.enabled(draft) && item.enabled(saved));
		if (id == "cursorPositionThreshold")
		{
			draft.followCursorInPlayback = false;
			assert(item.enabled(draft));
		}
	}
	resetPage(draft, Page::Timeline);
	assert(draft.drawHiSpeedAutomation && draft.timelineWidth == 26 && draft.autoSaveMaxCount == 2);
	assert(!draft.input.save.count && draft.pinnedQuickSettings.size() == 4);
	resetPage(draft, Page::Keys);
	assert(draft.input.save.count == 1);
	const auto save = draft.input.save.bindings[0];
	assert(conflict(draft.input, -1, -1, save) == draft.input.save.name);
	assert(!conflict(draft.input, 2, 0, save));
	draft = saved;
	assert(!changed(draft, saved));
}

static void checkConfig(const fs::path& dir)
{
	const auto path = dir / L"設定.json";
	const auto file = path.u8string();
	std::ofstream(path) << R"({"timeline":{"draw_background":false,"background_image":"shared.png"}})";
	config.read(file);
	assert(!config.pvDrawBackground && config.pvBackgroundImage == "shared.png");
	config.pvDrawBackground = true;
	config.pvBackgroundImage.clear();
	config.language = "ja";
	config.settingsPos = {12, 38};
	config.settingsSize = {650, 520};
	config.pinnedQuickSettings = {"notesSe", "hiSpeedGraphLimit"};
	config.input.save.bindings[0] = InputBinding(ImGuiKey_F8);
	config.recentFiles = { u8"曲.mchmmws" };
	config.write(file);
	config.read(file);
	assert(config.pvDrawBackground && config.pvBackgroundImage.empty());
	assert(!config.drawBackground && config.backgroundImage == "shared.png");
	assert(config.settingsPos.x == 12 && config.settingsPos.y == 38);
	assert(config.settingsSize.x == 650 && config.settingsSize.y == 520);
	assert(config.input.save.bindings[0] == InputBinding(ImGuiKey_F8));
	assert(config.pinnedQuickSettings == std::vector<std::string>({"notesSe", "hiSpeedGraphLimit"}));
	assert(config.language == "ja" && config.recentFiles.at(0) == u8"曲.mchmmws");

	// A gallery save during preview must not make an unaccepted edit permanent.
	config.beginPreferencesEdit();
	config.timelineWidth = 39;
	config.followCursorInPlayback = false;
	config.resolvePreferencesEdit(true, false);
	config.timelineWidth = 45;
	config.language = "en";
	config.input.save.removeAt(0);
	config.pvBackgroundImage = "temporary.png";
	config.pinnedQuickSettings.clear();
	config.settingsSize.x = 720;
	config.write(file);
	ApplicationConfiguration disk;
	disk.read(file);
	assert(disk.timelineWidth == 39 && !disk.followCursorInPlayback);
	assert(disk.language == "ja" && disk.pvBackgroundImage.empty());
	assert(disk.input.save.count == 1 && disk.pinnedQuickSettings.size() == 2);
	assert(config.timelineWidth == 45 && config.appliedPreferences().timelineWidth == 39);
	config.resolvePreferencesEdit(false, false);
	assert(config.timelineWidth == 39 && config.language == "ja" && config.settingsSize.x == 720);
	config.timelineWidth = 47;
	config.resolvePreferencesEdit(false, true);
	assert(config.timelineWidth == 39);
	config.beginPreferencesEdit();
	config.timelineWidth = 44;
	config.resolvePreferencesEdit(true, true);
	assert(config.timelineWidth == 44 && config.appliedPreferences().timelineWidth == 44);

	for (const std::string bad : { "{\"language\":", "{\"language\":\"ja\",\"recent_files\":[5]}" })
	{
		std::ofstream(path) << bad;
		bool rejected = false;
		try { config.read(file); }
		catch (const std::exception&) { rejected = true; }
		assert(rejected && config.language == "auto" && config.recentFiles.empty());
		assert(contents(path) == bad);
		config.write(file);
		config.read(file);
	}
	const auto backup = fs::u8path(file + ".invalid");
	const auto second = fs::u8path(file + ".invalid-1");
	assert(contents(backup) == "{\"language\":");
	assert(contents(second) == "{\"language\":\"ja\",\"recent_files\":[5]}");
	assert(fs::remove(backup) && fs::remove(second) && fs::remove(path));

	// No writable backup possible. Shutdown must not overwrite the original.
	assert(fs::create_directory(path));
	try { config.read(file); assert(false); }
	catch (const std::exception&) {}
	config.write(file);
	assert(fs::is_directory(path) && fs::remove(path));
}

static void checkPresets(const fs::path& dir)
{
	Score score;
	auto speed = score.hiSpeedChanges.begin()->first;
	score.hiSpeedChanges.at(speed).tick = 50;
	Note tap(NoteType::Tap);
	tap.ID = 12;
	tap.tick = 120;
	score.notes[tap.ID] = tap;
	PresetManager manager;
	manager.createPreset(score, {}, {}, "empty", "");
	manager.createPreset(score, {}, { speed }, u8"速度", "first");
	manager.createPreset(score, { tap.ID }, { speed }, u8"速度", "second");
	manager.createPreset(score, { tap.ID }, {}, "tap", "");
	assert(manager.presets.size() == 3);
	manager.savePresets(dir.u8string());
	manager.savePresets(dir.u8string());

	NotesPreset preset;
	const auto first = dir / L"速度.json";
	const auto second = dir / L"速度(1).json";
	const auto third = dir / "tap.json";
	assert(preset.read(first.u8string()).isOk() && preset.description == "first");
	assert(preset.data.at("hiSpeedChanges").at(0).at("tick") == 0);
	const auto speedOnly = PasteData::fromJson(preset.data, false, 0, 0);
	assert(speedOnly.pasting && speedOnly.notes.empty() && speedOnly.hiSpeedChanges.size() == 1);
	assert(preset.read(second.u8string()).isOk() && preset.description == "second");
	assert(preset.data.at("notes").at(0).at("tick") == 70);
	const auto mixed = PasteData::fromJson(preset.data, false, 2, 0);
	assert(mixed.notes.at(0).layer == 2 && mixed.notes.at(0).tick == 70);
	assert(mixed.hiSpeedChanges.at(0).tick == 0);
	assert(preset.read(third.u8string()).isOk());
	assert(preset.data.at("notes").at(0).at("tick") == 0);

	std::ofstream(third) << "{";
	assert(preset.read(third.u8string()).getStatus() == ResultStatus::Error);
	assert(preset.read(first.u8string()).isOk());
	manager.removePreset(0);
	manager.createPreset(score, { tap.ID }, {}, "broken", "");
	manager.presets.at(3).description = "\xff";
	try { manager.savePresets(dir.u8string()); assert(false); }
	catch (const std::exception&) {}
	assert(fs::exists(first) && !fs::exists(dir / "broken.json"));
	manager.removePreset(3);
	manager.savePresets(dir.u8string());
	assert(!fs::exists(first) && fs::remove(second) && fs::remove(third));
}

static void checkPaste()
{
	using nlohmann::json;
	const auto legacy = json::parse(R"({"holds":[{"start":{"tick":0,"lane":0},"end":{"tick":240,"lane":3}}]})");
	const auto pasted = PasteData::fromJson(legacy, true, 0, 0);
	assert(pasted.holds.size() == 1 && pasted.notes.size() == 2);
	assert(pasted.notes.at(0).lane == 9 && pasted.notes.at(1).lane == 6);
	auto guide = legacy;
	guide["holds"][0]["start"]["type"] = "guide";
	guide["holds"][0]["start"]["width"] = 0;
	assert(PasteData::fromJson(guide, false, 0, 0).notes.at(0).width == 0);
	for (const char* bad : { "{", "[]", R"({"notes":[null]})", R"({"holds":[{"start":{}}]})",
	                         R"({"hiSpeedChanges":[{"tick":1}]})",
	                         R"({"notes":[{"tick":0,"lane":0},{"tick":1,"lane":"bad"}]})" })
	{
		bool rejected = false;
		try { PasteData::fromJson(json::parse(bad, nullptr, false), false, 0, 0); }
		catch (const std::exception&) { rejected = true; }
		assert(rejected);
	}
}

int main()
{
	const fs::path dir = "storage-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
	assert(fs::create_directory(dir));
	checkSettingsDraft();
	checkRecentFiles(dir);
	checkConfig(dir);
	checkPresets(dir);
	checkPaste();
	assert(fs::is_empty(dir) && fs::remove(dir));
}
