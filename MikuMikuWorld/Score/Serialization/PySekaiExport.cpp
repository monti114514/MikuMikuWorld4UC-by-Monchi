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
	class IdManager
	{
		inline int64_t getID(size_t idx)
		{
			auto it = indexToID.find(idx);
			if (it == indexToID.end())
				it = indexToID.emplace_hint(indexToID.end(), idx, nextID++);
			return it->second;
		}
		inline bool hasIdx(size_t idx) const
		{
			auto it = indexToID.find(idx);
			return it != indexToID.end();
		}
		inline static std::string toRef(int64_t index, int64_t base)
		{
			// Basically base 10 to base n
			if (index < 0)
				return toRef(-index, base).insert(0, "-");
			std::string ref;
			lldiv_t dv;
			do
			{
				dv = std::div(static_cast<long long>(index), static_cast<long long>(base));
				ref += dv.rem < 10 ? ('0' + dv.rem) : ('a' + (dv.rem - 10));
				index = dv.quot;
			} while (dv.quot);
			return { ref.rbegin(), ref.rend() };
		}

	  public:
		IdManager(int64_t base = 36ll, int64_t nextID = 0) : nextID(nextID), base(base), indexToID()
		{
		}

		inline void clear() { indexToID.clear(); }
		inline std::string getStartRef() { return toRef(getID(START_INDEX), base); }
		inline std::string getEndRef() { return toRef(getID(END_INDEX), base); }
		inline std::string getRef(size_t index) { return toRef(getID(index), base); }
		inline std::string getExistingRef(size_t index) const
		{
			return hasIdx(index) ? toRef(indexToID.at(index), base) : "";
		}
		inline std::string getNextRef() { return toRef(nextID++, base); }

	  private:
		int64_t nextID, base;
		std::map<size_t, int64_t> indexToID;
		static constexpr size_t START_INDEX = size_t(-1);
		static constexpr size_t END_INDEX = size_t(-2);
	};

	LevelData PySekaiEngine::serialize(const Score& score)
	{
		IdManager idMgr(16);
		LevelData levelData;
		const auto getEnityName = [&](size_t idx)
		{
			auto& entity = levelData.entities[idx];
			if (entity.name.empty())
				entity.name = idMgr.getNextRef();
			return entity.name;
		};
		levelData.bgmOffset = toBgmOffset(score.metadata.musicOffset);
		levelData.entities.reserve(score.hiSpeedChanges.size() + score.layers.size() +
		                           score.notes.size() * 2 + score.tempoChanges.size() +
		                           score.skills.size() + 3);
		auto& initEntity = levelData.entities.emplace_back("Initialization");
		initEntity.data["initialLife"] = score.metadata.baseLifePoint;

		for (const auto& tempo : score.tempoChanges)
			levelData.entities.emplace_back(toBpmChangeEntity(tempo));

		std::vector<size_t> groupEntIdx;
		groupEntIdx.reserve(score.layers.size());
		for (const auto& layer : score.layers)
		{
			groupEntIdx.push_back(levelData.entities.size());
			levelData.entities.emplace_back(toGroupEntity(layer));
		}

		std::vector<size_t> lastSpeedIdx = groupEntIdx;
		for (const auto& speed : score.orderedHiSpeedChanges())
		{
			size_t newSpeedIdx = levelData.entities.size();
			auto& newSpeedEnt = levelData.entities.emplace_back(
			    toTimeScaleEntity(speed, getEnityName(groupEntIdx[speed.layer])));
			newSpeedEnt.name = idMgr.getNextRef();
			size_t& lastSpeedIndex = lastSpeedIdx[speed.layer];
			if (lastSpeedIndex == groupEntIdx[speed.layer])
				levelData.entities[lastSpeedIndex].data["first"] = newSpeedEnt.name;
			else
				levelData.entities[lastSpeedIndex].data["next"] = newSpeedEnt.name;
			lastSpeedIndex = newSpeedIdx;
		}

		for (const auto& [_, skill] : score.skills)
			levelData.entities.emplace_back(toSkillEntity(skill));

		if (score.fever.startTick >= 0 && score.fever.endTick >= score.fever.startTick)
		{
			auto [feverChance, feverStart] = toFeverEntities(score.fever);
			levelData.entities.emplace_back(std::move(feverChance));
			levelData.entities.emplace_back(std::move(feverStart));
		}

		std::multimap<TickType, size_t> simBuilder;
		for (const auto& [id, note] : score.notes)
		{
			if (note.getType() != NoteType::Tap && note.getType() != NoteType::Damage)
				continue;
			simBuilder.emplace(note.tick, levelData.entities.size());
			levelData.entities.emplace_back(toNoteEntity(note, getTapNoteArchetype(note),
			                                             getEnityName(groupEntIdx[note.layer])));
		}

		std::vector<size_t> entityJoints;
		std::vector<std::pair<size_t, size_t>> attachEntities;
		for (const auto& [id, hold] : score.holdNotes)
		{
			entityJoints.clear();
			attachEntities.clear();

			const Note &startNote = score.notes.at(hold.start.ID),
			           &endNote = score.notes.at(hold.end);
			const HoldStep endStep = { hold.end, HoldStepType::Normal, EaseType::Linear };
			size_t lastEntityIndex = levelData.entities.size();
			const RealType totalSteps = hold.steps.size() + 1;

			entityJoints.push_back(lastEntityIndex);
			if (hold.startType == HoldNoteType::Normal)
				simBuilder.emplace(startNote.tick, lastEntityIndex);
			levelData.entities.emplace_back(toNoteEntity(startNote,
			                                             getHoldNoteArchetype(startNote, hold),
			                                             getEnityName(groupEntIdx[startNote.layer]),
			                                             &hold, hold.start.type, hold.start.ease,
			                                             hold.start.layer));

			for (size_t stepIdx = 0; stepIdx <= hold.steps.size(); ++stepIdx)
			{
				const HoldStep& step = stepIdx < hold.steps.size() ? hold.steps[stepIdx] : endStep;
				const Note& tickNote = score.notes.at(step.ID);
				RefType entName = idMgr.getRef(tickNote.ID);
				levelData.entities[lastEntityIndex].data.emplace("next", entName);
				lastEntityIndex = levelData.entities.size();
				levelData.entities
				    .emplace_back(toNoteEntity(tickNote, getHoldNoteArchetype(tickNote, hold),
				                               getEnityName(groupEntIdx[tickNote.layer]), &hold,
				                               step.type, step.ease, step.layer))
				    .name = std::move(entName);
				if (step.type != HoldStepType::Skip)
					entityJoints.push_back(lastEntityIndex);
				else
					attachEntities.emplace_back(
					    std::make_pair(lastEntityIndex, entityJoints.size() - 1));
			}
			if (hold.endType == HoldNoteType::Normal)
				simBuilder.emplace(endNote.tick, lastEntityIndex);
			if (!hold.isGuide())
				levelData.entities[lastEntityIndex].data.emplace("activeHead",
				                                                 idMgr.getRef(startNote.ID));

			RefType segStartRef = idMgr.getRef(startNote.ID), segEndRef = idMgr.getRef(endNote.ID);
			RefType lastHeadRef = levelData.entities[entityJoints[0]].name = segStartRef;
			for (size_t connHeadIdx = 0, connTailIdx = 1; connTailIdx < entityJoints.size();
			     ++connHeadIdx, ++connTailIdx)
			{
				const auto& startEnt = levelData.entities[entityJoints[0]];
				const auto& headEnt = levelData.entities[entityJoints[connHeadIdx]];
				const auto& tailEnt = levelData.entities[entityJoints[connTailIdx]];
				RefType tailRef = tailEnt.name;

				if (!hold.isGuide() && !hold.dummy)
					insertTransientTickNote(headEnt, tailEnt, startEnt, levelData.entities);

				levelData.entities.emplace_back(
				    toConnector(hold, lastHeadRef, tailRef, segStartRef, segEndRef));
				lastHeadRef = std::move(tailRef);
			}

			for (auto&& [entityIndex, jointIndex] : attachEntities)
			{
				auto& attachEntity = levelData.entities[entityIndex];
				auto& headEntity = levelData.entities[entityJoints[jointIndex]];
				auto& tailEntity = levelData.entities[entityJoints[jointIndex + 1]];
				attachEntity.data.emplace("attachHead", headEntity.name);
				attachEntity.data.emplace("attachTail", tailEntity.name);
				if (attachEntity.data.find("lane") != attachEntity.data.end())
					estimateAttachEntity(attachEntity, headEntity, tailEntity);
			}
		}

		std::vector<size_t> simEntities;
		for (auto it = simBuilder.begin(), end = simBuilder.end(); it != end;)
		{
			auto [startEnt, endEnt] = simBuilder.equal_range(it->first);
			simEntities.clear();
			std::transform(startEnt, endEnt, std::back_inserter(simEntities),
			               [](const std::multimap<TickType, size_t>::value_type& val)
			               { return val.second; });
			std::sort(simEntities.begin(), simEntities.end(),
			          [&](size_t aEnt, size_t bEnt)
			          {
				          return levelData.entities[aEnt].getDataValue<RealType>("lane") <
				                 levelData.entities[bEnt].getDataValue<RealType>("lane");
			          });

			for (size_t i = 1; i < simEntities.size(); ++i)
			{
				levelData.entities.push_back({ "SimLine",
				                               { { "left", getEnityName(simEntities[i - 1]) },
				                                 { "right", getEnityName(simEntities[i]) } } });
			}
			it = endEnt;
		}

		return levelData;
	}

	bool PySekaiEngine::canSerialize(const Score& score) { return true; }

	LevelDataEntity PySekaiEngine::toGroupEntity(const Layer& layer)
	{
		return { "#TIMESCALE_GROUP",
			     { { "editorName", layer.name },
			       { "editorHidden", layer.hidden ? 1 : 0 },
			       { "forceNoteSpeed", layer.forceNoteSpeed } } };
	}

	LevelDataEntity PySekaiEngine::toTimeScaleEntity(const HiSpeedChange& hispeed,
	                                                 const RefType& groupName)
	{
		return { "#TIMESCALE_CHANGE",
			     { { "#BEAT", ticksToBeats(hispeed.tick) },
			       { "#TIMESCALE", roundOff(hispeed.speed) },
			       { "#TIMESCALE_SKIP", hispeed.skips },
			       { "#TIMESCALE_EASE", static_cast<int>(hispeed.ease) },
			       { "#TIMESCALE_GROUP", groupName },
			       { "hideNotes", static_cast<int>(hispeed.hideNotes) } } };
	}

	LevelDataEntity PySekaiEngine::toSkillEntity(const SkillTrigger& skill)
	{
		return { "Skill",
			     { { "#BEAT", ticksToBeats(skill.tick) },
			       { "effect", static_cast<IntegerType>(skill.effect) },
			       { "level", static_cast<IntegerType>(skill.level) } } };
	}

	std::pair<Sonolus::LevelDataEntity, Sonolus::LevelDataEntity>
	PySekaiEngine::toFeverEntities(const Fever& fever)
	{
		return { { "FeverChance", { { "#BEAT", ticksToBeats(fever.startTick) } } },
			     { "FeverStart", { { "#BEAT", ticksToBeats(fever.endTick) } } } };
	}

	LevelDataEntity PySekaiEngine::toNoteEntity(const Note& note, const std::string& archetype,
	                                            const RefType& groupName, const HoldNote* hold,
	                                            HoldStepType step, EaseType easing,
	                                            HoldStepLayer layer)
	{
		float alpha = 1.f;
		if (hold)
		{
			switch (hold->fadeType)
			{
			default:
			case FadeType::Out:
				alpha = hold->end == note.ID ? 0.f : 1.f;
				break;
			case FadeType::In:
				alpha = hold->start.ID == note.ID ? 0.f : 1.f;
				break;
			case FadeType::None:
				break;
			}
		}

		return { archetype,
			     { { "#TIMESCALE_GROUP", groupName },
			       { "#BEAT", ticksToBeats(note.tick) },
			       { "lane", toSonolusLane(note.lane, note.width) },
			       { "size", widthToSize(note.width) },
			       { "direction", toDirectionNumeric(note.flick) },
			       { "isAttached", step == HoldStepType::Skip ? 1 : 0 },
			       { "isSeparator", 0 },
			       { "connectorEase", toEaseNumeric(easing) },
			       { "segmentKind", toKindNumeric(note.critical, hold) },
			       { "segmentAlpha", alpha },
			       { "segmentLayer", toLayerNumeric(layer) },
			       { "effectKind", toEffectNumeric(note.soundEffect) } } };
	}

	LevelDataEntity PySekaiEngine::toConnector(const HoldNote& hold, const RefType& head,
	                                           const RefType& tail, const RefType& segmentHead,
	                                           const RefType& segmentTail)
	{
		LevelDataEntity::MapDataType data = {
			{ "head", head },
			{ "tail", tail },
		};
		if (hold.isGuide())
		{
			data.emplace("segmentHead", segmentHead);
			data.emplace("segmentTail", segmentTail);
		}
		else
		{
			data.emplace("activeHead", segmentHead);
			data.emplace("activeTail", segmentTail);
			data.emplace("segmentHead", segmentHead);
			data.emplace("segmentTail", segmentTail);
		}
		return { "Connector", std::move(data) };
	}

	std::string PySekaiEngine::getTapNoteArchetype(const Note& note)
	{
		std::string archetype = (note.dummy ? "Fake" : "");
		switch (note.getType())
		{
		case NoteType::Tap:
			archetype += (note.critical ? "Critical" : "Normal");
			if (note.friction)
				archetype += "Trace";
			if (note.isFlick())
				archetype += "Flick";
			if (!note.friction && !note.isFlick())
				archetype += "Tap";
			break;
		case NoteType::Damage:
			archetype += "Damage";
			break;
		default:
			PRINT_DEBUG("Unknown tap note");
			archetype += "Anchor";
			break;
		}
		archetype += "Note";
		return archetype;
	}

	std::string PySekaiEngine::getHoldNoteArchetype(const Note& note, const HoldNote& holdNote)
	{
		std::string archetype = (note.dummy ? "Fake" : "");
		// No need to handle Damage type yet, Hold can only have normal note
		archetype += (note.critical ? "Critical" : "Normal");
		if (note.ID == holdNote.start.ID)
		{
			if (holdNote.startType != HoldNoteType::Normal)
				return "AnchorNote";
			archetype += "Head";
			if (note.friction)
				archetype += "Trace";
			else
				archetype += "Tap";
		}
		else if (note.ID == holdNote.end)
		{
			if (holdNote.endType != HoldNoteType::Normal)
				return "AnchorNote";
			archetype += "Tail";
			if (note.friction)
				archetype += "Trace";
			if (note.isFlick())
				archetype += "Flick";
			if (!note.friction && !note.isFlick())
				archetype += "Release";
		}
		else
		{
			int idx = findHoldStep(holdNote, note.ID);
			switch (holdNote.steps[idx].type)
			{
			case HoldStepType::Normal:
			case HoldStepType::Skip:
				archetype += "Tick";
				break;
			case HoldStepType::Hidden:
				return "AnchorNote";
			default: // Do something about this
				archetype += "Tap";
				break;
			}
		}
		archetype += "Note";
		return archetype;
	}

	void PySekaiEngine::insertTransientTickNote(const Sonolus::LevelDataEntity& head,
	                                            const Sonolus::LevelDataEntity& tail,
	                                            const Sonolus::LevelDataEntity& start,
	                                            std::vector<Sonolus::LevelDataEntity>& entities)
	{
		double startHalfBeat = start.getDataValue<RealType>("#BEAT") * 2;
		double headHalfBeat;
		double headFracHalfBeat =
		    std::modf(head.getDataValue<RealType>("#BEAT") * 2, &headHalfBeat);
		bool skips = (headHalfBeat <= startHalfBeat || headFracHalfBeat != 0) ? 1 : 0;
		int endHalfBeat = std::ceil(tail.getDataValue<RealType>("#BEAT") * 2);
		// Copying the name since they are apart of entities list. They may relocate when inserting.
		std::string headName = head.name, tailName = tail.name;
		for (int halfBeat = headHalfBeat + skips; halfBeat < endHalfBeat; ++halfBeat)
		{
			entities.emplace_back(LevelDataEntity{ "TransientHiddenTickNote",
			                                       { { "#BEAT", halfBeat / 2. },
			                                         { "isAttached", 1 },
			                                         { "attachHead", headName },
			                                         { "attachTail", tailName } } });
		}
	}

	void PySekaiEngine::estimateAttachEntity(Sonolus::LevelDataEntity& attach,
	                                         const Sonolus::LevelDataEntity& head,
	                                         const Sonolus::LevelDataEntity& tail)
	{
		int easeNumeric;
		RealType headBeat, headLane, headSize, tailBeat, tailLane, tailSize, attachBeat;
		if (!head.tryGetDataValue("#BEAT", headBeat) || !head.tryGetDataValue("lane", headLane) ||
		    !head.tryGetDataValue("size", headSize) || !tail.tryGetDataValue("#BEAT", tailBeat) ||
		    !tail.tryGetDataValue("lane", tailLane) || !tail.tryGetDataValue("size", tailSize) ||
		    !head.tryGetDataValue("connectorEase", easeNumeric) ||
		    !attach.tryGetDataValue("#BEAT", attachBeat))
			return;
		RealType ratio = unlerpD(headBeat, tailBeat, attachBeat);
		float (*easeFunc)(float, float, float);
		switch (easeNumeric)
		{
		default:
		case 1:
			easeFunc = lerp;
			break;
		case 2:
			easeFunc = easeIn;
			break;
		case 3:
			easeFunc = easeOut;
			break;
		}
		attach.data["lane"] = easeFunc(headLane, tailLane, ratio);
		attach.data["size"] = easeFunc(headSize, tailSize, ratio);
	}

	int PySekaiEngine::toDirectionNumeric(FlickType flick)
	{
		switch (flick)
		{
		case FlickType::Left:
			return 1;
		case FlickType::Right:
			return 2;
		case FlickType::Down:
			return 3;
		case FlickType::DownLeft:
			return 4;
		case FlickType::DownRight:
			return 5;
		default:
			PRINT_DEBUG("Unknown FlickType");
			[[fallthrough]];
		case FlickType::None:
		case FlickType::Default:
			return 0;
		}
	}

	int PySekaiEngine::toEaseNumeric(EaseType ease)
	{
		switch (ease)
		{
		case EaseType::Linear:
			return 1;
		case EaseType::EaseIn:
			return 2;
		case EaseType::EaseOut:
			return 3;
		case EaseType::EaseInOut:
			return 4;
		case EaseType::EaseOutIn:
			return 5;
		default:
			PRINT_DEBUG("Unknown EaseType");
			return 1;
		}
	}

	int PySekaiEngine::toEffectNumeric(SoundEffectType effect)
	{
		switch (effect)
		{
		case SoundEffectType::None:
			return 1;
		case SoundEffectType::TapPerfect:
			return 2;
		case SoundEffectType::Flick:
			return 3;
		case SoundEffectType::Trace:
			return 4;
		case SoundEffectType::Tick:
			return 5;
		case SoundEffectType::CritTap:
			return 6;
		case SoundEffectType::CritFlick:
			return 7;
		case SoundEffectType::CritTrace:
			return 8;
		case SoundEffectType::CritTick:
			return 9;
		case SoundEffectType::Damage:
			return 10;
		default:
			PRINT_DEBUG("Unknown SoundEffectType");
			[[fallthrough]];
		case SoundEffectType::Default:
			return 0;
		}
	}

	int PySekaiEngine::toLayerNumeric(HoldStepLayer layer)
	{
		switch (layer)
		{
		case HoldStepLayer::Top:
			return 0;
		case HoldStepLayer::Bottom:
			return 1;
		case HoldStepLayer::Under:
			return 2;
		case HoldStepLayer::Over:
			return 3;
		default:
			PRINT_DEBUG("Unknown HoldStepLayer");
			return 0;
		}
	}

	int PySekaiEngine::toKindNumeric(bool critical, const HoldNote* hold)
	{
		bool isGuideHold = hold && hold->isGuide();
		if (!isGuideHold)
		{
			bool isDummyHold = hold && hold->dummy;
			if (!isDummyHold)
				return (critical ? 2 : 1);
			else
				return (critical ? 52 : 51);
		}
		else
		{
			switch (hold->guideColor)
			{
			case GuideColor::Neutral:
				return 101;
			case GuideColor::Red:
				return 102;
			case GuideColor::Green:
				return 103;
			case GuideColor::Blue:
				return 104;
			case GuideColor::Yellow:
				return 105;
			case GuideColor::Purple:
				return 106;
			case GuideColor::Cyan:
				return 107;
			case GuideColor::Black:
				return 108;
			default:
				PRINT_DEBUG("Unknown segment kind");
				return 0;
			}
		}
	}
}
