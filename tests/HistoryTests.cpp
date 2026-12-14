// Standalone CPU test. Link HistoryManager, AudioTrackUtils, Note, Score and Tempo.
#include "AudioTrackUtils.h"
#include "ScoreEditor/Context/HistoryManager.h"
#include <cassert>

using namespace MikuMikuWorld;

int main()
{
	Score first;
	AudioTrackUtils::ensureDefaultAudioTrack(first, "music.wav", 0, 10000);
	first.metadata.musicFile = "music.wav";
	auto second = first;
	second.notes.emplace(1, Note(NoteType::Tap, 480, 2, 3));
	auto third = second;
	third.audioTrack.clips.front().gain = 0.5f;

	HistoryManager history;
	history.pushHistory("note", first, second);
	history.pushHistory("gain", second, third);
	for (int i = 0; i < 20; ++i)
	{
		auto result = history.undo();
		assert(result.notes.size() == 1);
		assert(!AudioTrackUtils::samePlaybackAudio(result.audioTrack, third.audioTrack));
		assert(AudioTrackUtils::samePlaybackAudio(result.audioTrack, first.audioTrack));
		result.notes.clear();
		assert(history.undo().notes.empty());
		assert(history.redo().notes.size() == 1);
		assert(history.redo().audioTrack.clips.front().gain == 0.5f);
	}
	history.undo();
	history.pushHistory("branch", second, first);
	assert(history.peekUndo() == "branch" && !history.hasRedo());

	auto track = first.audioTrack;
	track.clips.front().locked = true;
	assert(AudioTrackUtils::samePlaybackAudio(first.audioTrack, track));
	track.clips.front().fadeOutMs = 12;
	assert(!AudioTrackUtils::samePlaybackAudio(first.audioTrack, track));
	track.clips.clear();
	assert(!AudioTrackUtils::samePlaybackAudio(first.audioTrack, track));
	track.explicitEditorTrack = true;
	assert(!AudioTrackUtils::samePlaybackAudio(AudioTrack{}, track));
}
