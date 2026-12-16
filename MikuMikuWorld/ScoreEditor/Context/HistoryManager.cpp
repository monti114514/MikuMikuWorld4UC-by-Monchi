#include "HistoryManager.h"
#include <utility>

namespace MikuMikuWorld
{
	// Each entry holds the opposite side of an edit. The live score holds the other.
	static void transfer(Score& current, std::list<History>& from, std::list<History>& to)
	{
		auto entry = std::prev(from.end());
		std::swap(current, entry->snapshot);
		to.splice(to.end(), from, entry);
	}

	void HistoryManager::undo(Score& current)
	{
		activeEdit = 0;
		if (hasUndo())
			transfer(current, undoHistory, redoHistory);
	}

	void HistoryManager::redo(Score& current)
	{
		activeEdit = 0;
		if (hasRedo())
			transfer(current, redoHistory, undoHistory);
	}

	void HistoryManager::pushHistory(std::string description, Score&& previous)
	{
		undoHistory.push_back({ std::move(description), std::move(previous), ++lastRevision });
		activeEdit = 0;
		redoHistory.clear();
	}

	void HistoryManager::beginEdit(const char* description, const Score& current, unsigned edit)
	{
		if (edit && edit == activeEdit)
		{
			undoHistory.back().revision = ++lastRevision;
			return;
		}
		pushHistory(description, Score(current));
		activeEdit = edit;
	}

	void HistoryManager::clear()
	{
		activeEdit = 0;
		lastRevision = savedRevision = 0;
		undoHistory.clear();
		redoHistory.clear();
	}

	bool HistoryManager::hasUndo() const { return !undoHistory.empty(); }
	bool HistoryManager::hasRedo() const { return !redoHistory.empty(); }
	int HistoryManager::undoCount() const { return static_cast<int>(undoHistory.size()); }
	int HistoryManager::redoCount() const { return static_cast<int>(redoHistory.size()); }

	std::string HistoryManager::peekUndo() const
	{
		return hasUndo() ? undoHistory.back().description : "";
	}

	std::string HistoryManager::peekRedo() const
	{
		return hasRedo() ? redoHistory.back().description : "";
	}
}
