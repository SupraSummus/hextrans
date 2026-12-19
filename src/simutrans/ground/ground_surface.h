/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef GROUND_GROUND_SURFACE_H
#define GROUND_GROUND_SURFACE_H


#include <atomic>
#include <tuple>

#include "../dataobj/ribi.h"
#include "../simtypes.h"


/**
 * The ground a pakset draws on a tile: the hexagon cut along chords
 * between its corners into regions whose corners lie in one plane.
 * Of the cuts that every turn and mirror keeping the corner heights
 * keeps, the ground takes the one with the fewest regions, then the
 * most level area, then the lowest level area.
 * So where no edge rises more than a step, as on terrain, the ground of
 * a turned or mirrored slope is the turned or mirrored ground.
 * Symmetry costs a plane on the two slopes with alternating
 * corners: each of their three cuts into three planes is a 120° turn of
 * another, so they take a level triangle through the low corners.
 * hextrans-pak128 bakes its ground by the same rule
 * (`find_min_partition` in `tools/threed/hex_synth.py`).
 *
 * Points are object offsets on flat ground (`obj_t::xoff`, `yoff`): the
 * tile centre at (0, 0), its corners in `corner_x`, `corner_y`, as the
 * ground art places them.
 * tools/hex_ground_surface_test checks this file.
 */
