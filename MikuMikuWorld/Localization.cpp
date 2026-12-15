#include "Localization.h"
#include "IO.h"
#include "File.h"
#include "resource.h"
#include <Windows.h>
#include <filesystem>
#include <sstream>

namespace MikuMikuWorld
{
	static void loadBuiltIn(const char* code, int resourceID)
	{
		const auto module = GetModuleHandleW(nullptr);
		const auto resource = FindResourceW(module, MAKEINTRESOURCEW(resourceID), MAKEINTRESOURCEW(10));
		if (!resource)
			return;

		const auto handle = LoadResource(module, resource);
		const auto data = handle ? static_cast<const char*>(LockResource(handle)) : nullptr;
		if (!data)
			return;

		auto language = std::make_unique<Language>(code);
		std::istringstream csv(std::string(data, SizeofResource(module, resource)));
		language->read(csv);
		Localization::languages[code] = std::move(language);
	}

	std::unordered_map<std::string, std::unique_ptr<Language>> Localization::languages;
	Language* Localization::currentLanguage = nullptr;

	void Localization::load(const char* code, const std::string& filename)
	{
		if (!IO::File::exists(filename))
			return;

		auto& language = languages[code];
		if (!language)
			language = std::make_unique<Language>(code);
		language->read(filename);
	}

	bool Localization::setLanguage(const std::string& code)
	{
		auto it = languages.find(code);
		if (it == languages.end())
		{
			const auto base = code.substr(0, code.find_first_of("-_"));
			it = languages.find(base == "ko" ? "kr" : base);
			if (it == languages.end())
				return false;
		}

		Localization::currentLanguage = it->second.get();
		return true;
	}

	const char* getString(const std::string& key)
	{
		const auto current = Localization::currentLanguage;
		if (current && current->containsString(key))
			return current->getString(key);

		const auto english = Localization::languages.find("en");
		if (english != Localization::languages.end())
			return english->second->getString(key);

		static const Language fallback("en");
		return fallback.getString(key);
	}

	void Localization::loadLanguages(const std::string& path)
	{
		// Portable installations may still have the previous release's CSVs.
		// Load overrides on top of the dictionaries bundled with this binary.
		currentLanguage = nullptr;
		languages.clear();
		loadBuiltIn("en", IDR_LANGUAGE_EN);
		loadBuiltIn("ja", IDR_LANGUAGE_JA);
		setLanguage("en");

		std::wstring wPath = IO::mbToWideStr(path);
		if (!std::filesystem::exists(wPath))
			return;

		std::vector<std::filesystem::path> filePaths;
		for (const auto& file : std::filesystem::directory_iterator(wPath))
		{
			// look only for csv files and ignore any dot files present
			std::wstring wFilename = file.path().filename().wstring();
			if (file.path().extension().wstring() == L".csv" && wFilename[0] != L'.')
				filePaths.push_back(file.path());
		}

		for (const auto& filePath : filePaths)
		{
			auto countryCode = IO::wideStringToMb(filePath.stem().wstring());
			auto path = IO::wideStringToMb(filePath.wstring());
			Localization::load(countryCode.c_str(), path.c_str());
		}
	}
}
