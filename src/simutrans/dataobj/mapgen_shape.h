/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DATAOBJ_MAPGEN_SHAPE_H
#define DATAOBJ_MAPGEN_SHAPE_H


#include "koord.h"
#include "ribi.h"


// Shapes the map generator draws on the hex grid, kept apart from
// karte_t so tools/hex_mapgen_test can compile and check them.
// Header-only over koord.h and ribi.h.


/**
 * Weights of one climate smoothing pass in
 * karte_t::calc_climate_map_region: the tile itself and each of its six
 * neighbours, over their total.  All six neighbours are equivalent on the
 * hex grid, so they weigh the same; the weights must add up to the
 * divisor or a field of one climate does not stay that climate.
 */
enum {
	CLIMATE_SMOOTH_CENTRE    = 4,
	CLIMATE_SMOOTH_NEIGHBOUR = 2,
	CLIMATE_SMOOTH_TOTAL     = 16
};

static_assert(CLIMATE_SMOOTH_CENTRE + 6 * CLIMATE_SMOOTH_NEIGHBOUR == CLIMATE_SMOOTH_TOTAL,
              "the smoothing weights must add up to the divisor");


/**
 * One smoothing pass over a tile's climate value and those of its six
 * neighbours.  The mean is rounded to the nearest value: rounding down
 * turns a tile into the climate below it as soon as one neighbour is
 * lower, and never the other way round, so small pockets of a climate
 * drain into the climate below.
 */
static inline sint32 climate_smooth_cell(sint32 centre, const sint32 (&neighbour)[6])
{
	sint32 sum = CLIMATE_SMOOTH_CENTRE * centre;
	for(  int i = 0;  i < 6;  i++  ) {
		sum += CLIMATE_SMOOTH_NEIGHBOUR * neighbour[i];
	}
	return (sum + CLIMATE_SMOOTH_TOTAL / 2) / CLIMATE_SMOOTH_TOTAL;
}


/**
 * The tiles around its start tile that a patch of the height based
 * climate generator covers.  wx and wy are the patch's extent in tiles
 * along the physical x and y axes (screen horizontal and vertical, see
 * physical_distance_sq in koord.h), so patches of equal wx and wy are
 * round in the physical plane whatever their direction on the grid.
 *
 * The patch is the box of wx by wy around its start tile cut down to
 * an ellipse.  The ellipse is the legacy test, with the physical x and y
 * offsets in place of the axial ones: a tile belongs when
 *   threshold = 8 (wx^2 + wy^2) / distance > 40
 *   with distance = 1 + sqrt(x^2 wx^2 + y^2 wy^2),
 * and the square root drops out as `x^2 wx^2 + y^2 wy^2 < limit^2`.
 */
class climate_patch_t
{
	sint32 wx, wy;
	sint64 limit_sq_x4; // 4 * limit^2, to keep the physical y offset (q + 2r) / 2 integral

public:
	climate_patch_t(sint32 wx_, sint32 wy_) : wx(wx_), wy(wy_)
	{
		// distance <= 8 (wx^2 + wy^2) / 41 is threshold > 40; the tile
		// itself has distance 1, so isqrt(x^2 wx^2 + y^2 wy^2) < limit
		const sint64 limit = (8 * ((sint64)wx * wx + (sint64)wy * wy)) / 41;
		limit_sq_x4 = 4 * limit * limit;
	}

	/// |dq| <= reach_q() and |dr| <= reach_r() for every tile of the patch.
	sint16 reach_q() const { return (sint16)((5 * wx) / 8); }          // wx / sqrt(3) < 5 wx / 8
	sint16 reach_r() const { return (sint16)((wy + reach_q()) / 2); }  // |dq + 2 dr| <= wy

	/// Is the tile at axial offset (dq, dr) from the start tile in the patch?
	bool contains(sint16 dq, sint16 dr) const
	{
		// physical offset of (dq, dr): x = sqrt(3) dq / 2, y = (dq + 2 dr) / 2
		const sint64 x2 = 3 * (sint64)dq * dq;           // 4 x^2
		const sint64 y2 = (sint64)(dq + 2 * dr) * (dq + 2 * dr);  // 4 y^2
		return x2 <= (sint64)wx * wx
		    && y2 <= (sint64)wy * wy
		    && x2 * wx * wx + y2 * wy * wy < limit_sq_x4;
	}
};


/**
 * Carries a value with a wind that comes in over edge @p wind_edge
 * (an index into koord::neighbours) across the rectangle from (0, 0) to @p size.
 * The wind enters each row with @p start,
 * and @p cross(tile, value) returns the value it leaves the tile with.
 */
template<class cross_t>
void carry_downwind(koord size, uint8 wind_edge, sint16 start, cross_t cross)
{
	const koord upwind = koord::neighbours[wind_edge];
	const auto inside = [size](koord k) { return k.x >= 0  &&  k.y >= 0  &&  k.x < size.x  &&  k.y < size.y; };

	for(  sint16 y = 0;  y < size.y;  y++  ) {
		for(  sint16 x = 0;  x < size.x;  x++  ) {
			if(  !inside(koord(x, y) + upwind)  ) {
				sint16 value = start;
				for(  koord k(x, y);  inside(k);  k = k - upwind  ) {
					value = cross(k, value);
				}
			}
		}
	}
}


/**
 * Twice the height a wind over edge @p wind_edge climbs across a tile:
 * from the middle of that edge to the middle of the opposite one,
 * which is where the next tile downwind starts.
 */
static inline sint16 downwind_rise_x2(slope_t::type slope, uint8 wind_edge)
{
	// edge i runs between the corners i and i + 1
	const auto h = [=](int i) { return corner_height(slope, (hex_corner_t::type)((wind_edge + i) % 6)); };
	return h(3) + h(4) - h(0) - h(1);
}


#endif
