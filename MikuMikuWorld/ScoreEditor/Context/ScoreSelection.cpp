#include "ScoreContext.h"

namespace MikuMikuWorld
{
	TargetKind ScoreContext::objectKind(ChartObject object) const
	{
		if (object.type == ChartObject::Type::HiSpeed) return TargetKind::HiSpeed;
		if (object.type == ChartObject::Type::Event)
		{
			switch (object.kind)
			{
			case MetaEventKind::Waypoint: return TargetKind::Waypoint;
			case MetaEventKind::Bpm: return TargetKind::Bpm;
			case MetaEventKind::TimeSignature: return TargetKind::TimeSignature;
			case MetaEventKind::Skill: return TargetKind::Skill;
			case MetaEventKind::FeverStart:
			case MetaEventKind::FeverEnd: return TargetKind::Fever;
			}
		}

		const auto& note = score.notes.at(object.id);
		if (note.getType() == NoteType::Damage) return TargetKind::Damage;
		if (!note.isHold())
			return note.isFlick() ? TargetKind::Flick : note.friction ? TargetKind::Trace : TargetKind::Tap;
		const auto hold = score.holdNotes.find(note.getType() == NoteType::Hold ? note.ID : note.parentID);
		if (hold != score.holdNotes.end() && hold->second.isGuide()) return TargetKind::Guide;
		return note.getType() == NoteType::HoldMid ? TargetKind::Step : TargetKind::Hold;
	}

	int ScoreContext::objectLayer(ChartObject object) const
	{
		if (object.type == ChartObject::Type::Note)
		{
			const auto it = score.notes.find(object.id);
			if (it != score.notes.end()) return it->second.layer;
		}
		if (object.type == ChartObject::Type::HiSpeed)
		{
			const auto it = score.hiSpeedChanges.find(object.id);
			if (it != score.hiSpeedChanges.end()) return it->second.layer;
		}
		return -1;
	}

	bool ScoreContext::accepts(ChartObject object, TimelineMode tool) const
	{
		if (!isNotesEditing()) return false;
		if (object.type != ChartObject::Type::Event)
		{
			const int layer = objectLayer(object);
			if (layer < 0 || layer >= score.layers.size()) return false;
			if (isPointerTool(tool) && score.layers[layer].hidden) return false;
			if (!showAllLayers && tool != TimelineMode::SelectObject && tool != TimelineMode::PickLayer &&
			    layer != selectedLayer) return false;
		}
		if (tool == TimelineMode::PickLayer) return object.type != ChartObject::Type::Event;
		if (!isPointerTool(tool)) return true;

		const bool erasing = tool == TimelineMode::Eraser;
		const auto& filter = erasing ? selection.eraser : selection.targets;
		if (!filter.test(static_cast<size_t>(objectKind(object)))) return false;
		if (!erasing) return true;
		if (object.type == ChartObject::Type::HiSpeed) return score.hiSpeedChanges.at(object.id).tick != 0;
		if (object.type != ChartObject::Type::Event) return true;
		if (object.kind == MetaEventKind::TimeSignature) return object.id != 0;
		return object.kind != MetaEventKind::Bpm || getMetaEventTick(object.meta()) > 0;
	}

	bool ScoreContext::isSelected(ChartObject object) const
	{
		if (object.type == ChartObject::Type::Note) return selectedNotes.count(object.id);
		if (object.type == ChartObject::Type::HiSpeed) return selectedHiSpeedChanges.count(object.id);
		return isMetaEventSelected(object.meta());
	}

	void ScoreContext::applySelection(ChartObject object, SelectionMode mode)
	{
		if (mode == SelectionMode::Replace) clearSelection();
		const bool remove = mode == SelectionMode::Remove || (mode == SelectionMode::Toggle && isSelected(object));
		auto apply = [remove](auto& set, const auto& key) {
			if (remove) set.erase(key);
			else set.insert(key);
		};
		if (object.type == ChartObject::Type::Note) apply(selectedNotes, object.id);
		else if (object.type == ChartObject::Type::HiSpeed) apply(selectedHiSpeedChanges, object.id);
		else apply(selectedMetaEvents, object.meta());
	}

