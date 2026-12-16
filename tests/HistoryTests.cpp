// Standalone CPU test. Link HistoryManager, AudioTrackUtils, Note, Score and Tempo.
#include "AudioTrackUtils.h"
#include "ScoreEditor/Context/HistoryManager.h"
#include "ScoreEditor/Context/HiSpeedEdit.h"
#include <cassert>

using namespace MikuMikuWorld;

int main()
{
	{
		HiSpeedChange a{ 1, 0, 1.0f };
		HiSpeedChange b{ 2, 480, 3.0f, 2, 1.5f, static_cast<HiSpeedEaseType>(1) };
		HiSpeedEdit edit;
		assert(!edit.changed());
		edit.hideNotes = true;
		a.hideNotes = true;
		edit.apply(b, a);
		assert(b.hideNotes && b.speed == 3.0f && b.skips == 1.5f && b.ease != a.ease);
		edit = {};
		edit.speed = true;
		a.hideNotes = false;
		edit.apply(b, a);
		assert(b.speed == 1.0f && b.hideNotes && b.skips == 1.5f && b.ease != a.ease);
		assert(b.ID == 2 && b.tick == 480 && b.layer == 2);
	}
	Score first;
	AudioTrackUtils::ensureDefaultAudioTrack(first, "music.wav", 0, 10000);
	first.metadata.musicFile = "music.wav";
	auto second = first;
	second.notes.emplace(1, Note(NoteType::Tap, 480, 2, 3));
	auto third = second;
	third.audioTrack.clips.front().gain = 0.5f;

	HistoryManager history;
	assert(history.isSaved());
	history.pushHistory("note", Score(first));
	assert(!history.isSaved());
	history.markSaved();
	history.pushHistory("gain", Score(second));
	Score current = third;
	const auto* note = &current.notes.at(1);
	for (int i = 0; i < 20; ++i)
	{
		history.undo(current);
		assert(history.isSaved() && history.peekRedo() == "gain");
		assert(current.notes.size() == 1);
		assert(!AudioTrackUtils::samePlaybackAudio(current.audioTrack, third.audioTrack));
		assert(AudioTrackUtils::samePlaybackAudio(current.audioTrack, first.audioTrack));
		history.undo(current);
		assert(current.notes.empty());
		history.redo(current);
		assert(current.notes.size() == 1);
		history.redo(current);
		assert(current.audioTrack.clips.front().gain == 0.5f);
		assert(&current.notes.at(1) == note); // Original storage survives each round trip.
		assert(!history.isSaved());
	}
	history.markSaved();
	history.undo(current);
	history.pushHistory("branch", std::move(current));
	current = first;
	assert(!history.isSaved());
	assert(history.peekUndo() == "branch" && !history.hasRedo());
	history.clear();
	assert(history.isSaved());
	history.beginEdit("input", current, 42);
	current = second;
	history.beginEdit("input", current, 42);
	current = third;
	assert(history.undoCount() == 1);
	history.markSaved();
	history.beginEdit("input", current, 42);
	current = first;
	assert(history.undoCount() == 2 && !history.isSaved());
	history.undo(current);
	assert(current.audioTrack.clips.front().gain == 0.5f && history.isSaved());
	history.beginEdit("input", current, 42);
	current = second;
	history.finishInactiveEdit(0);
	history.beginEdit("input", current, 42);
	current = first;
	assert(history.undoCount() == 3);
	history.undo(current);
	assert(current.notes.size() == 1);
	history.undo(current);
	assert(history.isSaved());
	history.undo(current);
	assert(current.notes.empty() && !history.isSaved());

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
