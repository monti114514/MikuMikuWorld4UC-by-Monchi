#include "SonolusSerializer.h"
#include "../../Constants.h"
#include "../../IO.h"
#include "../../File.h"
#include "../../Application.h"
#include "../../ApplicationConfiguration.h"
#include "../../Colors.h"
#include <algorithm>
#include "SonolusDebug.h"

using json = nlohmann::json;
using namespace Sonolus;

namespace MikuMikuWorld
{
	constexpr int UNSUPPORTED_ENUM = 2;

	inline static bool stringMatching(const std::string& source, const std::string_view& toMatch,
	                                  size_t& offset)
	{
		if (toMatch.size() > source.size() - offset)
			return false;
		std::string_view source_view = std::string_view(source).substr(offset, toMatch.size());
		bool result = source_view == toMatch;
		if (result == true)
			offset += toMatch.size();
		return result;
	}

	inline static bool stringMatchAll(const std::string& source, const std::string_view& toMatch,
	                                  size_t offset)
	{
		return std::string_view(source).substr(offset, toMatch.size()) == toMatch;
	}

	Score PySekaiEngine::deserialize(const LevelData& levelData)
	{
		size_t errorCount = 0, unsupportedCount = 0;
		Score score;
		score.metadata.musicOffset = fromBgmOffset(levelData.bgmOffset);
		const auto isInitEntity = [](const Sonolus::LevelDataEntity& e)
		{ return e.archetype == "Initialization"; };
		const auto isBpmChangeEntity = [](const LevelDataEntity& e)
		{ return e.archetype == "#BPM_CHANGE"; };
		const auto isTimescaleGroupEntity = [](const LevelDataEntity& e)
		{ return e.archetype == "#TIMESCALE_GROUP"; };
		const auto isNoteEntity = [](const Sonolus::LevelDataEntity& e)
		{ return IO::endsWith(e.archetype, "Note") && e.archetype != "TransientHiddenTickNote"; };
		const auto isSkillEntity = [](const Sonolus::LevelDataEntity& e)
		{ return e.archetype == "Skill"; };
		const auto isFeverEntity = [](const Sonolus::LevelDataEntity& e)
		{ return e.archetype == "FeverChance" || e.archetype == "FeverStart"; };

		std::unordered_map<RefType, size_t> entityNameMap;
		entityNameMap.reserve(std::max<size_t>(levelData.entities.size() / 2, 32));
		std::vector<size_t> noteEntities;
		std::unordered_map<RefType, size_t> notePrevMap;
		const auto hasParentNote = [&](const LevelDataEntity& e)
		{ return e.name.size() && notePrevMap.find(e.name) != notePrevMap.end(); };
		const auto findPrevHold = [&](const LevelDataEntity& e) -> const LevelDataEntity*
		{
			const LevelDataEntity* p = &e;
			if (!hasParentNote(*p))
				return nullptr;
			int isSeparator = 0;
			do
				p = &levelData.entities[notePrevMap[p->name]];
			while (hasParentNote(*p) &&
			       !(p->tryGetDataValue("isSeparator", isSeparator) && isSeparator));
			return p;
		};
		for (size_t i = 0; i < levelData.entities.size(); ++i)
		{
			const auto& entity = levelData.entities[i];
			if (!entity.name.empty())
				entityNameMap.emplace(entity.name, i);
			if (isNoteEntity(entity))
			{
				noteEntities.push_back(i);
				std::string nextNoteEntity;
				if (entity.tryGetDataValue("next", nextNoteEntity))
					notePrevMap.emplace(nextNoteEntity, i);
			}
		}

		score.tempoChanges.clear();
		for (const auto& bpmChangeEntity : levelData.entities)
		{
			if (!isBpmChangeEntity(bpmChangeEntity))
				continue;
			Tempo tempo;
			if (fromBpmChangeEntity(bpmChangeEntity, tempo))
				score.tempoChanges.emplace_back(std::move(tempo));
			else
				errorCount++;
		}
		if (score.tempoChanges.empty())
			score.tempoChanges.push_back(Tempo{});
		std::sort(score.tempoChanges.begin(), score.tempoChanges.end(),
		          [](const Tempo& t1, const Tempo& t2) { return t1.tick < t2.tick; });

		score.layers.clear();
		score.hiSpeedChanges.clear();
		std::unordered_map<RefType, size_t> groupNameMap;
		for (const auto& groupEntity : levelData.entities)
		{
			if (!isTimescaleGroupEntity(groupEntity))
				continue;

			size_t layerIdx = score.layers.size();
			Layer layer{ layerIdx ? "#" + std::to_string(layerIdx) : "default" };
			if (!fromGroupEntity(groupEntity, layer))
			{
				errorCount++;
				continue;
			}
			RefType nextSpeedChange;
			groupEntity.tryGetDataValue("first", nextSpeedChange);
			if (groupEntity.name.size())
				groupNameMap.emplace(groupEntity.name, layerIdx);
			score.layers.emplace_back(layer);

			while (!nextSpeedChange.empty())
			{
				auto it = entityNameMap.find(nextSpeedChange);
				if (it == entityNameMap.end())
				{
					PRINT_DEBUG("#TIMESCALE_CHANGE entity not found!");
					errorCount++;
					break;
				}
				int status;
				HiSpeedChange hispeed;
				if (!(status = fromTimeScaleEntity(levelData.entities[it->second], groupEntity,
				                                   hispeed, groupNameMap)))
				{
					errorCount++;
					continue;
				}
				if (status == UNSUPPORTED_ENUM)
					unsupportedCount++;
				hispeed.ID = getNextHiSpeedID();
				hispeed.layer = layerIdx;
				score.hiSpeedChanges.emplace(hispeed.ID, hispeed);

				nextSpeedChange.clear();
				levelData.entities[it->second].tryGetDataValue("next", nextSpeedChange);
			}
		}
		if (score.layers.empty())
			score.layers.emplace_back(Layer{ "default" });

		for (const auto& entity : levelData.entities)
		{
			if (isInitEntity(entity))
			{
				entity.tryGetDataValue("initialLife", score.metadata.baseLifePoint);
			}
			else if (isSkillEntity(entity))
			{
				SkillTrigger skill{};
				if (fromSkillEntity(entity, skill))
					score.skills.emplace(skill.ID, skill);
				else
					errorCount++;
			}
			else if (isFeverEntity(entity))
			{
				if (!fromFeverEntity(entity, score.fever))
					errorCount++;
			}
		}

		for (const auto& entIdx : noteEntities)
		{
			auto& tapNoteEntity = levelData.entities[entIdx];
			if (tapNoteEntity.dataExists("next") || hasParentNote(tapNoteEntity))
				continue;
			Note note(NoteType::Tap);
			int status;
			if (!(status = fromTapNoteEntity(tapNoteEntity, note, groupNameMap)))
			{
				errorCount++;
				continue;
			}
			if (status == UNSUPPORTED_ENUM)
				++unsupportedCount;
			note.ID = Note::getNextID();
			score.notes.emplace(note.ID, note);
		}

		std::vector<Note> holdNotes;
		for (const auto& entIdx : noteEntities)
		{
			RefType next;
			auto& holdStartEntity = levelData.entities[entIdx];
			if (!holdStartEntity.tryGetDataValue("next", next))
				continue;
			if (!holdStartEntity.getDataValue<IntegerType>("isSeparator") &&
			    hasParentNote(holdStartEntity))
				continue;
			bool validHold = false;
			holdNotes.clear();
			HoldNote hold;
			if (!fromStartHoldEntity(levelData.entities[entIdx],
			                         holdNotes.emplace_back(NoteType::Hold), hold, groupNameMap,
			                         findPrevHold(levelData.entities[entIdx])))
				next.clear();
			while (next.size())
			{
				auto& noteEntity = levelData.entities[entityNameMap[next]];
				next.clear();
				bool isHoldEnd = noteEntity.getDataValue<IntegerType>("isSeparator") ||
				                 !noteEntity.tryGetDataValue("next", next);
				HoldStep holdStep{ -1, HoldStepType::Normal, EaseType::Linear };
				auto toNote = isHoldEnd ? fromEndHoldEntity : fromHoldMidEntity;
				Note& stepNote =
				    holdNotes.emplace_back(isHoldEnd ? NoteType::HoldEnd : NoteType::HoldMid);
				if (!toNote(noteEntity, stepNote, hold, holdStep, groupNameMap))
					break;
				if (isHoldEnd)
				{
					if (!hold.isGuide() && hold.endType == HoldNoteType::Hidden)
						// Anchor type don't have critical info so we have to do this
						// to ensure the hold is valid
						stepNote.critical = holdNotes.front().critical;
					validHold = true;
				}
				else
					hold.steps.push_back(holdStep);
			}
			if (!validHold || !isValidHoldNotes(holdNotes, hold))
			{
				errorCount++;
				continue;
			}

			// Assign valid ids
			for (auto& note : holdNotes)
			{
				note.ID = Note::getNextID();
				note.parentID = holdNotes.front().ID;
			}
			auto stepIt = ++holdNotes.begin();
			for (auto& step : hold.steps)
			{
				stepIt->critical = holdNotes.front().critical;
				step.ID = (stepIt++)->ID;
			}
			holdNotes.front().parentID = -1;
			for (auto& note : holdNotes)
				score.notes.emplace(note.ID, note);

			hold.start.ID = holdNotes.front().ID;
			hold.end = holdNotes.back().ID;
			score.holdNotes.emplace(hold.start.ID, std::move(hold));
			sortHoldSteps(score, hold);
		}

		LaneType lanes = MAX_NOTE_WIDTH / 2.f;
		for (const auto& [_, note] : score.notes)
		{
			LaneType noteMaxLane = std::max(std::abs(note.lane - MAX_NOTE_WIDTH / 2.f),
			                                note.lane + note.width - MAX_NOTE_WIDTH / 2.f);
			if (noteMaxLane > lanes)
				lanes = noteMaxLane;
		}
		score.metadata.laneExtension = lanes - 6;

		std::string message;
		if (unsupportedCount)
		{
			PRINT_DEBUG("Total of %zd unsupported feature(s) found", unsupportedCount);
			message += "Score contains unsupported features!\n\n";
		}
		if (errorCount)
		{
			PRINT_DEBUG("Total of %zd error(s) found", errorCount);
			message += IO::formatString("%s\n%s", getString("error_load_score_file"),
			                            getString("score_partially_missing"));
		}
		if (errorCount || unsupportedCount)
			throw PartialScoreDeserializeError(score, message);
		return score;
	}

