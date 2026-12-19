#include "ScoreEditorTimeline.h"
#include "../../ApplicationConfiguration.h"
#include "../../IO.h"
#include "../../UI.h"
#include "../../Tempo.h"
#include "../../Utilities.h"
#include <algorithm>
#include <cmath>

namespace MikuMikuWorld
{
	namespace
	{
		// Clip a swept pointer segment against an object's actual hit box. This
		// also catches narrow notes crossed between two frames of a fast stroke.
		bool crosses(ImVec2 a, ImVec2 b, const ImRect& box)
		{
			float enter = 0, leave = 1;
			for (int axis = 0; axis < 2; ++axis)
			{
				const float d = b[axis] - a[axis];
				if (d == 0)
				{
					if (a[axis] < box.Min[axis] || a[axis] > box.Max[axis]) return false;
					continue;
				}
				float lo = (box.Min[axis] - a[axis])/d, hi = (box.Max[axis] - a[axis])/d;
				if (lo > hi) std::swap(lo, hi);
				enter = std::max(enter, lo);
				leave = std::min(leave, hi);
				if (enter > leave) return false;
			}
			return true;
		}

		bool lassoHits(const std::vector<ImVec2>& path, const ImRect& box)
		{
			const ImVec2 p = box.GetCenter();
			bool inside = false;
			ImVec2 a = path.back();
			for (const auto b : path)
			{
				if (crosses(a, b, box)) return true;
				if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (b.x-a.x)*(p.y-a.y)/(b.y-a.y))
					inside = !inside;
				a = b;
			}
			return inside;
		}

