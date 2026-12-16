#include "../IO.h"
#include "../File.h"
#include "../MathUtils.h"
#include "../Stopwatch.h"

#define MINIAUDIO_IMPLEMENTATION
#include "Sound.h"
#include <algorithm>
#include <cstdlib>
#include <climits>

namespace Audio
{
	namespace mmw = MikuMikuWorld;

	mmw::Result SoundBuffer::initialize(const std::string& name, ma_uint32 sampleRate,
	                                    ma_uint32 channelCount, ma_uint64 frameCount, Samples samples)
	{
		if (!samples || !sampleRate || !channelCount || !frameCount)
			return mmw::Result(mmw::ResultStatus::Error, "Invalid or empty audio buffer");
		if (isValid())
			dispose();
		auto config = ma_audio_buffer_config_init(ma_format_s16, channelCount, frameCount,
		                                         samples.get(), nullptr);
		config.sampleRate = sampleRate;
		if (ma_audio_buffer_init(&config, &buffer) != MA_SUCCESS)
			return mmw::Result(mmw::ResultStatus::Error, "Cannot initialize audio buffer");
		this->name = name;
		this->sampleFormat = ma_format_s16;
		this->channelCount = channelCount;
		this->frameCount = frameCount;
		this->sampleRate = sampleRate;
		this->samples = std::move(samples);
		this->effectiveSampleRate = sampleRate;
		return mmw::Result::Ok();
	}

	void SoundBuffer::dispose()
	{
		name.clear();
		if (sampleFormat != ma_format_unknown)
			ma_audio_buffer_uninit(&buffer);
		samples.reset();

		sampleFormat = ma_format_unknown;
		sampleRate = 0;
		channelCount = 0;
		frameCount = 0;
		effectiveSampleRate = 0;
	}

	double audioDurationSeconds(const std::string& filename)
	{
		// Ask the decoder for a frame count without allocating a song-sized PCM buffer.
		const auto path = IO::mbToWideStr(filename);
		if (_wcsicmp(std::filesystem::path(path).extension().c_str(), L".ogg") == 0)
		{
			// Vorbis needs a seekable stream to read the final granule position.
			std::unique_ptr<FILE, decltype(&fclose)> file(_wfopen(path.c_str(), L"rb"), &fclose);
			if (!file)
				return 0;
			auto* vorbis = stb_vorbis_open_file(file.get(), false, nullptr, nullptr);
			if (!vorbis)
				return 0;
			const auto frames = stb_vorbis_stream_length_in_samples(vorbis);
			const auto rate = stb_vorbis_get_info(vorbis).sample_rate;
			stb_vorbis_close(vorbis);
			return rate ? static_cast<double>(frames) / rate : 0;
		}

		ma_decoder decoder{};
		if (ma_decoder_init_file_w(path.c_str(), nullptr, &decoder) != MA_SUCCESS)
			return 0;
		ma_uint64 frames{};
		const auto result = ma_decoder_get_length_in_pcm_frames(&decoder, &frames);
		const auto rate = decoder.outputSampleRate;
		ma_decoder_uninit(&decoder);
		return result == MA_SUCCESS && rate ? static_cast<double>(frames) / rate : 0;
	}

	mmw::Result decodeAudioFile(std::string filename, SoundBuffer& sound)
	{
		if (!IO::File::exists(filename))
			return mmw::Result(mmw::ResultStatus::Error, "File not found");

		std::string fileExtension = IO::File::getFileExtension(filename);
		std::transform(fileExtension.begin(), fileExtension.end(), fileExtension.begin(),
		               ::tolower);

		if (!isSupportedFileFormat(fileExtension))
			return mmw::Result(mmw::ResultStatus::Error, "Unsupported file format");

		std::string nameWithoutExtension = IO::File::getFilenameWithoutExtension(filename);

		std::vector<uint8_t> bytes;
		try
		{
			IO::File f(filename, IO::FileMode::ReadBinary);
			f.requireOpen();
			bytes = f.readAllBytes();
		}
		catch (const std::exception& err)
		{
			return mmw::Result(mmw::ResultStatus::Error, err.what());
		}
		if (bytes.empty())
			return mmw::Result(mmw::ResultStatus::Error, "Empty audio file");

		if (fileExtension == ".mp3")
		{
			ma_dr_mp3_config mp3Config{};
			uint64_t frameCount{};
			int16_t* samples = ma_dr_mp3_open_memory_and_read_pcm_frames_s16(
			    bytes.data(), bytes.size(), &mp3Config, &frameCount, nullptr);
			if (samples == nullptr)
				return mmw::Result(mmw::ResultStatus::Error, "Failed to decode mp3");

			return sound.initialize(nameWithoutExtension, mp3Config.sampleRate, mp3Config.channels,
			                        frameCount, { samples, [](int16_t* p) { ma_dr_mp3_free(p, nullptr); } });
		}
		else if (fileExtension == ".wav")
		{
			uint32_t channels{};
			uint32_t sampleRate{};
			uint64_t frameCount{};
			int16_t* samples = ma_dr_wav_open_memory_and_read_pcm_frames_s16(
			    bytes.data(), bytes.size(), &channels, &sampleRate, &frameCount, nullptr);
			if (samples == nullptr)
				return mmw::Result(mmw::ResultStatus::Error, "Failed to decode wav");

			return sound.initialize(nameWithoutExtension, sampleRate, channels, frameCount,
			                        { samples, [](int16_t* p) { ma_dr_wav_free(p, nullptr); } });
		}
		else if (fileExtension == ".flac")
		{
			uint32_t channels{};
			uint32_t sampleRate{};
			uint64_t frameCount{};
			int16_t* samples = ma_dr_flac_open_memory_and_read_pcm_frames_s16(
			    bytes.data(), bytes.size(), &channels, &sampleRate, &frameCount, nullptr);
			if (samples == nullptr)
				return mmw::Result(mmw::ResultStatus::Error, "Failed to decode flac");

			return sound.initialize(nameWithoutExtension, sampleRate, channels, frameCount,
			                        { samples, [](int16_t* p) { ma_dr_flac_free(p, nullptr); } });
		}
		else if (fileExtension == ".ogg")
		{
			int32_t channels{};
			int32_t sampleRate{};
			if (bytes.size() > INT_MAX)
				return mmw::Result(mmw::ResultStatus::Error, "Ogg file too large");
			int16_t* samples = nullptr;
			int32_t frameCount = stb_vorbis_decode_memory(bytes.data(), bytes.size(), &channels,
			                                              &sampleRate, &samples);
			Audio::SoundBuffer::Samples decoded{ samples, [](int16_t* p) { std::free(p); } };
			if (!decoded || frameCount <= 0 || channels <= 0 || sampleRate <= 0)
				return mmw::Result(mmw::ResultStatus::Error, "Failed to decode ogg vorbis");

			return sound.initialize(nameWithoutExtension, sampleRate, channels, frameCount,
			                        std::move(decoded));
		}

		// Getting here should mean an unsupported file format
		return mmw::Result(mmw::ResultStatus::Error, "Unsupported file format");
	}

