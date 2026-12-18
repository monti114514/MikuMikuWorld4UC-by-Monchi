#include "ScoreEditorWindows.h"
#include "Inspector.h"
#include "ScoreContext.h"
#include "HiSpeedEdit.h"
#include "../../Utilities.h"
#include <algorithm>
#include <cmath>

namespace MikuMikuWorld
{
	using namespace Inspector;

	namespace
	{
		const char* selectionName(const Note& note, const Score& score)
		{
			if (note.isHold())
			{
				const auto& hold = score.holdNotes.at(note.getType() == NoteType::Hold ? note.ID : note.parentID);
				if (hold.isGuide()) return "guide";
				if (note.getType() == NoteType::HoldMid) return "hold_step";
				return note.getType() == NoteType::Hold ? "inspector_head" : "inspector_tail";
			}
			if (note.getType() == NoteType::Damage) return "damage";
			if (note.isFlick()) return "flick";
			return note.friction ? "trace" : "tap";
		}

		void selectionTitle(const char* label, const Score& score, int tick)
		{
			{
				Typography::Scope font(Typography::Role::Section);
				ImGui::AlignTextToFramePadding();
				ImGui::TextWrapped("%s", label);
			}
			if (tick < 0 || score.timeSignatures.empty()) return;
			const int bar = accumulateMeasures(tick, TICKS_PER_BEAT, score.timeSignatures);
			const auto pos = IO::formatString(getString("inspector_measure"), bar);
			Typography::Scope font(Typography::Role::Caption);
			const float w = ImGui::CalcTextSize(pos.c_str()).x;
			if (ImGui::GetContentRegionAvail().x > ImGui::GetItemRectSize().x + w + 8*unit())
			{
				ImGui::SameLine();
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - w);
				ImGui::TextColored(Layout::muted(), "%s", pos.c_str());
			}
		}

		// Keep related values side by side, with labels above both inputs.
		template<class Draw>
		void pairedFields(const char* first, const char* second, Draw draw)
		{
			const float s = unit(), gap = 10*s;
			const float room = ImGui::GetContentRegionAvail().x - 6*s;
			const bool two = second && room >= 160*s;
			const float w = std::max(1.f, two ? (room-gap)/2 : room);
			ImGui::Indent(3*s);
			const auto origin = ImGui::GetCursorScreenPos();
			auto field = [&](const char* key, bool right) {
				ImGui::PushID(key);
				ImGui::BeginGroup();
				{
					Typography::Scope captionFont(Typography::Role::Caption);
					ImGui::TextColored(Layout::muted(), "%s", getString(key));
				}
				ImGui::Dummy({0, 3*s});
				draw(right, w);
				ImGui::EndGroup();
				ImGui::PopID();
			};
			field(first, false);
			if (second)
			{
				// SameLine would carry the first input's frame padding into the second label.
				if (two) ImGui::SetCursorScreenPos(origin + ImVec2{w+gap,0});
				else ImGui::Dummy({0, 5*s});
				field(second, true);
			}
			ImGui::Unindent(3*s);
			ImGui::Dummy({0, 5*s});
		}

		bool editTime(int& tick, int division)
		{
			bool changed = false;
			pairedFields("beat", config.showTickInProperties ? "tick" : nullptr, [&](bool ticks, float w) {
				if (ticks)
				{
					if (UI::numberField("##value", ImGuiDataType_S32, &tick, "%d", "", w))
					{
						tick = std::max(0, tick);
						changed = true;
					}
					return;
				}
				double beat = tick / double(TICKS_PER_BEAT);
				changed = UI::numberField("##value", ImGuiDataType_Double, &beat, "%.3f", "", w);
				if (ImGui::IsItemActive())
				{
					const int delta = (int)ImGui::IsKeyPressed(ImGuiKey_UpArrow) - (int)ImGui::IsKeyPressed(ImGuiKey_DownArrow);
					if (delta)
					{
						beat += delta * (ImGui::GetIO().KeyShift ? 16.0 : 4.0) / std::max(1, division);
						changed = true;
					}
				}
				changed &= std::isfinite(beat);
				if (changed) tick = (int)std::clamp(std::round(beat*TICKS_PER_BEAT), 0.0, double(INT_MAX));
			});
			return changed;
		}

