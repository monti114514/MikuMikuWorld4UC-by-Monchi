#include "ScoreEditorTimeline.h"
#include "../../Application.h"
#include "../../ApplicationConfiguration.h"
#include "../../Colors.h"
#include "../../Constants.h"
#include "../../ResourceManager.h"
#include "../../Tempo.h"
#include "../../Score.h"
#include "../../AudioTrackUtils.h"
#include "TimelineEventControls.h"
#include "../../IO.h"
#include "../../UI.h"
#include "../../Utilities.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace MikuMikuWorld
{
	void ScoreEditorTimeline::updateNotes(ScoreContext& context, EditArgs& edit, Renderer* renderer)
	{
		// directxmath dies
		if (size.y < 10 || size.x < 10)
			return;

		Shader* shader = ResourceManager::shaders[0].get();
		shader->use();
		shader->setMatrix4("projection", camera.getOffCenterOrthographicProjection(
		                                     0, size.x, position.y, position.y + size.y));

		glEnable(GL_FRAMEBUFFER_SRGB);
		framebuffer->bind();
		framebuffer->clear();
		renderer->beginBatch();

		const bool notesEditable = context.isNotesEditing();
		const Color audioEditReferenceTint = noteTint * Color{ 1.0f, 1.0f, 1.0f, 0.38f };
		const Color audioEditOtherLayerTint = otherLayerTint * Color{ 1.0f, 1.0f, 1.0f, 0.45f };

		minNoteYDistance = INT_MAX;
		for (auto& [id, note] : context.score.notes)
		{
			if (note.isHold())
				continue;
			const bool layerHidden = context.score.layers.at(note.layer).hidden;
			if (!isNoteVisible(note) || (layerHidden && !context.showAllLayers))
				continue;

			if (note.getType() == NoteType::Tap)
			{
				if (notesEditable)
					updateNote(context, edit, note);
				drawNote(note, renderer,
				         notesEditable
				             ? ((context.showAllLayers || note.layer == context.selectedLayer)
				                    ? noteTint
				                    : otherLayerTint)
				             : ((context.showAllLayers || note.layer == context.selectedLayer)
				                    ? audioEditReferenceTint
				                    : audioEditOtherLayerTint),
				         0, 0, context.showAllLayers || note.layer == context.selectedLayer);
			}
			if (note.getType() == NoteType::Damage)
			{
				if (notesEditable)
					updateNote(context, edit, note);
				drawCcNote(note, renderer,
				           notesEditable
				               ? ((context.showAllLayers || note.layer == context.selectedLayer)
				                      ? noteTint
				                      : otherLayerTint)
				               : ((context.showAllLayers || note.layer == context.selectedLayer)
				                      ? audioEditReferenceTint
				                      : audioEditOtherLayerTint),
				           0, 0, context.showAllLayers || note.layer == context.selectedLayer);
			}
		}

		const bool mouseHeld = ImGui::IsMouseDown(ImGuiMouseButton_Left);
		for (auto& [id, hold] : context.score.holdNotes)
		{
			Note& start = context.score.notes.at(hold.start.ID);
			Note& end = context.score.notes.at(hold.end);

			// Keep holds spanning the viewport. A drag can temporarily move
			// intermediate points beyond the endpoints.
			if (!mouseHeld && start.tick <= end.tick &&
			    (getNoteYPosFromTick(end.tick) < 0 ||
			     getNoteYPosFromTick(start.tick) > size.y + position.y + 100))
				continue;

			const bool startLayerHidden = context.score.layers.at(start.layer).hidden;
			const bool endLayerHidden = context.score.layers.at(end.layer).hidden;
			if ((startLayerHidden || endLayerHidden) && !context.showAllLayers)
				continue;

			if (notesEditable && isNoteVisible(start))
				updateNote(context, edit, start);
			if (notesEditable && isNoteVisible(end))
				updateNote(context, edit, end);

			for (const auto& step : hold.steps)
			{
				Note& mid = context.score.notes.at(step.ID);
				if (notesEditable && isNoteVisible(mid))
					updateNote(context, edit, mid);
				if (skipUpdateAfterSortingSteps)
					break;
			}

			drawHoldNote(context.score.notes, hold, renderer,
			             notesEditable ? noteTint : audioEditReferenceTint,
			             context.showAllLayers ? -1 : context.selectedLayer);
		}
		skipUpdateAfterSortingSteps = false;

		renderer->endBatch();
		renderer->beginBatch();

		const bool pasting = context.pasteData.pasting;
		if (notesEditable && pasting && mouseInTimeline && !playing)
		{
			context.pasteData.offsetTicks = hoverTick;
			context.pasteData.offsetLane = hoverLane;
			previewPaste(context, renderer);
			if (ImGui::IsMouseClicked(0))
				context.confirmPaste();
			else if (ImGui::IsMouseClicked(1))
				context.cancelPaste();
		}

		const bool handlingFeverInput =
		    currentMode == TimelineMode::InsertFever && (mouseInTimeline || insertingFever);
		const bool metaInputAllowedInAudioEdit =
		    context.isAudioEditing() &&
		    (currentMode == TimelineMode::InsertBPM ||
		     currentMode == TimelineMode::InsertTimeSign ||
		     currentMode == TimelineMode::InsertSkill ||
		     currentMode == TimelineMode::InsertFever);
		const bool timelineInputAllowed = notesEditable || metaInputAllowedInAudioEdit;
		if (timelineInputAllowed && (mouseInTimeline || handlingFeverInput) && !isHoldingNote &&
		    currentMode != TimelineMode::Select && !pasting && !playing && !UI::isAnyPopupOpen())
		{
			if (currentMode == TimelineMode::InsertFever)
			{
				updateFeverInsertion(context, edit);
			}
			else
			{
				previewInput(context, edit, renderer);
				if (ImGui::IsMouseClicked(0) && hoverTick >= 0 && !isHoveringNote)
					executeInput(context, edit);
			}

			if (insertingHold && !ImGui::IsMouseDown(0))
			{
				insertHold(context, edit);
				insertingHold = false;
			}
		}
		else
		{
			insertingHold = false;
			insertingFever = false;
		}

		renderer->endBatch();

		glDisable(GL_FRAMEBUFFER_SRGB);
		glDisable(GL_DEPTH_TEST);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);

		ImDrawList* drawList = ImGui::GetWindowDrawList();
		drawList->AddImage((void*)framebuffer->getTexture(), position, position + size);

		// draw hold step outlines
		for (const auto& data : drawSteps)
		{
			const bool layerHidden = context.score.layers.at(data.layer).hidden;
			if (layerHidden && !context.showAllLayers)
				continue;

			drawOutline(data, context.showAllLayers ? -1 : context.selectedLayer);
		}

		drawSteps.clear();
	}

	bool ScoreEditorTimeline::noteControl(ScoreContext& context, const Note& note,
	                                      const ImVec2& pos, const ImVec2& sz, const char* id,
	                                      ImGuiMouseCursor cursor)
	{
		float minLane = MIN_LANE - context.workingData.laneExtension;
		float maxLane = MAX_LANE + context.workingData.laneExtension;
		// Do not process notes if the cursor is outside of the timeline
		// This fixes ui buttons conflicting with note "buttons"
		if (!mouseInTimeline && !isHoldingNote)
			return false;

		// Do not allow editing notes during playback
		if (playing)
			return false;

		ImGui::SetCursorScreenPos(pos);
		ImGui::InvisibleButton(id, sz);
		if (mouseInTimeline && ImGui::IsItemHovered() && !dragging)
			ImGui::SetMouseCursor(cursor);

		// Note clicked
		if (ImGui::IsItemActivated())
		{
			prevUpdateScore = context.score;
			ctrlMousePos = mousePos;
			holdLane = hoverLane;
			holdTick = hoverTick;
		}

		// Holding note
		if (ImGui::IsItemActive())
		{
			ImGui::SetMouseCursor(cursor);
			isHoldingNote = true;
			return true;
		}

		// Note released
		if (ImGui::IsItemDeactivated())
		{
			bool noChange = false;
			auto it = context.score.notes.find(holdingNote);
			if (it != context.score.notes.end())
				noChange = noteTransformOrigin.isSame(it->second);

			isHoldingNote = false;
			holdingNote = 0;

			if (!noChange)
			{
				std::unordered_set<int> sortHolds = context.getHoldsFromSelection();
				for (int id : sortHolds)
				{
					HoldNote& hold = context.score.holdNotes.at(id);
					Note& start = context.score.notes.at(id);
					Note& end = context.score.notes.at(hold.end);

					if (start.tick > end.tick)
					{
						std::swap(start.tick, end.tick);
						std::swap(start.lane, end.lane);
						std::swap(start.width, end.width);
					}

					if (hold.steps.size())
					{
						sortHoldSteps(context.score, hold);

						// Ensure hold steps are between the start and end
						Note& firstMid = context.score.notes.at(hold.steps[0].ID);
						if (start.tick > firstMid.tick)
						{
							std::swap(start.tick, firstMid.tick);
							std::swap(start.lane, firstMid.lane);
							start.lane = std::clamp(start.lane, minLane, maxLane - start.width + 1);
							firstMid.lane =
							    std::clamp(firstMid.lane, minLane, maxLane - firstMid.width + 1);
						}

						Note& lastMid =
						    context.score.notes.at(hold.steps[hold.steps.size() - 1].ID);
						if (end.tick < lastMid.tick)
						{
							std::swap(end.tick, lastMid.tick);
							std::swap(end.lane, lastMid.lane);
							lastMid.lane =
							    std::clamp(lastMid.lane, minLane, maxLane - lastMid.width + 1);
							end.lane = std::clamp(end.lane, minLane, maxLane - end.width + 1);
						}
					}

					sortHoldSteps(context.score, hold);
					skipUpdateAfterSortingSteps = true;
				}

				context.pushHistory("Update notes", std::move(prevUpdateScore));
			}
		}

		return false;
	}

	void ScoreEditorTimeline::updateNote(ScoreContext& context, EditArgs& edit, Note& note)
	{
		if (!(context.showAllLayers || context.selectedLayer == note.layer))
			return;
		const float exLane = context.workingData.laneExtension;
		const float minLane = MIN_LANE - exLane;
		const float maxLane = MAX_LANE + exLane;
		const float maxNoteWidth = MAX_NOTE_WIDTH + exLane * 2;

		const float btnPosY =
		    position.y - tickToPosition(note.tick) + visualOffset - (notesHeight * 0.5f);
		float btnPosX = laneToPosition(note.lane) + position.x - 2.0f;

		ImVec2 pos{ btnPosX, btnPosY };
		ImVec2 noteSz{ laneToPosition(note.lane + note.width) + position.x + 2.0f - btnPosX,
			           notesHeight };
		ImVec2 sz{ noteControlWidth, notesHeight };

		const ImGuiIO& io = ImGui::GetIO();
		if (ImGui::IsMouseHoveringRect(pos, pos + noteSz, false) && mouseInTimeline)
		{
			isHoveringNote = true;

			float noteYDistance =
			    std::abs((btnPosY + notesHeight / 2 - visualOffset - position.y) - mousePos.y);
			if (noteYDistance < minNoteYDistance || io.KeyCtrl)
			{
				minNoteYDistance = noteYDistance;
				hoveringNote = note.ID;
				if (ImGui::IsMouseClicked(0) && !UI::isAnyPopupOpen())
				{
					if (!io.KeyCtrl && !io.KeyAlt && !context.isNoteSelected(note))
					{
						context.selectedNotes.clear();
						context.selectedHiSpeedChanges.clear();
						context.selectedMetaEvents.clear();
					}

					context.selectedNotes.insert(note.ID);

					if (io.KeyAlt && context.isNoteSelected(note))
						context.selectedNotes.erase(note.ID);

					if (context.isNoteSelected(note))
					{
						holdingNote = note.ID;
						noteTransformOrigin = NoteTransform::fromNote(note);
					}
				}
			}
		}

		// Left resize
		ImGui::PushID(note.ID);
		if (noteControl(context, note, pos, sz, "L", ImGuiMouseCursor_ResizeEW))
		{
			int curLane = positionToLane(mousePos.x);
			int grabLane = std::clamp(positionToLane(ctrlMousePos.x), minLane, maxLane);
			int diff = curLane - grabLane;

			if (abs(diff) > 0)
			{
				bool canResize = !std::any_of(
				    context.selectedNotes.begin(), context.selectedNotes.end(),
				    [&context, diff, minLane, maxLane, maxNoteWidth](int id)
				    {
					    Note& n = context.score.notes.at(id);
					    int newLane = n.lane + diff;
					    int newWidth = n.width - diff;
					    return (newLane < minLane || newLane + newWidth - 1 > maxLane ||
					            !isWithinRange(newWidth, MIN_NOTE_WIDTH, maxNoteWidth));
				    });

				if (canResize)
				{
					ctrlMousePos.x = mousePos.x;
					for (id_t id : context.selectedNotes)
					{
						Note& n = context.score.notes.at(id);
						n.width = std::clamp(n.width - diff, (float)MIN_NOTE_WIDTH, maxNoteWidth);
						n.lane = std::clamp(n.lane + diff, minLane, maxLane - n.width + 1);
					}
				}
			}
		}

		pos.x += noteControlWidth;
		// account for <1 width by always having this be positive
		sz.x = std::max((laneWidth * note.width) + 4.0f - (noteControlWidth * 2.0f),
		                (noteControlWidth * 2.0f));

		// Move
		if (noteControl(context, note, pos, sz, "M", ImGuiMouseCursor_Hand))
		{
			float curLane = truncf(positionToLane(mousePos.x));
			float grabLane = truncf(std::clamp(positionToLane(ctrlMousePos.x), minLane, maxLane));
			int grabTick = snapTickFromPos(-ctrlMousePos.y);

			int laneDiff = curLane - grabLane;
			if (abs(laneDiff) > 0)
			{
				isMovingNote = true;
				ctrlMousePos.x = mousePos.x;
				bool canMove =
				    !std::any_of(context.selectedNotes.begin(), context.selectedNotes.end(),
				                 [&context, laneDiff, minLane, maxLane](int id)
				                 {
					                 Note& n = context.score.notes.at(id);
					                 int newLane = n.lane + laneDiff;
					                 return (newLane < minLane || newLane + n.width - 1 > maxLane);
				                 });

				if (canMove)
				{
					for (id_t id : context.selectedNotes)
					{
						Note& n = context.score.notes.at(id);
						n.lane = std::clamp(n.lane + laneDiff, minLane, maxLane - n.width + 1);
					}
				}
			}

			int tickDiff = hoverTick - grabTick;
			if (abs(tickDiff) > 0)
			{
				isMovingNote = true;
				ctrlMousePos.y = mousePos.y;

				bool canMove =
				    !std::any_of(context.selectedNotes.begin(), context.selectedNotes.end(),
				                 [&context, tickDiff](int id)
				                 { return context.score.notes.at(id).tick + tickDiff < 0; });

				if (canMove)
				{
					switch (snapMode)
					{
					case SnapMode::Relative:
					{
						for (id_t id : context.selectedNotes)
						{
							Note& n = context.score.notes.at(id);
							n.tick = std::max(n.tick + tickDiff, 0);
						}
						break;
					}
					case SnapMode::Absolute:
					{
						int grabbingNoteTick = note.tick;
						int grabbingNoteTickSnapped =
						    roundTickDown(grabbingNoteTick + tickDiff, division);
						int actualDiff = grabbingNoteTickSnapped - grabbingNoteTick;

						for (id_t id : context.selectedNotes)
						{
							Note& n = context.score.notes.at(id);
							n.tick = std::max(n.tick + actualDiff, 0);
						}

						break;
					}
					case SnapMode::IndividualAbsolute:
					{
						std::vector<id_t> sortedSelectedNotes(context.selectedNotes.size());
						std::copy(context.selectedNotes.begin(), context.selectedNotes.end(),
						          sortedSelectedNotes.begin());
						std::sort(sortedSelectedNotes.begin(), sortedSelectedNotes.end(),
						          [&context](id_t a, id_t b)
						          {
							          return context.score.notes.at(a).tick <
							                 context.score.notes.at(b).tick;
						          });

						for (int id : sortedSelectedNotes)
						{
							Note& n = context.score.notes.at(id);
							auto shiftedTick = n.tick + tickDiff;
							n.tick = std::max(roundTickDown(shiftedTick, division), 0);
						}

						break;
					}
					default:
						throw std::runtime_error("Invalid snap mode (Unreachable)");
					}
				}
			}
		}

		// Per note options here
		if (ImGui::IsItemDeactivated())
		{
			if (!isMovingNote && !context.selectedNotes.empty())
			{
				switch (currentMode)
				{
				case TimelineMode::InsertFlick:
					context.setFlick(FlickType::FlickTypeCount);
					break;

				case TimelineMode::MakeCritical:
					context.toggleCriticals();
					break;

				case TimelineMode::InsertLong:
					context.setEase(EaseType::EaseTypeCount);
					break;

				case TimelineMode::InsertLongMid:
					context.setStep(HoldStepType::HoldStepTypeCount);
					break;

				case TimelineMode::InsertGuide:
					context.setGuideColor(GuideColor::GuideColorCount);
					break;

				case TimelineMode::MakeFriction:
					context.toggleFriction();
					break;

				case TimelineMode::MakeDummy:
					context.toggleDummy();
					break;

				default:
					break;
				}
			}

			isMovingNote = false;
		}

		pos.x += sz.x;
		sz.x = noteControlWidth;

		// Right resize
		if (noteControl(context, note, pos, sz, "R", ImGuiMouseCursor_ResizeEW))
		{
			int grabLane = std::clamp(positionToLane(ctrlMousePos.x), minLane, maxLane);
			int curLane = positionToLane(mousePos.x);

			int diff = curLane - grabLane;
			if (abs(diff) > 0)
			{
				bool canResize = !std::any_of(
				    context.selectedNotes.begin(), context.selectedNotes.end(),
				    [&context, diff, maxLane](int id)
				    {
					    Note& n = context.score.notes.at(id);
					    int newWidth = n.width + diff;
					    return (newWidth < MIN_NOTE_WIDTH || n.lane + newWidth - 1 > maxLane);
				    });

				if (canResize)
				{
					ctrlMousePos.x = mousePos.x;
					for (id_t id : context.selectedNotes)
					{
						Note& n = context.score.notes.at(id);
						n.width = std::clamp(n.width + diff, (float)MIN_NOTE_WIDTH,
						                     maxNoteWidth - n.lane);
					}
				}
			}
		}

		ImGui::PopID();
	}

	bool ScoreEditorTimeline::isMouseInHoldPath(const Note& n1, const Note& n2, EaseType ease, float x, float y)
	{
		float xStart1 = laneToPosition(n1.lane);
		float xStart2 = laneToPosition(n1.lane + n1.width);
		float xEnd1 = laneToPosition(n2.lane);
		float xEnd2 = laneToPosition(n2.lane + n2.width);
		float y1 = getNoteYPosFromTick(n1.tick);
		float y2 = getNoteYPosFromTick(n2.tick);

		if (!isWithinRange(y, y1, y2))
			return false;

		auto easeFunc = getEaseFunction(ease);
		float percent = (y - y1) / (y2 - y1);
		float x1 = easeFunc(xStart1, xEnd1, percent);
		float x2 = easeFunc(xStart2, xEnd2, percent);

		return isWithinRange(x, std::min(x1, x2), std::max(x1, x2));
	}
}
