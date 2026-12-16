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
	void ScoreEditorTimeline::drawHiSpeedGraph(ScoreContext& context)
{
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	if (!drawList) return;

	std::map<int, std::vector<HiSpeedChange>> layerChanges;
	for (const auto& [id, hiSpeed] : context.score.hiSpeedChanges)
	{
		if (context.score.layers[hiSpeed.layer].hidden)
			continue;
		layerChanges[hiSpeed.layer].push_back(hiSpeed);
	}

	if (layerChanges.empty()) return;

	for (auto& [layer, changes] : layerChanges) {
		std::sort(changes.begin(), changes.end(), HiSpeedChange::earlier);
	}

	float dpiScale = ImGui::GetMainViewport()->DpiScale;
	const ImRect hiSpeedRect = getHiSpeedDisplayRect(context);
	float laneStartX = hiSpeedRect.Min.x;
	float laneWidth = hiSpeedRect.Max.x - hiSpeedRect.Min.x;
	float laneEndX = hiSpeedRect.Max.x;
	if (laneWidth <= 20.0f * dpiScale)
		return;

	int bgAlpha = std::clamp((int)(config.hiSpeedGraphBgOpacity * 255.0f), 0, 255);
	ImU32 bgColor = IM_COL32(31, 26, 28, bgAlpha);
	drawList->AddRectFilled(ImVec2(laneStartX, position.y), ImVec2(laneEndX, position.y + size.y), bgColor);

	float padding = 15.0f * dpiScale;
	float drawableStartX = laneStartX + padding;
	float drawableWidth = laneWidth - (padding * 2);
	if (drawableWidth <= 1.0f)
		return;

	float graphLimit = config.hiSpeedGraphLimit;

	auto calcScale = [&](const std::vector<HiSpeedChange>& changes) {
		float minS = 0.0f;
		float maxS = 1.0f;
		for (const auto& change : changes) {
			float s = std::clamp(change.speed, -graphLimit, graphLimit);
			if (s < minS) minS = s;
			if (s > maxS) maxS = s;
		}

		float requiredMin = -maxS * 0.25f;
		if (minS > requiredMin) {
			minS = requiredMin;
		}
		return std::make_pair(minS, maxS);
	};

	auto getX = [&](float speed, float minS, float maxS) {
		float normalized = (speed - minS) / (maxS - minS);
		return drawableStartX + (normalized * drawableWidth);
	};

	float activeMin = 0.0f, activeMax = 1.0f;
	if (layerChanges.find(context.selectedLayer) != layerChanges.end()) {
		auto scale = calcScale(layerChanges[context.selectedLayer]);
		activeMin = scale.first;
		activeMax = scale.second;
	} else {
		std::vector<HiSpeedChange> dummy;
		auto scale = calcScale(dummy);
		activeMin = scale.first;
		activeMax = scale.second;
	}

	float baselineX = getX(0.0f, activeMin, activeMax);
	ImU32 baselineColor = IM_COL32(255, 255, 255, 60);
	drawList->AddLine(ImVec2(baselineX, position.y), ImVec2(baselineX, position.y + size.y), baselineColor, 1.0f);

	ImVec2 mousePos = ImGui::GetMousePos();
	bool isAnyNodeHovered = false;

	ImU32 ghostLineColor = IM_COL32(150, 150, 150, 60);
	ImU32 ghostPointColor = IM_COL32(150, 150, 150, 60);

	for (const auto& [layer, changes] : layerChanges) {
		if (layer == context.selectedLayer) continue;

		auto ghostScale = calcScale(changes);
		float gMin = ghostScale.first;
		float gMax = ghostScale.second;

		for (size_t i = 0; i < changes.size(); ++i) {
			const auto& current = changes[i];

			bool isLarge = (current.speed >= graphLimit || current.speed <= -graphLimit);
			bool isUltraExtreme = (current.speed >= 1000.0f || current.speed <= -1000.0f);

			float cSpeed1 = std::clamp(current.speed, -graphLimit, graphLimit);
			float y1 = position.y - tickToPosition(current.tick) + visualOffset;
			float x1 = getX(cSpeed1, gMin, gMax);

			if (i < changes.size() - 1) {
				const auto& next = changes[i + 1];
				float cSpeed2 = std::clamp(next.speed, -graphLimit, graphLimit);
				float y2 = position.y - tickToPosition(next.tick) + visualOffset;
				float x2 = getX(cSpeed2, gMin, gMax);

				if (current.ease == HiSpeedEaseType::Linear) {
					drawList->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), ghostLineColor, 1.5f);
				} else {
					drawList->AddLine(ImVec2(x1, y1), ImVec2(x1, y2), ghostLineColor, 1.5f);
					drawList->AddLine(ImVec2(x1, y2), ImVec2(x2, y2), ghostLineColor, 1.5f);
				}
			} else {
				drawList->AddLine(ImVec2(x1, y1), ImVec2(x1, position.y), ghostLineColor, 1.5f);
			}

			float radius = isLarge ? 3.5f : 2.0f;
			ImU32 pColor = isUltraExtreme ? IM_COL32(255, 120, 120, 80) : ghostPointColor;
			drawList->AddCircleFilled(ImVec2(x1, y1), radius, pColor);
		}
	}

	ImU32 lineColor = speedColor;
	ImU32 pointColor = IM_COL32(255, 255, 255, 255);
	ImU32 hoverColor = IM_COL32(255, 150, 150, 255);
	ImU32 selectedColor = IM_COL32(255, 200, 100, 255);

	static id_t draggingNodeID = -1;
	static bool nodeWasDragged = false;
	static Score prevScoreForDrag;
	static float dragAccumulatedSpeed = 0.0f;

	const bool hiSpeedEditable = context.isNotesEditing();
	if (!hiSpeedEditable)
	{
		draggingNodeID = -1;
		nodeWasDragged = false;
	}

	std::vector<HiSpeedChange> hoveredTooltips;

	if (layerChanges.find(context.selectedLayer) != layerChanges.end()) {
		auto& activeChanges = layerChanges[context.selectedLayer];

		for (size_t i = 0; i < activeChanges.size(); ++i)
		{
			const auto& current = activeChanges[i];

			bool isLarge = (current.speed >= graphLimit || current.speed <= -graphLimit);
			bool isUltraExtreme = (current.speed >= 1000.0f || current.speed <= -1000.0f);

			float cSpeed1 = std::clamp(current.speed, -graphLimit, graphLimit);
			float y1 = position.y - tickToPosition(current.tick) + visualOffset;
			float x1 = getX(cSpeed1, activeMin, activeMax);

			if (i < activeChanges.size() - 1)
			{
				const auto& next = activeChanges[i + 1];
				float cSpeed2 = std::clamp(next.speed, -graphLimit, graphLimit);
				float y2 = position.y - tickToPosition(next.tick) + visualOffset;
				float x2 = getX(cSpeed2, activeMin, activeMax);

				if (current.ease == HiSpeedEaseType::Linear) {
					drawList->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), lineColor, 2.0f);
				} else {
					drawList->AddLine(ImVec2(x1, y1), ImVec2(x1, y2), lineColor, 2.0f);
					drawList->AddLine(ImVec2(x1, y2), ImVec2(x2, y2), lineColor, 2.0f);
				}
			}
			else
			{
				drawList->AddLine(ImVec2(x1, y1), ImVec2(x1, position.y), lineColor, 2.0f);
			}

			bool isSelected = context.selectedHiSpeedChanges.find(current.ID) != context.selectedHiSpeedChanges.end();
			bool isHovered = false;
			bool isDraggingThis = (draggingNodeID == current.ID);

			if (abs(mousePos.x - x1) < 8.0f && abs(mousePos.y - y1) < 8.0f) {
				isHovered = true;
				isAnyNodeHovered = true;
			}

			if (hiSpeedEditable && (isHovered || isDraggingThis)) {
				isHoveringNote = true;
			}

			ImU32 extremeNormalColor = IM_COL32(255, 140, 140, 255);
			ImU32 extremeHoverColor  = IM_COL32(255, 180, 180, 255);
			ImU32 extremeSelectColor = IM_COL32(255, 150, 50, 255);

			float radius = (isHovered || isDraggingThis) ? 5.0f : 3.0f;
			if (isLarge) radius += 2.0f;

			ImU32 circleColor;

			if (isUltraExtreme) {
				circleColor = isSelected ? extremeSelectColor : ((isHovered || isDraggingThis) ? extremeHoverColor : extremeNormalColor);
			} else {
				circleColor = isSelected ? selectedColor : ((isHovered || isDraggingThis) ? hoverColor : pointColor);
			}
			drawList->AddCircleFilled(ImVec2(x1, y1), radius, circleColor);

			if (hiSpeedEditable && isHovered && draggingNodeID == -1) {
				hoveredTooltips.push_back(current);

				if (ImGui::IsMouseClicked(0)) {
					if (ImGui::GetIO().KeyCtrl) {
						if (isSelected) {
							context.selectedHiSpeedChanges.erase(current.ID);
						} else {
							context.selectedHiSpeedChanges.insert(current.ID);
						}
					} else {
						if (!isSelected) {
							context.selectedNotes.clear();
							context.selectedHiSpeedChanges.clear();
							context.selectedMetaEvents.clear();
							context.selectedHiSpeedChanges.insert(current.ID);
						}
					}

					draggingNodeID = current.ID;
					nodeWasDragged = false;
					prevScoreForDrag = context.score;
					dragAccumulatedSpeed = current.speed;
				}

				if (ImGui::IsMouseClicked(1)) {
					if (!isSelected) {
						context.selectedNotes.clear();
						context.selectedMetaEvents.clear();
						context.selectedHiSpeedChanges.clear();
						context.selectedHiSpeedChanges.insert(current.ID);
					}
					eventEdit.editId = current.ID;
					eventEdit.editHiSpeed = current.speed;
					eventEdit.editHiSpeedEase = current.ease;
					eventEdit.editHiSpeedSkip = current.skips;
					eventEdit.editHiSpeedHideNote = current.hideNotes;
					eventEdit.type = EventType::HiSpeed;
					suppressTimelineContextMenu = true;
					ImGui::OpenPopup("edit_event");
				}
			}

			if (hiSpeedEditable && isDraggingThis) {
				if (ImGui::IsMouseDragging(0, 2.0f)) {
					nodeWasDragged = true;
				}

				if (nodeWasDragged) {
					float speedPerPixel = (activeMax - activeMin) / drawableWidth;
					if (speedPerPixel < 0.01f) speedPerPixel = 0.01f;

					dragAccumulatedSpeed += ImGui::GetIO().MouseDelta.x * speedPerPixel;

					float newSpeed = std::round(dragAccumulatedSpeed * 4.0f) / 4.0f;

					int originalTick = prevScoreForDrag.hiSpeedChanges[current.ID].tick;
					float originalSpeed = prevScoreForDrag.hiSpeedChanges[current.ID].speed;

					int newTick = std::max(0, hoverTick);
					if (originalTick == 0) newTick = 0;

					int tickDelta = newTick - originalTick;
					float speedDelta = newSpeed - originalSpeed;

					if (ImGui::GetIO().KeyShift) {
						speedDelta = 0.0f;
					}

					std::unordered_set<id_t> moveIds;
					if (context.selectedHiSpeedChanges.find(current.ID) != context.selectedHiSpeedChanges.end()) {
						moveIds = context.selectedHiSpeedChanges;
					} else {
						moveIds.insert(current.ID);
					}

					for (auto id : moveIds) {
						if (prevScoreForDrag.hiSpeedChanges[id].tick + tickDelta < 0) {
							tickDelta = -prevScoreForDrag.hiSpeedChanges[id].tick;
						}
					}

					for (auto id : moveIds) {
						if (prevScoreForDrag.hiSpeedChanges[id].tick == 0) {
							tickDelta = 0;
						}
					}

					bool canMoveTime = true;
					if (tickDelta != 0) {
						for (auto id : moveIds) {
							int targetT = prevScoreForDrag.hiSpeedChanges[id].tick + tickDelta;
							int targetL = prevScoreForDrag.hiSpeedChanges[id].layer;
							for (const auto& [otherId, hsc] : prevScoreForDrag.hiSpeedChanges) {
								if (moveIds.find(otherId) == moveIds.end() && hsc.tick == targetT && hsc.layer == targetL) {
									canMoveTime = false; break;
								}
							}
							if (!canMoveTime) break;
						}
					} else {
						canMoveTime = true;
					}

					if (!canMoveTime) tickDelta = 0;

					for (auto id : moveIds) {
						auto& editingNode = context.score.hiSpeedChanges[id];
						const auto& prevNode = prevScoreForDrag.hiSpeedChanges[id];
						editingNode.tick = prevNode.tick + tickDelta;
						editingNode.speed = prevNode.speed + speedDelta;
					}

					ImGui::BeginTooltip();
					ImGui::Text("Speed: %.2fx", context.score.hiSpeedChanges[current.ID].speed);
					ImGui::Text("Tick: %d", context.score.hiSpeedChanges[current.ID].tick);
					if (moveIds.size() > 1) {
						ImGui::Text("(%zu items moving)", moveIds.size());
					}
					ImGui::EndTooltip();
				}

				if (ImGui::IsMouseReleased(0)) {
					if (nodeWasDragged) {
						context.pushHistory("Drag hi-speed node", std::move(prevScoreForDrag));
					}
					draggingNodeID = -1;
				}
			}
		}
	}

	if (hiSpeedEditable && !hoveredTooltips.empty() && draggingNodeID == -1) {
		ImGui::BeginTooltip();
		for (const auto& node : hoveredTooltips) {
			ImGui::Text("%.2fx", node.speed);
			ImGui::SameLine();
			ImGui::TextDisabled("Tick: %d", node.tick);
			if (node.skips > 0.0f) {
				ImGui::SameLine();
				ImGui::TextDisabled("| Skip: %.2f", node.skips);
			}
		}
		ImGui::EndTooltip();
	}

	if (hiSpeedEditable && !isAnyNodeHovered && mouseInTimeline && mousePos.x >= laneStartX && mousePos.x <= laneEndX) {
		if (ImGui::IsMouseDoubleClicked(0)) {
			float normalizedX = std::clamp((mousePos.x - drawableStartX) / drawableWidth, 0.0f, 1.0f);
			float newSpeed = activeMin + (normalizedX * (activeMax - activeMin));
			newSpeed = std::round(newSpeed * 4.0f) / 4.0f;

			bool canAdd = true;
			for (const auto& [id, hsc] : context.score.hiSpeedChanges) {
				if (hsc.tick == hoverTick && hsc.layer == context.selectedLayer) {
					canAdd = false; break;
				}
			}

			if (canAdd) {
				Score prev = context.score;
				id_t newId = getNextHiSpeedID();
				context.score.hiSpeedChanges[newId] = {
					newId,
					hoverTick,
					newSpeed,
					context.selectedLayer,
					0.0f,
					HiSpeedEaseType::None,
					false
				};
				context.pushHistory("Add hi-speed", std::move(prev));
			}
		}
	}
}
}
