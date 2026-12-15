#include "HistoryManager.h"
#include <utility>

namespace MikuMikuWorld
{
	Score HistoryManager::undo()
	{
		activeEdit = 0;
		redoHistory.push(std::move(undoHistory.top()));
		undoHistory.pop();

		return redoHistory.top().prev;
	}

	Score HistoryManager::redo()
	{
		activeEdit = 0;
		undoHistory.push(std::move(redoHistory.top()));
		redoHistory.pop();

		return undoHistory.top().curr;
	}

	void HistoryManager::pushHistory(const std::string& description, const Score& prev,
	                                 const Score& curr, unsigned edit)
	{
		if (edit && edit == activeEdit && !undoHistory.empty())
		{
			undoHistory.top().curr = curr;
			undoHistory.top().revision = ++lastRevision;
		}
		else
			undoHistory.push({ description, prev, curr, ++lastRevision });
		activeEdit = edit;

		while (!redoHistory.empty())
			redoHistory.pop();
	}

	void HistoryManager::clear()
	{
		activeEdit = 0;
		lastRevision = savedRevision = 0;
		while (!undoHistory.empty())
			undoHistory.pop();

		while (!redoHistory.empty())
			redoHistory.pop();
	}

	bool HistoryManager::hasUndo() const { return undoHistory.size(); }

	bool HistoryManager::hasRedo() const { return redoHistory.size(); }

	int HistoryManager::undoCount() const { return undoHistory.size(); }

	int HistoryManager::redoCount() const { return redoHistory.size(); }

	std::string HistoryManager::peekUndo() const
	{
		return undoHistory.size() ? undoHistory.top().description : "";
	}

	std::string HistoryManager::peekRedo() const
	{
		return redoHistory.size() ? redoHistory.top().description : "";
	}
}