		bool mixedSpeed(const char* label, float& value, bool mixed, const char* suffix)
		{
			if (!mixed) return number(label, value, "%.3f", suffix);
			Field field(label, 108);
			return mixedInput("##value", value, field.width);
		}

	}

	// A heterogeneous time selection must not collapse onto the first digit typed.
	bool ScoreNotePropertiesWindow::editMixedTime(ImGuiID selection, int count, int& tick)
	{
		if (draftSelection != selection || (editTicks && !config.showTickInProperties))
		{
			draftSelection = selection;
			draftBeat.clear();
			draftTick.clear();
			editTicks = false;
		}
		ImGui::PushID((int)selection);
		pairedFields("beat", config.showTickInProperties ? "tick" : nullptr, [&](bool ticks, float w) {
			auto& text = ticks ? draftTick : draftBeat;
			ImGui::SetNextItemWidth(w);
			if (ImGui::InputTextWithHint("##draft", getString("mixed_values"), &text,
			                             ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll))
			{
				editTicks = ticks;
				(ticks ? draftBeat : draftTick).clear();
			}
		});
		const auto& text = editTicks ? draftTick : draftBeat;
		bool apply = false;
		if (!text.empty())
		{
			double parsed{};
			const auto end = text.data() + text.size();
			const auto result = std::from_chars(text.data(), end, parsed);
			const double next = std::round(parsed * (editTicks ? 1 : TICKS_PER_BEAT));
			const bool valid = result.ec == std::errc{} && result.ptr == end && parsed >= 0 &&
			                   (!editTicks || parsed == next) && next <= INT_MAX;
			if (valid) ImGui::TextWrapped(getString("inspector_align"), count, next/TICKS_PER_BEAT);
			else caption(getString("inspector_invalid_time"));
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			const float w = std::max(1.f, (ImGui::GetContentRegionAvail().x - gap)/2);
			const bool cancel = Layout::quietButton(getString("cancel"), {w,0}) || ImGui::IsKeyPressed(ImGuiKey_Escape);
			ImGui::SameLine();
			ImGui::BeginDisabled(!valid);
			apply = UI::primaryButton(getString("prefs_accept"), {w,0}) && !cancel;
			ImGui::EndDisabled();
			if (apply) tick = (int)next;
			if (apply || cancel) draftSelection = 0;
			ImGui::Dummy({0, 4*unit()});
		}
		ImGui::PopID();
		return apply;
	}

	void ScoreNotePropertiesWindow::update(ScoreContext& context, int currentDivision)
	{
		const auto& notes = context.selectedNotes;
		const auto& speeds = context.selectedHiSpeedChanges;
		auto& score = context.score;
		const int count = (int)(notes.size() + speeds.size());
		if (count < 2) draftSelection = 0;
		if (count == 0 && context.selectedMetaEvents.empty())
		{
			const float s = unit();
			const float room = ImGui::GetContentRegionAvail().x;
			const float width = std::max(1.f, std::min(room - 12*s, 235*s));
			ImGui::Dummy({0, std::max(0.f, (ImGui::GetContentRegionAvail().y - 100*s)*0.4f)});
			auto center = [&](const char* text, ImVec4 color) {
				const auto pad = std::max(0.f, (room - ImGui::CalcTextSize(text).x)/2);
				ImGui::SetCursorPosX(ImGui::GetCursorPosX()+pad);
				ImGui::TextColored(color, "%s", text);
			};
			center(ICON_FA_MOUSE_POINTER, Layout::muted());
			ImGui::Dummy({0, 7*s});
			{
				Typography::Scope heading(Typography::Role::Section);
				center(getString("inspector_empty"), Layout::ink());
			}
			ImGui::Dummy({0, 5*s});
			ImGui::Indent((room-width)/2);
			ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+width);
			ImGui::TextColored(Layout::muted(), "%s", getString("inspector_pick"));
			ImGui::PopTextWrapPos();
			ImGui::Unindent((room-width)/2);
			return;
		}

		bool edited = false;
		auto beginChange = [&] {
			if (!edited)
				context.history.beginEdit("Edit selection", score, ImGui::GetActiveID());
			edited = true;
		};

		if (count == 0)
		{
			if (context.selectedMetaEvents.size() > 1)
			{
				caption(getString("multi_meta"));
				return;
			}
			const SelectedMetaEvent selectedMeta = *context.selectedMetaEvents.begin();
			int selectedTick = context.getMetaEventTick(selectedMeta);
			if (selectedTick < 0)
			{
				caption(getString("note_properties_not_selected"));
				return;
			}
			selectionTitle(getString("meta_event"), score, selectedTick);
			if (editTime(selectedTick, currentDivision))
				edited = context.setMetaEventTick(selectedMeta, selectedTick, ImGui::GetActiveID());
			divider();
			switch (selectedMeta.kind)
			{
			case MetaEventKind::Waypoint:
				for (Waypoint& waypoint : context.score.waypoints)
				{
					if (waypoint.runtimeId != selectedMeta.key)
						continue;
					auto name = waypoint.name;
					{
						Field field("waypoint_name");
						ImGui::SetNextItemWidth(field.width);
						ImGui::InputText("##name", &name);
					}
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
					if (number("bpm", bpm, "%g"))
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
						Field field("measure");
						ImGui::Text("%d", measure);
					}
					else if (number("measure", measure, 0, INT_MAX))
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
					if (timeSignature(updatedTs.numerator, updatedTs.denominator))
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
					if (select("skill_effect", effect, skillEffectTypes))
					{
						beginChange();
						skill.effect = effect;
					}
					if (number("skill_level", level, 1, 4))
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
				bool changed = number("fever_start_tick", fever.startTick, -1, INT_MAX);
				changed |= number("fever_end_tick", fever.endTick, -1, INT_MAX);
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

			if (edited) context.refreshAfterEdit(false);
			return;
		}

		if ((!notes.empty() && !score.notes.count(*notes.begin())) ||
		    (!speeds.empty() && !score.hiSpeedChanges.count(*speeds.begin()))) return;
		const Note* first = notes.empty() ? nullptr : &score.notes.at(*notes.begin());
		int tick = first ? first->tick : score.hiSpeedChanges.at(*speeds.begin()).tick;
		const int layer = first ? first->layer : score.hiSpeedChanges.at(*speeds.begin()).layer;
		bool mixedTick = false, mixedLayer = false;
		ImGuiID selection = ImGui::GetID("##selection");
		auto inspect = [&](const auto& item) {
			mixedTick |= item.tick != tick;
			mixedLayer |= item.layer != layer;
			selection = ImHashData(&item.ID, sizeof(item.ID), selection);
		};
		for (auto id : notes) inspect(score.notes.at(id));
		for (auto id : speeds) inspect(score.hiSpeedChanges.at(id));
		ImGui::PushID((int)selection);
		if (count > 1)
		{
			const auto summary = IO::formatString(getString("selection_count"), (int)notes.size(), (int)speeds.size());
			selectionTitle(summary.c_str(), score, mixedTick ? -1 : tick);
		}
		else selectionTitle(getString(first ? selectionName(*first, score) : "hi_speed"), score, tick);

		if (first)
		{
			ImGui::Dummy({0, 4*unit()});
			if (notes.size() == 1)
			{
				selectionPreview(score, *first);
				ImGui::Dummy({0, 7*unit()});
			}
			pairedFields("lane", "width", [&](bool width, float w) {
				const auto member = width ? &Note::width : &Note::lane;
				float value = first->*member;
				const bool multiple = std::any_of(notes.begin(), notes.end(), [&](auto id) {
					return score.notes.at(id).*member != value;
				});
				const bool changed = multiple ? mixedInput("##value", value, w)
				    : UI::numberField("##value", ImGuiDataType_Float, &value, "%.7g", "", w);
				if (!changed || !std::isfinite(value)) return;
				beginChange();
				if (!width)
				{
					for (auto id : notes) score.notes.at(id).lane = value;
					return;
				}
				for (auto id : notes)
				{
					auto& n = score.notes.at(id);
					bool allowZero = false;
					if (n.isHold())
					{
						const auto& h = score.holdNotes.at(n.getType() == NoteType::Hold ? id : n.parentID);
						if (n.getType() == NoteType::Hold) allowZero = h.startType != HoldNoteType::Normal;
						else if (n.getType() == NoteType::HoldEnd) allowZero = h.endType != HoldNoteType::Normal;
						else
						{
							const int index = findHoldStep(h, id);
							allowZero = index >= 0 && h.steps[index].type != HoldStepType::Normal;
						}
					}
					n.width = std::max(allowZero ? 0.f : 0.5f, value);
				}
			});
		}
		divider();
		heading(ICON_FA_CLOCK, "inspector_position");
		if (!mixedTick) draftSelection = 0;
		if (mixedTick ? editMixedTime(selection, count, tick) : editTime(tick, currentDivision))
		{
			beginChange();
			for (auto id : notes) score.notes.at(id).tick = tick;
			for (auto id : speeds) score.hiSpeedChanges.at(id).tick = tick;
		}
		{
			Field field("layer");
			const auto label = mixedLayer ? getString("mixed_values")
			    : layer >= 0 && layer < (int)score.layers.size() ? score.layers[layer].name.c_str() : "";
			ImGui::SetNextItemWidth(field.width);
			if (ImGui::BeginCombo("##layer", label))
			{
				for (int i = 0; i < (int)score.layers.size(); ++i)
				{
					const bool selected = !mixedLayer && layer == i;
					ImGui::PushID(i);
					if (ImGui::Selectable(score.layers[i].name.c_str(), selected) && !selected)
					{
						beginChange();
						for (auto id : notes) score.notes.at(id).layer = i;
						for (auto id : speeds) score.hiSpeedChanges.at(id).layer = i;
					}
					ImGui::PopID();
				}
				ImGui::EndCombo();
			}
		}

		if (first)
		{
			divider();
			Note note = *first;
			auto mixed = [&](auto member) {
				return std::any_of(notes.begin(), notes.end(), [&](auto id) {
					return score.notes.at(id).*member != note.*member;
				});
			};

			HoldNote* hold = nullptr;
			bool multipleHold = false;
			Note* flick = nullptr;
			Note* trace = nullptr;
			Note* sound = nullptr;
			bool mixedFlick = false, mixedTrace = false, mixedSound = false;
			bool allowDummy = false;
			for (auto id : notes)
			{
				auto& n = score.notes.at(id);
				if (n.isHold())
				{
					auto& h = score.holdNotes.at(n.getType() == NoteType::Hold ? id : n.parentID);
					multipleHold |= hold && hold != &h;
					hold = &h;
					if (n.getType() == NoteType::Hold) allowDummy |= h.startType != HoldNoteType::Hidden;
					else if (n.getType() == NoteType::HoldEnd) allowDummy |= h.endType != HoldNoteType::Hidden;
					else
					{
						const int index = findHoldStep(h, id);
						allowDummy |= index >= 0 && h.steps[index].type != HoldStepType::Hidden;
					}
				}
				else allowDummy = true;
				if (n.canFlick())
				{
					mixedFlick |= flick && flick->flick != n.flick;
					flick = &n;
				}
				if (n.canTrace())
				{
					mixedTrace |= trace && trace->friction != n.friction;
					trace = &n;
				}
				if (n.canSoundEffect())
				{
					mixedSound |= sound && sound->soundEffect != n.soundEffect;
					sound = &n;
				}
			}

			const bool isGuide = hold && hold->isGuide();
			if (!multipleHold && !isGuide)
			{
				auto direction = flick ? flick->flick : FlickType::None;
				if (flick && select("flick", direction, flickDirectionKeys, mixedFlick))
				{
					beginChange();
					for (auto id : notes)
					{
						auto& n = score.notes.at(id);
						if (!n.canFlick()) continue;
						n.flick = direction;
						if (n.getType() == NoteType::HoldEnd)
							score.notes.at(n.parentID).flick = direction;
					}
				}
				if (toggle("critical", note.critical, mixed(&Note::critical)))
				{
					beginChange();
					if (hold)
					{
						score.notes.at(hold->start.ID).critical = note.critical;
						for (const auto& step : hold->steps) score.notes.at(step.ID).critical = note.critical;
						score.notes.at(hold->end).critical = note.critical;
					}
					for (auto id : notes) score.notes.at(id).critical = note.critical;
				}
				bool friction = trace && trace->friction;
				if (trace && toggle("trace", friction, mixedTrace))
				{
					beginChange();
					for (auto id : notes)
					{
						auto& n = score.notes.at(id);
						if (n.canTrace()) n.friction = friction;
					}
				}
				if (allowDummy && toggle("dummy", note.dummy, mixed(&Note::dummy)))
				{
					beginChange();
					// Playback already mutes fake notes. Keep each note's individual SE.
					for (auto id : notes) score.notes.at(id).dummy = note.dummy;
					if (note.dummy) sound = nullptr;
				}
				if (allowDummy && !sound && note.dummy) caption(getString("inspector_muted"));
			}
			if (sound)
			{
				auto value = sound->soundEffect;
				if (select("inspector_se", value, soundEffectTypes, mixedSound))
				{
					beginChange();
					for (auto id : notes)
						if (score.notes.at(id).canSoundEffect()) score.notes.at(id).soundEffect = value;
				}
			}
			if (multipleHold)
				caption(getString("note_properties_many_hold_notes"));
			else if (hold)
			{
				divider();
				heading(ICON_FA_LAYER_GROUP, isGuide ? "guide" : "hold");
				const bool startSelected = notes.count(hold->start.ID) != 0;
				const bool endSelected = notes.count(hold->end) != 0;
				std::vector<HoldStep*> selectedSteps;
				for (auto id : notes)
				{
					if (score.notes.at(id).getType() != NoteType::HoldMid) continue;
					const int index = findHoldStep(*hold, id);
					if (index >= 0) selectedSteps.push_back(&hold->steps.at(index));
				}

				auto editSteps = [&](const char* label, auto field, const auto& names, bool includeStart) {
					const bool useStart = includeStart && startSelected;
					if (!useStart && selectedSteps.empty()) return;
					auto value = useStart ? hold->start.*field : selectedSteps.front()->*field;
					const bool multiple = std::any_of(selectedSteps.begin(), selectedSteps.end(),
					    [&](const HoldStep* step) { return step->*field != value; });
					if (select(label, value, names, multiple))
					{
						beginChange();
						if (useStart) hold->start.*field = value;
						for (auto* step : selectedSteps) step->*field = value;
					}
				};
				editSteps("ease_type", &HoldStep::ease, easeTypes, true);
				editSteps("step_type", &HoldStep::type, stepTypes, false);
				editSteps("inspector_order", &HoldStep::layer, holdStepLayers, true);

				if (isGuide)
				{
					auto color = hold->guideColor;
					auto fade = hold->fadeType;
					bool changed = guidePalette(color);
					changed |= select("fade_type", fade, fadeTypes);
					if (changed)
					{
						beginChange();
						hold->guideColor = color;
						hold->fadeType = fade;
					}
				}
				else
				{
					if (startSelected || endSelected)
					{
						auto holdType = startSelected ? hold->startType : hold->endType;
						const bool mixedType = startSelected && endSelected && hold->startType != hold->endType;
						if (select("hold_type", holdType, holdTypes, mixedType, 0, 2))
						{
							beginChange();
							if (startSelected) hold->startType = holdType;
							if (endSelected) hold->endType = holdType;
						}
					}

					bool dummy = hold->dummy;
					if (toggle("hold_dummy", dummy))
					{
						beginChange();
						hold->dummy = dummy;
					}
				}
			}
		}

		if (!speeds.empty())
		{
			divider();
			HiSpeedEdit edit;
			auto input = score.hiSpeedChanges.at(*speeds.begin());
			auto mixed = [&](auto member) {
				return std::any_of(speeds.begin(), speeds.end(),
				    [&](id_t id) { return score.hiSpeedChanges.at(id).*member != input.*member; });
			};
			edit.speed = mixedSpeed("hi_speed_speed", input.speed, mixed(&HiSpeedChange::speed), u8"\u00D7");
			edit.ease = select("hi_speed_ease", input.ease, hiSpeedEaseNames, mixed(&HiSpeedChange::ease));
			edit.skips = mixedSpeed("hi_speed_skip_beat", input.skips, mixed(&HiSpeedChange::skips), getString("beat"));
			edit.hideNotes = toggle("hi_speed_hide_notes", input.hideNotes, mixed(&HiSpeedChange::hideNotes));
			if (edit.changed())
			{
				beginChange();
				for (auto id : speeds) edit.apply(score.hiSpeedChanges.at(id), input);
			}
		}
		ImGui::PopID();
		if (edited) context.refreshAfterEdit(false);
	}
}
