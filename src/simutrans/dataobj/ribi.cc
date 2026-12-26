/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include <stdio.h>
#include "../simdebug.h"
#include "../simconst.h"
#include "ribi.h"
#include "koord.h"
#include "koord3d.h"
#include "../macros.h"

// since we have now a dummy function instead an array
const ribi_t::_nesw ribi_t::nesw;

// Building layout → primary hex-edge direction.  Indices 0..3
// preserve the old square `layout_to_ribi[4]` semantic by rename
// only: old south/east/north/west are the same displacement vectors
// as hex south/southeast/north/northwest, so 4-rotation callers
// (`[layout & 3]`) continue to work on the same 4 visual rotations.
// Indices 4..5 extend with the two hex-only directions (NE, SW) for
// future 6-rotation building support.
const ribi_t::ribi ribi_t::layout_to_ribi[6] = {
	south,     // was old south  (0, 1)
	southeast, // was old east   (1, 0)
	north,     // was old north  (0,-1)
	northwest, // was old west   (-1,0)
	northeast, // hex-only       (1,-1)
	southwest, // hex-only       (-1,1)
};


uint8 ribi_t::ribi_to_layout(ribi single)
{
	for (uint8 layout = 0; layout < lengthof(layout_to_ribi); layout++) {
		if (layout_to_ribi[layout] == single) {
			return layout;
		}
	}
	dbg->fatal("ribi_t::ribi_to_layout", "ribi %d is not a single direction", single);
}


uint8 ribi_t::axis_to_layout(ribi x)
{
	const ribi axis = straight_axis(x);
	if (axis == none) {
		dbg->fatal("ribi_t::axis_to_layout", "ribi %d is not straight", x);
	}
	return ribi_to_layout(backward(axis));
}


const ribi_t::ribi ribi_t::lines[ribi_t::LINES][2] = {
	{ south,     north     },
	{ southeast, northwest },
	{ southwest, northeast },
	{ southeast, north     },
	{ south,     northeast },
	{ southwest, southeast },
	{ northwest, south     },
	{ north,     southwest },
	{ northeast, northwest },
};


uint8 ribi_t::get_line(ribi x)
{
	const ribi ends = is_single(x) ? (ribi)(x | backward(x)) : x;
	uint8 line = 0;
	while (line < LINES  &&  (lines[line][0] | lines[line][1]) != ends) {
		line++;
	}
	return line;
}


ribi_t::ribi ribi_t::through_line(ribi x)
{
	const uint8 line = get_line(x);
	return line < LINES ? (ribi)(lines[line][0] | lines[line][1]) : (ribi)none;
}


ribi_t::ribi ribi_t::line_start(ribi x)
{
	const uint8 line = get_line(x);
	return line < LINES ? lines[line][0] : (ribi)none;
}


bool ribi_t::lines_oppose(ribi a, ribi b)
{
	const koord u = koord((ribi)(through_line(a) & ~line_start(a))) - koord(line_start(a));
	const koord v = koord((ribi)(through_line(b) & ~line_start(b))) - koord(line_start(b));
	// twice the dot product on the ground, the axial axes being 60 degrees apart
	return 2 * (u.x * v.x + u.y * v.y) + u.x * v.y + u.y * v.x < 0;
}


// Runtime-initialised name table: see ribi.h for the column layout.
char ribi_t::names[64][7] = {};

namespace {
	struct ribi_names_init {
		ribi_names_init()
		{
			for (int i = 0; i < 64; i++) {
				ribi_t::names[i][0] = (i & ribi_t::southeast) ? 'e' : ' ';
				ribi_t::names[i][1] = (i & ribi_t::south)     ? 'S' : ' ';
				ribi_t::names[i][2] = (i & ribi_t::southwest) ? 'w' : ' ';
				ribi_t::names[i][3] = (i & ribi_t::northwest) ? 'W' : ' ';
				ribi_t::names[i][4] = (i & ribi_t::north)     ? 'N' : ' ';
				ribi_t::names[i][5] = (i & ribi_t::northeast) ? 'E' : ' ';
				ribi_t::names[i][6] = 0;
			}
		}
	};
	ribi_names_init _ribi_names_init;
}


