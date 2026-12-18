#pragma once
#include "Sound.h"
#include <unordered_map>
#include <vector>
#include <array>
#include <memory>

namespace Audio
{
	class AudioManager
	{
	  private:
		MikuMikuWorld::Result bindMusicBuffer();
		ma_engine engine;
		ma_sound music;
		ma_sound_group musicGroup;
		ma_sound_group soundEffectsGroup;
		std::array<SoundEffectProfile, soundEffectsProfileCount> sounds;

		// Offset from chart time in seconds
		float musicOffset{ 0.0f };

		float masterVolume{ 1.0f };
		float musicVolume{ 1.0f };
		float soundEffectsVolume{ 1.0f };

		float playbackSpeed{ 1.0f };
		size_t soundEffectsProfileIndex{ 0 };

		float lastPlaybackTime{};

	  public:
		SoundBuffer musicBuffer;
		std::vector<SoundInstance> debugSounds;

		void initializeAudioEngine();
		void uninitializeAudioEngine();
		void syncAudioEngineTimer();
		void startEngine();
		void stopEngine();
		bool isEngineStarted() const;

		uint32_t getDeviceSampleRate() const;
		uint32_t getDeviceChannelCount() const;
		float getDeviceLatency() const;
		float getAudioEngineAbsoluteTime() const;

		void loadSoundEffects();
		MikuMikuWorld::Result loadMusic(const std::string& filename);
		MikuMikuWorld::Result loadMusicFromSamples(const std::string& name, ma_uint32 sampleRate,
		                                           ma_uint32 channelCount, ma_uint64 frameCount,
		                                           SoundBuffer::Samples samples);

		void setMasterVolume(float volume);
		float getMasterVolume() const;

		void setMusicVolume(float volume);
		float getMusicVolume() const;

		void setSoundEffectsVolume(float volume);
		float getSoundEffectsVolume() const;

		void setPlaybackSpeed(float speed, float currentTime);
		float getPlaybackSpeed() const;

		void playMusic(float currentTime);
		void stopMusic();
		void seekMusic(float time);
		void setMusicOffset(float currentTime, float offset);
		float getMusicPosition();
		float getMusicLength();
		float getMusicOffset() const;
		float getMusicEndTime();
		bool isMusicInitialized() const;
		bool isMusicAtEnd() const;
		void disposeMusic();

		void playOneShotSound(std::string_view name);
		void playOneShotSound(std::string_view name, size_t profile);
		void playSoundEffect(std::string_view name, float start, float end, float currentTime);
		void stopSoundEffects(bool all);
		bool isSoundPlaying(std::string_view name) const;

		size_t getSoundEffectsProfileIndex() const;
		void setSoundEffectsProfileIndex(size_t index);

		float getLastPlaybackTime() const;
		void setLastPlaybackTime(float time);

		using SoundPoolPair = std::pair<std::string_view, std::unique_ptr<SoundPool>>;
	};
}
