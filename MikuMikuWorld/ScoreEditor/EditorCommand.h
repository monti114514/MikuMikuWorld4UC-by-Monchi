#pragma once
#include "../ApplicationConfiguration.h"
#include "../UI.h"
#include "Context/ScoreContext.h"

namespace MikuMikuWorld
{
	template<class Target>
	struct EditorCommand
	{
		const char* label;
		const MultiInputBinding& binding;
		void (*execute)(Target&);
		bool (*enabled)(const Target&) = nullptr;

		bool available(const Target& target) const { return !enabled || enabled(target); }

		void shortcut(Target& target, bool repeat = false) const
		{
			if (ImGui::IsAnyPressed(binding, repeat) && available(target))
				execute(target);
		}

		void menu(Target& target) const
		{
			if (ImGui::MenuItem(getString(label), ToShortcutString(binding), false, available(target)))
				execute(target);
		}

		void button(Target& target, const char* icon) const
		{
			if (UI::toolbarButton(icon, getString(label), ToShortcutString(binding), available(target)))
				execute(target);
		}
	};

	namespace ChartCommands
	{
		using Command = EditorCommand<ScoreContext>;

		inline bool editable(const ScoreContext& c) { return c.isNotesEditing(); }
		inline bool selection(const ScoreContext& c)
		{
			return editable(c) && (!c.selectedNotes.empty() || !c.selectedHiSpeedChanges.empty() ||
			                       !c.selectedMetaEvents.empty());
		}

		inline const Command selectAll{ "select_all", config.input.selectAll, [](ScoreContext& c) { c.selectAll(); }, editable };
		inline const Command erase{ "delete", config.input.deleteSelection, [](ScoreContext& c) { c.deleteSelection(); }, selection };
		inline const Command cut{ "cut", config.input.cutSelection, [](ScoreContext& c) { c.cutSelection(); }, selection };
		inline const Command copy{ "copy", config.input.copySelection, [](ScoreContext& c) { c.copySelection(); }, selection };
		inline const Command paste{ "paste", config.input.paste, [](ScoreContext& c) { c.paste(false); }, editable };
		inline const Command flipPaste{ "flip_paste", config.input.flipPaste, [](ScoreContext& c) { c.paste(true); }, editable };
		inline const Command duplicate{ "duplicate", config.input.duplicate, [](ScoreContext& c) { c.duplicateSelection(false); }, selection };
		inline const Command flipDuplicate{ "flip_duplicate", config.input.flipDuplicate, [](ScoreContext& c) { c.duplicateSelection(true); }, selection };
		inline const Command flip{ "flip", config.input.flip, [](ScoreContext& c) { c.flipSelection(); },
		                           [](const ScoreContext& c) { return editable(c) && !c.selectedNotes.empty(); } };
	}
}