	bool PySekaiEngine::fromGroupEntity(const LevelDataEntity& groupEntity, Layer& layer)
	{
		groupEntity.tryGetDataValue("editorName", layer.name);
		groupEntity.tryGetDataValue("editorHidden", layer.hidden);
		groupEntity.tryGetDataValue("forceNoteSpeed", layer.forceNoteSpeed);
		if (layer.forceNoteSpeed < 1.0f || layer.forceNoteSpeed > 12.0f)
			layer.forceNoteSpeed = 0.0f;
		return true;
	}

	int PySekaiEngine::fromTimeScaleEntity(const LevelDataEntity& timescaleEntity,
	                                       const LevelDataEntity& groupEntity,
	                                       HiSpeedChange& hispeed,
	                                       std::unordered_map<RefType, size_t>& groupNameMap)
	{
		if (timescaleEntity.archetype != "#TIMESCALE_CHANGE")
		{
			PRINT_DEBUG("Mismatch entity archetype. Expected #TIMESCALE_CHANGE got '%s' instead",
			            timescaleEntity.archetype.c_str());
			return false;
		}
		std::string groupName;
		float beat;
		int easing = 0;
		if (!timescaleEntity.tryGetDataValue("#BEAT", beat))
		{
			PRINT_DEBUG("Missing #BEAT key on #TIMESCALE_CHANGE");
			return false;
		}
		hispeed.tick = beatsToTicks(beat);
		if (!timescaleEntity.tryGetDataValue("#TIMESCALE", hispeed.speed))
		{
			PRINT_DEBUG("Missing #TIMESCALE key on #TIMESCALE_CHANGE");
			return false;
		}
		if (!timescaleEntity.tryGetDataValue("#TIMESCALE_GROUP", groupName))
		{
			PRINT_DEBUG("Missing #TIMESCALE_GROUP key on #TIMESCALE_CHANGE");
			return false;
		}
		if (groupName != groupEntity.name)
		{
			PRINT_DEBUG("#TIMESCALE_CHANGE of group '%s' referencing group '%s'",
			            groupEntity.name.c_str(), groupName.c_str());
			return false;
		}
		timescaleEntity.tryGetDataValue("#TIMESCALE_SKIP", hispeed.skips);
		if (timescaleEntity.tryGetDataValue("#TIMESCALE_EASE", easing))
		{
			if (easing < 0 || easing >= static_cast<int>(HiSpeedEaseType::EaseTypeCount))
			{
				PRINT_DEBUG("Unknown ease type for hispeed!");
				return false;
			}
			hispeed.ease = static_cast<HiSpeedEaseType>(easing);
		}
		timescaleEntity.tryGetDataValue("hideNotes", hispeed.hideNotes);
		return true;
	}

