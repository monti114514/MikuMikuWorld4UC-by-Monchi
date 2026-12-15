#include "NotesPreset.h"
#include "Application.h"
#include "File.h"
#include "IO.h"
#include "JsonIO.h"
#include "Utilities.h"
#include <execution>
#include <filesystem>
#include <fstream>

using nlohmann::json;

namespace MikuMikuWorld
{
	NotesPreset::NotesPreset(id_t _id, std::string _name) : ID{ _id }, name{ _name } {}

	NotesPreset::NotesPreset() : ID{ static_cast<id_t>(-1) }, name{ "" }, description{ "" } {}

	Result NotesPreset::read(const std::string& filepath) try
	{
		std::ifstream file(std::filesystem::u8path(filepath));
		if (!file)
			return Result(ResultStatus::Error, "Cannot open preset " + filepath);
		file.exceptions(std::ios::badbit);
		data = json::parse(file);

		filename = IO::File::getFilenameWithoutExtension(filepath);
		if (data.find("name") != data.end())
			name = data["name"];

		if (data.find("description") != data.end())
			description = data["description"];

		if (!jsonIO::arrayHasData(data, "notes") && !jsonIO::arrayHasData(data, "holds") &&
		    !jsonIO::arrayHasData(data, "damages") && !jsonIO::arrayHasData(data, "hiSpeedChanges"))
			return Result(ResultStatus::Warning,
			              "The preset " + name + " does not contain any notes data. Skipping...");

		return Result::Ok();
	}
	catch (const std::exception& e)
	{
		return Result(ResultStatus::Error, filepath + ": " + e.what());
	}

	void NotesPreset::write(std::string filepath, bool overwrite)
	{
		std::wstring wFilename = IO::mbToWideStr(filepath);
		if (!overwrite)
		{
			int count = 1;
			std::wstring suffix = L".json";

			while (std::filesystem::exists(wFilename + suffix))
				suffix = L"(" + std::to_wstring(count++) + L").json";

			wFilename += suffix;
		}

		data["name"] = name;
		data["description"] = description;

		IO::writeFile(wFilename, [&](std::ostream& out) { out << std::setw(2) << data; },
		              false, overwrite);
		filename = std::filesystem::path(wFilename).stem().u8string();
	}

	void PresetManager::loadPresets(const std::string& path)
	{
		std::wstring wPath = IO::mbToWideStr(path);
		if (!std::filesystem::exists(wPath))
			return;

		std::vector<std::string> filenames;
		for (const auto& file : std::filesystem::directory_iterator(wPath))
		{
			// look only for json files and ignore any dot files present
			std::wstring wFilename = file.path().filename().wstring();
			if (file.path().extension() == L".json" && wFilename[0] != L'.' &&
			    file.is_regular_file())
				filenames.push_back(IO::wideStringToMb(file.path().wstring()));
		}

		std::mutex m2;
		presets.reserve(filenames.size());

		std::vector<Result> warnings;
		std::vector<Result> errors;

		std::for_each(std::execution::par, filenames.begin(), filenames.end(),
		              [this, &warnings, &errors, &m2](const auto& filename)
		              {
			              int id = nextPresetID++;

			              NotesPreset preset(id, "");
			              Result result = preset.read(filename);
			              {
				              std::lock_guard<std::mutex> lock{ m2 };

				              if (result.getStatus() == ResultStatus::Success)
					              presets.emplace(id, std::move(preset));
				              else if (result.getStatus() == ResultStatus::Warning)
					              warnings.push_back(result);
				              else if (result.getStatus() == ResultStatus::Error)
					              errors.push_back(result);
			              }
		              });

		if (errors.size())
		{
			std::string message;
			for (auto& error : errors)
				message += "- " + error.getMessage() + "\n";

			IO::messageBox(APP_NAME, message, IO::MessageBoxButtons::Ok, IO::MessageBoxIcon::Error);
		}

		if (warnings.size())
		{
			std::string message;
			for (auto& warning : warnings)
				message += "- " + warning.getMessage() + "\n";

			IO::messageBox(APP_NAME, message, IO::MessageBoxButtons::Ok,
			               IO::MessageBoxIcon::Warning);
		}
	}

	void PresetManager::savePresets(const std::string& path)
	{
		namespace fs = std::filesystem;

		const auto libPath = fs::u8path(path);
		fs::create_directories(libPath);

		// Reserve names in order and keep deletions pending until all additions succeed.
		for (int id : createPresets)
		{
			auto it = presets.find(id);
			if (it == presets.end() || !it->second.getFilename().empty())
				continue;
			auto& preset = it->second;
			const auto filename = libPath / fs::u8path(fixFilename(preset.name));
			preset.write(filename.u8string(), false);
		}
		createPresets.clear();

		for (const auto& filename : deletePresets)
		{
			const auto file = libPath / fs::u8path(filename + ".json");
			if (fs::is_regular_file(file))
				fs::remove(file);
		}
		deletePresets.clear();
	}

	void PresetManager::createPreset(const Score& score,
	                                 const std::unordered_set<id_t>& selectedNotes,
	                                 const std::unordered_set<id_t>& selectedHiSpeedChanges,
	                                 const std::string& name, const std::string& desc)
	{
		if (!(selectedNotes.size() + selectedHiSpeedChanges.size()) || !name.size())
			return;

		NotesPreset preset(nextPresetID++, name);
		preset.name = name;
		preset.description = desc;

		const int baseTick = jsonIO::firstSelectedTick(score, selectedNotes, selectedHiSpeedChanges);
		preset.data =
		    jsonIO::noteSelectionToJson(score, selectedNotes, selectedHiSpeedChanges, baseTick);

		presets[preset.getID()] = preset;
		createPresets.push_back(preset.getID());
	}

	void PresetManager::removePreset(int id)
	{
		if (presets.find(id) == presets.end())
			return;

		const auto& preset = presets.at(id);
		if (preset.getFilename().size())
			deletePresets.push_back(preset.getFilename());

		presets.erase(id);
	}

	std::string PresetManager::fixFilename(const std::string& name)
	{
		std::string result = name;
		constexpr std::array<char, 9> invalidFilenameChars{ '\\', '/', '\"', '|', '<',
			                                                '>',  '?', '*',  ':' };
		for (char c : invalidFilenameChars)
		{
			std::replace(result.begin(), result.end(), c, '_');
		}

		if (!result.empty() && result.front() == '.')
			result.front() = '_';
		return result;
	}

	void PresetManager::applyPreset(int presetId, ScoreContext& context)
	{
		if (presets.find(presetId) == presets.end())
			return;

		const json data = presets.at(presetId).data;
		if (jsonIO::arrayHasData(data, "notes") || jsonIO::arrayHasData(data, "holds") ||
		    jsonIO::arrayHasData(data, "damages") || jsonIO::arrayHasData(data, "hiSpeedChanges"))
			context.doPasteData(data, false);
	}
}
