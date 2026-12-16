#include "ChartGalleryWindow.h"
#include "../Application.h"
#include "../Audio/Sound.h"
#include "../File.h"
#include "../IO.h"
#include "../Score/Serialization/ScoreSerializer.h"
#include "../ScoreStats.h"
#include "../Rendering/Texture.h"
#include "../Localization.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <future>
#include <iomanip>
#include <sstream>
#include <Windows.h>
namespace
{
	uint64_t fileTimeToUint64(const FILETIME& fileTime)
	{
		ULARGE_INTEGER value{};
		value.LowPart = fileTime.dwLowDateTime;
		value.HighPart = fileTime.dwHighDateTime;
		return value.QuadPart;
	}

	void getFileTimes(const std::string& filepath, uint64_t& createdTime, uint64_t& modifiedTime)
	{
		WIN32_FILE_ATTRIBUTE_DATA fileData{};
		if (!GetFileAttributesExW(IO::mbToWideStr(filepath).c_str(), GetFileExInfoStandard, &fileData))
			return;

		createdTime = fileTimeToUint64(fileData.ftCreationTime);
		modifiedTime = fileTimeToUint64(fileData.ftLastWriteTime);
	}

	uint64_t modifiedTimeOf(const std::string& path)
	{
		uint64_t created{}, modified{};
		if (!path.empty())
			getFileTimes(path, created, modified);
		return modified;
	}

	std::string mediaPath(const std::string& chart, const std::string& media)
	{
		if (media.empty() || IO::File::exists(media))
			return media;
		return (std::filesystem::u8path(chart).parent_path() / std::filesystem::u8path(media)).u8string();
	}

	std::string toLowerAscii(std::string s)
	{
		for (char& c : s) {
			if (c >= 'A' && c <= 'Z')
				c += ('a' - 'A');
		}
		return s;
	}

	int compareTextForSort(const std::string& left, const std::string& right)
	{
		std::wstring leftWide = IO::mbToWideStr(left);
		std::wstring rightWide = IO::mbToWideStr(right);
		int result = CompareStringEx(
			LOCALE_NAME_USER_DEFAULT,
			NORM_IGNORECASE | NORM_IGNOREWIDTH | NORM_IGNOREKANATYPE,
			leftWide.c_str(),
			-1,
			rightWide.c_str(),
			-1,
			nullptr,
			nullptr,
			0);

		if (result == CSTR_LESS_THAN) return -1;
		if (result == CSTR_GREATER_THAN) return 1;
		if (result == CSTR_EQUAL) return 0;

		std::string leftKey = toLowerAscii(left);
		std::string rightKey = toLowerAscii(right);
		if (leftKey < rightKey) return -1;
		if (leftKey > rightKey) return 1;
		if (left < right) return -1;
		if (left > right) return 1;
		return 0;
	}
}

namespace MikuMikuWorld
{
	std::shared_ptr<GalleryItem> ChartGalleryWindow::queueItem(const std::string& filepath, bool recent)
	{
		auto item = std::make_shared<GalleryItem>();
		item->filepath = filepath;
		item->filename = IO::File::getFilenameWithoutExtension(filepath);
		item->extension = IO::File::getFileExtension(filepath);
		item->title = "-"; 
		item->artist = "-";
		item->author = "-";
		item->folder = "-";
		getFileTimes(filepath, item->createdTime, item->modifiedTime);
		(recent ? pendingRecent : pendingLocal).emplace_back(item);
		return item;
	}

	void ChartGalleryWindow::loadItemInfo(const std::shared_ptr<GalleryItem>& item)
	{
		const auto& filepath = item->filepath;
		if (galleryStates.count(filepath)) {
			item->isFavorite = galleryStates[filepath].isFavorite;
			item->folder = galleryStates[filepath].folder;
		}

		try {
			const auto* format = findScoreFormat(ScoreSerializeController::toSerializeFormat(filepath));
			if (!format)
				throw std::runtime_error(getString("unknown_file_format"));
			const Score tempScore = format->create(true)->deserialize(filepath);
			if (!tempScore.metadata.title.empty()) item->title = tempScore.metadata.title;
			if (!tempScore.metadata.artist.empty()) item->artist = tempScore.metadata.artist;
			if (!tempScore.metadata.author.empty()) item->author = tempScore.metadata.author;
			ScoreStats stats{};
			stats.calculateStats(tempScore);
			item->totalCombo = stats.getCombo();

			item->audioPath = mediaPath(filepath, tempScore.metadata.musicFile);
			item->audioModifiedTime = modifiedTimeOf(item->audioPath);
			if (item->audioModifiedTime)
			{
				const double seconds = Audio::audioDurationSeconds(item->audioPath);
				if (seconds > 0)
				{
					const int minutes = static_cast<int>(seconds / 60);
					std::ostringstream timeStream;
					timeStream << std::setfill('0') << std::setw(2) << minutes << ":"
					           << std::setw(6) << std::fixed << std::setprecision(3) << seconds - minutes * 60;
					item->lengthStr = timeStream.str();
				}
			}

			item->jacketPath = mediaPath(filepath, tempScore.metadata.jacketFile);
			item->jacketModifiedTime = modifiedTimeOf(item->jacketPath);
		}
		catch (const std::exception& e)
		{
			item->loadError = e.what();
			item->title = getString("error_load_score_file");
		}
	}