		// The lasso can be concave or self-intersecting. Use the same even-odd
		// rule for the translucent fill and the point-in-polygon test.
		void drawLasso(ImDrawList* draw, const std::vector<ImVec2>& path, ImVec2 origin,
		               const ImRect& clip, ImU32 fill, ImU32 edge)
		{
			std::vector<float> intersections;
			const float spacing = 2.f;
			for (float y = clip.Min.y + spacing/2; y < clip.Max.y; y += spacing)
			{
				intersections.clear();
				ImVec2 a = path.back() + origin;
				for (auto b : path)
				{
					b += origin;
					if ((a.y > y) != (b.y > y))
						intersections.push_back(a.x + (b.x-a.x)*(y-a.y)/(b.y-a.y));
					a = b;
				}
				std::sort(intersections.begin(), intersections.end());
				for (size_t i = 1; i < intersections.size(); i += 2)
					draw->AddRectFilled({intersections[i-1], y-spacing/2}, {intersections[i], y+spacing/2}, fill);
			}

			float phase = 0;
			for (size_t i = 1; i < path.size(); ++i)
			{
				const auto delta = path[i] - path[i-1];
				const float length = std::sqrt(ImLengthSqr(delta));
				if (length == 0) continue;
				const auto at = [&](float d) { return origin + path[i-1] + delta*(d/length); };
				for (float d = -phase; d < length; d += 9)
					if (d + 5 > 0) draw->AddLine(at(std::max(d, 0.f)), at(std::min(d+5, length)), edge, 1.5f);
				phase = std::fmod(phase + length, 9.f);
			}
			draw->AddLine(path.back()+origin, path.front()+origin, edge, 1.f);
		}
	}

	void ScoreEditorTimeline::cancelGesture()
	{
		selectionPath.clear();
		pendingSingle.reset();
		erasing = brushInside = false;
		stroke.clear();
	}

	void ScoreEditorTimeline::pressObject(ScoreContext& context, ChartObject item, SelectionMode mode, bool allowDrag)
	{
		if (currentMode == TimelineMode::PickLayer)
		{
			const int layer = context.objectLayer(item);
			if (layer < 0) return;
			context.selectedLayer = layer;
			context.showAllLayers = false;
			auto& layers = context.score.layers;
			if (layers[layer].inFolder)
				for (int i = layer-1; i >= 0; --i)
					if (layers[i].isFolder)
					{
						layers[i].isCollapsed = false;
						break;
					}
			context.revealSelectedLayer = true;
			return;
		}

		// A press on an existing selection may start a group drag. Collapse
		// it only on release if the pointer never moved.
		if (mode == SelectionMode::Replace && allowDrag && context.isSelected(item))
		{
			if (isSelectionTool(currentMode)) pendingSingle = item;
		}
		else context.applySelection(item, mode);
		if (!allowDrag || !context.isSelected(item) || playing) return;

		if (item.type == ChartObject::Type::Note)
		{
			holdingNote = item.id;
			noteTransformOrigin = NoteTransform::fromNote(context.score.notes.at(item.id));
		}
		else if (item.type == ChartObject::Type::HiSpeed)
		{
			const auto& speed = context.score.hiSpeedChanges.at(item.id);
			if (config.drawHiSpeedAutomation && speed.layer == context.selectedLayer)
			{
				draggingNodeID = item.id;
				nodeWasDragged = false;
				prevScoreForDrag = context.score;
				dragAccumulatedSpeed = speed.speed;
			}
		}
		else
		{
			isHoldingMetaEvent = true;
			holdingMetaEvent = item.meta();
			metaEventDragSelection = context.selectedMetaEvents;
			metaEventDragStartScore = context.score;
			metaEventDragStartTick = context.getMetaEventTick(holdingMetaEvent);
			metaEventDragStartMeasure = accumulateMeasures(std::max(0, metaEventDragStartTick),
			                                              TICKS_PER_BEAT, context.score.timeSignatures);
		}
	}

	void ScoreEditorTimeline::matchMenu(ScoreContext& context)
	{
		if (!isSelectionTool(currentMode)) return;
		const id_t id = menuNote.value_or(context.selectedNotes.size() == 1 ? *context.selectedNotes.begin() : -1);
		if (!context.score.notes.count(id)) return;
		if (ImGui::BeginMenu(getString("select_matching")))
		{
			if (ImGui::MenuItem(getString("match_type"))) context.selectMatching(id, MatchNote::Type);
			if (ImGui::MenuItem(getString("match_width"))) context.selectMatching(id, MatchNote::Width);
			if (ImGui::MenuItem(getString("match_layer"))) context.selectMatching(id, MatchNote::Layer);
			if (context.objectKind(ChartObject::note(id)) == TargetKind::Guide &&
			    ImGui::MenuItem(getString("match_guide"))) context.selectMatching(id, MatchNote::GuideColor);
			ImGui::EndMenu();
		}
		ImGui::Separator();
	}

	void ScoreEditorTimeline::updatePointer(ScoreContext& context, EditArgs& edit)
	{
		hoveringNote = -1;
		const auto& io = ImGui::GetIO();
		const bool clicked = ImGui::IsMouseClicked(0);
		const bool released = ImGui::IsMouseReleased(0);
		const bool select = isSelectionTool(currentMode);
		const bool pick = currentMode == TimelineMode::PickLayer;
		const auto overlapTool = pick ? currentMode : TimelineMode::SelectObject;
		const bool erase = currentMode == TimelineMode::Eraser;
		const bool inCanvas = mouseInTimeline && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
		const ImVec2 origin{position.x, position.y + visualOffset};
		const ImVec2 point = io.MousePos - origin;
		const auto mode = select ? context.selection.effectiveMode(io.KeyCtrl, io.KeyAlt)
		                         : SelectionOptions{}.effectiveMode(io.KeyCtrl, io.KeyAlt);
		if (!context.isNotesEditing() || context.pasteData.pasting || io.AppFocusLost ||
		    ImGui::IsKeyPressed(ImGuiKey_Escape, false) || (erase && playing))
		{
			cancelGesture();
			return;
		}

		if (ImGui::BeginPopup("##overlap_picker"))
		{
			int index = 0;
			for (const auto& object : candidates)
			{
				const auto hit = std::find_if(hits.begin(), hits.end(), [&](const auto& h) { return h.object == object; });
				if (hit == hits.end() || !context.accepts(object, overlapTool)) continue;
				const auto kind = context.objectKind(object);
				const int layer = context.objectLayer(object);
				ImGui::PushID(index++);
				std::string text = getString(targetKeys[static_cast<size_t>(kind)]);
				if (layer >= 0) text += "    " + context.score.layers[layer].name;
				if (object.type == ChartObject::Type::Note)
				{
					const auto& note = context.score.notes.at(object.id);
					text += "    " + std::to_string(note.tick) + "t    " + getString("width") + " " +
					        IO::formatFixedFloatTrimmed(note.width);
				}
				else if (object.type == ChartObject::Type::HiSpeed)
					text += "    " + IO::formatFixedFloatTrimmed(context.score.hiSpeedChanges.at(object.id).speed) + "x";
				if (ImGui::Selectable(text.c_str(), context.isSelected(object)))
					pressObject(context, object, gestureMode, false);
				if (ImGui::IsItemHovered()) highlights.push_back(hit->rect);
				ImGui::PopID();
			}
			ImGui::EndPopup();
			return;
		}
		if (UI::isAnyPopupOpen())
		{
			cancelGesture();
			return;
		}

		if (pendingSingle && (released || ImGui::IsMouseDragging(0, 1.f)))
		{
			if (released && io.MouseDragMaxDistanceSqr[0] < 1.f && context.isSelected(*pendingSingle))
				context.applySelection(*pendingSingle, SelectionMode::Replace);
			pendingSingle.reset();
		}
		if (isHoldingNote)
		{
			auto it = context.score.notes.find(holdingNote);
			if (it != context.score.notes.end()) updateNote(context, edit, it->second);
			else isHoldingNote = false;
			return;
		}
		if (isHoldingMetaEvent || draggingNodeID != -1) return;

		if (erase)
		{
			if (clicked && inCanvas)
			{
				cancelGesture();
				erasing = true;
			}
			if (inCanvas) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			if (!erasing) stroke.clear();
			for (const auto& hit : hits)
			{
				const bool touched = inCanvas && (hit.rect.Contains(io.MousePos) ||
				    (erasing && brushInside && crosses(lastBrush, io.MousePos, hit.rect)));
				if (touched && context.accepts(hit.object, currentMode))
					stroke.insert(hit.object);
			}
			// Endpoints delete the entire slide or FEVER range. Preview that
			// impact without changing the set of objects actually brushed.
			auto affected = [&](ChartObject object) {
				if (stroke.count(object)) return true;
				if (object.type == ChartObject::Type::Event &&
				    (object.kind == MetaEventKind::FeverStart || object.kind == MetaEventKind::FeverEnd))
					return stroke.count(ChartObject::event({MetaEventKind::FeverStart, 0})) ||
					       stroke.count(ChartObject::event({MetaEventKind::FeverEnd, 0}));
				if (object.type != ChartObject::Type::Note) return false;
				const auto& note = context.score.notes.at(object.id);
				if (!note.isHold()) return false;
				const auto root = note.getType() == NoteType::Hold ? note.ID : note.parentID;
				const auto hold = context.score.holdNotes.find(root);
				return hold != context.score.holdNotes.end() &&
				       (stroke.count(ChartObject::note(root)) || stroke.count(ChartObject::note(hold->second.end)));
			};
			if (!stroke.empty())
				for (const auto& hit : hits)
					if (affected(hit.object)) highlights.push_back(hit.rect);
			if (!erasing) stroke.clear();
			brushInside = inCanvas;
			lastBrush = io.MousePos;
			if (erasing && released)
			{
				context.eraseStroke(stroke);
				cancelGesture();
			}
			else if (erasing && !io.MouseDown[0]) cancelGesture();
			return;
		}

		const ObjectHit* nearest = nullptr;
		if (inCanvas && selectionPath.empty())
		{
			if (clicked) candidates.clear();
			auto rank = [&](const ObjectHit& h) {
				const int layer = context.objectLayer(h.object);
				return std::make_tuple(layer >= 0 && layer != context.selectedLayer,
				                       std::abs(h.rect.GetCenter().y - io.MousePos.y), h.object);
			};
			for (const auto& hit : hits)
			{
				if (!hit.rect.Contains(io.MousePos)) continue;
				if (clicked && io.KeyShift && (select || pick) && context.accepts(hit.object, overlapTool))
					candidates.push_back(hit.object);
				if (!context.accepts(hit.object, currentMode)) continue;
				if (!nearest || rank(hit) < rank(*nearest)) nearest = &hit;
			}
			if (clicked && candidates.size() > 1)
			{
				isHoveringNote = true;
				std::sort(candidates.begin(), candidates.end());
				gestureMode = mode;
				ImGui::OpenPopup("##overlap_picker");
				return;
			}
			if (ImGui::IsMouseClicked(1))
			{
				menuNote.reset();
				if (nearest && nearest->object.type == ChartObject::Type::Note && select)
				{
					menuNote = nearest->object.id;
					if (!context.isSelected(nearest->object))
						context.applySelection(nearest->object, SelectionMode::Replace);
				}
			}
			if (nearest)
			{
				isHoveringNote = true;
				const auto item = nearest->object;
				if (pick)
				{
					const auto& name = context.score.layers[context.objectLayer(item)].name;
					ImGui::SetTooltip("%s", name.c_str());
					highlights.push_back(nearest->rect);
				}
				if (clicked) pressObject(context, item, mode, true);
				if (!pick && item.type == ChartObject::Type::Note)
				{
					hoveringNote = item.id;
					if (!io.MouseDown[0] || (clicked && context.isSelected(item)))
						updateNote(context, edit, context.score.notes.at(item.id));
				}
				return;
			}
			if (select && clicked && !playing)
			{
				gestureMode = mode;
				selectionPath.push_back(point);
				if (mode == SelectionMode::Replace) context.clearSelection();
			}
		}

		if (selectionPath.empty()) return;
		const bool lasso = context.selection.shape == SelectionShape::Lasso;
		if (io.MouseDragMaxDistanceSqr[0] >= 16.f)
		{
			if (!lasso) selectionPath.resize(1);
			if (!lasso || ImLengthSqr(point-selectionPath.back()) >= 4.f || released)
				selectionPath.push_back(point);

			ImRect area(selectionPath.front(), selectionPath.front());
			for (const auto p : selectionPath) area.Add(p);
			const auto operation = gestureMode == SelectionMode::Replace ? SelectionMode::Add : gestureMode;
			for (const auto& hit : hits)
			{
				const ImRect local(hit.rect.Min-origin, hit.rect.Max-origin);
				if (!area.Overlaps(local) || !context.accepts(hit.object, currentMode) ||
				    (lasso && !lassoHits(selectionPath, local))) continue;
				highlights.push_back(hit.rect);
				if (released) context.applySelection(hit.object, operation);
			}
		}
		if (released || !io.MouseDown[0]) selectionPath.clear();
	}

	void ScoreEditorTimeline::drawPointerOverlay(const ScoreContext& context)
	{
		auto* draw = ImGui::GetWindowDrawList();
		const ImVec2 origin{position.x, position.y + visualOffset};
		const bool erase = currentMode == TimelineMode::Eraser;
		const auto accent = ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab);
		const auto color = erase ? ImVec4{1.f, 0.27f, 0.28f, 1.f} : accent;
		const auto edge = ImGui::GetColorU32(color);
		const auto fill = ImGui::GetColorU32(ImVec4{color.x, color.y, color.z, 0.18f});
		if (selectionPath.size() >= 2)
		{
			if (context.selection.shape == SelectionShape::Lasso)
				drawLasso(draw, selectionPath, origin, boundaries, fill, edge);
			else
			{
				ImRect area(selectionPath.front(), selectionPath.front());
				area.Add(selectionPath.back());
				draw->AddRectFilled(area.Min+origin, area.Max+origin, fill);
				draw->AddRect(area.Min+origin, area.Max+origin, edge);
			}
			if (gestureMode != SelectionMode::Replace)
				draw->AddText(origin + selectionPath.front(), edge, gestureMode == SelectionMode::Add ?
				    ICON_FA_PLUS_CIRCLE : gestureMode == SelectionMode::Remove ? ICON_FA_MINUS_CIRCLE : ICON_FA_EXCHANGE_ALT);
		}
		for (const auto& rect : highlights)
		{
			if (!rect.Overlaps(boundaries)) continue;
			draw->AddRectFilled(rect.Min, rect.Max, fill, 3);
			draw->AddRect(rect.Min, rect.Max, edge, 3, 0, 2);
		}
	}
}
