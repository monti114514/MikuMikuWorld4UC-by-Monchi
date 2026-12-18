#include "Inspector.h"
#include "ScoreContext.h"
#include "../../ResourceManager.h"
#include "../../ScorePreview/ImageCrop.h"
#include "../../Score.h"

namespace MikuMikuWorld::Inspector
{
	namespace
	{
		// Resolve against the active skin for each draw. Texture objects can move on reload.
		struct Region
		{
			ImTextureID texture{};
			ImVec2 lo{}, hi{};

			Region(int atlas, int sprite)
			{
				if (atlas < 0 || atlas >= (int)ResourceManager::textures.size()) return;
				const auto& tex = ResourceManager::textures[atlas];
				if (!tex.getID() || sprite < 0 || sprite >= (int)tex.sprites.size() ||
				    tex.getWidth() <= 0 || tex.getHeight() <= 0) return;
				const auto& s = tex.sprites[sprite];
				texture = (ImTextureID)(intptr_t)tex.getID();
				lo = {s.getX()/tex.getWidth(), s.getY()/tex.getHeight()};
				hi = {(s.getX()+s.getWidth())/tex.getWidth(), (s.getY()+s.getHeight())/tex.getHeight()};
			}

			void image(ImVec2 a, ImVec2 b, ImVec2 from = {0,0}, ImVec2 to = {1,1}) const
			{
				if (!texture || b.x <= a.x || b.y <= a.y) return;
				ImGui::GetWindowDrawList()->AddImage(texture, a, b, lo+(hi-lo)*from, lo+(hi-lo)*to);
			}

			void centered(ImVec2 center, float side) const
			{
				ImVec2 half{side/2, side/2};
				image(center-half, center+half);
			}
		};

		void noteImage(const Note& n, ImVec2 center, float width, float height)
		{
			const bool damage = n.getType() == NoteType::Damage;
			Region body(damage ? noteTextures.ccNotes : noteTextures.notes,
			            damage ? getCcNoteSpriteIndex(n) : getNoteSpriteIndex(n));
			if (n.getType() == NoteType::HoldMid)
				body.centered(center, height*0.85f);
			else
			{
				// The timeline skin has transparent margins and two fixed end caps.
				const float cap = std::min(height*0.48f, width/2);
				const float l = center.x - width/2, r = center.x + width/2;
				const float t = center.y - height/2, b = center.y + height/2;
				constexpr float trim = 30.f/354, split = (30.f+90)/354;
				body.image({l,t}, {l+cap,b}, {trim,0}, {split,1});
				body.image({l+cap,t}, {r-cap,b}, {split,0}, {1-split,1});
				body.image({r-cap,t}, {r,b}, {1-split,0}, {1-trim,1});
			}

			if (n.friction)
				Region(noteTextures.notes, getFrictionSpriteIndex(n)).centered(center, height*0.8f);
			if (n.isFlick())
			{
				const int size = (int)std::clamp(n.width, 1.f, 6.f)-1;
				const bool right = n.flick == FlickType::Right || n.flick == FlickType::DownRight;
				const bool down = n.flick >= FlickType::Down;
				const ImVec2 arrow{center.x, center.y + (down ? 0.65f : -0.65f)*height};
				const ImVec2 half{height*flickArrowWidths[size]*0.45f, height*flickArrowHeights[size]*0.45f};
				Region(noteTextures.notes, getFlickArrowSpriteIndex(n)).image(arrow-half, arrow+half,
				    {right ? 1.f : 0.f, down ? 1.f : 0.f}, {right ? 0.f : 1.f, down ? 0.f : 1.f});
			}
			if (n.dummy)
				Region(noteTextures.dummyNotes, getDummySpriteIndex(n)).centered(center, height*0.88f);
		}
	}

