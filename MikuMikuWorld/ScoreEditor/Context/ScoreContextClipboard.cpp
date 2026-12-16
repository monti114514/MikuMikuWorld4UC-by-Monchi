#include "ScoreContext.h"
#include "../../Constants.h"
#include "../../IO.h"
#include "ScoreMetaEventUtils.h"
#include "../../UI.h"
#include "../../Utilities.h"
#include "../../MathUtils.h"
#include <algorithm>
#include <climits>
#include <stdio.h>
#include <map>
#include <unordered_map>
#include <vector>

using json = nlohmann::json;
using namespace IO;

namespace MikuMikuWorld
{
	constexpr const char* clipboardSignature = "MikuMikuWorld clipboard\n";

	void ScoreContext::cutSelection()
	{
		if (copySelection())
			deleteSelection();
	}

	bool ScoreContext::copySelection() try
	{
		const auto data = selectionToJson();
		if (data.is_null())
			return false;

		// ImGui's setter has no return value. Only allow a cut after read-back succeeds.
		const std::string clipboard = clipboardSignature + data.dump();
		ImGui::SetClipboardText(clipboard.c_str());
		const char* actual = ImGui::GetClipboardText();
		if (actual && clipboard == actual)
			return true;

		IO::messageBox(getString("error"), getString("copy_failed"),
		               IO::MessageBoxButtons::Ok, IO::MessageBoxIcon::Error);
		return false;
	}
	catch (const std::exception& e)
	{
		IO::messageBox(getString("error"), std::string(getString("copy_failed")) + "\n" + e.what(),
		               IO::MessageBoxButtons::Ok, IO::MessageBoxIcon::Error);
		return false;
	}

	json ScoreContext::selectionToJson()
	{
		if (selectedNotes.empty() && selectedHiSpeedChanges.empty() && selectedMetaEvents.empty())
			return nullptr;

		assignMissingMetaEventRuntimeIds();

		int minTick = jsonIO::firstSelectedTick(score, selectedNotes, selectedHiSpeedChanges);
		for (const SelectedMetaEvent& event : selectedMetaEvents)
		{
			const int tick = getMetaEventTick(event);
			if (tick < 0)
				return nullptr;
			minTick = std::min(minTick, tick);
		}
		if (minTick == INT_MAX)
			return nullptr;

		json data =
		    jsonIO::noteSelectionToJson(score, selectedNotes, selectedHiSpeedChanges, minTick);
		json waypoints = json::array();
		json tempoChanges = json::array();
		json timeSignatures = json::array();
		json skills = json::array();
		const int baseMeasure = accumulateMeasures(minTick, TICKS_PER_BEAT, score.timeSignatures);
		bool copiedFever = false;

		for (const SelectedMetaEvent& event : selectedMetaEvents)
		{
			switch (event.kind)
			{
			case MetaEventKind::Waypoint:
				if (const Waypoint* waypoint =
				        ScoreMetaEvents::findWaypointByRuntimeId(score, event.key))
				{
					json waypointData;
					waypointData["name"] = waypoint->name;
					waypointData["tick"] = waypoint->tick - minTick;
					waypoints.push_back(waypointData);
				}
				break;
			case MetaEventKind::Bpm:
				if (const Tempo* tempo =
				        ScoreMetaEvents::findTempoByRuntimeId(score, event.key))
				{
					json tempoData;
					tempoData["tick"] = tempo->tick - minTick;
					tempoData["bpm"] = tempo->bpm;
					tempoChanges.push_back(tempoData);
				}
				break;
			case MetaEventKind::TimeSignature:
				if (score.timeSignatures.find((int)event.key) != score.timeSignatures.end())
				{
					const TimeSignature& timeSignature = score.timeSignatures.at((int)event.key);
					json timeSignatureData;
					timeSignatureData["measure"] = timeSignature.measure - baseMeasure;
					timeSignatureData["numerator"] = timeSignature.numerator;
					timeSignatureData["denominator"] = timeSignature.denominator;
					timeSignatures.push_back(timeSignatureData);
				}
				break;
			case MetaEventKind::Skill:
				if (score.skills.find(event.key) != score.skills.end())
				{
					const SkillTrigger& skill = score.skills.at(event.key);
					json skillData;
					skillData["tick"] = skill.tick - minTick;
					skillData["effect"] = static_cast<int>(skill.effect);
					skillData["level"] = skill.level;
					skills.push_back(skillData);
				}
				break;
			case MetaEventKind::FeverStart:
			case MetaEventKind::FeverEnd:
				copiedFever = true;
				break;
			}
		}

		if (!waypoints.empty())
			data["waypoints"] = waypoints;
		if (!tempoChanges.empty())
			data["tempoChanges"] = tempoChanges;
		if (!timeSignatures.empty())
			data["timeSignatures"] = timeSignatures;
		if (!skills.empty())
			data["skills"] = skills;
		if (copiedFever && score.fever.startTick >= 0 && score.fever.endTick >= 0)
		{
			data["fever"] = {
				{ "startTick", score.fever.startTick - minTick },
				{ "endTick", score.fever.endTick - minTick }
			};
		}

		if (copiedFever && !data.contains("fever"))
			return nullptr;
		return data;
	}

