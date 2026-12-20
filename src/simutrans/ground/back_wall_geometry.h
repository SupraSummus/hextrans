/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef GROUND_BACK_WALL_GEOMETRY_H
#define GROUND_BACK_WALL_GEOMETRY_H

#include "../dataobj/koord.h"
#include "../dataobj/ribi.h"


/// `grund_t::BACK_WALL_COUNT`, here so that this header builds without the engine.
static const uint8 back_wall_count = 3;


/// Per-back-wall geometry shared by `calc_back_image` and `display_boden`.
/// Under flat-top hex the 3 screen-up neighbours (NW, N, NE) each share an
/// edge with the tile.  For each wall this table records:
///   * `nbr`        — the neighbour's axial offset
///   * `nbr_ribi`   — the matching ribi bit (used by the fence-on-bridge
///                    bypass to ask whether a way runs in that direction)
///   * `this_a/b`   — the tile's two corners along the shared edge
///                    (screen-left endpoint first, screen-right second)
///   * `nbr_a/b`    — the same two world vertices named on the neighbour
///                    tile (each shared hex vertex has 3 (tile, corner)
///                    owners; pick the one whose tile is the neighbour
///                    — see `vertex_owners()` in `dataobj/koord_hex.cc`).
struct back_wall_geometry_t {
	koord nbr;
	ribi_t::ribi nbr_ribi;
	hex_corner_t::type this_a, this_b, nbr_a, nbr_b;
};
static const back_wall_geometry_t back_wall_geometry[back_wall_count] = {
	{ koord(-1,  0), ribi_t::northwest, hex_corner_t::W,  hex_corner_t::NW, hex_corner_t::SE, hex_corner_t::E  }, // wall 0: NW edge
	{ koord( 0, -1), ribi_t::north,     hex_corner_t::NW, hex_corner_t::NE, hex_corner_t::SW, hex_corner_t::SE }, // wall 1: N  edge
	{ koord( 1, -1), ribi_t::northeast, hex_corner_t::NE, hex_corner_t::E,  hex_corner_t::W,  hex_corner_t::SW }, // wall 2: NE edge
};


/// Whether a tile whose `abs(back_imageid)` is @p back_image has back wall
/// @p wall.  Values from `wall_image_count^3` up encode fences, not walls.
static inline bool has_back_wall(sint16 back_image, uint16 wall_image_count, uint8 wall)
{
	const sint32 fence_offset = (sint32)wall_image_count * wall_image_count * wall_image_count;
	if(  back_image <= 0  ||  back_image >= fence_offset  ) {
		return false;
	}
	sint32 digits = back_image;
	for(  uint8 i = 0;  i < wall; i++  ) {
		digits /= wall_image_count;
	}
	return digits % wall_image_count != 0;
}


/// Height of the lowest ground a tile shows at its corner @p c:
/// the corner, or the foot of a back wall through it,
/// which is drawn up from the lower corner of its edge.
static inline uint8 lowest_ground_at_corner(slope_t::type s, sint16 back_image, uint16 wall_image_count, hex_corner_t::type c)
{
	uint8 h = corner_height(s, c);
	for(  uint8 i = 0;  i < back_wall_count;  i++  ) {
		const back_wall_geometry_t &g = back_wall_geometry[i];
		if(  (g.this_a == c  ||  g.this_b == c)  &&  has_back_wall(back_image, wall_image_count, i)  ) {
			h = min(h, min(corner_height(s, g.this_a), corner_height(s, g.this_b)));
		}
	}
	return h;
}


/// The corner of a tile a row (`koord(0, -1)`, half a tile raster) above
/// its corner @p c on the screen, or @p c itself for W and E,
/// whose column touches the tile only there.
static inline hex_corner_t::type corner_above(hex_corner_t::type c)
{
	switch(  c  ) {
		case hex_corner_t::SW: return hex_corner_t::NW;
		case hex_corner_t::SE: return hex_corner_t::NE;
		default:               return c;
	}
}


/// Screen height of the lowest ground a tile shows on the column of the
/// screen through its front corner @p c (W, SW, SE or E), from the flat
/// height of that corner.  @p h is the tile's height, @p s its slope,
/// @p back_image `abs(back_imageid)`, all scaled as `calc_back_image` scales them.
static inline sint16 hide_test_height(sint16 h, slope_t::type s, sint16 back_image, uint16 wall_image_count,
	hex_corner_t::type c, sint16 scale_z, sint16 scale_y)
{
	return h + min(
		lowest_ground_at_corner(s, back_image, wall_image_count, c) * scale_z,
		lowest_ground_at_corner(s, back_image, wall_image_count, corner_above(c)) * scale_z + scale_y);
}


#endif