	void ChartGalleryWindow::invalidateRecentItem(const std::string& path)
	{
		refreshOnOpen = true;
		for (const auto& item : recentItems)
			if (item->filepath == path)
				item->modifiedTime = 0;
	}

	void ChartGalleryWindow::refreshRecentItems(const std::vector<std::string>& recentFiles)
	{
		if (!refreshOnOpen && recentFiles == loadedRecentFiles)
			return;
		refreshOnOpen = false;
		loadedRecentFiles = recentFiles;
		filedItems.clear();

		std::unordered_map<std::string, std::shared_ptr<GalleryItem>> previous;
		for (const auto& item : recentItems)
			previous.emplace(item->filepath, item);
		recentItems.clear();
		for (const auto& path : recentFiles)
		{
			const auto modified = modifiedTimeOf(path);
			if (!modified)
				continue;
			if (auto it = previous.find(path); it != previous.end())
			{
				const auto& item = it->second;
				if (item->modifiedTime == modified && item->loadError.empty() &&
				    item->audioModifiedTime == modifiedTimeOf(item->audioPath) &&
				    item->jacketModifiedTime == modifiedTimeOf(item->jacketPath))
				{
					recentItems.push_back(item);
					continue;
				}
			}
			auto fresh = queueItem(path, true);
			recentItems.push_back(fresh);
			for (auto& local : localItems)
				if (local->filepath == path)
					local = fresh;
		}
	}

void ChartGalleryWindow::sortItems(std::vector<std::shared_ptr<GalleryItem>>& items)
	{
		auto isUnset = [](const std::string& value) {
			return value.empty() || value == "-";
		};

		auto applyDirection = [&](int comparison) {
			if (comparison == 0)
				return false;
			return sortAscending ? comparison < 0 : comparison > 0;
		};

		std::sort(items.begin(), items.end(), [&](const std::shared_ptr<GalleryItem>& a, const std::shared_ptr<GalleryItem>& b) {
			auto compareName = [&](const std::string& left, const std::string& right, const std::string& leftFallback, const std::string& rightFallback) {
				bool leftUnset = isUnset(left);
				bool rightUnset = isUnset(right);
				if (leftUnset != rightUnset)
					return !leftUnset;

				const std::string& leftValue = leftUnset ? leftFallback : left;
				const std::string& rightValue = rightUnset ? rightFallback : right;
				int valueComparison = compareTextForSort(leftValue, rightValue);
				if (valueComparison != 0)
					return applyDirection(valueComparison);

				int fallbackComparison = compareTextForSort(leftFallback, rightFallback);
				if (fallbackComparison != 0)
					return fallbackComparison < 0;

				return a->filepath < b->filepath;
			};

			auto compareNameNoUnset = [&](const std::string& left, const std::string& right) {
				int valueComparison = compareTextForSort(left, right);
				if (valueComparison != 0)
					return applyDirection(valueComparison);

				return a->filepath < b->filepath;
			};

			auto compareNumber = [&](uint64_t left, uint64_t right) {
				if (left != right)
					return sortAscending ? left < right : left > right;

				int filenameComparison = compareTextForSort(a->filename, b->filename);
				if (filenameComparison != 0)
					return filenameComparison < 0;

				return a->filepath < b->filepath;
			};

			if (sortMode == 0) return compareNumber(a->modifiedTime, b->modifiedTime);
			if (sortMode == 1) return compareNumber(a->createdTime, b->createdTime);
			if (sortMode == 3) return compareNumber(static_cast<uint64_t>(a->totalCombo), static_cast<uint64_t>(b->totalCombo));

			if (nameSortTarget == 0) return compareName(a->title, b->title, a->filename, b->filename);
			if (nameSortTarget == 1) return compareNameNoUnset(a->filename, b->filename);
			if (nameSortTarget == 2) return compareName(a->artist, b->artist, a->filename, b->filename);
			if (nameSortTarget == 3) return compareName(a->author, b->author, a->filename, b->filename);
			return a->filepath < b->filepath;
		});
	}

void ChartGalleryWindow::removeDeletedItemFromLists(const std::string& filepath)
	{
		config.removeRecentFile(filepath);
		auto removePredicate = [&](const std::shared_ptr<GalleryItem>& item) { return item->filepath == filepath; };
		recentItems.erase(std::remove_if(recentItems.begin(), recentItems.end(), removePredicate), recentItems.end());
		localItems.erase(std::remove_if(localItems.begin(), localItems.end(), removePredicate), localItems.end());
		galleryStates.erase(filepath);
		filedItems.erase(filepath);
		saveGalleryData();
	}

void ChartGalleryWindow::deleteFolder(int index)
	{
		std::string folderName = "";
		if (index == 3) folderName = "Team Projects";
		else if (index == 4) folderName = "Personal";
		else if (index >= 5 && (index - 5) < (int)customFolders.size()) folderName = customFolders[index - 5];

		if (folderName.empty()) return;

		for (auto& [path, state] : galleryStates) if (state.folder == folderName) state.folder = "-";
		for (auto& item : recentItems) if (item->folder == folderName) item->folder = "-";
		for (auto& item : localItems) if (item->folder == folderName) item->folder = "-";

		if (index >= 5) customFolders.erase(customFolders.begin() + (index - 5));

		activeTab = 0; 
		saveGalleryData();
	}

