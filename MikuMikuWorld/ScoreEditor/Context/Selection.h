#pragma once
#include "../../Score.h"
#include <bitset>
#include <tuple>

namespace MikuMikuWorld
{
	enum class MetaEventKind : uint8_t
	{
		Waypoint,
		Bpm,
		TimeSignature,
		Skill,
		FeverStart,
		FeverEnd
	};

	struct SelectedMetaEvent
	{
		MetaEventKind kind = MetaEventKind::Waypoint;
		id_t key = static_cast<id_t>(-1);

		bool operator<(const SelectedMetaEvent& other) const
		{
			if (kind != other.kind)
				return static_cast<uint8_t>(kind) < static_cast<uint8_t>(other.kind);
			return key < other.key;
		}

		bool operator==(const SelectedMetaEvent& other) const
		{
			return kind == other.kind && key == other.key;
		}
	};

	enum class SelectionMode { Replace, Add, Remove, Toggle };
	enum class SelectionShape { Rectangle, Lasso };
	enum class MatchNote { Type, Width, Layer, GuideColor };
	enum class TargetKind
	{
		Tap, Flick, Trace, Hold, Step, Guide, Damage, HiSpeed, Bpm, TimeSignature, Skill, Fever, Waypoint, Count
	};
	using TargetMask = std::bitset<static_cast<size_t>(TargetKind::Count)>;
	constexpr const char* targetKeys[] = {
		"tap", "flick", "trace", "hold", "hold_step", "guide", "damage", "hi_speed",
		"bpm", "time_signature", "skill", "fever", "waypoints"
	};
	static_assert(sizeof(targetKeys) / sizeof(*targetKeys) == static_cast<size_t>(TargetKind::Count));

	struct SelectionOptions
	{
		SelectionMode mode{SelectionMode::Replace};
		SelectionShape shape{SelectionShape::Rectangle};
		TargetMask targets{~TargetMask{}};
		TargetMask eraser{~TargetMask{}};
		bool acrossLayers{};

		SelectionMode effectiveMode(bool ctrl, bool alt) const
		{
			if (ctrl && alt) return SelectionMode::Toggle;
			if (ctrl) return SelectionMode::Add;
			if (alt) return SelectionMode::Remove;
			return mode;
		}
	};

	// Keys stay valid across redraws. IDs from different score collections can overlap.
	struct ChartObject
	{
		enum class Type { Note, HiSpeed, Event };
		Type type;
		id_t id;
		MetaEventKind kind{};

		static ChartObject note(id_t id) { return {Type::Note, id}; }
		static ChartObject speed(id_t id) { return {Type::HiSpeed, id}; }
		static ChartObject event(SelectedMetaEvent e) { return {Type::Event, e.key, e.kind}; }
		SelectedMetaEvent meta() const { return {kind, id}; }
		bool operator==(const ChartObject& rhs) const
		{
			return type == rhs.type && kind == rhs.kind && id == rhs.id;
		}
		bool operator<(const ChartObject& rhs) const
		{
			return std::tie(type, kind, id) < std::tie(rhs.type, rhs.kind, rhs.id);
		}
	};
}