	bool PySekaiEngine::fromSkillEntity(const LevelDataEntity& skillEntity, SkillTrigger& skill)
	{
		RealType beat;
		IntegerType effect = 0, level = 1;
		if (!skillEntity.tryGetDataValue("#BEAT", beat))
		{
			PRINT_DEBUG("Missing '#BEAT' key on %s (%s)", skillEntity.archetype.c_str(),
			            skillEntity.name.c_str());
			return false;
		}
		skillEntity.tryGetDataValue("effect", effect);
		skillEntity.tryGetDataValue("level", level);
		skill.ID = getNextSkillID();
		skill.tick = beatsToTicks(beat);
		skill.effect = static_cast<SkillEffect>(effect);
		if (skill.effect >= SkillEffect::EffectCount)
			skill.effect = SkillEffect::Score;
		skill.level = static_cast<uint8_t>(std::clamp<IntegerType>(level, 1, 4));
		return true;
	}

	bool PySekaiEngine::fromFeverEntity(const LevelDataEntity& feverEntity, Fever& fever)
	{
		RealType beat;
		if (!feverEntity.tryGetDataValue("#BEAT", beat))
		{
			PRINT_DEBUG("Missing '#BEAT' key on %s (%s)", feverEntity.archetype.c_str(),
			            feverEntity.name.c_str());
			return false;
		}
		if (feverEntity.archetype == "FeverChance")
			fever.startTick = beatsToTicks(beat);
		else
			fever.endTick = beatsToTicks(beat);
		return true;
	}