	void ChartGalleryWindow::scanSearchPaths()
	{
		localItems.clear();
		pendingLocal.clear();
		filedItems.clear();
		scannedPaths.clear();
		scanIterator = {};
		nextSearchPath = 0;
		hasAutoScanned = true;
	}

	void ChartGalleryWindow::advanceLoading()
	{
		// The serializers share editor state. Keep them on the UI thread, one chart per frame.
		namespace fs = std::filesystem;
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(2);
		while (std::chrono::steady_clock::now() < deadline)
		{
			std::error_code ec;
			if (scanIterator == fs::recursive_directory_iterator{})
			{
				if (nextSearchPath >= searchPaths.size())
					break;
				const auto& root = searchPaths[nextSearchPath++];
				scanIterator = fs::recursive_directory_iterator(fs::u8path(root), fs::directory_options::skip_permission_denied, ec);
				continue;
			}

			const auto entry = *scanIterator;
			scanIterator.increment(ec);
			if (!entry.is_regular_file(ec))
				continue;
			const auto path = entry.path().u8string();
			const auto* format = findScoreFormat(ScoreSerializeController::toSerializeFormat(path));
			if (!format || !format->native || !scannedPaths.insert(IO::File::normalizedPath(path)).second)
				continue;

			auto recent = std::find_if(recentItems.begin(), recentItems.end(), [&](const auto& item) {
				return item->filepath == path;
			});
			localItems.push_back(recent == recentItems.end() ? queueItem(path, false) : *recent);
		}

		while (!pendingRecent.empty() || !pendingLocal.empty())
		{
			auto& pendingInfo = pendingRecent.empty() ? pendingLocal : pendingRecent;
			auto item = pendingInfo.front().lock();
			pendingInfo.pop_front();
			if (item)
			{
				loadItemInfo(item);
				break;
			}
		}
	}

bool ChartGalleryWindow::addSearchPath(const std::string& path)
	{
		pathInputError.clear();

		if (path.empty())
			return false;

		std::filesystem::path folderPath = IO::mbToWideStr(path);
		std::error_code errorCode{};
		if (!std::filesystem::exists(folderPath, errorCode) || !std::filesystem::is_directory(folderPath, errorCode)) {
			pathInputError = getString("gallery_invalid_search_path");
			return false;
		}

		if (std::find(searchPaths.begin(), searchPaths.end(), path) == searchPaths.end()) {
			searchPaths.push_back(path);
			saveGalleryData();
		}

		scanSearchPaths();
		return true;
	}

void ChartGalleryWindow::startFolderDialog()
	{
		if (folderDialogInProgress)
			return;

		std::string title = getString("gallery_browse_folder");
		void* parentWindowHandle = Application::windowState.windowHandle;
		folderDialogInProgress = true;
		folderDialogFuture = std::async(std::launch::async, [title, parentWindowHandle]() {
			IO::FileDialog fileDialog{};
			fileDialog.title = title;
			fileDialog.parentWindowHandle = parentWindowHandle;

			if (fileDialog.openFolder() == IO::FileDialogResult::OK)
				return fileDialog.outputFilename;

			return std::string{};
		});
	}

void ChartGalleryWindow::pollFolderDialog()
	{
		if (!folderDialogInProgress || !folderDialogFuture.valid())
			return;

		if (folderDialogFuture.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
			return;

		std::string selectedPath = folderDialogFuture.get();
		folderDialogInProgress = false;

		if (!selectedPath.empty())
			addSearchPath(selectedPath);
	}
}
