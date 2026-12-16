#include "PreviewEngine.h"
#include "../Constants.h"
#include "../Tempo.h"
#include <algorithm>
#include <cmath>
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

	// Match LevelData's seven-decimal beats and the Web player's f32 input.
	static float previewBeat(int tick)
	{
		return static_cast<float>(roundOff(static_cast<double>(tick) / TICKS_PER_BEAT));
	}

	double PreviewTempoMap::Section::timeAtBeat(float targetBeat) const
	{
		// BeatToTime subtracts beats in f32, then accumulates BPM sections in f64.
		return startTime + static_cast<double>(targetBeat - beat) * 60.0 / bpm;
	}

	PreviewTempoMap::PreviewTempoMap(const std::vector<Tempo>& tempos)
	{
		sections.reserve(tempos.size());
		for (const auto& tempo : tempos)
		{
			const float beat = previewBeat(tempo.tick);
			const double time = sections.empty() ? 0.0 : sections.back().timeAtBeat(beat);
			sections.push_back({ beat, tempo.bpm, time });
		}
	}

	float PreviewTempoMap::timeAt(int tick) const
	{
		if (sections.empty()) return 0.0f;
		const float beat = previewBeat(tick);
		auto it = std::upper_bound(sections.begin(), sections.end(), beat,
		                           [](float b, const Section& section) { return b < section.beat; });
		const auto& section = it == sections.begin() ? sections.front() : *std::prev(it);
		// The VM rounds each absolute timestamp before NextRUSH+ subtracts event times.
		// A single ULP matters for short intervals with very high speed multipliers.
		return static_cast<float>(section.timeAtBeat(beat));
	}

	double HiSpeedCacheNode::scaledTimeAt(float songTime) const
	{
		const double elapsed = static_cast<double>(songTime) - time;
		return stm + elapsed * (baseSpeed + 0.5 * speedSlope * elapsed);
	}

	LayerHiSpeedCache::LayerHiSpeedCache(const Score& score, int layer, const PreviewTempoMap& timing)
	    : LayerHiSpeedCache(score, score.orderedHiSpeedChanges(layer), timing)
	{
	}

	LayerHiSpeedCache::LayerHiSpeedCache(const Score& score, const std::vector<HiSpeedChange>& changes,
	                                     const PreviewTempoMap& timing)
	{

		// BPM changes are already included in song time. A linear ramp spans the
		// entire interval between two speed changes, even across BPM boundaries.
		nodes.reserve(changes.size() + 1);
		if (changes.empty() || changes.front().tick > 0)
			nodes.push_back({ 0.0f, 0.0, 1.0f, 0.0, false });

		auto next = changes.begin();
		while (next != changes.end())
		{
			const int tick = next->tick;
			const float time = timing.timeAt(tick);
			double stm = nodes.empty() ? time : nodes.back().scaledTimeAt(time);
			while (next != changes.end() && next->tick == tick)
			{
				if (next->skips != 0.0f)
				{
					const float bpm = getTempoAt(tick, score.tempoChanges).bpm;
					if (bpm != 0.0f)
						stm += next->skips * (60.0f / bpm);
				}
				++next;
			}

			const auto& active = *std::prev(next);
			const float speed = static_cast<float>(roundOff(active.speed));
			double slope = 0.0;
			if (active.ease == HiSpeedEaseType::Linear && next != changes.end())
			{
				const float duration = timing.timeAt(next->tick) - time;
				if (duration > 0.0f)
					slope = (static_cast<float>(roundOff(next->speed)) - speed) / static_cast<double>(duration);
			}
			nodes.push_back({ time, stm, speed, slope, active.hideNotes });
		}
	}

	const HiSpeedCacheNode& LayerHiSpeedCache::nodeAtTime(float songTime) const
	{
		auto it = std::upper_bound(nodes.begin(), nodes.end(), songTime,
		                           [](float t, const HiSpeedCacheNode& node) { return t < node.time; });
		return it == nodes.begin() ? nodes.front() : *std::prev(it);
	}

	double LayerHiSpeedCache::scaledTimeAt(float songTime) const
	{
		return nodeAtTime(songTime).scaledTimeAt(songTime);
	}

	int holdCurveSteps(EaseType ease, double laneSpan, double timeFraction, double y0, double y1)
	{
		if (laneSpan == 0 || timeFraction == 0)
			return 1;

		// Bound horizontal chord error at the stage's reference resolution.
		// Quadratic eases have slope <= 2 and second derivative bounded by 4.
		// With exponential depth, interpolating projected endpoints also adds
		// at most the lane change times |log(y1/y0)| / 4 before scaling.
		const double slope = ease == EaseType::Linear ? 1.0 : 2.0;
		const double curvature = ease == EaseType::Linear ? 0.0 :
		    (ease == EaseType::EaseIn || ease == EaseType::EaseOut ? 2.0 : 4.0);
		const double perspective = slope * std::abs(std::log(y1 / y0)) * timeFraction / 4;
		const double bending = curvature * timeFraction * timeFraction / 8;
		const double pixels = STAGE_TARGET_WIDTH * STAGE_WIDTH_RATIO * std::max(y0, y1) * laneSpan;
		constexpr double tolerance = 0.35;
		const double steps = std::sqrt(pixels * (perspective + bending) / tolerance);
		return static_cast<int>(std::clamp(std::ceil(steps), 1.0, 200.0));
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
