#pragma once
#include <stack>
#include <map>
#include <unordered_map>
#include <string>
#include "../../Score.h"

namespace MikuMikuWorld
{
	struct History
	{
		std::string description;
		Score prev;
		Score curr;
		uint64_t revision;
	};

	class HistoryManager
	{
	  private:
		std::stack<History> undoHistory;
		std::stack<History> redoHistory;
		uint64_t lastRevision{};
		uint64_t savedRevision{};
		unsigned activeEdit{};

		uint64_t revision() const { return undoHistory.empty() ? 0 : undoHistory.top().revision; }

	  public:
		Score undo();
		Score redo();

		int undoCount() const;
		int redoCount() const;
		std::string peekUndo() const;
		std::string peekRedo() const;

		void pushHistory(const std::string& description, const Score& prev, const Score& curr,
		                 unsigned edit = 0);
		void finishInactiveEdit(unsigned edit) { if (activeEdit != edit) activeEdit = 0; }
		void markSaved() { savedRevision = revision(); activeEdit = 0; }
		bool isSaved() const { return savedRevision == revision(); }
		void clear();
		bool hasUndo() const;
		bool hasRedo() const;
	};
}
