#include "File.h"
#include "IO.h"
#include <Windows.h>
#include <ShObjIdl.h>
#include <algorithm>
#include <cctype>
#include <ctime>
#include <stdio.h>
#include <iostream>
#include <stdlib.h>
#include <filesystem>
#include <chrono>
#include <sstream>

namespace IO
{
	namespace fs = std::filesystem;

	StagedFile::StagedFile(const fs::path& destination, bool preserveExtension)
	    : target(fs::absolute(destination))
	{
		GUID id{};
		wchar_t name[40]{};
		if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, name, 40))
			throw std::runtime_error("Cannot create temporary filename.");
		temporary = target.parent_path() / (std::wstring(L".mmw-") + name + L".tmp");
		if (preserveExtension)
			temporary += target.extension();
		HANDLE handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
		                            FILE_ATTRIBUTE_NORMAL, nullptr);
		if (handle == INVALID_HANDLE_VALUE)
			throw fs::filesystem_error("Cannot create temporary file", target,
			                           std::error_code(GetLastError(), std::system_category()));
		CloseHandle(handle);
	}

	StagedFile::~StagedFile()
	{
		if (!temporary.empty())
			DeleteFileW(temporary.c_str());
	}

	void StagedFile::commit(bool overwrite)
	{
		const DWORD flags = MOVEFILE_WRITE_THROUGH | (overwrite ? MOVEFILE_REPLACE_EXISTING : 0);
		if (!MoveFileExW(temporary.c_str(), target.c_str(), flags))
			throw fs::filesystem_error("Cannot install completed file", target,
			                           std::error_code(GetLastError(), std::system_category()));
		temporary.clear();
	}

	void StagedFile::commitWith(StagedFile& companion, bool replaceCompanion)
	{
		// Publish the audio first. If the chart cannot be installed, restore its old audio.
		std::unique_ptr<StagedFile> backup;
		if (replaceCompanion && fs::exists(companion.target))
		{
			backup = std::make_unique<StagedFile>(companion.target);
			fs::copy_file(companion.target, backup->path(), fs::copy_options::overwrite_existing);
		}
		companion.commit(backup != nullptr);
		try
		{
			commit();
		}
		catch (...)
		{
			if (backup)
			{
				try
				{
					backup->commit();
				}
				catch (...)
				{
					auto recovery = std::move(backup->temporary);
					backup->temporary.clear();
					throw std::runtime_error("Could not restore previous audio. Backup: " + recovery.u8string());
				}
			}
			else
				fs::remove(companion.target);
			throw;
		}
	}

	void writeFile(const fs::path& path, const std::function<void(std::ostream&)>& write,
	               bool binary, bool overwrite)
	{
		StagedFile file(path);
		std::ofstream stream;
		stream.exceptions(std::ios::badbit | std::ios::failbit);
		stream.open(file.path(), binary ? std::ios::binary : std::ios::out);
		write(stream);
		stream.flush();
		stream.close();
		file.commit(overwrite);
	}

	FileDialogFilter mmwsFilter{ "Any MikuMikuWorld Score", "*.mchmmws;*.unchmmws;*.ccmmws;*.mmws" };
	FileDialogFilter mchMmwsFilter{ "Monchi MikuMikuWorld Score", "*.mchmmws" };
	FileDialogFilter ucMmwsFilter{ "UntitledCharts MikuMikuWorld Score", "*.unchmmws" };
	FileDialogFilter ccMmwsFilter{ "Chart Cyanvas MikuMikuWorld Score", "*.ccmmws" };
	FileDialogFilter legacyMmwsFilter{ "MikuMikuWorld Score", "*.mmws" };
	FileDialogFilter susFilter{ "Sliding Universal Score", "*.sus" };
	FileDialogFilter uscFilter{ "Universal Sekai Chart", "*.usc" };
	FileDialogFilter lvlDatFilter{ "Sonolus Level Data", "*.json.gz;*.json" };
	FileDialogFilter imageFilter{ "Image Files", "*.jpg;*.jpeg;*.png" };
	FileDialogFilter audioFilter{ "Audio Files", "*.mp3;*.wav;*.flac;*.ogg" };
	FileDialogFilter presetFilter{ "Notes Preset", "*.json" };
	FileDialogFilter allFilter{ "All Files", "*.*" };

	File::File(const std::string& filename, FileMode mode)
	{
		stream = std::make_unique<std::fstream>();
		open(filename, mode);
	}

	File::File(const std::wstring& filename, FileMode mode)
	{
		stream = std::make_unique<std::fstream>();
		open(filename, mode);
	}

	File::~File()
	{
		if (stream->is_open())
			stream->close();
	}

	int File::getStreamMode(FileMode mode) const
	{
		switch (mode)
		{
		case FileMode::Read:
			return std::fstream::in;
		case FileMode::ReadBinary:
			return std::fstream::in | std::fstream::binary;
		default:
			return 0;
		}
	}

	void File::open(const std::string& filename, FileMode mode)
	{
		openFilename = filename;
		open(IO::mbToWideStr(filename), mode);
	}

	void File::open(const std::wstring& filename, FileMode mode)
	{
		openFilenameW = filename;
		stream->open(filename, getStreamMode(mode));
	}

	void File::close()
	{
		openFilename.clear();
		openFilenameW.clear();
		stream->close();
	}

	void File::requireOpen() const
	{
		if (!stream->is_open())
			throw std::runtime_error("Cannot open file for reading.");
		stream->exceptions(std::ios::badbit);
	}

	std::vector<uint8_t> File::readAllBytes()
	{
		if (!stream->is_open())
			return {};

		stream->seekg(0, std::ios_base::end);
		const std::streamoff length = stream->tellg();
		if (length < 0)
			throw std::runtime_error("Cannot determine file size.");
		stream->seekg(0, std::ios_base::beg);

		std::vector<uint8_t> bytes;
		bytes.resize(length);
		if (length && !stream->read(reinterpret_cast<char*>(bytes.data()), length))
			throw std::runtime_error("Incomplete file read.");

		return bytes;
	}

	std::string File::readLine()
	{
		if (!stream->is_open())
			return {};

		std::string line{};
		std::getline(*stream, line);
		return line;
	}

	std::vector<std::string> File::readAllLines()
	{
		if (!stream->is_open())
			return {};

		std::vector<std::string> lines;
		for (std::string line; std::getline(*stream, line);)
			lines.push_back(std::move(line));
		if (!stream->eof() || stream->bad())
			throw std::runtime_error("Failed to read file.");

		return lines;
	}

	std::string File::readAllText()
	{
		if (!stream->is_open())
			return {};

		std::string text;
		char buffer[8192];
		while (stream->read(buffer, sizeof(buffer)) || stream->gcount())
			text.append(buffer, static_cast<size_t>(stream->gcount()));
		if (!stream->eof() || stream->bad())
			throw std::runtime_error("Failed to read file.");
		return text;
	}

	bool File::isEndofFile() const
	{
		return stream->is_open() ? stream->eof() : true;
	}

	std::string File::getFilename(const std::string& filename)
	{
		size_t start = filename.find_last_of("\\/");
		return filename.substr(start + 1, filename.size() - (start + 1));
	}

	std::string File::getFileExtension(const std::string& filename)
	{
		size_t end = filename.find_last_of(".");
		if (end == std::string::npos)
			return "";

		return filename.substr(end);
	}

	std::string File::getFilenameWithoutExtension(const std::string& filename)
	{
		std::string str = getFilename(filename);
		size_t end = str.find_last_of(".");

		return str.substr(0, end);
	}

	std::string File::getFilepath(const std::string& filename)
	{
		size_t start = 0;
		size_t end = filename.find_last_of("\\/");

		return filename.substr(start, end - start + 1);
	}

	std::string File::normalizedPath(const std::string& entry)
	{
		if (entry.empty())
			return {};
		const auto path = std::filesystem::u8path(entry);
		std::error_code ec;
		const auto absolute = std::filesystem::absolute(path, ec);
		std::string normalizedEntry = (ec ? path : absolute).lexically_normal().u8string();
		std::replace(normalizedEntry.begin(), normalizedEntry.end(), '\\', '/');
		std::transform(normalizedEntry.begin(), normalizedEntry.end(), normalizedEntry.begin(),
		               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

		return normalizedEntry;
	}

	bool File::sameFile(const std::string& left, const std::string& right)
	{
		if (left.empty() || right.empty())
			return false;
		if (normalizedPath(left) == normalizedPath(right))
			return true;
		std::error_code ec;
		return std::filesystem::equivalent(std::filesystem::u8path(left), std::filesystem::u8path(right), ec);
	}

	std::string File::fixPath(const std::string& path)
	{
		std::string result = path;
		int index = 0;
		while (true)
		{
			index = result.find("\\", index);
			if (index == result.npos)
				break;

			result.replace(index, 1, "/");
			index += 1;
		}

		return result;
	}

	bool File::exists(const std::string& path)
	{
		std::wstring wPath = mbToWideStr(path);
		return std::filesystem::exists(wPath);
	}

	bool File::exists(const std::wstring& path) { return std::filesystem::exists(path); }

	FileDialogResult FileDialog::showFileDialog(DialogType type, DialogSelectType selectType)
	{
		std::wstring wTitle = mbToWideStr(title);

		if (selectType == DialogSelectType::Folder)
		{
			outputFilename.clear();

			HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
			const bool needsCoUninitialize = SUCCEEDED(hr);
			if (FAILED(hr))
				return FileDialogResult::Error;

			IFileOpenDialog* dialog = nullptr;
			hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
			                      IID_PPV_ARGS(&dialog));
			if (FAILED(hr)) {
				if (needsCoUninitialize)
					CoUninitialize();
				return FileDialogResult::Error;
			}

			DWORD options = 0;
			if (SUCCEEDED(dialog->GetOptions(&options))) {
				dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
			}

			if (!wTitle.empty())
				dialog->SetTitle(wTitle.c_str());

			hr = dialog->Show(reinterpret_cast<HWND>(parentWindowHandle));
			if (FAILED(hr)) {
				dialog->Release();
				if (needsCoUninitialize)
					CoUninitialize();
				return hr == HRESULT_FROM_WIN32(ERROR_CANCELLED) ? FileDialogResult::Cancel : FileDialogResult::Error;
			}

			IShellItem* item = nullptr;
			hr = dialog->GetResult(&item);
			if (SUCCEEDED(hr)) {
				PWSTR folderPath = nullptr;
				hr = item->GetDisplayName(SIGDN_FILESYSPATH, &folderPath);
				if (SUCCEEDED(hr) && folderPath) {
					outputFilename = wideStringToMb(folderPath);
					CoTaskMemFree(folderPath);
				}
				item->Release();
			}

			dialog->Release();
			if (needsCoUninitialize)
				CoUninitialize();

			if (FAILED(hr))
				return FileDialogResult::Error;

			return outputFilename.empty() ? FileDialogResult::Cancel : FileDialogResult::OK;
		}

		OPENFILENAMEW ofn;
		memset(&ofn, 0, sizeof(ofn));
		ofn.lStructSize = sizeof(ofn);
		ofn.hwndOwner = reinterpret_cast<HWND>(parentWindowHandle);
		ofn.lpstrTitle = wTitle.c_str();
		ofn.nFilterIndex = filterIndex + 1;
		ofn.nFileOffset = 0;
		ofn.nMaxFile = MAX_PATH;
		ofn.Flags = OFN_LONGNAMES | OFN_EXPLORER | OFN_ENABLESIZING | OFN_OVERWRITEPROMPT |
		            OFN_HIDEREADONLY | OFN_PATHMUSTEXIST;

		std::wstring wDefaultExtension = mbToWideStr(defaultExtension);
		ofn.lpstrDefExt = wDefaultExtension.c_str();

		std::vector<std::wstring> ofnFilters;
		ofnFilters.reserve(filters.size());

		/*
		    since '\0' terminates the string,
		    we'll do a C# by using ' | ' then replacing it with '\0' when constructing the final
		   wide string
		*/
		std::string filtersCombined;
		for (const auto& filter : filters)
		{
			filtersCombined.append(filter.filterName)
			    .append(" (")
			    .append(filter.filterType)
			    .append(")|")
			    .append(filter.filterType)
			    .append("|");
		}

		std::wstring wFiltersCombined = mbToWideStr(filtersCombined);
		std::replace(wFiltersCombined.begin(), wFiltersCombined.end(), '|', '\0');
		ofn.lpstrFilter = wFiltersCombined.c_str();

		std::wstring wInputFilename = mbToWideStr(inputFilename);
		wchar_t ofnFilename[1024]{ 0 };

		// suppress return value not used warning
#pragma warning(suppress : 6031)
		lstrcpynW(ofnFilename, wInputFilename.c_str(), 1024);
		ofn.lpstrFile = ofnFilename;

		if (type == DialogType::Save)
		{
			ofn.Flags |= OFN_HIDEREADONLY;
			if (GetSaveFileNameW(&ofn))
			{
				outputFilename = wideStringToMb(ofn.lpstrFile);
				filterIndex = ofn.nFilterIndex ? ofn.nFilterIndex - 1 : 0;
			}
			else
			{
				// user canceled
				return FileDialogResult::Cancel;
			}
		}
		else if (GetOpenFileNameW(&ofn))
		{
			outputFilename = wideStringToMb(ofn.lpstrFile);
			filterIndex = ofn.nFilterIndex ? ofn.nFilterIndex - 1 : 0;
		}
		else
		{
			return FileDialogResult::Cancel;
		}

		return outputFilename.empty() ? FileDialogResult::Cancel : FileDialogResult::OK;
	}

	FileDialogResult FileDialog::openFile()
	{
		return showFileDialog(DialogType::Open, DialogSelectType::File);
	}

	FileDialogResult FileDialog::openFolder()
	{
		return showFileDialog(DialogType::Open, DialogSelectType::Folder);
	}

	FileDialogResult FileDialog::saveFile()
	{
		return showFileDialog(DialogType::Save, DialogSelectType::File);
	}
}
