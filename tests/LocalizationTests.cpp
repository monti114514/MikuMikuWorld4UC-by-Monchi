// Link Language, Localization, File and IO with the application .res file.
#include "Localization.h"
#include <cassert>
#include <sstream>

using namespace MikuMikuWorld;

int main()
{
	Localization::loadLanguages("no-external-translations");
	assert(std::string(getString("gallery_recent_charts")) == "Recent Charts");
	assert(Localization::setLanguage("ja-JP"));
	assert(std::string(getString("gallery_recent_charts")) == u8"最近の譜面");

	std::istringstream overrides(
	    "\xef\xbb\xbfgallery_file, Override\r\n"
	    "gallery_recent_charts, \r\n"
	    "    \r\n"
	    "missing separator\r\n"
	    "gallery_title, With, comma\r\n");
	Localization::currentLanguage->read(overrides);
	assert(std::string(getString("gallery_file")) == "Override");
	assert(std::string(getString("gallery_title")) == "With, comma");
	assert(std::string(getString("gallery_recent_charts")) == u8"最近の譜面");
	assert(std::string(getString("fullscreen_preview")) == u8"プレビューを全画面表示");
	Localization::languages["test"] = std::make_unique<Language>("test");
	assert(Localization::setLanguage("test"));
	assert(std::string(getString("gallery_sort_ascending")) == "Ascending");
	assert(std::string(getString("draw_hispeed_automation")) == "Show Hi-Speed Graph");

	// Gallery rows retain the pointers for all seven labels simultaneously.
	const char* first = getString(std::string("missing_translation_one"));
	const char* second = getString(std::string("missing_translation_two"));
	assert(std::string(first) == "missing_translation_one");
	assert(std::string(second) == "missing_translation_two");
}