	void ScoreContext::cancelPaste() { pasteData.pasting = false; }

	void ScoreContext::doPasteData(const json& data, bool flip) try
	{
		pasteData = PasteData::fromJson(data, flip, selectedLayer, workingData.laneExtension);
	}
	catch (const std::exception& e)
	{
		cancelPaste();
		IO::messageBox(getString("error"), std::string(getString("paste_failed")) + "\n" + e.what(),
		               IO::MessageBoxButtons::Ok, IO::MessageBoxIcon::Error);
	}

	void ScoreContext::confirmPaste()
	{
		Score prev = score;

		std::unordered_map<int, int> noteIDMap;

		auto getNewID = [this, &noteIDMap](int oldID) -> int
		{
			if (noteIDMap.find(oldID) != noteIDMap.end())
				return noteIDMap[oldID];
			auto id = Note::getNextID();
			noteIDMap[oldID] = id;
			return id;
		};

		// update IDs and copy notes
		for (auto& [_, note] : pasteData.notes)
		{
			note.ID = getNewID(note.ID);
			if (note.parentID != -1)
				note.parentID = getNewID(note.parentID);

			note.lane += pasteData.offsetLane;
			note.tick += pasteData.offsetTicks;
			note.layer = selectedLayer;
			score.notes[note.ID] = note;
		}

		for (auto& [_, note] : pasteData.damages)
		{
			note.ID = getNewID(note.ID);
			if (note.parentID != -1)
				note.parentID = getNewID(note.parentID);

			note.lane += pasteData.offsetLane;
			note.tick += pasteData.offsetTicks;
			note.layer = selectedLayer;
			score.notes[note.ID] = note;
		}
		for (auto& [_, hold] : pasteData.holds)
		{
			hold.start.ID = getNewID(hold.start.ID);
			hold.end = getNewID(hold.end);
			for (auto& step : hold.steps)
				step.ID = getNewID(step.ID);

			score.holdNotes[hold.start.ID] = hold;
		}

		for (auto& [_, hsc] : pasteData.hiSpeedChanges)
		{
			hsc.ID = getNextHiSpeedID();
			hsc.layer = selectedLayer;
			hsc.tick += pasteData.offsetTicks;
			score.hiSpeedChanges[hsc.ID] = hsc;
		}

		std::vector<SelectedMetaEvent> pastedMetaEvents;
		for (Waypoint waypoint : pasteData.waypoints)
		{
			waypoint.tick += pasteData.offsetTicks;
			if (waypoint.tick < 0)
				continue;
			waypoint.runtimeId = getNextWaypointRuntimeID();
			score.waypoints.push_back(waypoint);
			pastedMetaEvents.push_back({ MetaEventKind::Waypoint, waypoint.runtimeId });
		}
		std::sort(score.waypoints.begin(), score.waypoints.end(),
		          [](const Waypoint& a, const Waypoint& b) { return a.tick < b.tick; });

		for (Tempo tempo : pasteData.tempoChanges)
		{
			tempo.tick += pasteData.offsetTicks;
			if (tempo.tick < 0)
				continue;
			const bool duplicate = std::any_of(score.tempoChanges.begin(), score.tempoChanges.end(),
			                                   [&tempo](const Tempo& existing)
			                                   { return existing.tick == tempo.tick; });
			if (duplicate)
				continue;
			tempo.runtimeId = getNextTempoRuntimeID();
			score.tempoChanges.push_back(tempo);
			pastedMetaEvents.push_back({ MetaEventKind::Bpm, tempo.runtimeId });
		}
		std::sort(score.tempoChanges.begin(), score.tempoChanges.end(),
		          [](const Tempo& a, const Tempo& b) { return a.tick < b.tick; });

		const int targetBaseMeasure =
		    accumulateMeasures(std::max(0, pasteData.offsetTicks), TICKS_PER_BEAT,
		                       score.timeSignatures);
		for (TimeSignature timeSignature : pasteData.timeSignatures)
		{
			timeSignature.measure += targetBaseMeasure;
			if (timeSignature.measure < 0 ||
			    score.timeSignatures.find(timeSignature.measure) != score.timeSignatures.end())
			{
				continue;
			}
			score.timeSignatures[timeSignature.measure] = timeSignature;
			pastedMetaEvents.push_back(
			    { MetaEventKind::TimeSignature, static_cast<id_t>(timeSignature.measure) });
		}

		for (SkillTrigger skill : pasteData.skills)
		{
			skill.ID = getNextSkillID();
			skill.tick += pasteData.offsetTicks;
			if (skill.tick < 0)
				continue;
			score.skills[skill.ID] = skill;
			pastedMetaEvents.push_back({ MetaEventKind::Skill, skill.ID });
		}

		if (pasteData.hasFever)
		{
			score.fever.startTick = pasteData.fever.startTick + pasteData.offsetTicks;
			score.fever.endTick = pasteData.fever.endTick + pasteData.offsetTicks;
			if (score.fever.startTick > score.fever.endTick)
				std::swap(score.fever.startTick, score.fever.endTick);
			if (score.fever.startTick < 0 || score.fever.endTick < 0)
			{
				score.fever.startTick = score.fever.endTick = -1;
			}
			else
			{
				pastedMetaEvents.push_back({ MetaEventKind::FeverStart, 0 });
				pastedMetaEvents.push_back({ MetaEventKind::FeverEnd, 0 });
			}
		}

		// select newly pasted notes
		clearSelection();
		std::transform(pasteData.notes.begin(), pasteData.notes.end(),
		               std::inserter(selectedNotes, selectedNotes.end()),
		               [this](const auto& it) { return it.second.ID; });
		std::transform(pasteData.damages.begin(), pasteData.damages.end(),
		               std::inserter(selectedNotes, selectedNotes.end()),
		               [this](const auto& it) { return it.second.ID; });
		std::transform(pasteData.hiSpeedChanges.begin(), pasteData.hiSpeedChanges.end(),
		               std::inserter(selectedHiSpeedChanges, selectedHiSpeedChanges.end()),
		               [this](const auto& it) { return it.second.ID; });
		selectedMetaEvents.insert(pastedMetaEvents.begin(), pastedMetaEvents.end());

		pasteData.pasting = false;
		pushHistory("Paste notes", std::move(prev));
	}

	void ScoreContext::paste(bool flip)
	{
		const char* clipboardDataPtr = ImGui::GetClipboardText();
		if (clipboardDataPtr == nullptr)
			return;

		std::string clipboardData(clipboardDataPtr);
		if (!startsWith(clipboardData, clipboardSignature))
			return;

		doPasteData(json::parse(clipboardData.substr(strlen(clipboardSignature)), nullptr, false), flip);
	}

	void ScoreContext::duplicateSelection(bool flip) try
	{
		const auto data = selectionToJson();
		if (!data.is_null())
			doPasteData(data, flip);
	}
	catch (const std::exception& e)
	{
		cancelPaste();
		IO::messageBox(getString("error"), std::string(getString("copy_failed")) + "\n" + e.what(),
		               IO::MessageBoxButtons::Ok, IO::MessageBoxIcon::Error);
	}
}
