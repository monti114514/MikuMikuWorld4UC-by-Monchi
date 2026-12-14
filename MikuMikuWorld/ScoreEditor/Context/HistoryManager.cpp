#include "HistoryManager.h"
#include <utility>

namespace MikuMikuWorld
{
	Score HistoryManager::undo()
	{
		redoHistory.push(std::move(undoHistory.top()));
		undoHistory.pop();

		return redoHistory.top().prev;
	}

	Score HistoryManager::redo()
	{
		undoHistory.push(std::move(redoHistory.top()));
		redoHistory.pop();

		return undoHistory.top().curr;
	}

	void HistoryManager::pushHistory(const std::string& description, const Score& prev,
	                                 const Score& curr)
	{
		undoHistory.push({ description, prev, curr });

		while (!redoHistory.empty())
			redoHistory.pop();
	}

	void HistoryManager::clear()
	{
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