namespace ground_surface {

// The lattice corners; `hex_corner_centre_offset` (display/hex_proj.h) is
// where the raster puts them, a pixel inside on the right and bottom.
static const sint8 corner_x[hex_corner_t::count] = { 32, 16, -16, -32, -16,  16 };
static const sint8 corner_y[hex_corner_t::count] = {  0, 16,  16,   0, -16, -16 };

static const uint8 chord_count = 9;
static const uint8 chords[chord_count][2] = {
	{0, 2}, {0, 3}, {0, 4},
	{1, 3}, {1, 4}, {1, 5},
	{2, 4}, {2, 5}, {3, 5},
};

/// Corners of a region, in the clockwise order of the hexagon.
struct region_t {
	uint8 n;
	uint8 v[hex_corner_t::count];
};

/// At most three chords cut a hexagon without crossing.
struct cut_t {
	uint8 n;
	region_t region[4];
};


/// Twice the area of the triangle from corner @p a to corner @p b to
/// (@p x, @p y): positive when the point lies on the side of a -> b that
/// the tile lies on.
inline sint32 cross(uint8 a, uint8 b, sint32 x, sint32 y)
{
	return (corner_x[b] - corner_x[a]) * (y - corner_y[a])
	     - (corner_y[b] - corner_y[a]) * (x - corner_x[a]);
}


inline void corner_heights(slope_t::type slope, uint8 h[hex_corner_t::count])
{
	for(  uint8 i = 0;  i < hex_corner_t::count;  i++  ) {
		h[i] = corner_height(slope, (hex_corner_t::type)i);
	}
}


/// Twice the area of the triangle of the first three corners of @p r.
inline sint32 area(const region_t &r)
{
	return cross(r.v[0], r.v[1], corner_x[r.v[2]], corner_y[r.v[2]]);
}


/// Height at (@p x, @p y) of the plane through the first three corners of
/// @p r, times `area(r)`.
inline sint32 plane_height_times_area(const region_t &r, const uint8 h[hex_corner_t::count], sint32 x, sint32 y)
{
	const uint8 a = r.v[0], b = r.v[1], c = r.v[2];
	return h[a] * area(r)
	     + (h[b] - h[a]) * cross(c, a, x, y)
	     + (h[c] - h[a]) * cross(a, b, x, y);
}


/// The hexagon cut along the chords in @p mask; false if a chord crosses
/// another.
inline bool cut_along(uint16 mask, cut_t &cut)
{
	cut.n = 1;
	cut.region[0].n = hex_corner_t::count;
	for(  uint8 i = 0;  i < hex_corner_t::count;  i++  ) {
		cut.region[0].v[i] = i;
	}
	for(  uint8 c = 0;  c < chord_count;  c++  ) {
		if(  (mask & (1u << c)) == 0  ) {
			continue;
		}
		// the region with both ends of the chord, at places at[0] < at[1]
		uint8 r = 0, at[2];
		for(  ;  r < cut.n;  r++  ) {
			const region_t &reg = cut.region[r];
			uint8 found = 0;
			for(  uint8 i = 0;  i < reg.n;  i++  ) {
				if(  reg.v[i] == chords[c][0]  ||  reg.v[i] == chords[c][1]  ) {
					at[found++] = i;
				}
			}
			if(  found == 2  ) {
				break;
			}
		}
		if(  r == cut.n  ) {
			return false;
		}
		// the chord splits it into the corners from one end to the other
		// and those from the other end round to the first
		const region_t whole = cut.region[r];
		region_t &front = cut.region[r];
		region_t &back = cut.region[cut.n++];
		front.n = back.n = 0;
		for(  uint8 i = at[0];  i <= at[1];  i++  ) {
			front.v[front.n++] = whole.v[i];
		}
		for(  uint8 i = at[1];  i <= at[0] + whole.n;  i++  ) {
			back.v[back.n++] = whole.v[i % whole.n];
		}
	}
	return true;
}


/// Bit of the chord from corner @p a to corner @p b in a cut's mask.
inline uint16 chord_bit(uint8 a, uint8 b)
{
	for(  uint8 c = 0;  c < chord_count;  c++  ) {
		if(  (chords[c][0] == a  &&  chords[c][1] == b)  ||  (chords[c][0] == b  &&  chords[c][1] == a)  ) {
			return 1u << c;
		}
	}
	return 0;
}


/// Whether every turn and mirror of the hexagon that keeps the corner
/// heights @p h keeps the cut along @p mask.
inline bool keeps_symmetries(uint16 mask, const uint8 h[hex_corner_t::count])
{
	for(  uint8 k = 0;  k < hex_corner_t::count;  k++  ) {
		for(  uint8 mirror = 0;  mirror < 2;  mirror++  ) {
			// corner i goes to k + i, or to k - i in a mirror
			uint8 to[hex_corner_t::count];
			bool keeps_heights = true;
			for(  uint8 i = 0;  i < hex_corner_t::count;  i++  ) {
				to[i] = (mirror ? k + hex_corner_t::count - i : k + i) % hex_corner_t::count;
				keeps_heights &= h[to[i]] == h[i];
			}
			if(  !keeps_heights  ) {
				continue;
			}
			uint16 image = 0;
			for(  uint8 c = 0;  c < chord_count;  c++  ) {
				if(  mask & (1u << c)  ) {
					image |= chord_bit(to[chords[c][0]], to[chords[c][1]]);
				}
			}
			if(  image != mask  ) {
				return false;
			}
		}
	}
	return true;
}


/// Chord mask of the cut the ground of @p slope is drawn on.
inline uint16 ground_cut(slope_t::type slope)
{
	uint8 h[hex_corner_t::count];
	corner_heights(slope, h);
	// fewest regions, then most level area, then lowest level area
	typedef std::tuple<uint8, sint32, sint32> rank_t;
	uint16 best = 0;
	rank_t best_rank(255, 0, 0);
	for(  uint16 mask = 0;  mask < (1u << chord_count)  &&  std::get<0>(best_rank) > 1;  mask++  ) {
		cut_t cut;
		if(  !cut_along(mask, cut)  ||  !keeps_symmetries(mask, h)  ) {
			continue;
		}
		bool planar = true;
		// twice the level area, and that times its height
		sint32 level = 0, level_height = 0;
		for(  uint8 r = 0;  r < cut.n;  r++  ) {
			const region_t &reg = cut.region[r];
			bool flat = true;
			sint32 fan = 0;
			for(  uint8 i = 0;  i < reg.n;  i++  ) {
				const uint8 k = reg.v[i], next = reg.v[(i + 1) % reg.n];
				planar &= plane_height_times_area(reg, h, corner_x[k], corner_y[k]) == h[k] * area(reg);
				flat &= h[k] == h[reg.v[0]];
				fan += cross(reg.v[0], k, corner_x[next], corner_y[next]);
			}
			if(  flat  ) {
				level += fan;
				level_height += fan * h[reg.v[0]];
			}
		}
		const rank_t rank(cut.n, -level, level_height);
		if(  planar  &&  rank < best_rank  ) {
			best = mask;
			best_rank = rank;
		}
	}
	return best;
}


/**
 * Height above the tile base of the ground drawn at (@p x, @p y) on a
 * tile of @p slope, in 1/@p scale of a height step, rounded down.
 * The point lies in the first region on whose inner side of every chord
 * it is, or else in the last.
 */
inline sint32 ground_height_at(slope_t::type slope, sint16 x, sint16 y, sint32 scale)
{
	// ground_cut + 1 of each slope once asked, 0 before: the search takes
	// tens of microseconds, all 4096 slopes a tenth of a second
	static std::atomic<uint16> known[slope_t::max_slopes];
	uint16 mask_1 = known[slope].load(std::memory_order_relaxed);
	if(  mask_1 == 0  ) {
		mask_1 = ground_cut(slope) + 1;
		known[slope].store(mask_1, std::memory_order_relaxed);
	}

	uint8 h[hex_corner_t::count];
	corner_heights(slope, h);
	cut_t cut;
	cut_along(mask_1 - 1, cut);
	uint8 r = 0;
	for(  ;  r + 1 < cut.n;  r++  ) {
		const region_t &reg = cut.region[r];
		bool inside = true;
		for(  uint8 i = 0;  i < reg.n;  i++  ) {
			const uint8 a = reg.v[i], b = reg.v[(i + 1) % reg.n];
			const bool chord = (b - a + hex_corner_t::count) % hex_corner_t::count != 1;
			inside &= !chord  ||  cross(a, b, x, y) >= 0;
		}
		if(  inside  ) {
			break;
		}
	}
	const region_t &reg = cut.region[r];
	return plane_height_times_area(reg, h, x, y) * scale / area(reg);
}

} // namespace ground_surface

#endif