	int PySekaiEngine::fromNoteEntity(const LevelDataEntity& noteEntity, Note& note,
	                                  const std::unordered_map<RefType, size_t>& groupNameMap)
	{
		RealType beat, lane, size;
		std::string group;
		if (!noteEntity.tryGetDataValue("#BEAT", beat))
		{
			PRINT_DEBUG("Missing #BEAT key on %s (%s)", noteEntity.archetype.c_str(),
			            noteEntity.name.c_str());
			return false;
		}
		if (!noteEntity.tryGetDataValue("lane", lane))
		{
			PRINT_DEBUG("Missing 'lane' key on %s (%s)", noteEntity.archetype.c_str(),
			            noteEntity.name.c_str());
			return false;
		}
		if (!noteEntity.tryGetDataValue("size", size))
		{
			PRINT_DEBUG("Missing 'size' key on %s (%s)", noteEntity.archetype.c_str(),
			            noteEntity.name.c_str());
			return false;
		}
		note.tick = beatsToTicks(beat);
		note.width = sizeToWidth(size);
		note.lane = toNativeLane(lane, size);
		note.layer = 0;
		if (noteEntity.tryGetDataValue("#TIMESCALE_GROUP", group))
		{
			auto it = groupNameMap.find(group);
			if (it == groupNameMap.end())
			{
				PRINT_DEBUG("%s (%s) referencing non group '%s'", noteEntity.archetype.c_str(),
				            noteEntity.name.c_str(), group.c_str());
				return false;
			}
			note.layer = it->second;
		}
		int effect = 0;
		noteEntity.tryGetDataValue("effectKind", effect);
		note.soundEffect = fromEffectNumeric(effect);
		if (note.soundEffect == SoundEffectType::SoundEffectTypeCount)
		{
			PRINT_DEBUG("Unknown effect value %d!", effect);
			note.soundEffect = SoundEffectType::Default;
			return UNSUPPORTED_ENUM;
		}
		if (!isValidNoteState(note))
		{
			PRINT_DEBUG("Invalid note state (t:%d, w:%f, l:%f) on %s (%s)", note.tick, note.width,
			            note.lane, noteEntity.archetype.c_str(), noteEntity.name.c_str());
			return false;
		}
		return true;
	}

