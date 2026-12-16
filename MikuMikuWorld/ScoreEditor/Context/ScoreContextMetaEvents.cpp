#include "ScoreContext.h"

#include "../../Constants.h"
#include "ScoreMetaEventUtils.h"
#include "../../Tempo.h"
#include <algorithm>

namespace MikuMikuWorld
{
	bool ScoreContext::isMetaEventSelected(const SelectedMetaEvent& event) const
	{
		return selectedMetaEvents.find(event) != selectedMetaEvents.end();
	}

	void ScoreContext::selectMetaEvent(const SelectedMetaEvent& event, bool additive)
	{
		if (!additive)
			clearSelection();
		selectedMetaEvents.insert(event);
	}

	void ScoreContext::toggleMetaEventSelection(const SelectedMetaEvent& event)
	{
		auto it = selectedMetaEvents.find(event);
		if (it == selectedMetaEvents.end())
			selectedMetaEvents.insert(event);
		else
			selectedMetaEvents.erase(it);
	}

	void ScoreContext::assignMissingMetaEventRuntimeIds()
	{
		for (Tempo& tempo : score.tempoChanges)
		{
			if (tempo.runtimeId == static_cast<id_t>(-1))
				tempo.runtimeId = getNextTempoRuntimeID();
		}
		for (Waypoint& waypoint : score.waypoints)
		{
			if (waypoint.runtimeId == static_cast<id_t>(-1))
				waypoint.runtimeId = getNextWaypointRuntimeID();
		}
	}

	bool ScoreContext::setMetaEventTick(const SelectedMetaEvent& event, int tick, unsigned editID)
	{
		tick = std::max(0, tick);
		int* target = nullptr;
		switch (event.kind)
		{
		case MetaEventKind::Waypoint:
			if (auto* waypoint = ScoreMetaEvents::findWaypointByRuntimeId(score, event.key))
				target = &waypoint->tick;
			break;
		case MetaEventKind::Bpm:
			if (auto* tempo = ScoreMetaEvents::findTempoByRuntimeId(score, event.key))
			{
				if (tempo->tick == 0 || std::any_of(score.tempoChanges.begin(), score.tempoChanges.end(),
				                                  [tick](const Tempo& t) { return t.tick == tick; }))
					return false;
				target = &tempo->tick;
			}
			break;
		case MetaEventKind::Skill:
			if (auto it = score.skills.find(event.key); it != score.skills.end())
				target = &it->second.tick;
			break;
		case MetaEventKind::FeverStart:
			target = &score.fever.startTick;
			if (score.fever.endTick >= 0)
				tick = std::min(tick, score.fever.endTick);
			break;
		case MetaEventKind::FeverEnd:
			target = &score.fever.endTick;
			tick = std::max(tick, score.fever.startTick);
			break;
		case MetaEventKind::TimeSignature:
			return false; // Time signatures are positioned by measure.
		}
		if (!target || *target == tick)
			return false;

		history.beginEdit("Move meta event", score, editID);
		*target = tick;
		if (event.kind == MetaEventKind::Bpm)
			std::sort(score.tempoChanges.begin(), score.tempoChanges.end(),
			          [](const Tempo& a, const Tempo& b) { return a.tick < b.tick; });
		return true;
	}

	int ScoreContext::getMetaEventTick(const SelectedMetaEvent& event) const
	{
		switch (event.kind)
		{
		case MetaEventKind::Waypoint:
			if (const Waypoint* waypoint =
			        ScoreMetaEvents::findWaypointByRuntimeId(score, event.key))
				return waypoint->tick;
			break;
		case MetaEventKind::Bpm:
			if (const Tempo* tempo = ScoreMetaEvents::findTempoByRuntimeId(score, event.key))
				return tempo->tick;
			break;
		case MetaEventKind::TimeSignature:
			if (score.timeSignatures.find((int)event.key) != score.timeSignatures.end())
				return measureToTicks((int)event.key, TICKS_PER_BEAT, score.timeSignatures);
			break;
		case MetaEventKind::Skill:
			if (score.skills.find(event.key) != score.skills.end())
				return score.skills.at(event.key).tick;
			break;
		case MetaEventKind::FeverStart:
		case MetaEventKind::FeverEnd:
			return ScoreMetaEvents::getFeverEndpointTick(score.fever, event.kind);
		}
		return -1;
	}
}
