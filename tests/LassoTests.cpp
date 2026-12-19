#include "LassoRegion.h"
#include <cassert>

using namespace MikuMikuWorld;

int main()
{
	// The last segment is implicit, even if the user releases before returning to the start.
	LassoRegion open({{10,10}, {50,10}, {50,50}, {10,50}});
	assert(open.contains({30,30}) && !open.contains({5,30}));

	LassoRegion twice({{0,0}, {60,0}, {60,60}, {0,60}, {0,0}, {60,0}, {60,60}, {0,60}});
	assert(twice.contains({30,30}));
	LassoRegion reversed({{0,0}, {60,0}, {60,60}, {0,60}, {0,0}, {0,60}, {60,60}, {60,0}});
	assert(reversed.contains({30,30}));

	// Crossing a previous loop in the opposite direction must not cut a hole in the overlap.
	LassoRegion overlap({{0,0}, {40,0}, {40,40}, {0,40}, {0,0}, {20,0}, {20,40}, {60,40}, {60,0}});
	for (float x : {10.f, 30.f, 50.f}) assert(overlap.contains({x,20}));

	LassoRegion bowTie({{0,0}, {60,60}, {0,60}, {60,0}});
	assert(bowTie.contains({30,10}) && bowTie.contains({30,50}));
	assert(!bowTie.contains({10,30}) && !bowTie.contains({50,30}));

	// A concave opening can reach the outside through a different strip.
	LassoRegion c({{0,0}, {60,0}, {60,10}, {10,10}, {10,50}, {60,50}, {60,60}, {0,60}});
	assert(!c.contains({30,30}) && c.contains({5,30}));
	LassoRegion line({{-10,-20}, {-10,-20}, {40,40}});
	assert(!line.contains({12,32}));
}