// Slope → direction of travel that goes UP this slope.  Convention
// "going X walks up slope named after low-edge opposite(X)": e.g.
// going north walks up slope_t::south_narrow (N corners raised).  Two
// kinds of slope share each direction: 2-corner narrow edge and the
// 4-corner wide variant.  Track on either climbs the same 0→1 path
// along the axis; off-axis ground shape varies.  Planar double-height
// (`*_double`) slopes face the same direction with a 0→2 climb.
// Any other slope, the legacy square diagonals ::east / ::west among
// them, has no uphill edge.
ribi_t::ribi ribi_type(slope_t::type hang)
{
	switch (hang) {
		case slope_t::north_narrow:     case slope_t::north_wide:     case slope_t::north_double:     return ribi_t::south;
		case slope_t::south_narrow:     case slope_t::south_wide:     case slope_t::south_double:     return ribi_t::north;
		case slope_t::northeast_narrow: case slope_t::northeast_wide: case slope_t::northeast_double: return ribi_t::southwest;
		case slope_t::southwest_narrow: case slope_t::southwest_wide: case slope_t::southwest_double: return ribi_t::northeast;
		case slope_t::southeast_narrow: case slope_t::southeast_wide: case slope_t::southeast_double: return ribi_t::northwest;
		case slope_t::northwest_narrow: case slope_t::northwest_wide: case slope_t::northwest_double: return ribi_t::southeast;
		default:                                                                    return ribi_t::none;
	}
}


ribi_t::ribi ribi_typ_intern(sint16 dx, sint16 dy)
{
	// koord displacement → ribi bit.
	//
	// Unit-step fast path (the 6 hex neighbours, bit positions match
	// koord::neighbours[]): SE=(1,0), S=(0,1), SW=(-1,1), NW=(-1,0),
	// N=(0,-1), NE=(1,-1).
	//
	// Multi-step: if the displacement lies on one of the 3 hex axes
	// — N-S (dx=0), NW-SE (dy=0), NE-SW (dx+dy=0) — return the
	// matching direction bit.  Matches the old 4-bit `ribi_typ_intern`
	// which OR-ed sign(dx) and sign(dy) bits so a straight multi-tile
	// displacement gave a single-axis ribi (runway builder, etc.
	// rely on this).  Off-axis multi-step inputs return none;
	// hex_heading gives them the two edges they lie between.
	if (dx == 0 && dy == 0) return ribi_t::none;
	if (dy == 0) return dx > 0 ? ribi_t::southeast : ribi_t::northwest;
	if (dx == 0) return dy > 0 ? ribi_t::south     : ribi_t::north;
	if (dx + dy == 0) return dx > 0 ? ribi_t::northeast : ribi_t::southwest;
	// Off-axis displacement — (1,1) and (-1,-1) are the old-square
	// diagonals that have no hex-neighbour equivalent, and anything
	// further off-axis isn't on a single hex axis either.
	return ribi_t::none;
}


ribi_t::ribi ribi_type(const koord& dir)
{
	return ribi_typ_intern(dir.x, dir.y);
}


ribi_t::ribi ribi_type(const koord3d& dir)
{
	return ribi_typ_intern(dir.x, dir.y);
}


slope_t::type slope_type(koord dir)
{
	// Direction → slope walking which UP goes in that direction
	// (corners on the destination side raised).  Three hex axes:
	// N-S (dx==0), NW-SE (dy==0), NE-SW (dx+dy==0).  Mirrors the
	// ribi overload below.
	if (dir.x == 0) {
		if (dir.y < 0) return slope_t::south_narrow; // toward N
		if (dir.y > 0) return slope_t::north_narrow; // toward S
	}
	if (dir.y == 0) {
		if (dir.x < 0) return slope_t::southeast_narrow; // toward NW
		if (dir.x > 0) return slope_t::northwest_narrow; // toward SE
	}
	if (dir.x + dir.y == 0) {
		if (dir.x > 0) return slope_t::southwest_narrow; // toward NE
		if (dir.x < 0) return slope_t::northeast_narrow; // toward SW
	}
	return slope_t::flat;
}


static slope_t::type ramp_of_height(slope_t::type narrow, sint8 height)
{
	switch (height) {
		case 0: return slope_t::flat;
		case 1: return narrow;
		case 2: return slope_t::narrow_to_double(narrow);
	}
	dbg->fatal("slope_type()", "no ramp climbs %d levels", height);
}


slope_t::type slope_type(koord dir, sint8 height)
{
	return ramp_of_height(slope_type(dir), height);
}


slope_t::type slope_type(ribi_t::ribi dir, sint8 height)
{
	return ramp_of_height(slope_type(dir), height);
}


slope_t::type slope_type(ribi_t::ribi r)
{
	// Single hex-edge direction → slope whose low edge is opposite
	// that direction (i.e. the destination corners are raised).
	switch (r) {
		case ribi_t::north:     return slope_t::south_narrow;
		case ribi_t::south:     return slope_t::north_narrow;
		case ribi_t::northeast: return slope_t::southwest_narrow;
		case ribi_t::southwest: return slope_t::northeast_narrow;
		case ribi_t::northwest: return slope_t::southeast_narrow;
		case ribi_t::southeast: return slope_t::northwest_narrow;
		default:                return slope_t::flat;
	}
}
