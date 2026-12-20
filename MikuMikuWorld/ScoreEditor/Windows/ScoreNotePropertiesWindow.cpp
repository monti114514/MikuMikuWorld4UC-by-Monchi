#include "ScoreEditorWindows.h"
#include "Inspector.h"
#include "ScoreContext.h"
#include "HiSpeedEdit.h"
#include "../../Utilities.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace MikuMikuWorld
{
	using namespace Inspector;

	namespace
	{

		// Keep related values side by side, with labels above both inputs.
		template<class Draw>
		void pairedFields(const char* first, const char* second, Draw draw)
		{
			const float s = unit(), gap = 10*s;
			const float room = ImGui::GetContentRegionAvail().x - 6*s;
			const bool two = second && room >= 2 * 94*s + gap;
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

		float minimumWidth(const Score& score, const Note& note)
		{
			if (!note.isHold()) return 0.5f;
			const auto& hold = score.holdNotes.at(note.getType() == NoteType::Hold ? note.ID : note.parentID);
			if (note.getType() == NoteType::Hold) return hold.startType == HoldNoteType::Normal ? 0.5f : 0.f;
			if (note.getType() == NoteType::HoldEnd) return hold.endType == HoldNoteType::Normal ? 0.5f : 0.f;
			const int index = findHoldStep(hold, note.ID);
			return index >= 0 && hold.steps[index].type != HoldStepType::Normal ? 0.f : 0.5f;
		}

		// A nudge must not move just part of a selection, cross a hold endpoint,
		// or merge two speed changes on the same layer.
		bool canShift(const ScoreContext& context, int delta, const std::unordered_set<int>& holds)
		{
			const auto& score = context.score;
			auto moved = [&](id_t id) {
				return score.notes.at(id).tick + (context.selectedNotes.count(id) ? delta : 0);
			};
			for (auto id : holds)
			{
				const auto& hold = score.holdNotes.at(id);
				const int start = moved(id), end = moved(hold.end);
				if (start > end) return false;
				for (const auto& step : hold.steps)
				{
					const int tick = moved(step.ID);
					if (tick < start || tick > end) return false;
				}
			}
			const auto& speeds = context.selectedHiSpeedChanges;
			if (speeds.empty()) return true;
			std::set<std::pair<int, int>> destinations;
			for (auto id : speeds)
			{
				const auto& speed = score.hiSpeedChanges.at(id);
				destinations.emplace(speed.layer, speed.tick + delta);
			}
			for (const auto& [id, speed] : score.hiSpeedChanges)
				if (!speeds.count(id) && destinations.count({speed.layer, speed.tick})) return false;
			return true;
		}

	}

	TimeEdit ScoreNotePropertiesWindow::editTime(int division, int earliest, int latest, ImGuiID selection, int count)
	{
		const bool mixed = earliest != latest;
		if (!mixed || draftSelection != selection || (editTicks && !config.showTickInProperties))
		{
			draftSelection = mixed ? selection : 0;
			draftBeat.clear();
			draftTick.clear();
			editTicks = false;
		}

		TimeEdit edit;
		const bool showTicks = config.showTickInProperties;
		const float s = unit();
		const float width = std::max(1.f, ImGui::GetContentRegionAvail().x - 6*s);
		const int beatStep = TimeEdit::beatStep(division);
		const std::string beatHint = Utilities::getDivisionString(division) +
		    (showTicks ? IO::formatString(u8"  ·  ±%d %s", beatStep, getString("tick")) : "");
		const std::string tickHint = std::string(u8"±1 ") + getString("tick");
		const float unitWidth = ImGui::GetStyle().FramePadding.x + std::max(
		    ImGui::CalcTextSize(getString("beat")).x, showTicks ? ImGui::CalcTextSize(getString("tick")).x : 0.f);

		// Stack both units in a single frame. Even a narrow inspector has room for
		// a full tick value, and the +/- targets stay in the same two columns.
		ImGui::Indent(3*s);
		auto row = [&](bool ticks) {
			const int step = ticks ? 1 : beatStep;
			const auto corners = !showTicks ? ImDrawFlags_RoundCornersAll :
			    ticks ? ImDrawFlags_RoundCornersBottom : ImDrawFlags_RoundCornersTop;
			const char* key = ticks ? "tick" : "beat";
			const int direction = UI::stepper(key, width, earliest >= step, latest <= INT_MAX - step, [&](float w) {
				const auto start = ImGui::GetCursorScreenPos();
				const char* label = getString(key);
				const float pad = ImGui::GetStyle().FramePadding.x;
				const float labelWidth = std::min(w * 0.4f, unitWidth);
				ImGui::PushStyleColor(ImGuiCol_Text, Layout::muted());
				ImGui::RenderTextClipped(start + ImVec2{pad, 0}, start + ImVec2{labelWidth, ImGui::GetFrameHeight()},
				                         label, nullptr, nullptr, {0, 0.5f});
				ImGui::PopStyleColor();
				ImGui::SetCursorScreenPos(start + ImVec2{labelWidth, 0});
				w = std::max(1.f, w - labelWidth);
				if (mixed)
				{
					auto& text = ticks ? draftTick : draftBeat;
					ImGui::SetNextItemWidth(w);
					if (ImGui::InputTextWithHint("##draft", getString("mixed_values"), &text,
					        ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll))
					{
						editTicks = ticks;
						(ticks ? draftBeat : draftTick).clear();
					}
				}
				else if (ticks)
				{
					ImS64 value = earliest;
					if (UI::numberField("##value", ImGuiDataType_S64, &value, "%lld", "", w))
						edit.absolute = TimeEdit::fromInput((double)value, true);
				}
				else
				{
					double beat = earliest / double(TICKS_PER_BEAT);
					if (UI::numberField("##value", ImGuiDataType_Double, &beat, "%.3f", "", w))
						edit.absolute = TimeEdit::fromInput(beat, false);
				}

				if (ImGui::IsItemActive() && !mixed)
				{
					const int arrow = int(ImGui::IsKeyPressed(ImGuiKey_UpArrow)) - int(ImGui::IsKeyPressed(ImGuiKey_DownArrow));
					const int delta = arrow * step * (!ticks && ImGui::GetIO().KeyShift ? 4 : 1);
					if (delta && earliest >= -delta && latest <= INT_MAX - delta)
					{
						edit.delta = delta;
						ImGui::ClearActiveID();
						ImGui::SetKeyboardFocusHere(-1);
					}
				}
			}, corners, ticks ? tickHint.c_str() : beatHint.c_str());
			if (direction) edit.delta = direction * step;
		};
		row(false);
		if (showTicks)
		{
			// Share the seam instead of drawing two adjacent outlines.
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 1);
			row(true);
		}
		ImGui::Unindent(3*s);
		ImGui::Dummy({0, 5*s});

		if (edit.delta)
		{
			edit.absolute.reset();
			draftSelection = 0;
			return edit;
		}

		// Only explicit, confirmed input may collapse a mixed selection to one time.
		const auto& text = editTicks ? draftTick : draftBeat;
		if (mixed && !text.empty())
		{
			double parsed{};
			const auto end = text.data() + text.size();
			const auto result = std::from_chars(text.data(), end, parsed);
			const auto next = result.ec == std::errc{} && result.ptr == end ?
			    TimeEdit::fromInput(parsed, editTicks) : std::nullopt;
			if (next) ImGui::TextWrapped(getString("inspector_align"), count, *next / double(TICKS_PER_BEAT));
			else caption(getString("inspector_invalid_time"));
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			const float w = std::max(1.f, (ImGui::GetContentRegionAvail().x - gap)/2);
			const bool cancel = Layout::quietButton(getString("cancel"), {w,0}) || ImGui::IsKeyPressed(ImGuiKey_Escape);
			ImGui::SameLine();
			ImGui::BeginDisabled(!next);
			if (UI::primaryButton(getString("prefs_accept"), {w,0}) && !cancel) edit.absolute = next;
			ImGui::EndDisabled();
			if (edit.absolute || cancel) draftSelection = 0;
			ImGui::Dummy({0, 4*unit()});
		}
		return edit;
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
			const auto text = getString("inspector_empty");
			const auto space = ImGui::GetContentRegionAvail() - ImGui::CalcTextSize(text);
			ImGui::SetCursorPos(ImGui::GetCursorPos() + ImMax(space, ImVec2{}) * 0.5f);
			ImGui::TextColored(Layout::muted(), "%s", text);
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
			heading(ICON_FA_CLOCK, "inspector_position");
			const bool fixed = selectedMeta.kind == MetaEventKind::TimeSignature ||
			    (selectedMeta.kind == MetaEventKind::Bpm && selectedTick == 0);
			ImGui::PushID((int)selectedMeta.kind);
			ImGui::PushID(selectedMeta.key);
			ImGui::BeginDisabled(fixed);
			const int nextTick = editTime(currentDivision, selectedTick, selectedTick).apply(selectedTick);
			ImGui::EndDisabled();
			ImGui::PopID();
			ImGui::PopID();
			if (selectedTick != nextTick)
				edited = context.setMetaEventTick(selectedMeta, nextTick, ImGui::GetActiveID());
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
					if (skillLevel(level))
					{
						beginChange();
						skill.level = static_cast<uint8_t>(level);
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
		int earliest = INT_MAX, latest = 0;
		const int layer = first ? first->layer : score.hiSpeedChanges.at(*speeds.begin()).layer;
		bool mixedLayer = false, fixedTime = false;
		ImGuiID selection = ImGui::GetID("##selection");
		auto inspect = [&](const auto& item) {
			earliest = std::min(earliest, item.tick);
			latest = std::max(latest, item.tick);
			mixedLayer |= item.layer != layer;
			selection = ImHashData(&item.ID, sizeof(item.ID), selection);
		};
		for (auto id : notes) inspect(score.notes.at(id));
		for (auto id : speeds)
		{
			const auto& speed = score.hiSpeedChanges.at(id);
			fixedTime |= speed.tick == 0;
			inspect(speed);
		}
		ImGui::PushID((int)selection);
		if (count > 1)
		{
			const auto summary = IO::formatString(getString("selection_count"), (int)notes.size(), (int)speeds.size());
			Typography::Scope font(Typography::Role::Caption);
			if (ImGui::CalcTextSize(summary.c_str()).x <= ImGui::GetContentRegionAvail().x)
				caption(summary.c_str());
			else
			{
				caption(IO::formatString(getString("selection_total"), count).c_str());
				UI::tooltip(summary.c_str());
			}
		}

		heading(ICON_FA_CLOCK, "inspector_position");
		if (first)
		{
			const float left = MIN_LANE - context.workingData.laneExtension;
			const float right = MAX_LANE + 1 + context.workingData.laneExtension;
			bool canMoveLeft = true, canGrow = true, canShrink = true;
			for (auto id : notes)
			{
				const auto& n = score.notes.at(id);
				canMoveLeft &= n.lane - 1 >= left;
				canGrow &= n.lane + n.width + 1 <= right;
				if (canShrink && n.width < 1.5f)
					canShrink = n.width >= 1 && minimumWidth(score, n) == 0;
			}
			pairedFields("lane", "width", [&](bool width, float w) {
				const auto member = width ? &Note::width : &Note::lane;
				float value = first->*member;
				const bool multiple = std::any_of(notes.begin(), notes.end(), [&](auto id) {
					return score.notes.at(id).*member != value;
				});
				bool typed = false;
				const int delta = UI::stepper("##position", w, width ? canShrink : canMoveLeft, canGrow, [&](float field) {
					typed = multiple ? mixedInput("##value", value, field)
					    : UI::numberField("##value", ImGuiDataType_Float, &value, "%.7g", "", field, 0.f, 0.5f);
				});
				if (!delta && (!typed || !std::isfinite(value))) return;
				// Relative edits keep the spacing and fractional parts of the entire selection.
				for (auto id : notes)
				{
					auto& n = score.notes.at(id);
					float next = delta ? n.*member + delta : value;
					if (width && !delta) next = std::max(minimumWidth(score, n), next);
					if (n.*member == next) continue;
					beginChange();
					n.*member = next;
				}
			});
		}
		ImGui::BeginDisabled(fixedTime);
		const auto time = editTime(currentDivision, earliest, latest, selection, count);
		ImGui::EndDisabled();
		if (time.delta || (time.absolute && (earliest != latest || *time.absolute != earliest)))
		{
			const auto holds = context.getHoldsFromSelection();
			if (!time.delta || canShift(context, time.delta, holds))
			{
				beginChange();
				for (auto id : notes)
				{
					auto& tick = score.notes.at(id).tick;
					tick = time.apply(tick);
				}
				for (auto id : speeds)
				{
					auto& tick = score.hiSpeedChanges.at(id).tick;
					tick = time.apply(tick);
				}
				for (auto id : holds) sortHoldSteps(score, score.holdNotes.at(id));
			}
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
			if (isGuide && !multipleHold) heading(ICON_FA_LAYER_GROUP, "guide");
			else heading(ICON_FA_SLIDERS_H, "inspector_attributes");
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
				if (!isGuide)
				{
					divider();
					heading(ICON_FA_LAYER_GROUP, "hold");
				}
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
			heading(ICON_FA_BOLT, "hi_speed");
			HiSpeedEdit edit;
			auto input = score.hiSpeedChanges.at(*speeds.begin());
			auto mixed = [&](auto member) {
				return std::any_of(speeds.begin(), speeds.end(),
				    [&](id_t id) { return score.hiSpeedChanges.at(id).*member != input.*member; });
			};
			edit.speed = hiSpeed(input.speed, mixed(&HiSpeedChange::speed) ? &edit.speedDelta : nullptr);
			edit.ease = select("hi_speed_ease", input.ease, hiSpeedEaseNames, mixed(&HiSpeedChange::ease));
			if (mixed(&HiSpeedChange::skips))
			{
				Field field("hi_speed_skip_beat", 108);
				edit.skips = mixedInput("##value", input.skips, field.width);
			}
			else edit.skips = number("hi_speed_skip_beat", input.skips, "%.3f", getString("beat"));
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
