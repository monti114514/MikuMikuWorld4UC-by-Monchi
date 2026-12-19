#pragma once
#include <stdint.h>

namespace MikuMikuWorld
{
	enum class TimelineMode : uint8_t
	{
		Select,
		SelectObject,
		PickLayer,
		Eraser,
		InsertTap,
		InsertLong,
		InsertLongMid,
		InsertFlick,
		MakeCritical,
		MakeFriction,
		InsertGuide,
		InsertDamage,
		MakeDummy,
		InsertBPM,
		InsertTimeSign,
		InsertHiSpeed,
		InsertSkill,
		InsertFever,
		TimelineModeMax
	};

	constexpr bool isSelectionTool(TimelineMode mode)
	{
		return mode == TimelineMode::Select || mode == TimelineMode::SelectObject;
	}

	constexpr bool isPointerTool(TimelineMode mode)
	{
		return isSelectionTool(mode) || mode == TimelineMode::PickLayer || mode == TimelineMode::Eraser;
	}

	constexpr const char* timelineModes[]{ "select", "select_object", "pick_layer", "eraser",
		                                   "tap",      "hold",  "hold_step",
		                                   "flick",   "critical", "trace", "guide",
		                                   "damage",  "dummy",  "bpm",   "time_signature",
		                                   "hi_speed", "skill", "fever" };
	static_assert(sizeof(timelineModes) / sizeof(*timelineModes) == static_cast<int>(TimelineMode::TimelineModeMax));

	constexpr int divisions[]{ 4, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192, 1920 };

	enum class SnapMode : uint8_t
	{
		Relative,
		Absolute,
		IndividualAbsolute,
		SnapModeMax
	};

	constexpr const char* snapModes[]{ "snap_mode_relative", "snap_mode_absolute",
		                               "snap_mode_individual_absolute" };

	constexpr int timeSignatureDenominators[]{ 2, 4, 8, 16, 32, 64 };

	enum class EventType : uint8_t
	{
		None,
		Bpm,
		TimeSignature,
		HiSpeed,
		Skill,
		Fever,
		Waypoint,
		EventTypeMax
	};

	constexpr const char* eventTypes[]{ "none",  "bpm",   "time_signature", "hi_speed",
		                                "skill", "fever", "waypoint" };

	enum class Direction : uint8_t
	{
		Down,
		Up,
		DirectionMax
	};
}