	int PySekaiEngine::fromTapNoteEntity(const LevelDataEntity& tapNoteEntity, Note& note,
	                                     const std::unordered_map<RefType, size_t>& groupNameMap)
	{
		int status;
		if (!(status = fromNoteEntity(tapNoteEntity, note, groupNameMap)))
			return false;

		size_t offset = 0;
		if (stringMatching(tapNoteEntity.archetype, "Fake", offset))
		{
			note.dummy = true;
		}
		if (stringMatchAll(tapNoteEntity.archetype, "DamageNote", offset))
		{
			Note damage(NoteType::Damage);
			damage.dummy = note.dummy;
			damage.tick = note.tick;
			damage.lane = note.lane;
			damage.width = note.width;
			note = damage;
			return true;
		}
		if (stringMatching(tapNoteEntity.archetype, "Critical", offset))
			note.critical = true;
		else if (!stringMatching(tapNoteEntity.archetype, "Normal", offset))
		{
			PRINT_DEBUG("Invalid note archetype %s (%s)", tapNoteEntity.archetype.c_str(),
			            tapNoteEntity.name.c_str());
			return false;
		}
		bool hasModifier = false;
		if (stringMatching(tapNoteEntity.archetype, "Trace", offset))
		{
			hasModifier = true;
			note.friction = true;
		}
		if (stringMatching(tapNoteEntity.archetype, "Flick", offset))
		{
			hasModifier = true;
			int direction;
			if (!tapNoteEntity.tryGetDataValue("direction", direction))
			{
				PRINT_DEBUG("Missing 'direction' key on %s (%s)", tapNoteEntity.archetype.c_str(),
				            tapNoteEntity.name.c_str());
				return false;
			}
			note.flick = fromDirectionNumeric(direction);
			if (note.flick == FlickType::FlickTypeCount)
			{
				PRINT_DEBUG("Unknown direction value %d!", direction);
				return false;
			}
		}
		if ((!hasModifier && !stringMatching(tapNoteEntity.archetype, "Tap", offset)) ||
		    !stringMatchAll(tapNoteEntity.archetype, "Note", offset))
		{
			PRINT_DEBUG("Invalid note archetype %s (%s)", tapNoteEntity.archetype.c_str(),
			            tapNoteEntity.name.c_str());
			return false;
		}
		return status;
	}

