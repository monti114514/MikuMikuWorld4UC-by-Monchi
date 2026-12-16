#pragma once
#include <chrono>
#include <string>
#include <vector>
#include <fstream>
#include <filesystem>
#include <functional>
#include <numeric>

namespace IO
{
	// The destination stays untouched until commit. An abandoned stage is discarded.
	class StagedFile
	{
	public:
		explicit StagedFile(const std::filesystem::path& destination, bool preserveExtension = false);
		~StagedFile();
		StagedFile(const StagedFile&) = delete;
		StagedFile& operator=(const StagedFile&) = delete;
		const std::filesystem::path& path() const { return temporary; }
		void commit(bool overwrite = true);
		void commitWith(StagedFile& companion, bool replaceCompanion);

	private:
		std::filesystem::path target, temporary;
	};

	void writeFile(const std::filesystem::path& path, const std::function<void(std::ostream&)>& write,
	               bool binary = false, bool overwrite = true);

	enum class FileMode : uint8_t
	{
		Read,
		ReadBinary
	};

	class File
	{
	public:
		static std::string getFilename(const std::string& filename);
		static std::string getFileExtension(const std::string& filename);
		static std::string getFilenameWithoutExtension(const std::string& filename);
		static std::string getFilepath(const std::string& filename);
		static std::string fixPath(const std::string& path);
		static std::string normalizedPath(const std::string& entry);
		static bool sameFile(const std::string& left, const std::string& right);
		static bool exists(const std::string& path);
		static bool exists(const std::wstring& path);

		void open(const std::string& filename, FileMode mode);
		void open(const std::wstring& filename, FileMode mode);
		void close();
		void requireOpen() const;

		std::vector<uint8_t> readAllBytes();
		std::string readLine();
		std::vector<std::string> readAllLines();
		std::string readAllText();
		bool isEndofFile() const;

		std::string_view getOpenFilename() const { return openFilename; }
		std::wstring_view getOpenFilenameW() const { return openFilenameW; }

		File(const std::string& filename, FileMode mode);
		File(const std::wstring& filename, FileMode mode);
		~File();

	private:
		std::unique_ptr<std::fstream> stream{};
		std::string openFilename{};
		std::wstring openFilenameW{};

		int getStreamMode(FileMode) const;
	};

	enum class FileDialogResult : uint8_t
	{
		Error,
		Cancel,
		OK
	};

	enum class DialogType : uint8_t
	{
		Open,
		Save
	};

	enum class DialogSelectType : uint8_t
	{
		File,
		Folder
	};

	struct FileDialogFilter
	{
		std::string filterName;
		std::string filterType;
	};

	class FileDialog
	{
	  private:
		FileDialogResult showFileDialog(DialogType type, DialogSelectType selectType);

	  public:
		std::string title;
		std::vector<FileDialogFilter> filters;
		std::string inputFilename;
		std::string outputFilename;
		std::string defaultExtension;
		uint32_t filterIndex = 0;
		void* parentWindowHandle = nullptr;

		FileDialogResult openFile();
		FileDialogResult openFolder();
		FileDialogResult saveFile();
	};

	inline FileDialogFilter combineFilters(const std::string& filterName,
	                                       const std::initializer_list<FileDialogFilter>& filters)
	{
		std::string filterType;
		if (!filters.size())
			return { filterName, "*.*" };
		filterType.reserve(std::accumulate(filters.begin(), filters.end(), size_t(0),
		                                   [](size_t sz, const FileDialogFilter& filter)
		                                   { return sz + filter.filterType.size() + 1; }) -
		                   1);
		auto begin = filters.begin(), end = filters.end();
		filterType += (begin++)->filterType;
		for (; begin != end; ++begin)
			filterType.append(";").append(begin->filterType);
		return { filterName, filterType };
	}

	extern FileDialogFilter mmwsFilter;
	extern FileDialogFilter mchMmwsFilter;
	extern FileDialogFilter ucMmwsFilter;
	extern FileDialogFilter ccMmwsFilter;
	extern FileDialogFilter legacyMmwsFilter;
	extern FileDialogFilter susFilter;
	extern FileDialogFilter uscFilter;
	extern FileDialogFilter lvlDatFilter;
	extern FileDialogFilter imageFilter;
	extern FileDialogFilter audioFilter;
	extern FileDialogFilter presetFilter;
	extern FileDialogFilter allFilter;
}
