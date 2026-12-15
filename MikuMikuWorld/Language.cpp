#include "Language.h"
#include "IO.h"
#include <filesystem>
#include <fstream>
#include <unordered_set>

using namespace IO;

namespace MikuMikuWorld
{
	Language::Language(const char* code, const std::string& filename)
	{
		this->code = code;
		read(filename);
	}

	Language::Language(const char* code,
	                   const std::unordered_map<std::string, std::string>& strings)
	{
		this->code = code;
		this->strings = strings;
	}

	void Language::read(const std::string& filename)
	{
		std::ifstream input(std::filesystem::u8path(filename));
		read(input);
	}

	void Language::read(std::istream& input)
	{
		std::string line;
		while (std::getline(input, line))
		{
			if (startsWith(line, "\xef\xbb\xbf"))
				line.erase(0, 3);
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			line = trim(line);
			if (line.empty() || line.front() == '#' || line.find(',') == std::string::npos)
				continue;

			auto [key, value] = split_first(line, ",");
			key = trim(key);
			value = trim(value);
			if (!key.empty() && !value.empty())
				strings[key] = std::move(value);
		}
	}

	const char* Language::getCode() const { return code.c_str(); }

	const bool Language::containsString(const std::string& key)
	{
		return strings.find(key) != strings.end();
	}

	const char* Language::getString(const std::string& key) const
	{
		const auto& it = strings.find(key);

		if (it != strings.end())
			return it->second.c_str();

		// Callers keep multiple labels at once and may pass temporary strings.
		static thread_local std::unordered_set<std::string> missing;
		return missing.insert(key).first->c_str();
	}
}
