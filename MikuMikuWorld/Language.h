#pragma once
#include <iosfwd>
#include <unordered_map>
#include <string>

namespace MikuMikuWorld
{
	class Language
	{
	  private:
		std::string code;
		std::unordered_map<std::string, std::string> strings;

	  public:
		explicit Language(const char* code) : code(code) {}
		Language(const char* code, const std::string& filename);
		Language(const char* code, const std::unordered_map<std::string, std::string>& strings);

		void read(const std::string& filename);
		void read(std::istream& input);
		const char* getCode() const;
		const auto& translations() const { return strings; }
		const bool containsString(const std::string& key);
		const char* getString(const std::string& key) const;
	};
}
