#include "ScoreContext.h"
#include "../../Utilities.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace MikuMikuWorld
{
	// Decode into a candidate so a malformed clipboard or preset cannot leave a partial paste.
	PasteData PasteData::fromJson(const nlohmann::json& data, bool flip, int selectedLayer, float extend)
	{
		if (!data.is_object())
			throw std::invalid_argument("Invalid paste data.");
		for (const char* key : { "notes", "holds", "damages", "hiSpeedChanges",
		                         "waypoints", "tempoChanges", "timeSignatures", "skills" })
		{
			const auto it = data.find(key);
			if (it == data.end() || it->is_null())
				continue;
			if (!it->is_array() || !std::all_of(it->begin(), it->end(),
			                                  [](const auto& item) { return item.is_object(); }))
				throw std::invalid_argument("Invalid selection array.");
		}

		PasteData pasteData;
		int baseId = 0;
		if (jsonIO::arrayHasData(data, "notes"))
		{
			for (const auto& entry : data["notes"])
			{
				Note note = jsonIO::jsonToNote(entry, NoteType::Tap);
				note.ID = baseId++;
				note.layer = selectedLayer;

				pasteData.notes[note.ID] = note;
			}
		}

		if (jsonIO::arrayHasData(data, "damages"))
		{
			for (const auto& entry : data["damages"])
			{
				Note note = jsonIO::jsonToNote(entry, NoteType::Damage);
				note.ID = baseId++;
				note.layer = selectedLayer;

				pasteData.damages[note.ID] = note;
			}
		}

		if (jsonIO::arrayHasData(data, "holds"))
		{
			for (const auto& entry : data["holds"])
			{
				if (!jsonIO::keyExists(entry, "start") || !jsonIO::keyExists(entry, "end"))
					throw std::invalid_argument("Incomplete hold note.");

				Note start = jsonIO::jsonToNote(entry["start"], NoteType::Hold);
				start.ID = baseId++;
				start.layer = selectedLayer;

				Note end = jsonIO::jsonToNote(entry["end"], NoteType::HoldEnd);
				end.ID = baseId++;
				end.parentID = start.ID;
				end.critical = start.critical || ((end.isFlick() || end.friction) && end.critical);
				end.layer = selectedLayer;

				std::string startEase =
				    jsonIO::tryGetValue<std::string>(entry["start"], "ease", "linear");

				HoldNote hold;
				hold.start = { start.ID, HoldStepType::Normal,
					           (EaseType)findArrayItem(startEase.c_str(), easeTypes,
					                                   arrayLength(easeTypes)) };
				if (hold.start.ease == static_cast<EaseType>(-1))
					hold.start.ease = EaseType::Linear;
				hold.end = end.ID;
				for (int i = 0; i < arrayLength(fadeTypes); ++i)
				{
					if (entry.contains("fade") && entry["fade"] == fadeTypes[i])
					{
						hold.fadeType = (FadeType)i;
						break;
					}
				}
				for (int i = 0; i < arrayLength(guideColors); ++i)
				{
					if (entry.contains("guide") && entry["guide"] == guideColors[i])
					{
						hold.guideColor = (GuideColor)i;
						break;
					}
				}
				if (jsonIO::keyExists(entry, "steps"))
				{
					if (!entry["steps"].is_null() && !entry["steps"].is_array())
						throw std::invalid_argument("Invalid hold steps.");
					hold.steps.reserve(entry["steps"].size());
					for (const auto& step : entry["steps"])
					{
						Note mid = jsonIO::jsonToNote(step, NoteType::HoldMid);
						mid.critical = start.critical;
						mid.ID = baseId++;
						mid.parentID = start.ID;
						mid.layer = selectedLayer;
						pasteData.notes[mid.ID] = mid;

						std::string midType =
						    jsonIO::tryGetValue<std::string>(step, "type", "normal");
						std::string midEase =
						    jsonIO::tryGetValue<std::string>(step, "ease", "linear");
						int stepTypeIndex =
						    findArrayItem(midType.c_str(), stepTypes, arrayLength(stepTypes));
						int easeTypeIndex =
						    findArrayItem(midEase.c_str(), easeTypes, arrayLength(easeTypes));

						// Maintain compatibility with old step type names
						if (stepTypeIndex == -1)
						{
							stepTypeIndex = 0;
							if (midType == "invisible")
								stepTypeIndex = 1;
							if (midType == "ignored")
								stepTypeIndex = 2;
						}

						// Maintain compatibility with old ease type names
						if (easeTypeIndex == -1)
						{
							easeTypeIndex = 0;
							if (midEase == "in")
								easeTypeIndex = 1;
							if (midEase == "out")
								easeTypeIndex = 2;
						}

						hold.steps.push_back(
						    { mid.ID, (HoldStepType)stepTypeIndex, (EaseType)easeTypeIndex });
					}
				}

				std::string startType =
				    jsonIO::tryGetValue<std::string>(entry["start"], "type", "normal");
				std::string endType =
				    jsonIO::tryGetValue<std::string>(entry["end"], "type", "normal");

				if (startType == "guide" || endType == "guide")
				{
					hold.startType = hold.endType = HoldNoteType::Guide;
					start.friction = end.friction = false;
					end.flick = FlickType::None;
				}
				else
				{
					if (startType == "hidden")
					{
						hold.startType = HoldNoteType::Hidden;
						start.friction = false;
					}

					if (endType == "hidden")
					{
						hold.endType = HoldNoteType::Hidden;
						end.friction = false;
						end.flick = FlickType::None;
					}
				}

				hold.dummy = jsonIO::tryGetValue<bool>(entry, "dummy", false);

				pasteData.notes[start.ID] = start;
				pasteData.notes[end.ID] = end;
				pasteData.holds[hold.start.ID] = hold;
			}
		}

		int baseHiSpeedID = 0;

		if (jsonIO::arrayHasData(data, "hiSpeedChanges"))
		{
			for (const auto& entry : data["hiSpeedChanges"])
			{
				HiSpeedChange hs;
				hs.ID = baseHiSpeedID++;
				hs.tick = entry.at("tick");
				hs.speed = entry.at("speed");
				hs.skips = jsonIO::tryGetValue(entry, "skip", 0.0f);
				hs.ease = jsonIO::tryGetValue(entry, "ease", HiSpeedEaseType::None);
				if (!std::isfinite(hs.speed) || !std::isfinite(hs.skips) ||
				    hs.ease >= HiSpeedEaseType::EaseTypeCount)
					throw std::invalid_argument("Invalid speed change.");
				hs.hideNotes = jsonIO::tryGetValue(entry, "hideNotes", false);

				pasteData.hiSpeedChanges[hs.ID] = hs;
			}
		}

		if (jsonIO::arrayHasData(data, "waypoints"))
		{
			for (const auto& entry : data["waypoints"])
			{
				Waypoint waypoint;
				waypoint.name = jsonIO::tryGetValue<std::string>(entry, "name", "");
				waypoint.tick = jsonIO::tryGetValue<int>(entry, "tick", 0);
				pasteData.waypoints.push_back(waypoint);
			}
		}

		if (jsonIO::arrayHasData(data, "tempoChanges"))
		{
			for (const auto& entry : data["tempoChanges"])
			{
				Tempo tempo;
				tempo.tick = jsonIO::tryGetValue<int>(entry, "tick", 0);
				tempo.bpm = std::clamp(jsonIO::tryGetValue<float>(entry, "bpm", 160.0f),
				                       static_cast<float>(MIN_BPM), static_cast<float>(MAX_BPM));
				pasteData.tempoChanges.push_back(tempo);
			}
		}

		if (jsonIO::arrayHasData(data, "timeSignatures"))
		{
			for (const auto& entry : data["timeSignatures"])
			{
				TimeSignature timeSignature;
				timeSignature.measure = jsonIO::tryGetValue<int>(entry, "measure", 0);
				timeSignature.numerator =
				    std::clamp(abs(jsonIO::tryGetValue<int>(entry, "numerator", 4)),
				               MIN_TIME_SIGNATURE, MAX_TIME_SIGNATURE_NUMERATOR);
				timeSignature.denominator =
				    std::clamp(abs(jsonIO::tryGetValue<int>(entry, "denominator", 4)),
				               MIN_TIME_SIGNATURE, MAX_TIME_SIGNATURE_DENOMINATOR);
				pasteData.timeSignatures.push_back(timeSignature);
			}
		}

		if (jsonIO::arrayHasData(data, "skills"))
		{
			for (const auto& entry : data["skills"])
			{
				SkillTrigger skill;
				skill.ID = baseId++;
				skill.tick = jsonIO::tryGetValue<int>(entry, "tick", 0);
				const int effect = std::clamp(jsonIO::tryGetValue<int>(entry, "effect", 0), 0,
				                              static_cast<int>(SkillEffect::EffectCount) - 1);
				skill.effect = static_cast<SkillEffect>(effect);
				skill.level = static_cast<uint8_t>(std::clamp(jsonIO::tryGetValue<int>(entry, "level", 1), 1, 4));
				pasteData.skills.push_back(skill);
			}
		}

		if (jsonIO::keyExists(data, "fever"))
		{
			pasteData.hasFever = true;
			pasteData.fever.startTick = data.at("fever").at("startTick");
			pasteData.fever.endTick = data.at("fever").at("endTick");
		}

		if (flip)
		{
			for (auto& [_, note] : pasteData.notes)
			{
				note.lane = MAX_LANE - note.lane - note.width + 1;

				if (note.flick == FlickType::Left)
					note.flick = FlickType::Right;
				else if (note.flick == FlickType::Right)
					note.flick = FlickType::Left;
			}
			for (auto& [_, note] : pasteData.damages)
			{
				note.lane = MAX_LANE - note.lane - note.width + 1;
			}
		}

		pasteData.pasting = !(pasteData.notes.empty() && pasteData.damages.empty() &&
		                      pasteData.holds.empty() && pasteData.hiSpeedChanges.empty() &&
		                      pasteData.waypoints.empty() && pasteData.tempoChanges.empty() &&
		                      pasteData.timeSignatures.empty() && pasteData.skills.empty() &&
		                      !pasteData.hasFever);
		if (pasteData.pasting)
		{
			// find the lane in which the cursor is in the middle of pasted notes
			float left = MAX_LANE + extend;
			float right = MIN_LANE - extend;
			float leftmostLane = MAX_LANE + extend;
			float rightmostLane = MIN_LANE - extend;
			auto addLane = [&](const Note& note) {
				leftmostLane = std::min((float)leftmostLane, note.lane);
				rightmostLane = std::max((float)rightmostLane, note.lane + note.width - 1);
				left = std::min((float)left, note.lane + note.width);
				right = std::max((float)right, note.lane);
			};
			for (const auto& [_, note] : pasteData.notes)
				addLane(note);
			for (const auto& [_, note] : pasteData.damages)
				addLane(note);

			pasteData.minLaneOffset = MIN_LANE - extend - leftmostLane;
			pasteData.maxLaneOffset = MAX_LANE + extend - rightmostLane;
			if (pasteData.minLaneOffset > pasteData.maxLaneOffset)
				throw std::invalid_argument("Pasted notes do not fit the available lanes.");
			pasteData.midLane = (left + right) / 2;
		}
		return pasteData;
	}
}
