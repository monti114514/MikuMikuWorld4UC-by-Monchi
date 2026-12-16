#define CPPHTTPLIB_OPENSSL_SUPPORT 1
#include <cpp-httplib/httplib.h>
#include "AppUpdate.h"
#include "Version.h"
#include <Windows.h>
#include <shellapi.h>
#include <json.hpp>
#include <algorithm>
#include <array>
#include <charconv>
#include <filesystem>
#include <iostream>
#include <string_view>

namespace MikuMikuWorld::AppUpdate
{
	namespace
	{
		constexpr auto releases = L"https://github.com/monti114514/MikuMikuWorld4UC-by-Monchi/releases";
		constexpr auto latest = "/repos/monti114514/MikuMikuWorld4UC-by-Monchi/releases/latest";
		constexpr std::array<std::string_view, 3> packages{
		    "mmw-update.json", "MMW4UC-by-Monchi.zip", "MikuMikuWorld.zip"
		};

		bool newerStableTag(std::string_view tag)
		{
			if (tag.empty() || tag.front() != 'v') return false;
			tag.remove_prefix(1);
			constexpr std::array<unsigned, 4> current{ MMW_APP_VERSION_WINDOWS_NUMERIC };
			std::array<unsigned, 4> parts{};
			for (size_t i = 0; i < parts.size(); ++i)
			{
				const auto* end = tag.data() + tag.size();
				const auto result = std::from_chars(tag.data(), end, parts[i]);
				if (result.ec != std::errc() || parts[i] > 65535) return false;
				if (result.ptr == end) return i >= 2 && parts > current;
				if (*result.ptr != '.') return false;
				tag.remove_prefix(result.ptr - tag.data() + 1);
			}
			return false;
		}

		bool validHash(const std::string& hash)
		{
			return hash.size() == 64 && hash.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
		}

		Release parseRelease(const nlohmann::json& data)
		{
			const auto tag = data.value("tag_name", "");
			if (data.value("draft", false) || data.value("prerelease", false) || !newerStableTag(tag))
				return {};

			// Without GitHub's digest we can still offer the manual release page.
			if (!data.contains("assets") || !data["assets"].is_array()) return { tag };
			for (auto name : packages)
			{
				for (const auto& asset : data["assets"])
				{
					if (asset.value("name", "") != name || asset.value("state", "") != "uploaded" ||
					    !asset.contains("digest") || !asset["digest"].is_string())
						continue;
					const std::string digest = asset["digest"];
					if (digest.compare(0, 7, "sha256:") == 0 && validHash(digest.substr(7)))
						return { tag, std::string(name), digest.substr(7) };
				}
			}
			return { tag };
		}
	}

	static std::filesystem::path appDirectory();

	Release check()
	{
		try
		{
			httplib::Client client("https://api.github.com");
			client.enable_server_certificate_verification(true);
			client.set_connection_timeout(5);
			client.set_read_timeout(10);
			auto response = client.Get(latest, { { "User-Agent", "MikuMikuWorld4UC-by-Monchi" },
			                                     { "Accept", "application/vnd.github+json" } });
			if (response && response->status == 200)
			{
				auto release = parseRelease(nlohmann::json::parse(response->body));
				const auto dir = appDirectory();
				if (dir.empty() || !std::filesystem::is_regular_file(dir / L"MikuMikuWorld.Updater.exe"))
					release.asset.clear();
				return release;
			}
		}
		catch (const std::exception& e)
		{
			std::cerr << "Update check failed: " << e.what() << std::endl;
		}
		return {};
	}

	static std::filesystem::path appDirectory()
	{
		std::wstring path(32768, L'\0');
		const auto length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
		if (!length || length >= path.size()) return {};
		path.resize(length);
		return std::filesystem::path(path).parent_path();
	}

	static void removeRunningUpdater()
	{
		const auto root = appDirectory();
		if (root.empty()) return;
		const auto running = root / L"MikuMikuWorld.Updater.running.exe";
		for (int i = 0; i < 40; ++i)
		{
			if (DeleteFileW(running.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND) return;
			Sleep(50);
		}
	}

	void finish()
	{
		// The updater waits for the first rendered frame before discarding its backup.
		wchar_t token[33]{};
		if (GetEnvironmentVariableW(L"MMW4UC_UPDATE_TOKEN", token, 33) == 32)
		{
			SetEnvironmentVariableW(L"MMW4UC_UPDATE_TOKEN", nullptr);
			std::wstring name = std::wstring(L"Local\\MMW4UC.Ready.") + token;
			if (HANDLE ready = OpenEventW(EVENT_MODIFY_STATE, FALSE, name.c_str()))
			{
				SetEvent(ready);
				CloseHandle(ready);
			}
		}
		removeRunningUpdater();
	}

	static bool runUpdater(const std::filesystem::path& root, const std::wstring& args)
	{
		const auto updater = root / L"MikuMikuWorld.Updater.exe";
		// Run a separate copy so the installed updater can itself be replaced.
		const auto running = root / L"MikuMikuWorld.Updater.running.exe";
		removeRunningUpdater();
		if (!CopyFileW(updater.c_str(), running.c_str(), TRUE)) return false;

		std::wstring command = L"\"" + running.wstring() + L"\" " + std::to_wstring(GetCurrentProcessId()) + L" " + args;
		STARTUPINFOW startup{ sizeof(STARTUPINFOW) };
		PROCESS_INFORMATION process{};
		if (!CreateProcessW(running.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
		                    root.c_str(), &startup, &process))
		{
			DeleteFileW(running.c_str());
			return false;
		}
		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);
		return true;
	}

	bool recoverPending()
	{
		const auto root = appDirectory();
		if (root.empty() || GetFileAttributesW((root / L".mmw-update.pending").c_str()) == INVALID_FILE_ATTRIBUTES)
			return false;
		// The updater waits for this process to release the executable and its DLLs.
		if (!runUpdater(root, L"--recover"))
		{
			const bool japanese = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_JAPANESE;
			MessageBoxW(nullptr, japanese
				? L"更新中か、復旧を開始できません。.mmw-update フォルダを残し、しばらくしてから再起動してください。"
				: L"Update in progress or recovery unavailable. Keep the .mmw-update folders and retry.",
				L"MikuMikuWorld", MB_ICONWARNING);
		}
		return true;
	}

	bool launch(const Release& release, bool japanese)
	{
		const auto root = appDirectory();
		if (root.empty() || !newerStableTag(release.tag) || !validHash(release.sha256) ||
		    std::find(packages.begin(), packages.end(), release.asset) == packages.end())
			return false;
		return runUpdater(root, std::wstring(release.tag.begin(), release.tag.end()) +
		    L" " + std::wstring(release.asset.begin(), release.asset.end()) +
		    L" " + std::wstring(release.sha256.begin(), release.sha256.end()) +
		    (japanese ? L" ja" : L" en"));
	}

	void openReleases()
	{
		ShellExecuteW(nullptr, L"open", releases, nullptr, nullptr, SW_SHOWNORMAL);
	}
}
