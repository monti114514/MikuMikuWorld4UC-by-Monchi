#pragma once
#include "../../ImGui/imgui_internal.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace MikuMikuWorld
{
	// A lasso selects every enclosed face, even when the pointer retraces a
	// loop backwards. Treat the stroke as a barrier and mark the outside.
	// Vertical strips avoid allocating a bitmap as tall as a scrolled score.
	class LassoRegion
	{
		struct Interval
		{
			float lo, hi;
			size_t component{};
		};
		float left{};
		std::vector<std::vector<Interval>> strips;
		std::vector<size_t> parents{0}; // component zero reaches the exterior

		size_t root(size_t id)
		{
			while (parents[id] != id)
			{
				parents[id] = parents[parents[id]];
				id = parents[id];
			}
			return id;
		}

		void addEdge(ImVec2 a, ImVec2 b)
		{
			if (a.x > b.x) std::swap(a, b);
			const int first = int(a.x - left), last = int(b.x - left);
			const float slope = first == last ? 0 : (b.y - a.y) / (b.x - a.x);
			float y = a.y;
			for (int x = first; x <= last; ++x)
			{
				const float next = x == last ? b.y : a.y + (left + x + 1 - a.x) * slope;
				strips[x].push_back({std::min(y, next), std::max(y, next)});
				y = next;
			}
		}

		void findGaps(std::vector<Interval>& strip)
		{
			std::sort(strip.begin(), strip.end(), [](auto a, auto b) { return a.lo < b.lo; });
			size_t count = 0;
			float y = -FLT_MAX;
			for (const auto wall : strip)
			{
				if (y < wall.lo)
				{
					const size_t id = count == 0 ? 0 : parents.size();
					if (id) parents.push_back(id);
					strip[count++] = {y, wall.lo, id};
				}
				y = std::max(y, wall.hi);
			}
			strip.resize(count);
			strip.push_back({y, FLT_MAX, 0});
		}

		void connect(const std::vector<Interval>& leftGaps, const std::vector<Interval>& rightGaps)
		{
			size_t i = 0, j = 0;
			while (i < leftGaps.size() && j < rightGaps.size())
			{
				const auto& a = leftGaps[i];
				const auto& b = rightGaps[j];
				if (a.lo < b.hi && b.lo < a.hi)
				{
					const auto u = root(a.component), v = root(b.component);
					parents[std::max(u, v)] = std::min(u, v);
				}
				if (a.hi <= b.hi) ++i;
				if (b.hi <= a.hi) ++j;
			}
		}

	public:
		explicit LassoRegion(const std::vector<ImVec2>& path)
		{
			if (path.size() < 3) return;
			ImRect bounds(path.front(), path.front());
			for (auto p : path) bounds.Add(p);
			left = std::floor(bounds.Min.x) - 1;
			strips.resize(size_t(bounds.Max.x - left) + 2);
			ImVec2 previous = path.back();
			for (auto point : path)
			{
				addEdge(previous, point);
				previous = point;
			}
			for (size_t i = 0; i < strips.size(); ++i)
			{
				findGaps(strips[i]);
				if (i) connect(strips[i-1], strips[i]);
			}
		}

		bool contains(ImVec2 point)
		{
			if (point.x < left || point.x - left >= strips.size()) return false;
			for (const auto& gap : strips[size_t(point.x - left)])
				if (gap.lo < point.y && point.y < gap.hi) return root(gap.component) != 0;
			return true;
		}
	};
}
