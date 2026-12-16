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
	ScoreEditorTimeline* timelineInstance = nullptr;

	void scrollTimeline(ScoreContext& context, const int tick)
	{
		if (timelineInstance != nullptr)
			timelineInstance->scrollTimeline(context, tick);
	}

	bool ScoreEditorTimeline::isNoteVisible(const Note& note, int offsetTicks) const
	{
		const float y = getNoteYPosFromTick(note.tick + offsetTicks);
		return y >= 0 && y <= size.y + position.y + 100;
	}

	void ScoreEditorTimeline::setZoom(float value)
	{
		int tick = positionToTick(offset - size.y);
		float x1 = position.y - tickToPosition(tick) + offset;

		zoom = std::clamp(value, minZoom, maxZoom);

		// Prevent jittery movement when zooming
		float x2 = position.y - tickToPosition(tick) + offset;
		visualOffset = offset = std::max(offset + x1 - x2, minOffset);
	}

	int ScoreEditorTimeline::snapTickFromPos(double posY) const
	{
		return snapTick(positionToTick(posY), division);
	}

	int ScoreEditorTimeline::laneFromCenterPosition(const ScoreContext& context, int lane,
	                                                int width)
	{
		return std::clamp(lane - (width / 2), MIN_LANE - context.workingData.laneExtension,
		                  MAX_LANE - width + 1 + context.workingData.laneExtension);
	}

	void ScoreEditorTimeline::focusCursor(ScoreContext& context, Direction direction)
	{
		float cursorY = tickToPosition(context.currentTick);
		if (direction == Direction::Down)
		{
			float timelineOffset = size.y * (1.0f - config.cursorPositionThreshold);
			if (cursorY <= offset - timelineOffset)
				offset = cursorY + timelineOffset;
		}
		else
		{
			float timelineOffset = size.y * config.cursorPositionThreshold;
			if (cursorY >= offset - timelineOffset)
				offset = cursorY + timelineOffset;
		}
	}

	void ScoreEditorTimeline::updateScrollbar()
	{
		ImDrawList* drawList = ImGui::GetWindowDrawList();
		if (!drawList)
			return;

		float scrollbarWidth = ImGui::GetStyle().ScrollbarSize;
		float paddingY = 30.0f;
		ImVec2 windowEndTop = ImGui::GetWindowPos() +
		                      ImVec2{ ImGui::GetWindowSize().x - scrollbarWidth - 4, paddingY };

		ImVec2 windowEndBottom =
		    windowEndTop +
		    ImVec2{ scrollbarWidth + 2,
			        ImGui::GetWindowSize().y - (paddingY * 1.3f) - (UI::toolbarBtnSize.y * 2.0f + ImGui::GetStyle().ItemSpacing.y) - 5 };

		// calculate handle height
		float heightRatio = size.y / ((maxOffset - minOffset) * zoom);
		float handleHeight =
		    std::max(20.0f, ((windowEndBottom.y - windowEndTop.y) * heightRatio) + 30.0f);
		float scrollHeight = windowEndBottom.y - windowEndTop.y - handleHeight;

		// calculate handle position
		float currentOffset = offset - minOffset;
		float positionRatio = std::min(1.0f, currentOffset / ((maxOffset * zoom) - minOffset));
		float handlePosition = windowEndBottom.y - (scrollHeight * positionRatio) - handleHeight;

		// make handle slightly narrower than the background
		ImVec2 scrollHandleMin = ImVec2{ windowEndTop.x + 2, handlePosition };
		ImVec2 scrollHandleMax =
		    ImVec2{ windowEndTop.x + scrollbarWidth - 2, handlePosition + handleHeight };

		// handle "button"
		ImGuiCol handleColor = ImGuiCol_ScrollbarGrab;
		ImGui::SetCursorScreenPos(scrollHandleMin);
		ImGui::InvisibleButton("##scroll_handle", ImVec2{ scrollbarWidth, handleHeight });
		if (ImGui::IsItemHovered())
			handleColor = ImGuiCol_ScrollbarGrabHovered;

		if (ImGui::IsItemActivated())
			scrollStartY = ImGui::GetMousePos().y;

		if (ImGui::IsItemActive())
		{
			handleColor = ImGuiCol_ScrollbarGrabActive;
			float dragDeltaY = scrollStartY - ImGui::GetMousePos().y;
			if (abs(dragDeltaY) > 0)
			{
				// convert handle position to timeline offset
				handlePosition -= dragDeltaY;
				positionRatio =
				    std::min(1.0f, 1 - ((handlePosition - windowEndTop.y) / scrollHeight));
				float newOffset = ((maxOffset * zoom) - minOffset) * positionRatio;

				offset = newOffset + minOffset;
				scrollStartY = ImGui::GetMousePos().y;
			}
		}

		if (!ImGui::IsItemActive() && positionRatio >= 0.92f)
			maxOffset += 2000;

		ImGui::SetCursorScreenPos(windowEndTop);
		ImGui::InvisibleButton("##scroll_background",
		                       ImVec2{ scrollbarWidth, scrollHeight + handleHeight },
		                       ImGuiButtonFlags_AllowItemOverlap);
		if (ImGui::IsItemActivated())
		{
			float yPos = std::clamp(ImGui::GetMousePos().y, windowEndTop.y,
			                        windowEndBottom.y - handleHeight);

			// convert handle position to timeline offset
			positionRatio = std::clamp(1 - ((yPos - windowEndTop.y)) / scrollHeight, 0.0f, 1.0f);
			float newOffset = ((maxOffset * zoom) - minOffset) * positionRatio;

			offset = newOffset + minOffset;
		}

		ImU32 scrollBgColor =
		    ImGui::ColorConvertFloat4ToU32(ImGui::GetStyleColorVec4(ImGuiCol_ScrollbarBg));
		ImU32 scrollHandleColor =
		    ImGui::ColorConvertFloat4ToU32(ImGui::GetStyleColorVec4(handleColor));
		drawList->AddRectFilled(windowEndTop, windowEndBottom, scrollBgColor, 0);
		drawList->AddRectFilled(scrollHandleMin, scrollHandleMax, scrollHandleColor,
		                        ImGui::GetStyle().ScrollbarRounding, ImDrawFlags_RoundCornersAll);
	}

	void ScoreEditorTimeline::calculateMaxOffsetFromScore(const Score& score)
	{
		int maxTick = 0;
		for (const auto& [id, note] : score.notes)
			maxTick = std::max(maxTick, note.tick);

		// Current offset maybe greater than calculated offset from score
		maxOffset = std::max(offset / zoom, (maxTick * unitHeight) + 1000);
	}

	void ScoreEditorTimeline::updateScrollingPosition()
	{
		if (config.useSmoothScrolling)
		{
			float scrollAmount = offset - visualOffset;
			float remainingScroll = abs(scrollAmount);
			float delta =
			    scrollAmount / (config.smoothScrollingTime / (ImGui::GetIO().DeltaTime * 1000));

			visualOffset += std::min(remainingScroll, delta);
			remainingScroll = std::max(0.0f, remainingScroll - abs(delta));
		}
		else
		{
			visualOffset = offset;
		}
	}

	void ScoreEditorTimeline::contextMenu(ScoreContext& context)
	{
		if (suppressTimelineContextMenu || ImGui::IsPopupOpen("audio_clip_context"))
			return;

		if (context.isAudioEditing())
		{
			for (const AudioClip& clip : context.score.audioTrack.clips)
			{
				if (clip.visible && getAudioClipRect(context, clip).Contains(ImGui::GetIO().MousePos))
					return;
			}
			return;
		}

		if (ImGui::BeginPopupContextWindow(IMGUI_TITLE(ICON_FA_MUSIC, "notes_timeline")))
		{
			if (ImGui::MenuItem(getString("delete"), ToShortcutString(config.input.deleteSelection),
			                    false, !context.selectedNotes.empty()))
				context.deleteSelection();

			ImGui::Separator();
			if (ImGui::MenuItem(getString("cut"), ToShortcutString(config.input.cutSelection),
			                    false, !context.selectedNotes.empty()))
				context.cutSelection();

			if (ImGui::MenuItem(getString("copy"), ToShortcutString(config.input.copySelection),
			                    false, !context.selectedNotes.empty()))
				context.copySelection();

			if (ImGui::MenuItem(getString("paste"), ToShortcutString(config.input.paste)))
				context.paste(false);

			if (ImGui::MenuItem(getString("flip_paste"), ToShortcutString(config.input.flipPaste)))
				context.paste(true);

			if (ImGui::MenuItem(getString("duplicate"), ToShortcutString(config.input.duplicate),
			                    false, !context.selectedNotes.empty()))
				context.duplicateSelection(false);

			if (ImGui::MenuItem(getString("flip_duplicate"),
			                    ToShortcutString(config.input.flipDuplicate), false,
			                    !context.selectedNotes.empty()))
				context.duplicateSelection(true);

			if (ImGui::MenuItem(getString("flip"), ToShortcutString(config.input.flip), false,
			                    !context.selectedNotes.empty()))
				context.flipSelection();

			ImGui::Separator();
			if (ImGui::BeginMenu(getString("ease_type"), context.selectionHasEase()))
			{
				for (int i = 0; i < arrayLength(easeTypes); ++i)
					if (ImGui::MenuItem(getString(easeTypes[i])))
						context.setEase((EaseType)i);
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu(getString("step_type"), context.selectionHasStep()))
			{
				for (int i = 0; i < arrayLength(stepTypes); ++i)
					if (ImGui::MenuItem(getString(stepTypes[i])))
						context.setStep((HoldStepType)i);
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu(getString("flick_type"), context.selectionHasFlickable()))
			{
				for (int i = 0; i < arrayLength(flickDirectionKeys); ++i)
					if (ImGui::MenuItem(getString(flickDirectionKeys[i])))
						context.setFlick((FlickType)i);
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu(getString("hold_type"), context.selectionCanChangeHoldType()))
			{
				/*
				 * We we won't show the option to change holds to guides and vice versa
				 * at least for now since it will complicate changing hold types
				 */
				for (int i = 0; i < arrayLength(holdTypes) - 1; i++)
					if (ImGui::MenuItem(getString(holdTypes[i])))
						context.setHoldType((HoldNoteType)i);
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu(getString("fade_type"), context.selectionCanChangeFadeType()))
			{
				for (int i = 0; i < arrayLength(fadeTypes); ++i)
					if (ImGui::MenuItem(getString(fadeTypes[i])))
						context.setFadeType((FadeType)i);
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu(getString("guide_color"), context.selectionCanChangeFadeType()))
			{
				for (int i = 0; i < arrayLength(guideColors); ++i)
				{
					char str[32];
					sprintf_s(str, "guide_%s", guideColors[i]);
					if (ImGui::MenuItem(getString(str)))
						context.setGuideColor((GuideColor)i);
				}
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu(getString("layer"), context.selectedNotes.size() > 0))
			{
				for (int i = 0; i < context.score.layers.size(); ++i)
					if (ImGui::MenuItem(context.score.layers[i].name.c_str()))
						context.setLayer(i);
				ImGui::EndMenu();
			}

			ImGui::Separator();
			bool canShrink =
			    (context.selectedNotes.size() + context.selectedHiSpeedChanges.size()) >= 1;
			if (ImGui::MenuItem(getString("shrink_up"), NULL, false, canShrink))
				context.shrinkSelection(Direction::Up);

			if (ImGui::MenuItem(getString("shrink_down"), NULL, false, canShrink))
				context.shrinkSelection(Direction::Down);

			if (ImGui::MenuItem(getString("compress_selection"), NULL, false, canShrink))
				context.compressSelection();

			ImGui::Separator();
			if (ImGui::MenuItem(getString("connect_holds"), NULL, false,
			                    context.selectionCanConnect()))
				context.connectHoldsInSelection();

			if (ImGui::MenuItem(getString("split_hold"), NULL, false,
			                    context.selectionHasStep() && context.selectedNotes.size() == 1))
				context.splitHoldInSelection();

			int selectedMidNum = 0;
			int selectedStartNum = 0;
			for (const auto& noteId : context.selectedNotes)
			{
				auto noteType = context.score.notes.at(noteId).getType();
				if (noteType == NoteType::HoldMid)
					selectedMidNum += 1;
				if (noteType == NoteType::Hold)
					selectedStartNum += 1;
			}
			int selectedTickNum = selectedMidNum + selectedStartNum;

			if (ImGui::MenuItem(getString("repeat_hold_mids"), NULL, false,
			                    selectedTickNum >= 3 and selectedStartNum < 2))
				context.repeatMidsInSelection();

			if (ImGui::BeginMenu(getString("hold_to_traces"), context.selectionHasHold()))
			{
				if (ImGui::MenuItem(getString("add_traces_for_hold")))
					context.convertHoldToTraces(division, false);
				if (ImGui::MenuItem(getString("convert_hold_to_traces")))
					context.convertHoldToTraces(division, true);
				ImGui::EndMenu();
			}

			ImGui::Separator();
			if (ImGui::BeginMenu(getString("lerp_hispeeds"),
			                     context.selectedHiSpeedChanges.size() >= 2))
			{
				for (int i = 0; i < arrayLength(easeTypes); ++i)
				{
					if (ImGui::MenuItem(getString(easeTypes[i])))
					{
						context.lerpHiSpeeds(division, (EaseType)i);
					}
				}
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu(getString("convert_guide_hold"), context.selectionHasHold()))
			{
				if (ImGui::MenuItem(getString("convert_guide_to_hold")))
					context.convertGuideToHold();

				if (ImGui::BeginMenu(getString("convert_hold_to_guide"),
				                     context.selectionHasHold()))
				{
					for (int i = 0; i < arrayLength(guideColors); ++i)
					{
						char str[32];
						sprintf_s(str, "guide_%s", guideColors[i]);
						if (ImGui::MenuItem(getString(str)))
							context.convertHoldToGuide((GuideColor)i);
					}
					ImGui::EndMenu();
				}

				ImGui::EndMenu();
			}
			ImGui::EndPopup();
		}
	}

	void ScoreEditorTimeline::update(ScoreContext& context, EditArgs& edit, Renderer* renderer)
	{
		prevSize = size;
		prevPos = position;

		// Make space for the scrollbar and the status bar
		size = ImGui::GetContentRegionAvail() -
		       ImVec2{ ImGui::GetStyle().ScrollbarSize, UI::toolbarBtnSize.y * 2.0f + ImGui::GetStyle().ItemSpacing.y };

		position = ImGui::GetCursorScreenPos();
		boundaries = ImRect(position, position + size);
		mouseInTimeline = ImGui::IsMouseHoveringRect(position, position + size);

		laneOffset = (size.x * 0.5f) - ((NUM_LANES * laneWidth) * 0.5f);
		minOffset = size.y - 50;

		ImDrawList* drawList = ImGui::GetWindowDrawList();
		drawList->PushClipRect(boundaries.Min, boundaries.Max, true);
		drawList->AddRectFilled(boundaries.Min, boundaries.Max, 0xff202020);

		if (background.isDirty())
		{
			background.resize({ size.x, size.y });
			background.process(renderer);
		}
		else if (prevSize.x != size.x || prevSize.y != size.y)
		{
			background.resize({ size.x, size.y });
		}

		if (config.drawBackground)
		{
			const float bgWidth = static_cast<float>(background.getWidth());
			const float bgHeight = static_cast<float>(background.getHeight());
			ImVec2 bgPos{ position.x - (abs(bgWidth - size.x) / 2.0f),
				          position.y - (abs(bgHeight - size.y) / 2.0f) };
			drawList->AddImage((ImTextureID)background.getTextureID(), bgPos,
			                   bgPos + ImVec2{ bgWidth, bgHeight });
		}

		// Remember whether the last mouse click was in the timeline or not
		static bool clickedOnTimeline = false;
		if (ImGui::IsMouseClicked(0))
			clickedOnTimeline = mouseInTimeline;

		const bool pasting = context.pasteData.pasting;
		const ImGuiIO& io = ImGui::GetIO();
		// Get mouse position relative to timeline
		mousePos = io.MousePos - position;
		mousePos.y -= offset;
		if (mouseInTimeline && !UI::isAnyPopupOpen())
		{
			if (io.KeyCtrl)
			{
				setZoom(zoom + (io.MouseWheel * 0.1f));
			}
			else
			{
				float scrollAmount = io.MouseWheel * scrollUnit;
				offset += scrollAmount *
				          (io.KeyShift ? config.scrollSpeedShift : config.scrollSpeedNormal);
			}

			if (context.isNotesEditing() && !isHoveringNote && !isHoldingNote &&
			    !isHoldingMetaEvent && !insertingHold && !pasting &&
			    currentMode == TimelineMode::Select)
			{
				// Clicked inside timeline, the current mouse position is the first drag point
				if (ImGui::IsMouseClicked(0))
				{
					dragStart = mousePos;
					if (!io.KeyCtrl && !io.KeyAlt &&
					    !ImGui::IsPopupOpen(IMGUI_TITLE(ICON_FA_MUSIC, "notes_timeline")))
					{
						context.selectedNotes.clear();
						context.selectedHiSpeedChanges.clear();
						context.selectedMetaEvents.clear();
					}
				}

				// Clicked and dragging inside the timeline
				if (clickedOnTimeline && ImGui::IsMouseDown(0) &&
				    ImGui::IsMouseDragPastThreshold(0, 10.0f))
					dragging = true;
			}
		}

		offset = std::max(offset, minOffset);
		updateScrollingPosition();

		// Selection rectangle
		// Draw selection rectangle after notes are rendered
		if (dragging && ImGui::IsMouseReleased(0) && !pasting && context.isNotesEditing())
		{
			// Calculate drag selection
			float left = std::min(dragStart.x, mousePos.x);
			float right = std::max(dragStart.x, mousePos.x);
			float top = std::min(dragStart.y, mousePos.y);
			float bottom = std::max(dragStart.y, mousePos.y);

			if (!io.KeyAlt && !io.KeyCtrl)
			{
				context.selectedNotes.clear();
				context.selectedHiSpeedChanges.clear();
				context.selectedMetaEvents.clear();
			}

			float yThreshold = (notesHeight * 0.5f) + 2.0f;
			for (const auto& [id, note] : context.score.notes)
			{
				const bool layerHidden = context.score.layers.at(note.layer).hidden;
				if ((layerHidden || note.layer != context.selectedLayer) && !context.showAllLayers)
					continue;
				float x1 = laneToPosition(note.lane);
				float x2 = laneToPosition(note.lane + note.width);
				float y = -tickToPosition(note.tick);

				if (right > x1 && left < x2 &&
				    isWithinRange(y, top - yThreshold, bottom + yThreshold))
				{
					if (io.KeyAlt)
						context.selectedNotes.erase(id);
					else
						context.selectedNotes.insert(id);
				}
			}
			for (const auto& [id, hsc] : context.score.hiSpeedChanges)
			{
				float dpiScale = ImGui::GetMainViewport()->DpiScale;

				float lx, rx;
				if (config.drawHiSpeedAutomation) {

					const ImRect hiSpeedRect = getHiSpeedDisplayRect(context);
					lx = hiSpeedRect.Min.x - position.x;
					rx = hiSpeedRect.Max.x - position.x;
				} else {

					const ImRect hiSpeedRect = getHiSpeedDisplayRect(context);
					lx = hiSpeedRect.Min.x - position.x + 60.0f * dpiScale;
					rx = lx + 80.0f * dpiScale;
				}

				float y = -tickToPosition(hsc.tick);

				if (right > lx && left < rx &&
				    (hsc.layer == context.selectedLayer || context.showAllLayers) &&
				    isWithinRange(y, top - yThreshold / 2, bottom + yThreshold / 2))
				{
					if (io.KeyAlt)
						context.selectedHiSpeedChanges.erase(id);
					else
						context.selectedHiSpeedChanges.insert(id);
				}
			}
			ImRect selectionRect({ position.x + left, position.y + top + visualOffset },
			                     { position.x + right, position.y + bottom + visualOffset });
			for (const auto& [event, rect] : metaEventRects)
			{
				if (rect.Max.x < selectionRect.Min.x || rect.Min.x > selectionRect.Max.x ||
				    rect.Max.y < selectionRect.Min.y || rect.Min.y > selectionRect.Max.y)
				{
					continue;
				}
				if (io.KeyAlt)
					context.selectedMetaEvents.erase(event);
				else
					context.selectedMetaEvents.insert(event);
			}

			dragging = false;
		}
		else if (dragging && ImGui::IsMouseReleased(0) && context.isAudioEditing())
		{
			dragging = false;
		}

		const float x1 = getTimelineStartX();
		const float x2 = getTimelineEndX();
		const float exX1 = getTimelineStartX(context);
		const float exX2 = getTimelineEndX(context);

		// Draw solid background color
		drawList->AddRectFilled(
		    { exX1, position.y }, { x1, position.y + size.y },
		    Color::abgrToInt(std::clamp((int)(config.laneOpacity * 255), 0, 255), 0x1c, 0x1a,
		                     0x0f));
		drawList->AddRectFilled(
		    { x1, position.y }, { x2, position.y + size.y },
		    Color::abgrToInt(std::clamp((int)(config.laneOpacity * 255), 0, 255), 0x1c, 0x1a,
		                     0x1f));
		drawList->AddRectFilled(
		    { x2, position.y }, { exX2, position.y + size.y },
		    Color::abgrToInt(std::clamp((int)(config.laneOpacity * 255), 0, 255), 0x1c, 0x1a,
		                     0x0f));

		if ((config.drawWaveform || context.isAudioEditing()) &&
		    !AudioTrackUtils::hasAudioTrackData(context.score))
			drawWaveform(context);
		drawAudioTrack(context);

		// Draw lanes
		for (int l = 0; l <= NUM_LANES; ++l)
		{
			const int x = position.x + laneToPosition(l);
			const bool boldLane = !(l & 1);
			drawList->AddLine(ImVec2(x, position.y), ImVec2(x, position.y + size.y),
			                  boldLane ? divColor1 : divColor2,
			                  boldLane ? primaryLineThickness : secondaryLineThickness);
		}

		// Draw measures
		int firstTick = std::max(0, positionToTick(visualOffset - size.y));
		int lastTick = positionToTick(visualOffset);
		int measure = accumulateMeasures(firstTick, TICKS_PER_BEAT, context.score.timeSignatures);
		firstTick = measureToTicks(measure, TICKS_PER_BEAT, context.score.timeSignatures);

		int tsIndex = findTimeSignature(measure, context.score.timeSignatures);
		int ticksPerMeasure =
		    beatsPerMeasure(context.score.timeSignatures[tsIndex]) * TICKS_PER_BEAT;
		int beatTicks = ticksPerMeasure / context.score.timeSignatures[tsIndex].numerator;
		int subdivision = TICKS_PER_BEAT / (division / 4);

		// Snap to the sub-division before the current measure to prevent the lines from jumping
		// around
		for (int tick = firstTick - (firstTick % subdivision); tick <= lastTick;
		     tick += subdivision)
		{
			const int y = position.y - tickToPosition(tick) + visualOffset;
			int currentMeasure =
			    accumulateMeasures(tick, TICKS_PER_BEAT, context.score.timeSignatures);

			// Time signature changes on current measure
			if (context.score.timeSignatures.find(currentMeasure) !=
			        context.score.timeSignatures.end() &&
			    currentMeasure != tsIndex)
			{
				tsIndex = currentMeasure;
				ticksPerMeasure =
				    beatsPerMeasure(context.score.timeSignatures[tsIndex]) * TICKS_PER_BEAT;
				beatTicks = ticksPerMeasure / context.score.timeSignatures[tsIndex].numerator;

				// snap to sub-division again on time signature change
				tick = measureToTicks(currentMeasure, TICKS_PER_BEAT, context.score.timeSignatures);
				tick -= tick % subdivision;
			}

			// determine whether the tick is a beat relative to its measure's tick
			int measureTicks =
			    measureToTicks(currentMeasure, TICKS_PER_BEAT, context.score.timeSignatures);

			ImU32 color;
			ImU32 exColor;
			float thickness;
			if (!((tick - measureTicks) % beatTicks))
			{
				color = measureColor;
				exColor = exMeasureColor;
				thickness = primaryLineThickness;
			}
			else if (division >= 192)
			{
				continue;
			}
			else
			{
				color = divColor2;
				exColor = exDivColor2;
				thickness = secondaryLineThickness;
			}

			drawList->AddLine(ImVec2(exX1, y), ImVec2(x1, y), exColor, thickness);
			drawList->AddLine(ImVec2(x1, y), ImVec2(x2, y), color, thickness);
			drawList->AddLine(ImVec2(x2, y), ImVec2(exX2, y), exColor, thickness);
		}

		tsIndex = findTimeSignature(measure, context.score.timeSignatures);
		ticksPerMeasure = beatsPerMeasure(context.score.timeSignatures[tsIndex]) * TICKS_PER_BEAT;

		// Overdraw one measure to make sure the measure string is always visible
		for (int tick = firstTick; tick < lastTick + ticksPerMeasure; tick += ticksPerMeasure)
		{
			if (context.score.timeSignatures.find(measure) != context.score.timeSignatures.end())
			{
				tsIndex = measure;
				ticksPerMeasure =
				    beatsPerMeasure(context.score.timeSignatures[tsIndex]) * TICKS_PER_BEAT;
			}

			std::string measureStr = std::to_string(measure);
			const float txtPos =
			    exX1 - MEASURE_WIDTH - (ImGui::CalcTextSize(measureStr.c_str()).x * 0.5f);
			const int y = position.y - tickToPosition(tick) + visualOffset;

			drawList->AddLine(ImVec2(exX1 - MEASURE_WIDTH, y), ImVec2(exX2 + MEASURE_WIDTH, y),
			                  measureColor, primaryLineThickness);
			drawShadedText(drawList, ImVec2(txtPos, y), 26, measureTxtColor, measureStr.c_str());

			++measure;
		}

		// draw lanes
		for (int l = -context.workingData.laneExtension;
		     l <= NUM_LANES + context.workingData.laneExtension; ++l)
		{
			const int x = position.x + laneToPosition(l);
			const bool boldLane = !(l & 1);
			const bool outOfBounds = l < 0 || l > NUM_LANES;
			drawList->AddLine(ImVec2(x, position.y), ImVec2(x, position.y + size.y),
			                  outOfBounds ? boldLane ? exDivColor1 : exDivColor2
			                  : boldLane  ? divColor1
			                              : divColor2,
			                  boldLane ? primaryLineThickness : secondaryLineThickness);
		}

		hoverTick = snapTickFromPos(-mousePos.y);
		hoverLane = positionToLane(mousePos.x);
		hoveringNote = -1;
		isHoveringNote = false;
		updateAudioTrackEditing(context);

		// Draw cursor behind notes
		const float y = position.y - tickToPosition(context.currentTick) + visualOffset;
		const int triPtOffset = 6;
		const int triXPos = exX1 - (triPtOffset * 2);
		drawList->AddTriangleFilled(ImVec2(triXPos, y - triPtOffset),
		                            ImVec2(triXPos, y + triPtOffset),
		                            ImVec2(triXPos + (triPtOffset * 2), y), cursorColor);
		drawList->AddLine(ImVec2(exX1, y), ImVec2(exX2, y), cursorColor,
		                  primaryLineThickness + 1.0f);

		if (config.drawHiSpeedAutomation) {
			// WIP 

			drawHiSpeedGraph(context);
		}

		else
		{

			for (auto& [id, hiSpeed] : context.score.hiSpeedChanges)
			{
				if (context.score.layers[hiSpeed.layer].hidden &&
				    context.selectedLayer != hiSpeed.layer)
					continue;
				if (hiSpeedControl(context, hiSpeed))
				{
					eventEdit.editId = id;
					eventEdit.editHiSpeed = hiSpeed.speed;
					eventEdit.editHiSpeedEase = hiSpeed.ease;
					eventEdit.editHiSpeedSkip = hiSpeed.skips;
					eventEdit.editHiSpeedHideNote = hiSpeed.hideNotes;
					eventEdit.type = EventType::HiSpeed;
					ImGui::OpenPopup("edit_event");
				}
			}
		}

		drawLeftMetaEventClusters(context);
		updateMetaEventDrag(context);

		if (feverControl(context, context.score.fever))
		{
			eventEdit.editId = 0;
			eventEdit.editFeverStartTick = context.score.fever.startTick;
			eventEdit.editFeverEndTick = context.score.fever.endTick;
			eventEdit.type = EventType::Fever;
			ImGui::OpenPopup("edit_event");
		}

		contextMenu(context);
		eventEditor(context);
		updateNotes(context, edit, renderer);

		// Update cursor tick after determining whether a note is hovered
		// The cursor tick should not change if a note is hovered
		if (ImGui::IsMouseClicked(0) && !isHoveringNote && mouseInTimeline && !playing &&
		    !pasting && !UI::isAnyPopupOpen() && currentMode == TimelineMode::Select &&
		    ImGui::IsWindowFocused())
		{
			context.currentTick = hoverTick;
			lastSelectedTick = context.currentTick;
		}

		// Selection boxes
		if (context.isNotesEditing())
		{
			for (id_t id : context.selectedNotes)
			{
				const Note& note = context.score.notes.at(id);
				if (!isNoteVisible(note, 0))
					continue;

				float x = position.x;
				float y = position.y - tickToPosition(note.tick) + visualOffset;

				ImVec2 p1{ x + laneToPosition(note.lane) - 3, y - (notesHeight * 0.5f) };
				ImVec2 p2{ x + laneToPosition(note.lane + note.width) + 3, y + (notesHeight * 0.5f) };

				drawList->AddRectFilled(p1, p2, 0x20f4f4f4, 2.0f, ImDrawFlags_RoundCornersAll);
				drawList->AddRect(p1, p2, 0xcccccccc, 2.0f, ImDrawFlags_RoundCornersAll, 2.0f);
			}
		}

		if (dragging && !pasting && context.isNotesEditing())
		{
			float startX = std::min(position.x + dragStart.x, position.x + mousePos.x);
			float endX = std::max(position.x + dragStart.x, position.x + mousePos.x);
			float startY =
			    std::min(position.y + dragStart.y, position.y + mousePos.y) + visualOffset;
			float endY = std::max(position.y + dragStart.y, position.y + mousePos.y) + visualOffset;
			ImVec2 start{ startX, startY };
			ImVec2 end{ endX, endY };

			drawList->AddRectFilled(start, end, selectionColor1);
			drawList->AddRect(start, end, 0xbbcccccc, 0.2f, ImDrawFlags_RoundCornersAll, 1.0f);

			ImVec2 iconPos = ImVec2(position + dragStart);
			iconPos.y += visualOffset;
			if (io.KeyCtrl)
			{
				drawList->AddText(ImGui::GetFont(), 12, iconPos, 0xdddddddd, ICON_FA_PLUS_CIRCLE);
			}
			else if (io.KeyAlt)
			{
				drawList->AddText(ImGui::GetFont(), 12, iconPos, 0xdddddddd, ICON_FA_MINUS_CIRCLE);
			}
		}

		drawList->PopClipRect();

		// Status bar: division, snap, edit target, current time and rhythm
		ImGui::SetCursorPos(
		    ImVec2{ ImGui::GetStyle().WindowPadding.x,
		            size.y + UI::toolbarBtnSize.y + 4 + ImGui::GetStyle().WindowPadding.y });
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.0f, 0.0f, 0.0f, 0.0f });

		ImGui::TextUnformatted(getString("quantize"));
		ImGui::SameLine();
		UI::divisionSelect(getString("division"), division, divisions,
		                   sizeof(divisions) / sizeof(int));

		ImGui::SameLine(0.0f, 18.0f);
		ImGui::TextUnformatted(getString("snap_mode"));
		ImGui::SameLine();
		int snapModeInt = (uint8_t)snapMode;
		ImGui::SetNextItemWidth(125);
		if (UI::inlineSelect(getString("snap_mode"), snapModeInt, snapModes,
		                     (size_t)SnapMode::SnapModeMax))
		{
			snapMode = (SnapMode)snapModeInt;
		}

		auto editTargetButton = [&](TimelineEditTarget target, const char* labelKey)
		{
			const bool selected = context.timelineEditTarget == target;
			ImGui::PushStyleColor(ImGuiCol_Button,
			                      selected ? ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive)
			                               : ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
			                      selected ? ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive)
			                               : ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive,
			                      ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));

			const char* label = getString(labelKey);
			const float width =
			    std::max(68.0f, ImGui::CalcTextSize(label).x + ImGui::GetStyle().FramePadding.x * 2.0f);
			if (ImGui::Button(label, ImVec2(width, UI::btnSmall.y)))
			{
				if (context.timelineEditTarget != target)
				{
					context.clearSelection();
					context.timelineEditTarget = target;
					audioRangeClip = static_cast<id_t>(-1);
					audioDragMode = AudioDragMode::None;
				}
			}

			ImGui::PopStyleColor(3);
		};

		ImGui::SameLine(0.0f, 18.0f);
		ImGui::TextUnformatted(getString("edit_target"));
		ImGui::SameLine();
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,
		                    ImVec2(0.0f, ImGui::GetStyle().ItemSpacing.y));
		editTargetButton(TimelineEditTarget::Notes, "edit_target_notes");
		ImGui::SameLine();
		editTargetButton(TimelineEditTarget::Audio, "edit_target_audio");
		ImGui::PopStyleVar();

		ImGui::PopStyleColor();

		
		int currentMeasure =
		    accumulateMeasures(context.currentTick, TICKS_PER_BEAT, context.score.timeSignatures);

		const TimeSignature& ts =
		    context.score
		        .timeSignatures[findTimeSignature(currentMeasure, context.score.timeSignatures)];
		const Tempo& tempo = getTempoAt(context.currentTick, context.score.tempoChanges);
		id_t hiSpeed = findHighSpeedChange(context.currentTick, context.score.hiSpeedChanges,
		                                   context.selectedLayer);
		float speed = (hiSpeed == -1 ? 1.0f : context.score.hiSpeedChanges[hiSpeed].speed);

		std::string rhythmString;
		if (config.showTickInProperties)
		{
			rhythmString = IO::formatString("  %02d:%02d:%02d  |  %dt  |  %d/%d  |  %g BPM  |  %gx",
			                                (int)time / 60, (int)time % 60,
			                                (int)((time - (int)time) * 100), context.currentTick,
			                                ts.numerator, ts.denominator, tempo.bpm, speed);
		}
		else
		{
			rhythmString = IO::formatString(
			    "  %02d:%02d:%02d  |  %d/%d  |  %g BPM  |  %gx", (int)time / 60, (int)time % 60,
			    (int)((time - (int)time) * 100), ts.numerator, ts.denominator, tempo.bpm, speed);
		}

		float _zoom = zoom;
		int controlWidth = ImGui::GetContentRegionAvail().x -
		                   ImGui::CalcTextSize(rhythmString.c_str()).x - (UI::btnSmall.x * 3);
		if (UI::zoomControl("zoom", _zoom, minZoom, 10, std::clamp(controlWidth, 120, 320)))
			setZoom(_zoom);

		ImGui::SameLine();
		ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
		ImGui::SameLine();
		ImGui::Text("%s", rhythmString.c_str());

		updateScrollbar();

		updateNoteSE(context);

		timeLastFrame = time;
		if (playing)
		{
			time += ImGui::GetIO().DeltaTime * playbackSpeed;
			context.currentTick = accumulateTicks(time, TICKS_PER_BEAT, context.score.tempoChanges);

			float cursorY = tickToPosition(context.currentTick);
			if (config.followCursorInPlayback)
			{
				float timelineOffset = size.y * (1.0f - config.cursorPositionThreshold);
				if (cursorY >= offset - timelineOffset)
					visualOffset = offset = cursorY + timelineOffset;
			}
			else if (cursorY > offset)
			{
				visualOffset = offset = cursorY + size.y;
			}
		}
		else
		{
			time =
			    accumulateDuration(context.currentTick, TICKS_PER_BEAT, context.score.tempoChanges);
		}
	}

	void ScoreEditorTimeline::previousTick(ScoreContext& context)
	{
		if (playing || context.currentTick == 0)
			return;

		context.currentTick = std::max(
		    roundTickDown(context.currentTick, division) - (TICKS_PER_BEAT / (division / 4)), 0);
		lastSelectedTick = context.currentTick;
		focusCursor(context, Direction::Down);
	}

	void ScoreEditorTimeline::nextTick(ScoreContext& context)
	{
		if (playing)
			return;

		context.currentTick =
		    roundTickDown(context.currentTick, division) + (TICKS_PER_BEAT / (division / 4));
		lastSelectedTick = context.currentTick;
		focusCursor(context, Direction::Up);
	}

	int ScoreEditorTimeline::roundTickDown(int tick, int division) const
	{
		return std::max(tick - (tick % (TICKS_PER_BEAT / (division / 4))), 0);
	}

	void ScoreEditorTimeline::debug(ScoreContext& context)
	{
		ImGui::Text("Window position: (%.2f, %.2f)\nWindow size: (%.2f, %.2f)", position.x,
		            position.y, size.x, size.y);
		ImGui::Separator();

		ImGui::Text("Mouse position: (%.2f, %.2f)\nMouse in timeline: %s", mousePos.x, mousePos.y,
		            boolToString(mouseInTimeline));
		ImGui::Separator();

		ImGui::Text("Minimum offset: %g\nCurrent offset: %g\nMaximum offset: %g", minOffset, offset,
		            maxOffset);
		ImGui::Separator();

		if (mouseInTimeline)
		{
			ImGui::Text("Hover lane: %d\nHover tick: %d", hoverLane, hoverTick);
		}
		else
		{
			ImGui::TextDisabled("Hover lane: --\nHover tick: --");
		}

		ImGui::Text("Last selected tick : %d", lastSelectedTick);
		ImGui::Separator();

		if (ImGui::CollapsingHeader("Hover Note", ImGuiTreeNodeFlags_DefaultOpen))
		{
			ImGui::Text("Hovering note ID: %llu", hoveringNote);
			ImGui::Text("Holding note ID: %llu", holdingNote);

			auto it = context.score.notes.find(hoveringNote);
			if (it != context.score.notes.end())
			{
				const Note& note = it->second;
				ImGui::Text("ID: %llu\nType: %hhu\nTick: %d\nLane: %f\nWidth: %f\nCritical: "
				            "%s\nFriction: %s\nFlick: %s",
				            note.ID, static_cast<uint8_t>(note.getType()), note.tick, note.lane,
				            note.width, boolToString(note.critical), boolToString(note.friction),
				            getString(flickDirectionKeys[static_cast<int>(note.flick)]));
			}
			else
			{
				// Prevent window scrolling from jumping around
				ImGui::TextDisabled("ID: -\nType: -\nTick: -\nLane: -\nWidth: -\nCritical: "
				                    "-\nFriction: -\nFlick: -");
			}
		}
	}

		ScoreEditorTimeline::ScoreEditorTimeline()
	{
		framebuffer = std::make_unique<Framebuffer>(1920, 1080);
		playbackSpeed = 1.0f;

		background.load(config.backgroundImage.empty()
		                    ? (Application::getAppDir() + "res\\textures\\default.png")
		                    : config.backgroundImage);
		background.setBrightness(0.67);

		timelineInstance = this;
	}

	void ScoreEditorTimeline::scrollTimeline(ScoreContext& context, const int tick)
	{
		context.currentTick = tick;
		offset = std::max(minOffset, tickToPosition(context.currentTick) +
		                                 (size.y * (1.0f - config.cursorPositionThreshold)));
	}
}
