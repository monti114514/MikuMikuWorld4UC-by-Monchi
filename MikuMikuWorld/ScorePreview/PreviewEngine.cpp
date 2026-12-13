#include "PreviewEngine.h"
#include "../Constants.h"
#include "../Tempo.h"
#include <algorithm>
#include <iterator>
#include <vector>

namespace MikuMikuWorld
{
	SpriteTransform::SpriteTransform(float v[64]) : xx(v), xy(nullptr), yx(nullptr), yy(v + 48)
	{
		DirectX::XMMATRIX tmp(v + 16);
		if (!DirectX::XMMatrixIsNull(tmp))
			xy = std::make_unique<DirectX::XMMATRIX>(tmp);
		tmp = DirectX::XMMATRIX{v + 32};
		if (!DirectX::XMMatrixIsNull(tmp))
			yx = std::make_unique<DirectX::XMMATRIX>(tmp);
	}

	std::array<DirectX::XMFLOAT4, 4> SpriteTransform::apply(const std::array<DirectX::XMFLOAT4, 4> &vPos) const
	{
		DirectX::XMVECTOR x = DirectX::XMVectorSet(vPos[0].x, vPos[1].x, vPos[2].x, vPos[3].x);
		DirectX::XMVECTOR y = DirectX::XMVectorSet(vPos[0].y, vPos[1].y, vPos[2].y, vPos[3].y);
		DirectX::XMVECTOR
			tx = !xy ? DirectX::XMVector4Transform(x, xx) : DirectX::XMVectorAdd(DirectX::XMVector4Transform(x, xx), DirectX::XMVector4Transform(x, *xy)),
			ty = !yx ? DirectX::XMVector4Transform(y, yy) : DirectX::XMVectorAdd(DirectX::XMVector4Transform(y, *yx), DirectX::XMVector4Transform(y, yy));
		return {{
			{ DirectX::XMVectorGetX(tx), DirectX::XMVectorGetX(ty), vPos[0].z, vPos[0].z },
			{ DirectX::XMVectorGetY(tx), DirectX::XMVectorGetY(ty), vPos[1].z, vPos[1].z },
			{ DirectX::XMVectorGetZ(tx), DirectX::XMVectorGetZ(ty), vPos[2].z, vPos[2].z },
			{ DirectX::XMVectorGetW(tx), DirectX::XMVectorGetW(ty), vPos[3].z, vPos[3].z }
		}};
	}
}

namespace MikuMikuWorld::Engine
{

	double HiSpeedCacheNode::scaledTimeAfter(double seconds) const
	{
		return stm + seconds * speed + 0.5 * speedSlope * seconds * seconds;
	}

	LayerHiSpeedCache::LayerHiSpeedCache(const Score& score, int layer)
	{
		const auto& tempos = score.tempoChanges;
		std::vector<HiSpeedChange> changes;
		for (const auto& [id, hs] : score.hiSpeedChanges)
			if (hs.layer == layer)
				changes.push_back(hs);

		// Preserve the scroll order of simultaneous changes, including all skips.
		std::stable_sort(changes.begin(), changes.end(),
		                 [](const auto& a, const auto& b) { return a.tick < b.tick; });

		std::vector<int> boundaries{ 0 };
		for (const auto& tempo : tempos) boundaries.push_back(tempo.tick);
		for (const auto& hs : changes) boundaries.push_back(hs.tick);
		std::sort(boundaries.begin(), boundaries.end());
		boundaries.erase(std::unique(boundaries.begin(), boundaries.end()), boundaries.end());

		nodes.reserve(boundaries.size());
		auto next = changes.begin();
		bool hideNotes = false;
		float baseSpeed = 1.0f;
		double speed = 1.0, slope = 0.0;
		for (int tick : boundaries)
		{
			const double time = accumulateDuration(tick, TICKS_PER_BEAT, tempos);
			const double bpm = getTempoAt(tick, tempos).bpm;
			double stm = 0.0;
			if (!nodes.empty())
			{
				// A BPM boundary changes seconds per tick, but does not restart a linear ramp.
				const double elapsed = time - nodes.back().time;
				stm = nodes.back().scaledTimeAfter(elapsed);
				speed += slope * elapsed;
			}

			if (next != changes.end() && next->tick == tick)
			{
				auto visibility = next;
				while (next != changes.end() && next->tick == tick)
				{
					if (next->ID > visibility->ID)
						visibility = next;
					if (next->skips != 0.0f && bpm != 0.0)
						stm += next->skips * (60.0 / bpm);
					++next;
				}

				// For visibility, the highest ID at the current tick wins.
				hideNotes = visibility->hideNotes;
				const auto& active = *std::prev(next);
				baseSpeed = active.speed;
				speed = baseSpeed;
				slope = 0.0;
				if (active.ease == HiSpeedEaseType::Linear && next != changes.end())
				{
					const double duration = accumulateDuration(next->tick, TICKS_PER_BEAT, tempos) - time;
					if (duration > 1e-6)
						slope = (next->speed - active.speed) / duration;
				}
			}

			nodes.push_back({ tick, time, stm, (60.0 / bpm) / TICKS_PER_BEAT, speed, slope,
			                  baseSpeed, hideNotes });
		}
	}

