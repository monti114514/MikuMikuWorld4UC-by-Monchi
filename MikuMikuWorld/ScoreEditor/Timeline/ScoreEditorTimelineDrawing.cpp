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
	void ScoreEditorTimeline::drawHoldCurve(const Note& n1, const Note& n2, EaseType ease,
	                                        bool isGuide, bool isDummy, Renderer* renderer,
	                                        const Color& tint_, const int offsetTick,
	                                        const int offsetLane, const float startAlpha,
	                                        const float endAlpha, const GuideColor guideColor,
	                                        const int selectedLayer)
	{
		int texIndex{ noteTextures.holdPath };
		ZIndex zIndex{ ZIndex::HoldLine };
		if (isGuide)
		{
			zIndex = ZIndex::Guide;
			texIndex = noteTextures.guideColors;
		}

		if (texIndex == -1)
			return;

		auto tint = tint_;
		const Texture& pathTex = ResourceManager::textures[texIndex];
		const int sprIndex = isGuide ? static_cast<int>(guideColor) : n1.critical ? 3 : 1;
		if (!isArrayIndexInBounds(sprIndex, pathTex.sprites))
			return;

		const Sprite& spr = pathTex.sprites[sprIndex];

		float startX1 = laneToPosition(n1.lane + offsetLane);
		float startX2 = laneToPosition(n1.lane + n1.width + offsetLane);
		float startY = getNoteYPosFromTick(n1.tick + offsetTick);

		float endX1 = laneToPosition(n2.lane + offsetLane);
		float endX2 = laneToPosition(n2.lane + n2.width + offsetLane);
		float endY = getNoteYPosFromTick(n2.tick + offsetTick);

		const float visibleEnd = size.y + position.y + 100;
		if (std::max(startY, endY) < 0 || std::min(startY, endY) > visibleEnd)
			return;

		int left = spr.getX() + holdCutoffX;
		int right = spr.getX() + spr.getWidth() - holdCutoffX;

		auto easeFunc = getEaseFunction(ease);
		float steps = std::max(5.0f, std::ceilf(abs((endY - startY)) / 10));
		// Retain the original subdivision grid and easing at both clip edges.
		int firstStep = 0;
		int lastStep = static_cast<int>(steps);
		if (endY != startY)
		{
			const float a = -startY * steps / (endY - startY);
			const float b = (visibleEnd - startY) * steps / (endY - startY);
			firstStep = static_cast<int>(std::max(0.0f, std::floor(std::min(a, b)) - 1));
			lastStep = static_cast<int>(std::min(steps, std::ceil(std::max(a, b)) + 1));
		}
		const Color inactiveTint = tint * otherLayerTint;
		for (int y = firstStep; y < lastStep; ++y)
		{
			const float percent1 = y / steps;
			const float percent2 = (y + 1) / steps;

			float xl1 = easeFunc(startX1, endX1, percent1) - 2;
			float xr1 = easeFunc(startX2, endX2, percent1) + 2;
			float y1 = lerp(startY, endY, percent1);
			float y2 = lerp(startY, endY, percent2);
			float xl2 = easeFunc(startX1, endX1, percent2) - 2;
			float xr2 = easeFunc(startX2, endX2, percent2) + 2;

			int z = (selectedLayer == -1 || ((y < steps / 2) ? n1 : n2).layer == selectedLayer)
			            ? (int)ZIndex::zCount
			            : 0;

			Color localTint =
			    selectedLayer == -1
			        ? noteTint
			        : Color::lerp(n1.layer == selectedLayer ? noteTint : inactiveTint,
			                      n2.layer == selectedLayer ? noteTint : inactiveTint, percent1);

			localTint.a = tint.a * lerp(0.7, 1, lerp(startAlpha, endAlpha, percent1));
			localTint.a *= isDummy ? 0.9f : 1.f;

			Vector2 p1{ xl1, y1 };
			Vector2 p2{ xl1 + holdSliceSize, y1 };
			Vector2 p3{ xl2, y2 };
			Vector2 p4{ xl2 + holdSliceSize, y2 };
			renderer->drawQuad(p1, p2, p3, p4, pathTex, left, left + holdSliceWidth, spr.getY(),
			                   spr.getY() + spr.getHeight(), localTint);
			p1.x = xl1 + holdSliceSize;
			p2.x = xr1 - holdSliceSize;
			p3.x = xl2 + holdSliceSize;
			p4.x = xr2 - holdSliceSize;
			renderer->drawQuad(p1, p2, p3, p4, pathTex, left + holdSliceWidth,
			                   right - holdSliceWidth, spr.getY(), spr.getY() + spr.getHeight(),
			                   localTint);
			p1.x = xr1 - holdSliceSize;
			p2.x = xr1;
			p3.x = xr2 - holdSliceSize;
			p4.x = xr2;
			renderer->drawQuad(p1, p2, p3, p4, pathTex, right - holdSliceWidth, right, spr.getY(),
			                   spr.getY() + spr.getHeight(), localTint);
		}

		ImDrawList* drawList;
		if (isDummy && (drawList = ImGui::GetWindowDrawList()) && std::abs(endY - startY) > 3)
		{
			const ImU32 outlineCol = IM_COL32(255, 35, 87, 255);
			const float outlineWidth = 6.f;
			const float outlineOffset = -1.f;

			Vector2 topLeft =
			    ImVec2{ startX1 + outlineOffset, size.y - startY + position.y } + position;
			Vector2 topRight =
			    ImVec2{ startX2 - outlineOffset, size.y - startY + position.y } + position;
			Vector2 bottomLeft =
			    ImVec2{ endX1 + outlineOffset, size.y - endY + position.y } + position;
			Vector2 bottomRight =
			    ImVec2{ endX2 - outlineOffset, size.y - endY + position.y } + position;
			auto easeFunc = getEaseFunction(ease);
			Vector2 centerLeft = { midpoint(topLeft.x, bottomLeft.x),
				                   midpoint(topLeft.y, bottomLeft.y) };
			Vector2 centerRight = { midpoint(topRight.x, bottomRight.x),
				                    midpoint(topRight.y, bottomRight.y) };
			auto drawBezier = [&](const Vector2& start, const Vector2& end, EaseType ease)
			{
				auto&& [p1, p2, p3] = convertToBezier(start, end, ease);
				drawList->AddBezierQuadratic(p1, p2, p3, outlineCol, outlineWidth);
			};
			switch (ease)
			{
			case EaseType::EaseIn:
				drawBezier(topLeft, bottomLeft, EaseType::EaseIn);
				drawBezier(topRight, bottomRight, EaseType::EaseIn);
				break;
			case EaseType::EaseOut:
				drawBezier(topLeft, bottomLeft, EaseType::EaseOut);
				drawBezier(topRight, bottomRight, EaseType::EaseOut);
				break;
			case EaseType::EaseInOut:
				drawBezier(topLeft, centerLeft, EaseType::EaseIn);
				drawBezier(centerLeft, bottomLeft, EaseType::EaseOut);
				drawBezier(topRight, centerRight, EaseType::EaseIn);
				drawBezier(centerRight, bottomRight, EaseType::EaseOut);
				break;
			case EaseType::EaseOutIn:
				drawBezier(topLeft, centerLeft, EaseType::EaseOut);
				drawBezier(centerLeft, bottomLeft, EaseType::EaseIn);
				drawBezier(topRight, centerRight, EaseType::EaseOut);
				drawBezier(centerRight, bottomRight, EaseType::EaseIn);
				break;
			default:
			case EaseType::Linear:
				drawBezier(topLeft, bottomLeft, EaseType::Linear);
				drawBezier(topRight, bottomRight, EaseType::Linear);
				break;
			}
		}
	}

	void ScoreEditorTimeline::drawInputNote(Renderer* renderer)
	{
		if (insertingHold)
		{
			drawHoldCurve(inputNotes.holdStart, inputNotes.holdEnd, EaseType::Linear, false, false,
			              renderer, noteTint);
			drawNote(inputNotes.holdStart, renderer, noteTint);
			drawNote(inputNotes.holdEnd, renderer, noteTint);
		}
		else
		{
			drawNote(currentMode == TimelineMode::InsertLong ? inputNotes.holdStart
			                                                 : inputNotes.tap,
			         renderer, hoverTint);
		}
	}

	void ScoreEditorTimeline::drawHoldNote(const std::unordered_map<id_t, Note>& notes,
	                                       const HoldNote& note, Renderer* renderer,
	                                       const Color& tint_, const int selectedLayer,
	                                       const int offsetTicks, const int offsetLane)
	{
		const Note& start = notes.at(note.start.ID);
		const Note& end = notes.at(note.end);
		const int length = abs(end.tick - start.tick);
		auto tint = tint_;
		if (note.steps.size())
		{
			static constexpr auto isSkipStep = [](const HoldStep& step)
			{ return step.type == HoldStepType::Skip; };
			int s1 = -1;
			int s2 = -1;

			if (length > 0)
			{
				for (int i = 0; i < note.steps.size(); ++i)
				{
					if (isSkipStep(note.steps[i]))
						continue;

					s2 = i;
					const Note& n1 = s1 == -1 ? start : notes.at(note.steps[s1].ID);
					const Note& n2 = s2 == -1 ? end : notes.at(note.steps[s2].ID);
					const EaseType ease = s1 == -1 ? note.start.ease : note.steps[s1].ease;
					const float p1 = (n1.tick - start.tick) / (float)length;
					const float p2 = (n2.tick - start.tick) / (float)length;
					float a1, a2;
					if (!note.isGuide() || note.fadeType == FadeType::None)
					{
						a1 = 1;
						a2 = 1;
					}
					else if (note.fadeType == FadeType::In)
					{
						a1 = p1;
						a2 = p2;
					}
					else
					{
						a1 = 1 - p1;
						a2 = 1 - p2;
					}
					drawHoldCurve(n1, n2, ease, note.isGuide(), note.dummy, renderer, tint,
					              offsetTicks, offsetLane, a1, a2, note.guideColor, selectedLayer);

					s1 = s2;
				}

				const float p1 =
				    s1 == -1 ? 0 : (notes.at(note.steps[s1].ID).tick - start.tick) / (float)length;
				const float p2 = 1;
				float a1, a2;
				if (!note.isGuide() || note.fadeType == FadeType::None)
				{
					a1 = 1;
					a2 = 1;
				}
				else if (note.fadeType == FadeType::In)
				{
					a1 = p1;
					a2 = p2;
				}
				else
				{
					a1 = 1 - p1;
					a2 = 1 - p2;
				}

				const Note& n1 = s1 == -1 ? start : notes.at(note.steps[s1].ID);
				const EaseType ease = s1 == -1 ? note.start.ease : note.steps[s1].ease;
				drawHoldCurve(n1, end, ease, note.isGuide(), note.dummy, renderer, tint,
				              offsetTicks, offsetLane, a1, a2, note.guideColor, selectedLayer);
			}

			s1 = -1;
			s2 = 1;

			if (noteTextures.notes == -1)
				return;

			const Texture& tex = ResourceManager::textures[noteTextures.notes];
			const Vector2 nodeSz{ notesHeight - 5, notesHeight - 5 };
			for (int i = 0; i < note.steps.size(); ++i)
			{
				const Note& n3 = notes.at(note.steps[i].ID);

				// find first non-skip step
				s2 = std::distance(note.steps.cbegin(),
				                   std::find_if(note.steps.cbegin() + std::max(s2, i),
				                                note.steps.cend(), std::not_fn(isSkipStep)));

				if (isNoteVisible(n3, offsetTicks))
				{
					if (drawHoldStepOutlines)
						drawSteps.emplace_back(StepDrawData{
						    n3.tick + offsetTicks, n3.lane + (float)offsetLane, n3.width,
						    note.steps[i].type == HoldStepType::Skip ? StepDrawType::SkipStep
						                                             : StepDrawType::NormalStep,
						    n3.layer });

					if (note.steps[i].type != HoldStepType::Hidden)
					{
						int sprIndex = getNoteSpriteIndex(n3);
						if (sprIndex > -1 && sprIndex < tex.sprites.size())
						{
							const Sprite& s = tex.sprites[sprIndex];
							Vector2 pos{ laneToPosition(n3.lane + offsetLane + (n3.width / 2.0f)),
								         getNoteYPosFromTick(n3.tick + offsetTicks) };

							if (isSkipStep(note.steps[i]))
							{
								// find the note before and after the skip step
								const Note& n1 = s1 == -1 ? start : notes.at(note.steps[s1].ID);
								const Note& n2 =
								    s2 >= note.steps.size() ? end : notes.at(note.steps[s2].ID);

								// calculate the interpolation ratio based on the distance between
								// n1 and n2
								float ratio =
								    (float)(n3.tick - n1.tick) / (float)(n2.tick - n1.tick);
								const EaseType rEase =
								    s1 == -1 ? note.start.ease : note.steps[s1].ease;

								auto easeFunc = getEaseFunction(rEase);

								// interpolate the step's position
								float x1 = easeFunc(laneToPosition(n1.lane + offsetLane),
								                    laneToPosition(n2.lane + offsetLane), ratio);
								float x2 = easeFunc(laneToPosition(n1.lane + offsetLane + n1.width),
								                    laneToPosition(n2.lane + offsetLane + n2.width),
								                    ratio);
								pos.x = midpoint(x1, x2);
							}

							int z = (selectedLayer == -1
							             ? (int)ZIndex::zCount
							             : (n3.layer == selectedLayer ? (int)ZIndex::zCount : 0)) +
							        3;

							renderer->drawSprite(pos, 0.0f, nodeSz, AnchorType::MiddleCenter, tex,
							                     s.getX(), s.getX() + s.getWidth(), s.getY(),
							                     s.getY() + s.getHeight(),
							                     (selectedLayer == -1 || n3.layer == selectedLayer)
							                         ? tint
							                         : tint * otherLayerTint,
							                     z);
							if (n3.dummy)
								drawDummyCrossMark(n3, renderer, tint, offsetTicks, offsetLane);
						}
					}
				}

				// update first interpolation point
				if (!isSkipStep(note.steps[i]))
					s1 = i;
			}
		}
		else
		{
			float a1, a2;
			if (!note.isGuide() || note.fadeType == FadeType::None)
			{
				a1 = 1;
				a2 = 1;
			}
			else if (note.fadeType == FadeType::In)
			{
				a1 = 0;
				a2 = 1;
			}
			else
			{
				a1 = 1;
				a2 = 0;
			}
			drawHoldCurve(start, end, note.start.ease, note.isGuide(), note.dummy, renderer, tint,
			              offsetTicks, offsetLane, a1, a2, note.guideColor, selectedLayer);
		}

		auto inactiveTint = tint * otherLayerTint;

		if (isNoteVisible(start, offsetTicks))
		{
			if (note.startType == HoldNoteType::Normal)
			{
				drawNote(
				    start, renderer,
				    (selectedLayer == -1 || start.layer == selectedLayer) ? tint : inactiveTint,
				    offsetTicks, offsetLane, selectedLayer == -1 || start.layer == selectedLayer);
			}
			else if (drawHoldStepOutlines)
			{
				StepDrawType drawType;
				if (note.startType == HoldNoteType::Guide)
				{
					drawType =
					    static_cast<StepDrawType>(static_cast<int>(StepDrawType::GuideNeutral) +
					                              static_cast<int>(note.guideColor));
				}
				else
				{
					drawType = start.critical ? StepDrawType::InvisibleHoldCritical
					                          : StepDrawType::InvisibleHold;
				}
				drawSteps.push_back({ start.tick + offsetTicks, start.lane + (float)offsetLane,
				                      start.width, drawType, start.layer });
			}
		}

		if (isNoteVisible(end, offsetTicks))
		{
			if (note.endType == HoldNoteType::Normal)
			{
				drawNote(end, renderer,
				         (selectedLayer == -1 || end.layer == selectedLayer) ? tint : inactiveTint,
				         offsetTicks, offsetLane,
				         selectedLayer == -1 || start.layer == selectedLayer);
			}
			else if (drawHoldStepOutlines)
			{
				StepDrawType drawType;
				if (note.startType == HoldNoteType::Guide)
				{
					drawType =
					    static_cast<StepDrawType>(static_cast<int>(StepDrawType::GuideNeutral) +
					                              static_cast<int>(note.guideColor));
				}
				else
				{
					drawType = start.critical ? StepDrawType::InvisibleHoldCritical
					                          : StepDrawType::InvisibleHold;
				}
				drawSteps.push_back({ end.tick + offsetTicks, end.lane + (float)offsetLane,
				                      end.width, drawType, end.layer });
			}
		}
	}

	void ScoreEditorTimeline::drawHoldMid(Note& note, HoldStepType type, Renderer* renderer,
	                                      const Color& tint, const bool selectedLayer)
	{
		if (type == HoldStepType::Hidden || noteTextures.notes == -1)
			return;

		const Texture& tex = ResourceManager::textures[noteTextures.notes];
		int sprIndex = getNoteSpriteIndex(note);
		if (sprIndex < 0 || sprIndex >= tex.sprites.size())
			return;

		const Sprite& s = tex.sprites[sprIndex];

		// Center diamond
		Vector2 pos{ laneToPosition(note.lane + (note.width / 2.0f)),
			         getNoteYPosFromTick(note.tick) };
		Vector2 nodeSz{ notesHeight - 5, notesHeight - 5 };

		int z = (selectedLayer ? (int)ZIndex::zCount : 0) + 4;

		renderer->drawSprite(pos, 0.0f, nodeSz, AnchorType::MiddleCenter, tex, s.getX(),
		                     s.getX() + s.getWidth(), s.getY(), s.getY() + s.getHeight(), tint, z);
	}

	void ScoreEditorTimeline::drawOutline(const StepDrawData& data, int selectedLayer)
	{
		float x = position.x;
		float y = position.y - tickToPosition(data.tick) + visualOffset;

		ImVec2 p1{ x + laneToPosition(data.lane), y - (notesHeight * 0.15f) };
		ImVec2 p2{ x + laneToPosition(data.lane + data.width), y + (notesHeight * 0.15f) };
		auto fill = data.getFillColor();
		auto outline = data.getOutlineColor();

		if (selectedLayer != -1 && data.layer != -1 && selectedLayer != data.layer)
		{
			int fillAlpha = (fill & 0xFF000000) >> 24;
			fill = (fill & 0x00FFFFFF) | (fillAlpha / 2) << 24;
			int outlineAlpha = (outline & 0xFF000000) >> 24;
			outline = (outline & 0x00FFFFFF) | (outlineAlpha / 2) << 24;
		}

		ImGui::GetWindowDrawList()->AddRectFilled(p1, p2, fill, 1.0f, ImDrawFlags_RoundCornersAll);
		ImGui::GetWindowDrawList()->AddRect(p1, p2, outline, 1, ImDrawFlags_RoundCornersAll, 2);
	}

	void ScoreEditorTimeline::drawFlickArrow(const Note& note, Renderer* renderer,
	                                         const Color& tint, const int offsetTick,
	                                         const int offsetLane, const bool selectedLayer)
	{
		if (noteTextures.notes == -1)
			return;

		const Texture& tex = ResourceManager::textures[noteTextures.notes];
		const int sprIndex = getFlickArrowSpriteIndex(note);
		if (!isArrayIndexInBounds(sprIndex, tex.sprites))
			return;

		const Sprite& arrowS = tex.sprites[sprIndex];

		Vector2 pos{ 0, getNoteYPosFromTick(note.tick + offsetTick) };
		const float x1 = laneToPosition(note.lane + offsetLane);
		const float x2 = pos.x + laneToPosition(note.lane + note.width + offsetLane);
		pos.x = midpoint(x1, x2);
		pos.y += notesHeight * 0.7f; // Move the arrow up a bit

		// Notes wider than 6 lanes also use flick arrow size 6
		int sizeIndex = std::min(std::max(note.width, 1.f) - 1, 5.f);
		Vector2 size{ laneWidth * flickArrowWidths[sizeIndex],
			          notesHeight * flickArrowHeights[sizeIndex] };

		float sx1 = arrowS.getX();
		float sx2 = arrowS.getX() + arrowS.getWidth();
		if (note.flick == FlickType::Right || note.flick == FlickType::DownRight)
		{
			// Flip arrow to point to the right
			std::swap(sx1, sx2);
		}
		float sy1 = arrowS.getY();
		float sy2 = arrowS.getY() + arrowS.getHeight();
		if (note.flick >= FlickType::Down)
		{
			// Flip arrow to point to down
			std::swap(sy1, sy2);
		}

		renderer->drawSprite(pos, 0.0f, size, AnchorType::MiddleCenter, tex, sx1, sx2, sy1, sy2,
		                     tint, 2);
	}
	void ScoreEditorTimeline::drawDummyCrossMark(const Note& note, Renderer* renderer,
	                                             const Color& tint, const int offsetTick,
	                                             const int offsetLane, const bool selectedLayer)
	{
		if (noteTextures.dummyNotes == -1)
			return;

		const Texture& tex = ResourceManager::textures[noteTextures.dummyNotes];
		const int sprIndex = getDummySpriteIndex(note);
		if (!isArrayIndexInBounds(sprIndex, tex.sprites))
			return;

		const Sprite& crossSprite = tex.sprites[sprIndex];

		Vector2 pos{ 0, 0 };
		const float x1 = laneToPosition(note.lane + offsetLane);
		const float x2 = laneToPosition(note.lane + note.width + offsetLane);
		pos.x = midpoint(x1, x2);
		pos.y = getNoteYPosFromTick(note.tick + offsetTick);

		float width = std::max(std::min(laneWidth * note.width * 3 / 4, laneWidth * 1.25f),
		                       notesHeight * 0.5f);
		Vector2 size{ width, width };

		const int z = (selectedLayer ? (int)ZIndex::zCount : 0) + (int)ZIndex::Note + 1;

		float sx1 = crossSprite.getX();
		float sx2 = crossSprite.getX() + crossSprite.getWidth();
		float sy1 = crossSprite.getY();
		float sy2 = crossSprite.getY() + crossSprite.getHeight();

		renderer->drawSprite(pos, 0.0f, size, AnchorType::MiddleCenter, tex, sx1, sx2, sy1, sy2,
		                     tint, z);
	}
	void ScoreEditorTimeline::drawNote(const Note& note, Renderer* renderer, const Color& tint,
	                                   const int offsetTick, const int offsetLane,
	                                   const bool selectedLayer)
	{
		if (noteTextures.notes == -1)
			return;

		const Texture& tex = ResourceManager::textures[noteTextures.notes];
		const int sprIndex = getNoteSpriteIndex(note);
		if (!isArrayIndexInBounds(sprIndex, tex.sprites))
			return;

		const Sprite& s = tex.sprites[sprIndex];

		Vector2 pos{ laneToPosition(note.lane + offsetLane),
			         getNoteYPosFromTick(note.tick + offsetTick) };
		const Vector2 sliceSz(notesSliceSize, notesHeight);
		const AnchorType anchor = AnchorType::MiddleLeft;

		const float midLen =
		    std::max(0.0f, (laneWidth * note.width) - (sliceSz.x * 2) + noteOffsetX + 5);
		const Vector2 midSz{ midLen, notesHeight };

		pos.x -= noteOffsetX;
		const int left = s.getX() + noteCutoffX;
		const int right = s.getX() + s.getWidth() - noteCutoffX;

		const int z = (selectedLayer ? (int)ZIndex::zCount : 0) + (int)ZIndex::Note;

		// left slice
		renderer->drawSprite(pos, 0.0f, sliceSz, anchor, tex, left, left + noteSliceWidth, s.getY(),
		                     s.getY() + s.getHeight(), tint, z);
		pos.x += sliceSz.x;

		// Middle
		renderer->drawSprite(pos, 0.0f, midSz, anchor, tex, left + noteSliceWidth,
		                     left + noteSliceWidth + 1, s.getY(), s.getY() + s.getHeight(), tint,
		                     z);

		pos.x += midLen;

		// right slice
		renderer->drawSprite(pos, 0.0f, sliceSz, anchor, tex, right - noteSliceWidth, right,
		                     s.getY(), s.getY() + s.getHeight(), tint, z);

		if (note.friction)
		{
			int frictionSprIndex = getFrictionSpriteIndex(note);
			if (isArrayIndexInBounds(frictionSprIndex, tex.sprites))
			{
				// Friction diamond is slightly smaller
				const Sprite& frictionSpr = tex.sprites[frictionSprIndex];
				const Vector2 nodeSz{ notesHeight * 0.8f, notesHeight * 0.8f };

				// diamond is always centered
				pos.x = midpoint(laneToPosition(note.lane + offsetLane),
				                 laneToPosition(note.lane + offsetLane + note.width));
				renderer->drawSprite(
				    pos, 0.0f, nodeSz, AnchorType::MiddleCenter, tex, frictionSpr.getX(),
				    frictionSpr.getX() + frictionSpr.getWidth(), frictionSpr.getY(),
				    frictionSpr.getY() + frictionSpr.getHeight(), tint, z + 1);
			}
		}

		if (note.isFlick())
			drawFlickArrow(note, renderer, tint, offsetTick, offsetLane);
		if (note.dummy)
			drawDummyCrossMark(note, renderer, tint, offsetTick, offsetLane);
	}

	void ScoreEditorTimeline::drawCcNote(const Note& note, Renderer* renderer, const Color& tint,
	                                     const int offsetTick, const int offsetLane,
	                                     const bool selectedLayer)
	{
		if (noteTextures.notes == -1)
			return;

		const Texture& tex = ResourceManager::textures[noteTextures.ccNotes];
		const int sprIndex = getCcNoteSpriteIndex(note);
		if (sprIndex < 0 || sprIndex >= tex.sprites.size())
			return;

		const Sprite& s = tex.sprites[sprIndex];

		Vector2 pos{ laneToPosition(note.lane + offsetLane),
			         getNoteYPosFromTick(note.tick + offsetTick) };
		const Vector2 sliceSz(notesSliceSize, notesHeight);
		const AnchorType anchor = AnchorType::MiddleLeft;

		const float midLen =
		    std::max(0.0f, (laneWidth * note.width) - (sliceSz.x * 2) + noteOffsetX + 5);
		const Vector2 midSz{ midLen, notesHeight };

		pos.x -= noteOffsetX;
		const int left = s.getX() + noteCutoffX;
		const int right = s.getX() + s.getWidth() - noteCutoffX;

		const int z = (selectedLayer ? (int)ZIndex::zCount : 0) + 1;

		// left slice
		renderer->drawSprite(pos, 0.0f, sliceSz, anchor, tex, left, left + noteSliceWidth, s.getY(),
		                     s.getY() + s.getHeight(), tint, z);
		pos.x += sliceSz.x;

		// middle
		renderer->drawSprite(pos, 0.0f, midSz, anchor, tex, left + noteSliceWidth,
		                     right - noteSliceWidth, s.getY(), s.getY() + s.getHeight(), tint, z);
		pos.x += midLen;

		// right slice
		renderer->drawSprite(pos, 0.0f, sliceSz, anchor, tex, right - noteSliceWidth, right,
		                     s.getY(), s.getY() + s.getHeight(), tint, z);

		if (note.friction)
		{
			int frictionSprIndex = getFrictionSpriteIndex(note);
			if (frictionSprIndex >= 0 && frictionSprIndex < tex.sprites.size())
			{
				// friction diamond is slightly smaller
				const Sprite& frictionSpr = tex.sprites[frictionSprIndex];
				const Vector2 nodeSz{ notesHeight * 0.8f, notesHeight * 0.8f };

				// diamond is always centered
				pos.x = midpoint(laneToPosition(note.lane + offsetLane),
				                 laneToPosition(note.lane + offsetLane + note.width));
				renderer->drawSprite(
				    pos, 0.0f, nodeSz, AnchorType::MiddleCenter, tex, frictionSpr.getX(),
				    frictionSpr.getX() + frictionSpr.getWidth(), frictionSpr.getY(),
				    frictionSpr.getY() + frictionSpr.getHeight(), tint, z + 1);
			}
		}

		if (note.isFlick())
			drawFlickArrow(note, renderer, tint, offsetTick, offsetLane);
		if (note.dummy)
			drawDummyCrossMark(note, renderer, tint, offsetTick, offsetLane);
	}
}