	int PySekaiEngine::fromStartHoldEntity(const LevelDataEntity& noteEntity, Note& startNote,
	                                       HoldNote& hold,
	                                       const std::unordered_map<RefType, size_t>& groupNameMap,
	                                       const Sonolus::LevelDataEntity* prevNoteEntity)
	{
		int status;
		if (!(status = fromNoteEntity(noteEntity, startNote, groupNameMap)))
			return false;

		int kind = 0;
		if (noteEntity.tryGetDataValue("segmentKind", kind))
		{
			if (!fromKindNumeric(kind, hold, startNote))
			{
				PRINT_DEBUG("Unsupported segmentKind %d", kind);
				return false;
			}
		}
		else
		{
			PRINT_DEBUG("Hold note doesn't have a valid segmentKind!");
			return false;
		}

		int segmentLayer = 0;
		noteEntity.tryGetDataValue("segmentLayer", segmentLayer);
		hold.start.layer = fromLayerNumeric(segmentLayer);
		if (hold.start.layer == HoldStepLayer::LayerCount)
		{
			PRINT_DEBUG("Unknown segmentLayer %d", segmentLayer);
			hold.start.layer = HoldStepLayer::Top;
			status = UNSUPPORTED_ENUM;
		}

		// Handle separate holds
		// hold -> guide: set anchor
		// hold -> hold: set anchor
		// guide -> hold: no force anchor
		// guide -> guide: force anchor
		bool forceAnchor = false;
		int isSeperator = 0;
		noteEntity.tryGetDataValue("isSeparator", isSeperator);
		if (prevNoteEntity && isSeperator)
		{
			int prevKind;
			if (!prevNoteEntity->tryGetDataValue("segmentKind", prevKind))
				return false;
			forceAnchor = !isGuideKind(prevKind);
		}

		float alpha;
		if (hold.isGuide() && noteEntity.tryGetDataValue("segmentAlpha", alpha))
		{
			if (isClose(alpha, 1.f))
				hold.fadeType = FadeType::Out;
			else if (isClose(alpha, 0.f))
				hold.fadeType = FadeType::In;
			else
			{
				PRINT_DEBUG("Custom fading %.4f!", alpha);
				return false;
			}
		}

		int ease;
		if (noteEntity.tryGetDataValue("connectorEase", ease))
		{
			hold.start.ease = fromEaseNumeric(ease);
			if (hold.start.ease == EaseType::EaseTypeCount)
			{
				PRINT_DEBUG("Unknown connectorEase %d", ease);
				return false;
			}
		}

		if (forceAnchor)
		{
			if (!hold.isGuide())
				hold.startType = HoldNoteType::Hidden;
			hold.start.type = HoldStepType::Hidden;
			return true;
		}

		size_t offset = 0;
		if (stringMatching(noteEntity.archetype, "Fake", offset))
			startNote.dummy = true;
		if (stringMatchAll(noteEntity.archetype, "AnchorNote", offset))
		{
			if (!hold.isGuide())
				hold.startType = HoldNoteType::Hidden;
			hold.start.type = HoldStepType::Hidden;
			return true;
		}
		else if (hold.isGuide())
		{
			PRINT_DEBUG("None anchor note inside of guide");
			return false;
		}
		if (stringMatchAll(noteEntity.archetype, "DamageNote", offset))
		{
			PRINT_DEBUG("Damage note as hold start!");
			return false;
		}
		if (stringMatching(noteEntity.archetype, "Critical", offset))
		{
			if (!startNote.critical)
			{
				PRINT_DEBUG("Crit hold start with a normal tap!");
				return false;
			}
		}
		else if (stringMatching(noteEntity.archetype, "Normal", offset))
		{
			if (startNote.critical)
			{
				PRINT_DEBUG("Normal hold start with a crit tap!");
				return false;
			}
		}
		else
		{
			PRINT_DEBUG("Invalid note archetype %s (%s)", noteEntity.archetype.c_str(),
			            noteEntity.name.c_str());
			return false;
		}
		if (!stringMatching(noteEntity.archetype, "Head", offset))
		{
			PRINT_DEBUG("Mising Head in archetype %s", noteEntity.archetype.c_str());
			return false;
		}
		bool hasModifier = false;
		if (stringMatching(noteEntity.archetype, "Trace", offset))
		{
			hasModifier = true;
			startNote.friction = true;
		}
		if (stringMatching(noteEntity.archetype, "Flick", offset))
		{
			PRINT_DEBUG("Unsupported flick on head note");
			return false;
		}
		if ((!hasModifier && !stringMatching(noteEntity.archetype, "Tap", offset)) ||
		    !stringMatchAll(noteEntity.archetype, "Note", offset))
		{
			PRINT_DEBUG("Invalid note archetype %s (%s)", noteEntity.archetype.c_str(),
			            noteEntity.name.c_str());
			return false;
		}
		return status;
	}

	int PySekaiEngine::fromHoldMidEntity(const Sonolus::LevelDataEntity& noteEntity, Note& note,
	                                     HoldNote& hold, HoldStep& step,
	                                     const std::unordered_map<RefType, size_t>& groupNameMap)
	{
		int status;
		if (!(status = fromNoteEntity(noteEntity, note, groupNameMap)))
			return false;

		int segmentLayer = 0;
		noteEntity.tryGetDataValue("segmentLayer", segmentLayer);
		step.layer = fromLayerNumeric(segmentLayer);
		if (step.layer == HoldStepLayer::LayerCount)
		{
			PRINT_DEBUG("Unknown segmentLayer %d", segmentLayer);
			step.layer = HoldStepLayer::Top;
			status = UNSUPPORTED_ENUM;
		}

		int attached = 0;
		if (noteEntity.tryGetDataValue("isAttached", attached) && attached)
			step.type = HoldStepType::Skip;

		int ease;
		if (noteEntity.tryGetDataValue("connectorEase", ease))
		{
			step.ease = fromEaseNumeric(ease);
			if (step.ease == EaseType::EaseTypeCount)
			{
				PRINT_DEBUG("Unknown connectorEase %d", ease);
				return false;
			}
		}

		size_t offset = 0;
		if (stringMatching(noteEntity.archetype, "Fake", offset))
			note.dummy = true;
		if (stringMatchAll(noteEntity.archetype, "AnchorNote", offset))
		{
			step.type = HoldStepType::Hidden;
			return true;
		}
		else if (hold.isGuide())
		{
			PRINT_DEBUG("None anchor note inside of guide");
			return false;
		}
		if (stringMatchAll(noteEntity.archetype, "DamageNote", offset))
		{
			PRINT_DEBUG("Damage note in hold!");
			return false;
		}
		if (stringMatching(noteEntity.archetype, "Critical", offset))
			note.critical = true;
		else if (!stringMatching(noteEntity.archetype, "Normal", offset))
		{
			PRINT_DEBUG("Invalid note archetype %s (%s)", noteEntity.archetype.c_str(),
			            noteEntity.name.c_str());
			return false;
		}
		if (!stringMatchAll(noteEntity.archetype, "TickNote", offset))
		{
			step.type = HoldStepType::Normal;
			PRINT_DEBUG("Non tick note inside of hold");
			return false;
		}
		return status;
	}

