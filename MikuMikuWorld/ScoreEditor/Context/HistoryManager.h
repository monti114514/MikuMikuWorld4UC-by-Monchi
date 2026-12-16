#pragma once
#include <list>
#include <string>
#include "../../Score.h"

namespace MikuMikuWorld
{
	struct History
	{
		std::string description;
		Score snapshot;
		uint64_t revision;
	};

	class HistoryManager
	{
	  private:
		std::list<History> undoHistory;
		std::list<History> redoHistory;
		uint64_t lastRevision{};
		uint64_t savedRevision{};
		unsigned activeEdit{};

	  public:
		uint64_t revision() const { return undoHistory.empty() ? 0 : undoHistory.back().revision; }
		void undo(Score& current);
		void redo(Score& current);

		int undoCount() const;
		int redoCount() const;
		std::string peekUndo() const;
		std::string peekRedo() const;

		void pushHistory(std::string description, Score&& previous);
		void beginEdit(const char* description, const Score& current, unsigned edit);
		void finishInactiveEdit(unsigned edit) { if (activeEdit != edit) activeEdit = 0; }
		void markSaved() { savedRevision = revision(); activeEdit = 0; }
		bool isSaved() const { return savedRevision == revision(); }
		void clear();
		bool hasUndo() const;
		bool hasRedo() const;
	};
}