	void statIcon(TimelineMode mode, ImVec2 center, float side)
	{
		if (mode == TimelineMode::InsertHiSpeed || mode == TimelineMode::InsertGuide)
		{
			EditArgs sample;
			sample.fadeType = FadeType::None;
			toolIcon(toolTexture(mode, sample), center, side);
			return;
		}
		Note sample(mode == TimelineMode::InsertLong ? NoteType::Hold :
		            mode == TimelineMode::InsertLongMid ? NoteType::HoldMid : NoteType::Tap);
		if (mode == TimelineMode::InsertFlick)
		{
			sample.flick = FlickType::Default;
			center.y += side*0.2f;
		}
		sample.friction = mode == TimelineMode::MakeFriction;
		noteImage(sample, center, side*1.35f, mode == TimelineMode::InsertLongMid ? side : side*0.66f);
	}

	void selectionPreview(const Score& score, const Note& note)
	{
		if (!std::isfinite(note.lane) || !std::isfinite(note.width)) return;
		const float span = std::max(1.f, ImGui::GetContentRegionAvail().x);
		const float s = unit();
		const float height = 80*s;
		const ImVec2 start = ImGui::GetCursorScreenPos();
		ImGui::Dummy({span,height});
		if (!ImGui::IsItemVisible()) return;

		// Fit extended or fractional placements as well as the twelve standard lanes.
		const float left = std::min(0.f, note.lane);
		const float right = std::max(float(NUM_LANES), note.lane+note.width);
		const float lane = std::min(32*s, span/(right-left+1));
		const float mid = start.x + span/2;
		const float zero = mid - (left+right)*0.5f*lane;
		const ImVec2 end = start + ImVec2{span,height};
		auto* draw = ImGui::GetWindowDrawList();
		draw->PushClipRect(start,end,true);
		draw->AddRectFilled(start,end,IM_COL32(13,15,28,255),5*s);

		constexpr float judgement = Engine::STAGE_LANE_BOTTOM / Engine::STAGE_TEX_HEIGHT;
		const float y = start.y + height*0.55f;
		const float stageWidth = NUM_LANES*lane*Engine::STAGE_TEX_WIDTH/Engine::STAGE_LANE_WIDTH;
		const float stageX = zero + NUM_LANES*lane/2 - stageWidth/2;
		const float stageHeight = std::max(2*height, stageWidth*Engine::STAGE_TEX_HEIGHT/Engine::STAGE_TEX_WIDTH);
		const float stageY = y - judgement*stageHeight;
		const Region stage(ResourceManager::getTexture("stage"), SPR_SEKAI_STAGE);
		stage.image({stageX, stageY}, {stageX+stageWidth, stageY+stageHeight});

		const float l = zero + note.lane*lane, r = l + note.width*lane;
		const ImVec2 center{(l+r)/2,y};
		const float h = std::clamp(lane*1.25f, 12*s, 24*s);
		bool visible = true;
		if (note.isHold())
		{
			const auto it = score.holdNotes.find(note.getType() == NoteType::Hold ? note.ID : note.parentID);
			if (it != score.holdNotes.end())
			{
				const auto& hold = it->second;
				const bool head = note.getType() == NoteType::Hold, tail = note.getType() == NoteType::HoldEnd;
				const Region path = hold.isGuide() ? Region(noteTextures.guideColors,(int)hold.guideColor)
				                                   : Region(noteTextures.holdPath,note.critical ? 3 : 1);
				path.image({l,tail ? y : start.y}, {r,head ? y : end.y}, {0,0.5f}, {1,0.5f});
				const int step = !head && !tail ? findHoldStep(hold,note.ID) : -1;
				visible = !hold.isGuide() && !(head && hold.startType == HoldNoteType::Hidden)
				        && !(tail && hold.endType == HoldNoteType::Hidden)
				        && !(step >= 0 && hold.steps[step].type == HoldStepType::Hidden);
			}
		}
		if (visible && r > l) noteImage(note, center, r-l, h);
		draw->PopClipRect();
	}
}