	const HiSpeedCacheNode& LayerHiSpeedCache::nodeAt(int tick) const
	{
		auto it = std::upper_bound(nodes.begin(), nodes.end(), tick,
		                           [](int t, const HiSpeedCacheNode& node) { return t < node.tick; });
		return it == nodes.begin() ? nodes.front() : *std::prev(it);
	}

	double LayerHiSpeedCache::getStm(int tick) const
	{
		return nodeAt(tick).scaledTimeAt(tick);
	}

	double LayerHiSpeedCache::getTargetStm(int tick, double time) const
	{
		const auto& node = nodeAt(tick);
		return node.scaledTimeAfter(time - node.time);
	}

	std::array<DirectX::XMFLOAT4, 4> quadvPos(float left, float right, float top, float bottom)
	{
		return {{
			{ right, bottom, 0.0f, 1.0f },
			{ right,    top, 0.0f, 1.0f },
			{  left,    top, 0.0f, 1.0f },
			{  left, bottom, 0.0f, 1.0f }
		}};
	}

	std::array<DirectX::XMFLOAT4, 4> perspectiveQuadvPos(float left, float right, float top, float bottom)
	{
		float x1 = right * top,    y1 = top,
				x2 = right * bottom, y2 = bottom,
				x3 = left * bottom,  y3 = bottom,
				x4 = left * top,     y4 = top;
		return {{
			{ x1, y1, 0.0f, 1.0f },
			{ x2, y2, 0.0f, 1.0f },
			{ x3, y3, 0.0f, 1.0f },
			{ x4, y4, 0.0f, 1.0f }
		}};
	}

	std::array<DirectX::XMFLOAT4, 4> perspectiveQuadvPos(float leftStart, float leftStop, float rightStart, float rightStop, float top, float bottom)
	{
		float
			x1 = rightStart * top,   y1 = top,
			x2 = rightStop * bottom, y2 = bottom,
			x3 = leftStop * bottom,  y3 = bottom,
			x4 = leftStart * top,    y4 = top;
		return {{
			{ x1, y1, 0.0f, 1.0f },
			{ x2, y2, 0.0f, 1.0f },
			{ x3, y3, 0.0f, 1.0f },
			{ x4, y4, 0.0f, 1.0f }
		}};
	}

	std::array<DirectX::XMFLOAT4, 4> quadUV(const Sprite& sprite, const Texture &texture)
	{
		float left = sprite.getX() / texture.getWidth();
		float right = (sprite.getX() + sprite.getWidth()) / texture.getWidth();
		float top = sprite.getY() / texture.getHeight();
		float bottom = (sprite.getY() + sprite.getHeight()) / texture.getHeight();
		return quadvPos(left, right, top, bottom);
	}
}
