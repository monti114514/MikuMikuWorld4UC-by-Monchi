#pragma once

#include "NativeScoreSerializer.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <regex>

namespace MikuMikuWorld::AutoSave
{
	namespace fs = std::filesystem;

	inline fs::path create(const Score& score, const fs::path& directory, const std::string& timestamp)
	{
		fs::create_directories(directory);
		for (unsigned suffix = 0; ; ++suffix)
		{
			const auto name = "auto_save_" + timestamp +
			                  (suffix ? "-" + std::to_string(suffix) : "") + ".mchmmws";
			const auto path = directory / name;
			if (fs::exists(path))
				continue;
			try
			{
				NativeScoreSerializer().save(score, path.u8string(), false);
				return path;
			}
			catch (const fs::filesystem_error&)
			{
				// Another editor may have saved in the same second.
				if (!fs::exists(path))
					throw;
			}
		}
	}

	inline void prune(const fs::path& directory, int keep, const fs::path& newest,
	                  const fs::path& openScore, int manualCount = 0)
	{
		if (!fs::exists(directory))
			return;
		static const std::wregex pattern(
		    LR"(^auto_save_\d{4}-\d\d-\d\d-\d\d-\d\d-\d\d(-[1-9]\d*)?\.(mchmmws|unchmmws)$)");
		struct Candidate
		{
			fs::path path;
			fs::file_time_type time;
		};
		std::vector<Candidate> candidates;
		const bool protectOpen = !openScore.empty() && fs::exists(openScore);
		for (const auto& entry : fs::directory_iterator(directory))
		{
			const auto& path = entry.path();
			if (path == newest || !fs::is_regular_file(entry.symlink_status()) ||
			    !std::regex_match(path.filename().wstring(), pattern) ||
			    (protectOpen && fs::equivalent(path, openScore)))
				continue;
			// A name alone is not sufficient evidence for a recovery file.
			std::ifstream input(path, std::ios::binary);
			char signature[8]{};
			input.read(signature, sizeof(signature));
			if (input && (path.extension() == ".mchmmws"
			                  ? std::memcmp(signature, "MCHMMWS", 8) == 0
			                  : std::memcmp(signature, "UCMMWS", 7) == 0))
				candidates.push_back({ path, entry.last_write_time() });
		}
		std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
			return a.time > b.time;
		});
		// The new file already occupies one slot. An open recovery copy is exempt.
		const size_t retain = manualCount > 0
		    ? candidates.size() - std::min(candidates.size(), static_cast<size_t>(manualCount))
		    : static_cast<size_t>(std::max(1, keep) - 1);
		for (size_t i = retain; i < candidates.size(); ++i)
		{
			const auto& file = candidates[i];
			if (fs::is_regular_file(fs::symlink_status(file.path)) &&
			    fs::last_write_time(file.path) == file.time)
				fs::remove(file.path);
		}
	}
}