	int PySekaiEngine::fromEndHoldEntity(const Sonolus::LevelDataEntity& noteEntity, Note& note,
	                                     HoldNote& hold, HoldStep& step,
	                                     const std::unordered_map<RefType, size_t>& groupNameMap)
	{
		int status;
		if (!(status = fromNoteEntity(noteEntity, note, groupNameMap)))
			return false;

		int segmentLayer = 0;
		noteEntity.tryGetDataValue("segmentLayer", segmentLayer);
		step.layer = fromLayerNumeric(segmentLayer);
		if (step.layer == HoldStepLayer::LayerCount)
		{
			PRINT_DEBUG("Unknown segmentLayer %d", segmentLayer);
			step.layer = HoldStepLayer::Top;
			status = UNSUPPORTED_ENUM;
		}

		// Handle separate holds
		// hold -> guide: force release
		// hold -> hold:
		// guide -> hold:
		// guide -> guide: force anchor
		bool forceGuideAnchor = true, forceTail = true;
		if (noteEntity.getDataValue<int>("isSeparator"))
		{
			int kind = 0;
			if (noteEntity.tryGetDataValue("segmentKind", kind))
			{
				forceGuideAnchor = hold.isGuide() && isGuideKind(kind);
				forceTail = !hold.isGuide() && isGuideKind(kind);
			}
		}

		float alpha;
		if (hold.isGuide() && noteEntity.tryGetDataValue("segmentAlpha", alpha))
		{
			if (!isClose(alpha, 1.f) && (!isClose(alpha, 0.f) || hold.fadeType != FadeType::Out))
			{

				PRINT_DEBUG("Custom fading %.4f!", alpha);
				return false;
			}
			if (isClose(alpha, 1.f) && hold.fadeType == FadeType::Out)
				hold.fadeType = FadeType::None;
		}

		size_t offset = 0;
		if (stringMatching(noteEntity.archetype, "Fake", offset))
			note.dummy = true;
		if (stringMatchAll(noteEntity.archetype, "AnchorNote", offset))
		{
			if (!hold.isGuide())
				hold.endType = HoldNoteType::Hidden;
			return true;
		}
		else if (hold.isGuide())
		{
			if (!forceGuideAnchor)
				return true;
			PRINT_DEBUG("None anchor note inside of guide");
			return false;
		}
		if (stringMatchAll(noteEntity.archetype, "DamageNote", offset))
		{
			PRINT_DEBUG("Damage note as hold end!");
			return false;
		}
		if (stringMatching(noteEntity.archetype, "Critical", offset))
			note.critical = true;
		else if (!stringMatching(noteEntity.archetype, "Normal", offset))
		{
			PRINT_DEBUG("Invalid note archetype %s (%s)", noteEntity.archetype.c_str(),
			            noteEntity.name.c_str());
			return false;
		}
		if (forceTail && !stringMatching(noteEntity.archetype, "Tail", offset))
		{
			PRINT_DEBUG("Mising Tail in archetype %s", noteEntity.archetype.c_str());
			return false;
		}
		bool hasModifier = false;
		if (stringMatching(noteEntity.archetype, "Trace", offset))
		{
			hasModifier = true;
			note.friction = true;
		}
		if (stringMatching(noteEntity.archetype, "Flick", offset))
		{
			hasModifier = true;
			int direction;
			if (!noteEntity.tryGetDataValue("direction", direction))
			{
				PRINT_DEBUG("Missing 'direction' key on %s (%s)", noteEntity.archetype.c_str(),
				            noteEntity.name.c_str());
				return false;
			}
			note.flick = fromDirectionNumeric(direction);
			if (note.flick == FlickType::FlickTypeCount)
			{
				PRINT_DEBUG("Unknown direction value %d!", direction);
				return false;
			}
		}
		if ((!hasModifier && !stringMatching(noteEntity.archetype, "Release", offset)) ||
		    !stringMatchAll(noteEntity.archetype, "Note", offset))
		{
			PRINT_DEBUG("Invalid note archetype %s (%s)", noteEntity.archetype.c_str(),
			            noteEntity.name.c_str());
			return false;
		}
		return status;
	}

