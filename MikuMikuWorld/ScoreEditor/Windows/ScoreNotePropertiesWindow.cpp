#include "ScoreEditorWindows.h"
#include "../../ApplicationConfiguration.h"
#include "../../Constants.h"
#include "../../NoteTypes.h"
#include "ScoreContext.h"
#include "HiSpeedEdit.h"
#include "../../UI.h"
#include "../../Utilities.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <stdexcept>

namespace MikuMikuWorld
{
	void ScoreNotePropertiesWindow::update(ScoreContext& context, int currentDivision)
	{
		auto numSelected = context.selectedNotes.size() + context.selectedHiSpeedChanges.size() +
		                   context.selectedMetaEvents.size();
		if (numSelected == 0)
		{
			ImGui::Text("%s", getString("note_properties_not_selected"));
			return;
		}

		// Capture the score once, immediately before the first real change in this frame.
		bool edited = false;
		auto beginChange = [&] {
			if (!edited)
				context.history.beginEdit("Edit selection", context.score, ImGui::GetActiveID());
			edited = true;
		};

		if (!context.selectedMetaEvents.empty() && context.selectedNotes.empty() &&
		    context.selectedHiSpeedChanges.empty())
		{
			if (context.selectedMetaEvents.size() > 1)
			{
				ImGui::Text("%s", getString("multi_meta"));
				return;
			}

			const SelectedMetaEvent selectedMeta = *context.selectedMetaEvents.begin();
			int selectedTick = context.getMetaEventTick(selectedMeta);
			if (selectedTick < 0)
			{
				ImGui::Text("%s", getString("note_properties_not_selected"));
				return;
			}

			if (ImGui::CollapsingHeader(IO::concat(ICON_FA_COG, getString("general"), " ").c_str(),
			                            ImGuiTreeNodeFlags_DefaultOpen))
			{
				UI::beginPropertyColumns();
				double beat = selectedTick / static_cast<float>(TICKS_PER_BEAT);
				UI::propertyLabel(getString("beat"));
				ImGui::SetNextItemWidth(-1);
				double step = 4.0 / (currentDivision > 0 ? currentDivision : 4);
				double step_fast = step * 4.0;
				bool beatChanged =
				    ImGui::InputDouble(IO::concat("##", getString("beat")).c_str(), &beat, step,
				                       step_fast, "%.3f");
				ImGui::NextColumn();

				if (beatChanged)
					selectedTick = static_cast<int>(std::round(beat * TICKS_PER_BEAT));
				const bool tickChanged = config.showTickInProperties &&
				                         UI::addIntProperty(getString("tick"), selectedTick);
				if (beatChanged || tickChanged)
					edited = context.setMetaEventTick(selectedMeta, selectedTick, ImGui::GetActiveID());
				UI::endPropertyColumns();
			}

			if (ImGui::CollapsingHeader(getString("meta_event"),
			                            ImGuiTreeNodeFlags_DefaultOpen))
			{
				UI::beginPropertyColumns();
				switch (selectedMeta.kind)
				{
				case MetaEventKind::Waypoint:
					for (Waypoint& waypoint : context.score.waypoints)
					{
						if (waypoint.runtimeId != selectedMeta.key)
							continue;
						auto name = waypoint.name;
						UI::addStringProperty(getString("waypoint_name"), name);
						if (name != waypoint.name)
						{
							beginChange();
							waypoint.name = std::move(name);
						}
					}
					break;
				case MetaEventKind::Bpm:
					for (Tempo& tempo : context.score.tempoChanges)
					{
						if (tempo.runtimeId != selectedMeta.key)
							continue;
						float bpm = tempo.bpm;
						if (UI::addFloatProperty(getString("bpm"), bpm, "%g"))
						{
							beginChange();
							tempo.bpm = std::clamp(bpm, static_cast<float>(MIN_BPM),
							                       static_cast<float>(MAX_BPM));
						}
					}
					break;
				case MetaEventKind::TimeSignature:
					if (context.score.timeSignatures.find((int)selectedMeta.key) !=
					    context.score.timeSignatures.end())
					{
						int selectedMeasure = (int)selectedMeta.key;
						TimeSignature& ts = context.score.timeSignatures[selectedMeasure];
						int measure = ts.measure;
						if (measure == 0)
						{
							UI::addReadOnlyProperty(getString("measure"), measure);
						}
						else if (UI::addIntProperty(getString("measure"), measure, 0, INT_MAX))
						{
							if (measure != selectedMeasure &&
							    context.score.timeSignatures.find(measure) ==
							        context.score.timeSignatures.end())
							{
								beginChange();
								TimeSignature moved = ts;
								context.score.timeSignatures.erase(selectedMeasure);
								moved.measure = measure;
								context.score.timeSignatures[measure] = moved;
								context.selectedMetaEvents.clear();
								context.selectedMetaEvents.insert(
								    { MetaEventKind::TimeSignature, static_cast<id_t>(measure) });
								selectedMeasure = measure;
							}
						}
						auto updatedTsIt = context.score.timeSignatures.find(selectedMeasure);
						if (updatedTsIt == context.score.timeSignatures.end())
							break;
						auto updatedTs = updatedTsIt->second;
						if (UI::timeSignatureSelect(updatedTs.numerator, updatedTs.denominator))
						{
							beginChange();
							updatedTs.numerator =
							    std::clamp(abs(updatedTs.numerator), MIN_TIME_SIGNATURE,
							               MAX_TIME_SIGNATURE_NUMERATOR);
							updatedTs.denominator =
							    std::clamp(abs(updatedTs.denominator), MIN_TIME_SIGNATURE,
							               MAX_TIME_SIGNATURE_DENOMINATOR);
							updatedTsIt->second = updatedTs;
						}
					}
					break;
				case MetaEventKind::Skill:
					if (context.score.skills.find(selectedMeta.key) != context.score.skills.end())
					{
						SkillTrigger& skill = context.score.skills[selectedMeta.key];
						int level = skill.level;
						auto effect = skill.effect;
						if (UI::addSelectProperty(getString("skill_effect"), effect, skillEffectTypes,
						                          arrayLength(skillEffectTypes)))
						{
							beginChange();
							skill.effect = effect;
						}
						if (UI::addIntProperty(getString("skill_level"), level, "Lv.%d", 1, 4))
						{
							beginChange();
							skill.level = static_cast<uint8_t>(std::clamp(level, 1, 4));
						}
					}
					break;
				case MetaEventKind::FeverStart:
				case MetaEventKind::FeverEnd:
				{
					auto fever = context.score.fever;
					bool changed = UI::addIntProperty(getString("fever_start_tick"), fever.startTick, -1, INT_MAX);
					changed |= UI::addIntProperty(getString("fever_end_tick"), fever.endTick, -1, INT_MAX);
					if (changed)
					{
						beginChange();
						if (fever.startTick >= 0 && fever.endTick >= 0)
							fever.endTick = std::max(fever.startTick, fever.endTick);
						context.score.fever = fever;
					}
				}
					break;
				}
				UI::endPropertyColumns();
			}

			if (edited)
				context.refreshAfterEdit(false);
			return;
		}

		if (numSelected > 1)
			ImGui::TextWrapped(getString("selection_count"), (int)context.selectedNotes.size(),
			                   (int)context.selectedHiSpeedChanges.size());

		int selectedTick;
		int selectedLayer;
		try
		{
			selectedTick =
			    context.selectedNotes.size() >= 1
			        ? context.score.notes.at(*context.selectedNotes.begin()).tick
			        : context.score.hiSpeedChanges.at(*context.selectedHiSpeedChanges.begin()).tick;
			selectedLayer =
			    context.selectedNotes.size() >= 1
			        ? context.score.notes.at(*context.selectedNotes.begin()).layer
			        : context.score.hiSpeedChanges.at(*context.selectedHiSpeedChanges.begin())
			              .layer;
		}
		catch (const std::out_of_range& e)
		{
			ImGui::Text("%s", getString("note_properties_not_selected"));
			return;
		}

		if (ImGui::CollapsingHeader(IO::concat(ICON_FA_COG, getString("general"), " ").c_str(),
		                            ImGuiTreeNodeFlags_DefaultOpen))
		{
			UI::beginPropertyColumns();

			bool mixedTick = false, mixedLayer = false;
			auto inspect = [&](const auto& item) {
				mixedTick |= item.tick != selectedTick;
				mixedLayer |= item.layer != selectedLayer;
			};
			if (numSelected > 1)
			{
				for (auto id : context.selectedNotes) inspect(context.score.notes.at(id));
				for (auto id : context.selectedHiSpeedChanges) inspect(context.score.hiSpeedChanges.at(id));
			}
			double beat = selectedTick / static_cast<double>(TICKS_PER_BEAT);

			double step = 4.0 / (currentDivision > 0 ? currentDivision : 4);
			double step_fast = step * 4.0;
			
			bool beatChanged = false;
			if (mixedTick)
				beatChanged = UI::addMixedNumberProperty(getString("beat"), beat);
			else
			{
				UI::propertyLabel(getString("beat"));
				beatChanged = ImGui::InputDouble("##beat", &beat, step, step_fast, "%.3f");
				ImGui::NextColumn();
			}

			if (beatChanged)
				selectedTick = (int)std::clamp(std::round(beat * TICKS_PER_BEAT), 0.0, (double)INT_MAX);
			const bool tickChanged = config.showTickInProperties &&
			    (mixedTick ? UI::addMixedNumberProperty(getString("tick"), selectedTick)
			               : UI::addIntProperty(getString("tick"), selectedTick));
			if (beatChanged || tickChanged)
			{
				beginChange();
				for (auto id : context.selectedNotes)
					context.score.notes.at(id).tick = selectedTick;
				for (auto id : context.selectedHiSpeedChanges)
					context.score.hiSpeedChanges.at(id).tick = selectedTick;
			}

			UI::propertyLabel(getString("layer"));
			const std::string layer_name = mixedLayer ? getString("mixed_values") : context.score.layers[selectedLayer].name;
			if (ImGui::BeginCombo(IO::concat("##", getString("layer")).c_str(), layer_name.c_str()))
			{
				for (int i = 0; i < context.score.layers.size(); i++)
				{
					auto& layer = context.score.layers[i];
					bool selected = !mixedLayer && selectedLayer == i;
					if (ImGui::Selectable(layer.name.c_str(), selected))
					{
						beginChange();
						for (auto& id : context.selectedNotes)
						{
							context.score.notes.at(id).layer = i;
						}
						for (auto& id : context.selectedHiSpeedChanges)
						{
							context.score.hiSpeedChanges.at(id).layer = i;
						}
					}
				}
				ImGui::EndCombo();
			}

			UI::endPropertyColumns();
		}

		if (context.selectedNotes.size() >= 1)
		{
			bool isGuide = false;

			bool multipleHold = false;
			int holdIndex = -1;
			for (id_t id : context.selectedNotes)
			{
				const Note& n = context.score.notes.at(id);
				if (n.isHold())
				{
					auto prevHoldIndex = holdIndex;
					if (n.getType() == NoteType::Hold)
					{
						holdIndex = id;
					}
					else
					{
						holdIndex = n.parentID;
					}
					if (prevHoldIndex != -1 && prevHoldIndex != holdIndex)
					{
						multipleHold = true;
						break;
					}
				}
			}

			Note note = context.score.notes.at(*context.selectedNotes.begin());
			auto mixed = [&](auto member) {
				return std::any_of(context.selectedNotes.begin(), context.selectedNotes.end(),
				    [&](id_t id) { return context.score.notes.at(id).*member != note.*member; });
			};
			bool widthChanged = false;
			if (ImGui::CollapsingHeader(
			        IO::concat(ICON_FA_COG, getString("note_properties_note"), " ").c_str(),
			        ImGuiTreeNodeFlags_DefaultOpen))
			{
				UI::beginPropertyColumns();

				if (mixed(&Note::lane) ? UI::addMixedNumberProperty(getString("lane"), note.lane)
				                         : UI::addFloatProperty(getString("lane"), note.lane, "%.2f"))
				{
					beginChange();
					for (auto& id : context.selectedNotes)
					{
						context.score.notes.at(id).lane = note.lane;
					}
				}

				if (mixed(&Note::width) ? UI::addMixedNumberProperty(getString("width"), note.width)
				                         : UI::addFloatProperty(getString("width"), note.width, "%.2f"))
				{
					beginChange();
					widthChanged = true;
					for (auto& id : context.selectedNotes)
					{
						auto& localNote = context.score.notes.at(id);
						if (localNote.isHold())
						{
							auto& hold = context.score.holdNotes.at(
							    localNote.parentID == -1 ? id : localNote.parentID);
							if (!((localNote.getType() == NoteType::Hold &&
							       hold.startType == HoldNoteType::Normal) ||
							      (localNote.getType() == NoteType::HoldMid &&
							       hold.steps.at(findHoldStep(hold, localNote.ID)).type ==
							           HoldStepType::Normal) ||
							      (localNote.getType() == NoteType::HoldEnd &&
							       hold.endType == HoldNoteType::Normal)))
							{
								localNote.width = std::max(0.0f, note.width);
								continue;
							}
						}

						localNote.width = std::max(0.5f, note.width);
					}
				}
			}

			if (context.hasHoldInSelection())
			{
				if (!multipleHold)
				{
					auto& hold = context.score.holdNotes.at(holdIndex);
					auto& holdStart = context.score.notes.at(hold.start.ID);

					isGuide = hold.isGuide();
					if (widthChanged && context.score.notes.at(note.ID).width == 0 && !isGuide)
					{
						if (note.getType() == NoteType::Hold)
						{
							hold.startType = HoldNoteType::Hidden;
						}
						else if (note.getType() == NoteType::HoldEnd)
						{
							hold.endType = HoldNoteType::Hidden;
						}
					}

					if (!isGuide)
					{
						if (note.getType() == NoteType::Hold || note.getType() == NoteType::HoldEnd)
						{
							if (UI::addCheckboxProperty(getString("trace"), note.friction, mixed(&Note::friction)))
							{
								beginChange();
								for (auto& id : context.selectedNotes)
								{
									auto& n = context.score.notes.at(id);
									if (n.canTrace())
									{
										n.friction = note.friction;
									}
								}
							}
						}
						if (UI::addCheckboxProperty(getString("critical"), note.critical, mixed(&Note::critical)))
						{
							beginChange();
							context.score.notes.at(hold.start.ID).critical = note.critical;
							for (auto& step : hold.steps)
							{
								context.score.notes.at(step.ID).critical = note.critical;
							}
							context.score.notes.at(hold.end).critical = note.critical;
							for (auto& id : context.selectedNotes)
							{
								context.score.notes.at(id).critical = note.critical;
							}
						}

						bool selectingAnyDummy = !std::all_of(
						    context.selectedNotes.begin(), context.selectedNotes.end(),
						    [&](id_t id)
						    {
							    auto& n = context.score.notes.at(id);
							    if (!n.isHold())
								    return false;
							    auto& h = context.score.holdNotes.at(
							        n.getType() == NoteType::Hold ? n.ID : n.parentID);
							    switch (n.getType())
							    {
							    case NoteType::Hold:
								    return h.startType == HoldNoteType::Hidden;
							    case NoteType::HoldEnd:
								    return h.endType == HoldNoteType::Hidden;
							    case NoteType::HoldMid:
								    return h[findHoldStep(h, id)].type == HoldStepType::Hidden;
							    }
							    return false;
						    });

						if (selectingAnyDummy &&
						    UI::addCheckboxProperty(getString("dummy"), note.dummy, mixed(&Note::dummy)))
						{
							beginChange();
							for (auto& id : context.selectedNotes)
							{
								auto& n = context.score.notes.at(id);
								n.dummy = note.dummy;
								if (n.dummy)
									n.soundEffect = SoundEffectType::Default;
							}
						}
					}

					if (note.getType() == NoteType::HoldEnd && !isGuide)
					{
						if (UI::addFlickSelectPropertyWithNone(getString("flick"), note.flick,
						                                       flickDirectionKeys,
						                                       arrayLength(flickDirectionKeys), mixed(&Note::flick)))
						{
							beginChange();
							context.score.notes.at(note.ID).flick = note.flick;
							context.score.notes.at(hold.start.ID).flick = note.flick;
							for (auto& id : context.selectedNotes)
							{
								auto& n = context.score.notes.at(id);
								if (!n.isHold())
								{
									n.flick = note.flick;
								}
							}
						}
					}
				}
			}
			else
			{
				if (UI::addCheckboxProperty(getString("trace"), note.friction, mixed(&Note::friction)))
				{
					beginChange();
					for (auto& id : context.selectedNotes)
					{
						auto& n = context.score.notes.at(id);
						if (n.canTrace())
						{
							n.friction = note.friction;
						}
					}
				}
				if (UI::addCheckboxProperty(getString("critical"), note.critical, mixed(&Note::critical)))
				{
					beginChange();
					for (auto& id : context.selectedNotes)
					{
						context.score.notes.at(id).critical = note.critical;
					}
				}
				if (UI::addFlickSelectPropertyWithNone(getString("flick"), note.flick,
				                                       flickDirectionKeys,
				                                       arrayLength(flickDirectionKeys), mixed(&Note::flick)))
				{
					beginChange();
					for (auto& id : context.selectedNotes)
					{
						auto& n = context.score.notes.at(id);
						if (n.canFlick())
						{
							n.flick = note.flick;
						}
					}
				}

				if (UI::addCheckboxProperty(getString("dummy"), note.dummy, mixed(&Note::dummy)))
				{
					beginChange();
					for (auto& id : context.selectedNotes)
					{
						auto& n = context.score.notes.at(id);
						n.dummy = note.dummy;
						if (n.dummy)
							n.soundEffect = SoundEffectType::Default;
					}
				}
			}

			bool hasEditableSoundEffect = false, mixedSound = false;
			SoundEffectType soundEffect = note.soundEffect;
			for (auto id : context.selectedNotes)
			{
				auto& n = context.score.notes.at(id);
				if (!n.canSoundEffect())
					continue;
				if (!hasEditableSoundEffect)
					soundEffect = n.soundEffect;
					else if (n.soundEffect != soundEffect)
						mixedSound = true;
				hasEditableSoundEffect = true;
			}

			if (hasEditableSoundEffect &&
			    UI::addSelectProperty(getString("sound_effect"), soundEffect,
			                          soundEffectTypes, arrayLength(soundEffectTypes), mixedSound))
			{
				beginChange();
				for (auto& id : context.selectedNotes)
				{
					auto& n = context.score.notes.at(id);
					if (n.canSoundEffect())
						n.soundEffect = soundEffect;
				}
			}

			UI::endPropertyColumns();
			if (context.hasHoldInSelection())
			{
				if (ImGui::CollapsingHeader(IO::concat(ICON_FA_COG,
				                                       isGuide
				                                           ? getString("note_properties_guide")
				                                           : getString("note_properties_hold_note"),
				                                       " ")
				                                .c_str(),
				                            ImGuiTreeNodeFlags_DefaultOpen))
				{

					if (multipleHold)
					{
						ImGui::Text("%s", getString("note_properties_many_hold_notes"));
					}
					else
					{
						auto& hold = context.score.holdNotes.at(holdIndex);
						auto& holdStart = context.score.notes.at(hold.start.ID);

						int stepIndex = findHoldStep(hold, note.ID);

						UI::beginPropertyColumns();

						bool hasEaseable = false;
						Note easeableNote;
						bool hasStepType = false;
						Note stepTypeNote;
						bool hasStepLayer = false;
						Note stepLayerNote;
						for (auto id : context.selectedNotes)
						{
							auto& n = context.score.notes.at(id);
							if (n.hasEase())
							{
								if (!hasEaseable)
								{
									easeableNote = n;
								}
								hasEaseable = true;
							}
							if (context.score.notes.at(id).getType() == NoteType::HoldMid)
							{
								if (!hasStepType)
								{
									stepTypeNote = n;
								}
								hasStepType = true;
							}
							if (n.getType() == NoteType::Hold || n.getType() == NoteType::HoldMid)
							{
								if (!hasStepLayer)
								{
									stepLayerNote = n;
								}
								hasStepLayer = true;
							}
						}

						if (hasEaseable)
						{
							int stepIndex = findHoldStep(hold, easeableNote.ID);
							auto ease = easeableNote.getType() == NoteType::Hold
							                ? hold.start.ease
							                : hold.steps.at(stepIndex == -1 ? 0 : stepIndex).ease;
							if (UI::addSelectProperty(getString("ease_type"), ease, easeTypes,
							                          arrayLength(easeTypes)))
							{
								beginChange();
								for (auto id : context.selectedNotes)
								{
									auto& note = context.score.notes.at(id);
									if (note.hasEase())
									{
										if (note.getType() == NoteType::Hold)
										{
											hold.start.ease = ease;
										}
										else
										{
											auto& step = hold.steps.at(findHoldStep(hold, note.ID));
											step.ease = ease;
										}
									}
								}
							}
						}

						if (hasStepType)
						{
							int stepIndex = findHoldStep(hold, stepTypeNote.ID);
							auto stepType = hold.steps.at(stepIndex).type;

							if (UI::addSelectProperty(getString("step_type"), stepType, stepTypes,
							                          arrayLength(stepTypes)))
							{
								beginChange();
								for (auto id : context.selectedNotes)
								{
									auto& note = context.score.notes.at(id);
									if (note.getType() == NoteType::HoldMid)
									{
										auto& step = hold.steps.at(findHoldStep(hold, note.ID));
										step.type = stepType;
									}
								}
							}
						}

						if (hasStepLayer)
						{
							HoldStepLayer stepLayer = HoldStepLayer::Top;
							if (stepLayerNote.getType() == NoteType::Hold)
							{
								stepLayer = hold.start.layer;
							}
							else
							{
								int stepIndex = findHoldStep(hold, stepLayerNote.ID);
								if (stepIndex != -1)
								{
									stepLayer = hold.steps.at(stepIndex).layer;
								}
							}

							if (UI::addSelectProperty(getString("hold_step_layer"), stepLayer,
							                          holdStepLayers, arrayLength(holdStepLayers)))
							{
								beginChange();
								for (auto id : context.selectedNotes)
								{
									auto& note = context.score.notes.at(id);
									if (note.getType() == NoteType::Hold)
									{
										hold.start.layer = stepLayer;
									}
									else if (note.getType() == NoteType::HoldMid)
									{
										int localStepIndex = findHoldStep(hold, note.ID);
										if (localStepIndex != -1)
										{
											hold.steps.at(localStepIndex).layer = stepLayer;
										}
									}
								}
							}
						}

						if (isGuide)
						{
							auto color = hold.guideColor;
							auto fade = hold.fadeType;
							bool changed = UI::addSelectProperty(getString("guide_color"), color,
							                                     guideColorsForString, arrayLength(guideColors));
							changed |= UI::addSelectProperty(getString("fade_type"), fade, fadeTypes,
							                                 arrayLength(fadeTypes));
							if (changed)
							{
								beginChange();
								hold.guideColor = color;
								hold.fadeType = fade;
							}
						}
						else
						{
							auto holdType =
							    note.getType() == NoteType::Hold ? hold.startType : hold.endType;
							if (UI::addSelectProperty(getString("hold_type"), holdType, holdTypes,
							                          2))
							{
								beginChange();
								for (auto id : context.selectedNotes)
								{
									auto& note = context.score.notes.at(id);
									if (note.getType() == NoteType::Hold)
									{
										hold.startType = holdType;
									}
									else
									{
										hold.endType = holdType;
									}
								}
							}

							bool dummy = hold.dummy;
							if (UI::addCheckboxProperty(getString("hold_dummy"), dummy))
							{
								beginChange();
								hold.dummy = dummy;
							}
						}
					}
				}

				UI::endPropertyColumns();
			}
		}
		if (context.selectedHiSpeedChanges.size() >= 1)
		{
			HiSpeedEdit edit;
			auto input = context.score.hiSpeedChanges.at(*context.selectedHiSpeedChanges.begin());
			auto mixed = [&](auto member) {
				return std::any_of(context.selectedHiSpeedChanges.begin(), context.selectedHiSpeedChanges.end(),
				    [&](id_t id) { return context.score.hiSpeedChanges.at(id).*member != input.*member; });
			};
			if (ImGui::CollapsingHeader(
			        IO::concat(ICON_FA_FAST_FORWARD, getString("note_properties_hi_speed"), " ")
			            .c_str(),
			        ImGuiTreeNodeFlags_DefaultOpen))
			{
				UI::beginPropertyColumns();
				edit.speed = mixed(&HiSpeedChange::speed)
				    ? UI::addMixedNumberProperty(getString("hi_speed_speed"), input.speed)
				    : UI::addFloatProperty(getString("hi_speed_speed"), input.speed, "%.3f");
				edit.ease = UI::addSelectProperty(getString("hi_speed_ease"), input.ease, hiSpeedEaseNames,
				                                  arrayLength(hiSpeedEaseNames), mixed(&HiSpeedChange::ease));
				edit.skips = mixed(&HiSpeedChange::skips)
				    ? UI::addMixedNumberProperty(getString("hi_speed_skip_beat"), input.skips)
				    : UI::addFloatProperty(getString("hi_speed_skip_beat"), input.skips,
				                           IO::formatString("%%.3f %s", getString("beat")).c_str());
				edit.hideNotes = UI::addCheckboxProperty(getString("hi_speed_hide_notes"),
				                                         input.hideNotes, mixed(&HiSpeedChange::hideNotes));
				UI::endPropertyColumns();
			}

			if (edit.changed())
			{
				beginChange();
				for (auto id : context.selectedHiSpeedChanges)
					edit.apply(context.score.hiSpeedChanges.at(id), input);
			}
		}

		if (edited)
			context.refreshAfterEdit(false);
	}
}
