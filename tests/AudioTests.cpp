#include "AudioTrackUtils.h"
#include "Application.h"
#include "File.h"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace MikuMikuWorld;
using namespace MikuMikuWorld::AudioTrackUtils;

namespace MikuMikuWorld
{
	ApplicationConfiguration::ApplicationConfiguration() {}
	ApplicationConfiguration config;
}

ImU32 ImGui::ColorConvertFloat4ToU32(const ImVec4&) { return 0; }

const std::string& Application::getAppDir()
{
	static const std::string path = "../../Depends/ffmpeg/bin/";
	return path;
}

static void makeWav(const fs::path& file, ma_uint32 rate)
{
	auto config = ma_encoder_config_init(ma_encoding_format_wav, ma_format_s16, 1, rate);
	ma_encoder encoder{};
	assert(ma_encoder_init_file(file.string().c_str(), &config, &encoder) == MA_SUCCESS);
	int16_t samples[480]{ 100, 200, 300 };
	ma_uint64 written = 0;
	assert(ma_encoder_write_pcm_frames(&encoder, samples, 480, &written) == MA_SUCCESS);
	assert(written == 480);
	ma_encoder_uninit(&encoder);
}

static void checkDecode(const fs::path& path)
{
	const auto seconds = Audio::audioDurationSeconds(path.u8string());
	assert(seconds > 0);
	Audio::SoundBuffer buffer;
	for (int i = 0; i < 8; ++i)
	{
		assert(Audio::decodeAudioFile(path.u8string(), buffer).isOk());
		assert(buffer.isValid());
		assert(std::abs(seconds - static_cast<double>(buffer.frameCount) / buffer.sampleRate) < 0.001);
		buffer.dispose();
		assert(!buffer.isValid());
	}
}

static void checkExport(const fs::path& dir, Score score)
{
	const auto chart = dir / L"譜面.json.gz";
	const auto audio = fs::u8path(editedAudioFilename(score, chart.u8string()));
	assert(audio.parent_path() == fs::absolute(dir) && audio.filename() == "source_edited.wav");
	std::ofstream(audio) << "original";
	score.audioTrack.clips.back().sourceFile = audio.u8string();
	bool rejected = false;
	try { editedAudioFilename(score, chart.u8string()); }
	catch (const std::exception&) { rejected = true; }
	assert(rejected && fs::file_size(audio) == 8);
	score.audioTrack.clips.pop_back();

	if (fs::exists(Application::getAppDir() + "ffmpeg.exe"))
	{
		IO::StagedFile edited(audio, true);
		assert(exportEditedAudio(score, edited.path().u8string()).isOk());
		assert(fs::file_size(audio) == 8);
		edited.commit();
		checkDecode(audio);
	}
	assert(fs::remove(audio));
}

int main(int argc, char** argv)
{
	const fs::path dir = "audio-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
	assert(fs::create_directory(dir));
	const auto wav = dir / "source.wav";
	const auto other = dir / "other.wav";
	makeWav(wav, 48000);
	makeWav(other, 44100);
	checkDecode(wav);
	checkDecode("../../MikuMikuWorld/res/sound/damage.mp3");
	for (int i = 1; i < argc; ++i)
		checkDecode(argv[i]);

	for (const auto ext : { ".ogg", ".wav", ".flac", ".mp3" })
	{
		const auto broken = dir / (std::string("broken") + ext);
		std::ofstream(broken) << "bad audio file";
		Audio::SoundBuffer buffer;
		assert(!Audio::decodeAudioFile(broken.u8string(), buffer).isOk());
		assert(Audio::audioDurationSeconds(broken.u8string()) == 0);
		assert(!buffer.isValid());
		assert(fs::remove(broken));
	}

	Score score;
	RenderedAudio rendered;
	score.audioTrack.explicitEditorTrack = true;
	assert(renderToBuffer(score, "", rendered).isOk());
	assert(rendered.buffer.frameCount == 1 && rendered.buffer.samples[0] == 0);
	rendered.buffer.dispose();

	AudioClip clip;
	clip.sourceFile = wav.u8string();
	clip.timelineStartMs = 125;
	score.audioTrack.clips = { clip, clip };
	checkExport(dir, score);
	assert(renderToBuffer(score, "", rendered).isOk());
	assert(rendered.timelineStartMs == 125 && rendered.buffer.frameCount == 480);
	assert(rendered.buffer.samples[0] == 200 && rendered.buffer.samples[1] == 400);
	rendered.buffer.dispose();
	score.audioTrack.clips[1].sourceFile = other.u8string();
	assert(!renderToBuffer(score, "", rendered).isOk());
	score.audioTrack.clips[1].sourceFile.clear();
	assert(!renderToBuffer(score, "", rendered).isOk());
	assert(fs::remove(other) && fs::remove(wav));
	assert(fs::is_empty(dir) && fs::remove(dir));
}
