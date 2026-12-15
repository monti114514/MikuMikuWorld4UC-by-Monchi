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
	assert(history.isSaved());
	history.pushHistory("note", first, second);
	assert(!history.isSaved());
	history.markSaved();
	history.pushHistory("gain", second, third);
	for (int i = 0; i < 20; ++i)
	{
		auto result = history.undo();
		assert(history.isSaved());
		assert(result.notes.size() == 1);
		assert(!AudioTrackUtils::samePlaybackAudio(result.audioTrack, third.audioTrack));
		assert(AudioTrackUtils::samePlaybackAudio(result.audioTrack, first.audioTrack));
		result.notes.clear();
		assert(history.undo().notes.empty());
		assert(history.redo().notes.size() == 1);
		assert(history.redo().audioTrack.clips.front().gain == 0.5f);
		assert(!history.isSaved());
	}
	history.markSaved();
	history.undo();
	history.pushHistory("branch", second, first);
	assert(!history.isSaved());
	assert(history.peekUndo() == "branch" && !history.hasRedo());
	history.clear();
	assert(history.isSaved());
	history.pushHistory("input", first, second, 42);
	history.pushHistory("input", second, third, 42);
	assert(history.undoCount() == 1);
	history.markSaved();
	history.pushHistory("input", third, first, 42);
	assert(history.undoCount() == 2 && !history.isSaved());
	assert(history.undo().audioTrack.clips.front().gain == 0.5f && history.isSaved());
	history.pushHistory("input", third, second, 42);
	history.finishInactiveEdit(0);
	history.pushHistory("input", second, first, 42);
	assert(history.undoCount() == 3);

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