	bool isSupportedFileFormat(const std::string_view& fileExtension)
	{
		return std::find(supportedFileFormats.begin(), supportedFileFormats.end(), fileExtension) !=
		       supportedFileFormats.end();
	}

	ma_uint64 SoundPool::getDurationInFrames() const
	{
		ma_uint64 length{};
		ma_data_source_get_length_in_pcm_frames(pool[0].source.pDataSource, &length);

		return length;
	}

	float SoundPool::getDurationInSeconds() const
	{
		float length{};
		ma_data_source_get_length_in_seconds(pool[0].source.pDataSource, &length);

		return length;
	}

	void SoundPool::setLoopTime(ma_uint64 startFrames, ma_uint64 endFrames)
	{
		for (auto& instance : pool)
			ma_data_source_set_loop_point_in_pcm_frames(instance.source.pDataSource, startFrames,
			                                            endFrames);
	}

	bool SoundPool::isLooping() const { return flags & SoundFlags::LOOP; }

	void SoundPool::setVolume(float volume)
	{
		for (auto& instance : pool)
			ma_sound_set_volume(&instance.source, volume);
	}

	float SoundPool::getVolume() const { return ma_sound_get_volume(&pool[0].source); }

	void SoundPool::initialize(const std::string& path, ma_engine* engine, ma_sound_group* group,
	                           SoundFlags flags)
	{
		std::wstring wPath = IO::mbToWideStr(path);
		for (int i = 0; i < pool.size(); i++)
		{
			ma_result result = ma_sound_init_from_file_w(
			    engine, wPath.c_str(), maSoundFlagsDecodeAsync, group, NULL, &pool[i].source);
			if (flags & SoundFlags::LOOP)
				ma_sound_set_looping(&pool[i].source, true);
		}

		this->flags = flags;
		currentIndex = 0;
	}

	void SoundPool::initialize(const std::string& name, const std::string& path, ma_engine* engine,
	                           ma_sound_group* group, SoundFlags flags)
	{
		this->name = name;
		initialize(path, engine, group, flags);
	}

	void SoundPool::initialize(SoundBuffer& sound, ma_engine* engine, ma_sound_group* group,
	                           SoundFlags flags)
	{
		for (int i = 0; i < pool.size(); i++)
		{
			ma_result result = ma_sound_init_from_data_source(
			    engine, &sound.buffer, maSoundFlagsDefault, group, &pool[i].source);
			if (flags & SoundFlags::LOOP)
				ma_sound_set_looping(&pool[i].source, true);
		}

		this->flags = flags;
		currentIndex = 0;
	}

	void SoundPool::dispose()
	{
		for (auto& instance : pool)
			ma_sound_uninit(&instance.source);
	}

	void SoundPool::extendInstanceDuration(SoundInstance& instance, float newEndTime)
	{
		ma_sound_set_stop_time_in_milliseconds(&instance.source, newEndTime * 1000);
		instance.lastEndTime = newEndTime;
	}

	void SoundPool::play(float start, float end)
	{
		SoundInstance& instance = pool[currentIndex];

		instance.seek(0);
		ma_sound_set_start_time_in_milliseconds(&instance.source, start * 1000);

		if (end > -1)
			ma_sound_set_stop_time_in_milliseconds(&instance.source, end * 1000);

		instance.play();
		instance.lastStartTime = start;
		instance.lastEndTime = end;

		if ((flags & SoundFlags::EXTENDABLE) == 0)
			currentIndex = ++currentIndex % pool.size();
	}

	void SoundPool::stopAll()
	{
		for (auto& instance : pool)
		{
			instance.stop();
			instance.lastStartTime = 0;
			instance.lastEndTime = 0;
		}
	}

	bool SoundPool::isPlaying(const SoundInstance& soundInstance) const
	{
		return soundInstance.isPlaying();
	}

	bool SoundPool::isAnyPlaying() const
	{
		return std::any_of(pool.begin(), pool.end(),
		                   [this](const SoundInstance& a) { return isPlaying(a); });
	}
}
