#include "Inspector.h"
#include "ScoreContext.h"
#include "../../ResourceManager.h"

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

}