	void ScoreContext::selectAll()
	{
		if (!isNotesEditing()) return;
		assignMissingMetaEventRuntimeIds();
		clearSelection();
		const auto tool = selection.acrossLayers ? TimelineMode::SelectObject : TimelineMode::Select;
		auto add = [&](ChartObject item) {
			if (accepts(item, tool)) applySelection(item, SelectionMode::Add);
		};
		for (const auto& [id, note] : score.notes) add(ChartObject::note(id));
		for (const auto& [id, speed] : score.hiSpeedChanges) add(ChartObject::speed(id));
		for (const auto& tempo : score.tempoChanges) add(ChartObject::event({MetaEventKind::Bpm, tempo.runtimeId}));
		for (const auto& [measure, ts] : score.timeSignatures)
			add(ChartObject::event({MetaEventKind::TimeSignature, static_cast<id_t>(measure)}));
		for (const auto& [id, skill] : score.skills) add(ChartObject::event({MetaEventKind::Skill, id}));
		for (const auto& marker : score.waypoints) add(ChartObject::event({MetaEventKind::Waypoint, marker.runtimeId}));
		if (score.fever.startTick >= 0) add(ChartObject::event({MetaEventKind::FeverStart, 0}));
		if (score.fever.endTick >= 0) add(ChartObject::event({MetaEventKind::FeverEnd, 0}));
	}

	void ScoreContext::selectMatching(id_t reference, MatchNote match)
	{
		if (!score.notes.count(reference)) return;
		const auto& source = score.notes.at(reference);
		const auto kind = objectKind(ChartObject::note(reference));
		const auto tool = selection.acrossLayers ? TimelineMode::SelectObject : TimelineMode::Select;
		auto color = [&](const Note& note) {
			return score.holdNotes.at(note.getType() == NoteType::Hold ? note.ID : note.parentID).guideColor;
		};
		clearSelection();
		for (const auto& [id, note] : score.notes)
		{
			const auto item = ChartObject::note(id);
			if (!accepts(item, tool)) continue;
			if ((match == MatchNote::Type && objectKind(item) == kind) ||
			    (match == MatchNote::Width && std::abs(note.width - source.width) < 0.0001f) ||
			    (match == MatchNote::Layer && note.layer == source.layer) ||
			    (match == MatchNote::GuideColor && kind == TargetKind::Guide &&
			     objectKind(item) == kind && color(note) == color(source)))
				selectedNotes.insert(id);
		}
	}

	void ScoreContext::eraseStroke(const std::set<ChartObject>& objects)
	{
		std::unordered_set<id_t> notes, speeds;
		std::set<SelectedMetaEvent> events;
		for (const auto& item : objects)
		{
			if (!accepts(item, TimelineMode::Eraser)) continue;
			if (item.type == ChartObject::Type::Note) notes.insert(item.id);
			else if (item.type == ChartObject::Type::HiSpeed) speeds.insert(item.id);
			else if (getMetaEventTick(item.meta()) >= 0) events.insert(item.meta());
		}
		deleteObjects(notes, speeds, events);
		// Removing an endpoint can also remove unbrushed steps or the other FEVER endpoint.
		for (auto it = selectedNotes.begin(); it != selectedNotes.end();)
			if (!score.notes.count(*it)) it = selectedNotes.erase(it); else ++it;
		for (auto id : speeds) selectedHiSpeedChanges.erase(id);
		for (auto it = selectedMetaEvents.begin(); it != selectedMetaEvents.end();)
			if (getMetaEventTick(*it) < 0) it = selectedMetaEvents.erase(it); else ++it;
	}
}
