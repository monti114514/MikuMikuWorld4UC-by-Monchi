#include "ScoreContext.h"

#include "../../File.h"
#include "../../IO.h"
#include "../../UI.h"

#include <algorithm>

namespace MikuMikuWorld
{
	void ScoreContext::undo()
	{
		if (!history.hasUndo())
			return;
		score = history.undo();
		refreshAfterEdit(true);
	}

	void ScoreContext::redo()
	{
		if (!history.hasRedo())
			return;
		score = history.redo();
		refreshAfterEdit(true);
	}

	void ScoreContext::pushHistory(std::string description, const Score& prev, const Score& curr)
	{
		history.pushHistory(description, prev, curr);
		refreshAfterEdit(false);
	}

	void ScoreContext::refreshAfterEdit(bool restoring)
	{
		if (restoring)
		{
			assignMissingMetaEventRuntimeIds();
			clearSelection();
			if (selectedLayer < 0 || selectedLayer >= static_cast<int>(score.layers.size()))
				selectedLayer = 0;
			const auto& m = score.metadata;
			workingData.title = m.title;
			workingData.designer = m.author;
			workingData.artist = m.artist;
			workingData.musicFilename = m.musicFile;
			workingData.musicOffset = m.musicOffset;
			workingData.laneExtension = m.laneExtension;
			workingData.baseLifePoint = m.baseLifePoint;
			if (workingData.jacket.getFilename() != m.jacketFile)
				workingData.jacket.load(m.jacketFile);
		}
		UI::setWindowTitle((workingData.filename.empty() ? windowUntitled
		                                                 : IO::File::getFilename(workingData.filename)) +
		                   (history.isSaved() ? "" : "*"));
		scoreStats.calculateStats(score);
		scorePreviewDrawData.calculateDrawData(score);
	}

	void ScoreContext::commitProperties(unsigned editID)
	{
		const auto& old = score.metadata;
		if (old.title == workingData.title && old.author == workingData.designer &&
		    old.artist == workingData.artist && old.jacketFile == workingData.jacket.getFilename() &&
		    old.musicOffset == workingData.musicOffset && old.baseLifePoint == workingData.baseLifePoint &&
		    old.laneExtension == workingData.laneExtension)
			return;

		const auto prev = score;
		if (old.musicOffset != workingData.musicOffset)
		{
			const float delta = workingData.musicOffset - old.musicOffset;
			auto& clips = score.audioTrack.clips;
			for (auto& clip : clips)
				clip.timelineStartMs = clips.size() == 1 ? workingData.musicOffset
				                                         : clip.timelineStartMs + delta;
		}
		score.metadata = workingData.toScoreMetadata();
		history.pushHistory("Change score properties", prev, score, editID);
		UI::setWindowTitle((workingData.filename.empty() ? windowUntitled
		                                                 : IO::File::getFilename(workingData.filename)) + "*");
	}

	bool ScoreContext::selectionHasEase() const
	{
		return std::any_of(selectedNotes.begin(), selectedNotes.end(),
		                   [this](const int id) { return score.notes.at(id).hasEase(); });
	}

	bool ScoreContext::selectionHasHold() const
	{
		return std::any_of(selectedNotes.begin(), selectedNotes.end(),
		                   [this](int id)
		                   { return score.notes.at(id).getType() == NoteType::Hold; });
	}

	bool ScoreContext::selectionHasStep() const
	{
		return std::any_of(selectedNotes.begin(), selectedNotes.end(), [this](const int id)
		                   { return score.notes.at(id).getType() == NoteType::HoldMid; });
	}

	bool ScoreContext::selectionHasFlickable() const
	{
		return std::any_of(selectedNotes.begin(), selectedNotes.end(),
		                   [this](const int id) { return score.notes.at(id).canFlick(); });
	}

	bool ScoreContext::selectionCanConnect() const
	{
		if (selectedNotes.size() != 2)
			return false;

		const auto& note1 = score.notes.at(*selectedNotes.begin());
		const auto& note2 = score.notes.at(*std::next(selectedNotes.begin()));
		if (note1.tick == note2.tick)
			return (note1.getType() == NoteType::Hold && note2.getType() == NoteType::HoldEnd) ||
			       (note1.getType() == NoteType::HoldEnd && note2.getType() == NoteType::Hold);

		auto noteTickCompareFunc = [](const Note& n1, const Note& n2) { return n1.tick < n2.tick; };
		Note earlierNote = std::min(note1, note2, noteTickCompareFunc);
		Note laterNote = std::max(note1, note2, noteTickCompareFunc);

		return (earlierNote.getType() == NoteType::HoldEnd &&
		        laterNote.getType() == NoteType::Hold);
	}

	bool ScoreContext::selectionCanChangeHoldType() const
	{
		return std::any_of(
		    selectedNotes.begin(), selectedNotes.end(),
		    [this](const int id)
		    {
			    const Note& note = score.notes.at(id);
			    if (note.getType() == NoteType::Hold || note.getType() == NoteType::HoldEnd)
				    return !score.holdNotes
				                .at(note.getType() == NoteType::Hold ? note.ID : note.parentID)
				                .isGuide();

			    return false;
		    });
	}

	bool ScoreContext::selectionCanChangeFadeType() const
	{
		return std::any_of(
		    selectedNotes.begin(), selectedNotes.end(),
		    [this](const int id)
		    {
			    const Note& note = score.notes.at(id);
			    if (note.getType() == NoteType::Hold || note.getType() == NoteType::HoldEnd)
				    return score.holdNotes
				        .at(note.getType() == NoteType::Hold ? note.ID : note.parentID)
				        .isGuide();

			    return false;
		    });
	}
}
