#include "../../AudioTrackUtils.h"
#include "../../Application.h"
#include "../../File.h"
#include "../../IO.h"
#include <filesystem>
#include <fstream>
#include <vector>

#define NOMINMAX
#include <Windows.h>

namespace MikuMikuWorld::AudioTrackUtils
{
	namespace fs = std::filesystem;

	namespace
	{
		void writeU16(std::ofstream& stream, uint16_t value)
		{
			stream.write(reinterpret_cast<const char*>(&value), sizeof(value));
		}

		void writeU32(std::ofstream& stream, uint32_t value)
		{
			stream.write(reinterpret_cast<const char*>(&value), sizeof(value));
		}

		std::string quoteArgument(const std::string& value)
		{
			std::string quoted = "\"";
			for (char c : value)
			{
				if (c == '"')
					quoted += "\\\"";
				else
					quoted += c;
			}
			quoted += "\"";
			return quoted;
		}

		std::string findFfmpeg()
		{
			const std::string appDir = Application::getAppDir();
			const std::vector<std::string> bundledCandidates{
				appDir + "ffmpeg.exe",
				appDir + "tools\\ffmpeg.exe",
				appDir + "res\\tools\\ffmpeg.exe",
				appDir + "..\\Depends\\ffmpeg\\bin\\ffmpeg.exe"
			};

			for (const std::string& candidate : bundledCandidates)
			{
				if (IO::File::exists(candidate))
					return candidate;
			}

			wchar_t pathBuffer[MAX_PATH]{};
			if (SearchPathW(nullptr, L"ffmpeg.exe", nullptr, MAX_PATH, pathBuffer, nullptr) > 0)
				return IO::wideStringToMb(std::wstring(pathBuffer));

			return {};
		}

		Result runProcess(const std::string& commandLine)
		{
			std::wstring commandLineW = IO::mbToWideStr(commandLine);
			STARTUPINFOW startupInfo{};
			startupInfo.cb = sizeof(startupInfo);
			PROCESS_INFORMATION processInfo{};

			if (!CreateProcessW(nullptr, commandLineW.data(), nullptr, nullptr, FALSE,
			                    CREATE_NO_WINDOW, nullptr, nullptr, &startupInfo, &processInfo))
			{
				return Result(ResultStatus::Error, "Failed to start ffmpeg process");
			}

			WaitForSingleObject(processInfo.hProcess, INFINITE);
			DWORD exitCode = 1;
			GetExitCodeProcess(processInfo.hProcess, &exitCode);
			CloseHandle(processInfo.hThread);
			CloseHandle(processInfo.hProcess);

			if (exitCode != 0)
				return Result(ResultStatus::Error,
				              IO::formatString("ffmpeg exited with code %lu", exitCode));

			return Result::Ok();
		}

		Result writeTempWav(const Audio::SoundBuffer& buffer, const fs::path& filename)
		{
			if (!buffer.isValid())
				return Result(ResultStatus::Error, "Invalid audio buffer");

			std::ofstream stream(filename, std::ios::binary);
			if (!stream.is_open())
				return Result(ResultStatus::Error,
				              IO::formatString("Failed to write temporary wav file: %s",
				                               IO::wideStringToMb(filename.wstring()).c_str()));

			stream.exceptions(std::ios::failbit | std::ios::badbit);
			const uint16_t bitsPerSample = 16;
			const uint16_t blockAlign = static_cast<uint16_t>(buffer.channelCount * bitsPerSample / 8);
			const uint32_t byteRate = buffer.sampleRate * blockAlign;
			if (!buffer.channelCount ||
			    buffer.frameCount > (UINT32_MAX - 36) / sizeof(int16_t) / buffer.channelCount)
				return Result(ResultStatus::Error, "Edited audio exceeds the WAV file size limit.");
			const auto dataSize = static_cast<uint32_t>(buffer.frameCount * blockAlign);

			stream.write("RIFF", 4);
			writeU32(stream, 36 + dataSize);
			stream.write("WAVE", 4);
			stream.write("fmt ", 4);
			writeU32(stream, 16);
			writeU16(stream, 1);
			writeU16(stream, static_cast<uint16_t>(buffer.channelCount));
			writeU32(stream, buffer.sampleRate);
			writeU32(stream, byteRate);
			writeU16(stream, blockAlign);
			writeU16(stream, bitsPerSample);
			stream.write("data", 4);
			writeU32(stream, dataSize);
			stream.write(reinterpret_cast<const char*>(buffer.samples.get()), dataSize);
			stream.close();
			return Result::Ok();
		}

		std::string pathToUtf8(const fs::path& path)
		{
			return IO::wideStringToMb(path.wstring());
		}

		fs::path makeEditedAudioPath(const std::string& sourceFile,
		                             const fs::path& outputDirectory)
		{
			std::wstring sourceName = L"bgm";
			std::wstring extension = L".wav";
			if (!sourceFile.empty())
			{
				const fs::path sourcePath(IO::mbToWideStr(sourceFile));
				if (!sourcePath.stem().wstring().empty())
					sourceName = sourcePath.stem().wstring();
				if (!sourcePath.extension().wstring().empty())
					extension = sourcePath.extension().wstring();
			}

			return outputDirectory / (sourceName + L"_edited" + extension);
		}
	}

	std::string editedAudioFilename(const Score& score, const std::string& chartFilename)
	{
		std::string sourceFile = score.metadata.musicFile;
		for (const AudioClip& clip : score.audioTrack.clips)
		{
			if (!clip.sourceFile.empty())
			{
				sourceFile = clip.sourceFile;
				break;
			}
		}

		const auto chart = fs::absolute(fs::u8path(chartFilename));
		const auto audio = makeEditedAudioPath(sourceFile, chart.parent_path());
		auto protectSource = [&](const std::string& file) {
			if (file.empty())
				return;
			const auto source = fs::u8path(file);
			if (fs::exists(source) && ((fs::exists(audio) && fs::equivalent(source, audio)) ||
			                           (fs::exists(chart) && fs::equivalent(source, chart))))
				throw std::runtime_error("Export would overwrite an audio source: " + file);
		};
		protectSource(score.metadata.musicFile);
		for (const auto& clip : score.audioTrack.clips)
			protectSource(clip.sourceFile);
		return pathToUtf8(audio);
	}

	Result exportEditedAudio(const Score& score, const std::string& outputFilename)
	{
		RenderedAudio rendered;
		Result renderResult = renderToBuffer(score, score.metadata.musicFile, rendered, true);
		if (!renderResult.isOk())
			return renderResult;
		IO::StagedFile wav(fs::temp_directory_path() / "edited.wav", true);
		Result wavResult = writeTempWav(rendered.buffer, wav.path());
		if (!wavResult.isOk())
			return wavResult;

		const std::string ffmpeg = findFfmpeg();
		if (ffmpeg.empty())
			return Result(ResultStatus::Error,
			              "ffmpeg.exe was not found. Place it next to the application or in tools.");

		const std::string command = quoteArgument(ffmpeg) + " -y -hide_banner -loglevel error -i " +
		                            quoteArgument(pathToUtf8(wav.path())) + " " +
		                            quoteArgument(outputFilename);
		Result ffmpegResult = runProcess(command);
		if (ffmpegResult.isOk() && fs::file_size(fs::u8path(outputFilename)) == 0)
			return Result(ResultStatus::Error, "The encoded audio is empty.");
		return ffmpegResult;
	}
}