	bool PySekaiEngine::isValidNoteState(const Note& note)
	{
		return note.tick >= 0 && note.width >= 0;
	}

	bool PySekaiEngine::isValidHoldNotes(const std::vector<Note>& holdNotes, const HoldNote& hold)
	{
		if (holdNotes.size() < 2)
		{
			PRINT_DEBUG("Hold notes missing start/end");
			return false;
		}
		const Note& startNote = holdNotes.front();
		const Note& endNote = holdNotes.back();
		if (startNote.isFlick() || (startNote.critical && !endNote.critical) ||
		    (!startNote.critical && endNote.critical && !endNote.friction && !endNote.isFlick()))
		{
			PRINT_DEBUG("Invalid start-end hold note configuration");
			return false;
		}
		for (size_t i = 0; i < hold.steps.size(); i++)
		{
			if (holdNotes[i + 1].tick < startNote.tick || holdNotes[i + 1].tick > endNote.tick)
			{
				PRINT_DEBUG("Tick note outside hold note range!");
				return false;
			}
			if (hold.steps[i].type != HoldStepType::Hidden &&
			    holdNotes[i + 1].critical != startNote.critical)
			{
				PRINT_DEBUG("Tick note critical mismatch with the rest of the slide!");
				return false;
			}
		}
		return true;
	}

	FlickType PySekaiEngine::fromDirectionNumeric(int direction)
	{
		switch (direction)
		{
		case 0:
			return FlickType::Default;
		case 1:
			return FlickType::Left;
		case 2:
			return FlickType::Right;
		case 3:
			return FlickType::Down;
		case 4:
			return FlickType::DownLeft;
		case 5:
			return FlickType::DownRight;
		default:
			return FlickType::FlickTypeCount;
		}
	}

	EaseType PySekaiEngine::fromEaseNumeric(int ease)
	{
		switch (ease)
		{
		case 1:
			return EaseType::Linear;
		case 2:
			return EaseType::EaseIn;
		case 3:
			return EaseType::EaseOut;
		case 4:
			return EaseType::EaseInOut;
		case 5:
			return EaseType::EaseOutIn;
		default:
			return EaseType::EaseTypeCount;
		}
	}

	SoundEffectType PySekaiEngine::fromEffectNumeric(int effectKind)
	{
		switch (effectKind)
		{
		case 0:
			return SoundEffectType::Default;
		case 1:
			return SoundEffectType::None;
		case 2:
			return SoundEffectType::TapPerfect;
		case 3:
			return SoundEffectType::Flick;
		case 4:
			return SoundEffectType::Trace;
		case 5:
			return SoundEffectType::Tick;
		case 6:
			return SoundEffectType::CritTap;
		case 7:
			return SoundEffectType::CritFlick;
		case 8:
			return SoundEffectType::CritTrace;
		case 9:
			return SoundEffectType::CritTick;
		case 10:
			return SoundEffectType::Damage;
		default:
			return SoundEffectType::SoundEffectTypeCount;
		}
	}

	HoldStepLayer PySekaiEngine::fromLayerNumeric(int segmentLayer)
	{
		switch (segmentLayer)
		{
		case 0:
			return HoldStepLayer::Top;
		case 1:
			return HoldStepLayer::Bottom;
		case 2:
			return HoldStepLayer::Under;
		case 3:
			return HoldStepLayer::Over;
		default:
			return HoldStepLayer::LayerCount;
		}
	}

	bool PySekaiEngine::fromKindNumeric(int kind, HoldNote& hold, Note& note)
	{
		if (isGuideKind(kind))
		{
			hold.startType = hold.endType = HoldNoteType::Guide;
			hold.guideColor = static_cast<GuideColor>(kind - 101);
			return true;
		}
		if (50 < kind)
		{
			hold.dummy = true;
			kind -= 50;
		}
		switch (kind)
		{
		case 1:
			return true;
		case 2:
			note.critical = true;
			return true;
		default:
			return false;
		}
	}

	bool PySekaiEngine::isGuideKind(int kind) { return 101 <= kind && kind <= 108; }
}
