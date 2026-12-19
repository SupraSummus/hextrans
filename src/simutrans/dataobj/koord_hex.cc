/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

// Hex lattice geometry declared in koord.h.  Depends on koord.h alone,
// so tools/hex_vertex_test and tools/hex_proj_test compile it as is.

#include "koord.h"
#include "map_shape.h"


// Flat-top hex axial neighbours — clockwise from SE; see koord.h.
const koord koord::neighbours[6] = {
	koord(  1,  0 ), // SE
	koord(  0,  1 ), // S
	koord( -1,  1 ), // SW
	koord( -1,  0 ), // NW
	koord(  0, -1 ), // N
	koord(  1, -1 ), // NE
};


// ribi → koord displacement: sum of neighbours[i] for each set bit.
// Single-bit ribi returns the matching neighbour step; multi-bit
// returns the vector sum (which is (0, 0) for any straight pair).
// Replaces the old from_ribi[16] lookup table.
koord::koord(ribi_t::ribi r) : x(0), y(0)
{
	for (int i = 0; i < 6; i++) {
		if (r & (1 << i)) {
			*this += koord::neighbours[i];
		}
	}
}


// Step toward the raised side of a slope.  Used by bridge / tunnel /
// ramp builders as "which way does this slope face uphill".  The 6
// hex edge slopes (2 adjacent corners raised, at single and double
// height) each map to one of the 6 hex neighbours: edge between
// corners i and (i+1)%6 of the centre tile has the neighbour at
// koord::neighbours[i] across it, and that neighbour direction is
// the uphill step.  Narrow (2-corner) and wide (4-corner) variants
// of the same axis edge share the uphill direction — track on either
// climbs the same path along the axis.  Planar double-height
// (`*_double`) slopes face the same direction with a 0→2 climb.
// Two corners raised with a lowered corner between them, like the
// legacy square diagonals ::east / ::west, have no uphill edge: (0, 0).
koord::koord(slope_t::type slope) : x(0), y(0)
{
	switch (slope) {
		case slope_t::northwest_narrow: case slope_t::northwest_wide: case slope_t::northwest_double: x =  1;          break; // uphill SE (neighbours[0])
		case slope_t::north_narrow:     case slope_t::north_wide:     case slope_t::north_double:     y =  1;          break; // uphill S  (neighbours[1])
		case slope_t::northeast_narrow: case slope_t::northeast_wide: case slope_t::northeast_double: x = -1; y =  1;  break; // uphill SW (neighbours[2])
		case slope_t::southeast_narrow: case slope_t::southeast_wide: case slope_t::southeast_double: x = -1;          break; // uphill NW (neighbours[3])
		case slope_t::south_narrow:     case slope_t::south_wide:     case slope_t::south_double:     y = -1;          break; // uphill N  (neighbours[4])
		case slope_t::southwest_narrow: case slope_t::southwest_wide: case slope_t::southwest_double: x =  1; y = -1;  break; // uphill NE (neighbours[5])

		default: break;
	}
}

// Static factory matching koord(ribi_t::ribi); see koord.h.
koord koord::step(ribi_t::ribi r)
{
	return koord(r);
}


// Steps are reduced mod 6 first (also for negative values), then each
// power of the step (q, r) -> (-r, q + r) is written out.
koord hex_axial_rotate(koord c, int steps)
{
	const sint32 q = c.x, r = c.y;
	switch (((steps % 6) + 6) % 6) {
		case 1:  return koord((sint16)(-r),     (sint16)(q + r));
		case 2:  return koord((sint16)(-q - r), (sint16)q);
		case 3:  return koord((sint16)(-q),     (sint16)(-r));
		case 4:  return koord((sint16)r,        (sint16)(-q - r));
		case 5:  return koord((sint16)(q + r),  (sint16)(-q));
		default: return c;
	}
}


koord hex_axial_rotate_inv(koord c, int steps)
{
	return hex_axial_rotate(c, -steps);
}


// An edge is less than 60° from d if d lies strictly between the rays of the
// edge's two neighbours, which are 120° apart.
ribi_t::ribi hex_heading(koord d)
{
	auto cross = [d](koord e) { return (sint32)e.x * d.y - (sint32)e.y * d.x; };
	ribi_t::ribi heading = ribi_t::none;
	for (int i = 0; i < 6; i++) {
		if (cross(koord::neighbours[(i + 5) % 6]) > 0  &&  cross(koord::neighbours[(i + 1) % 6]) < 0) {
			heading |= (ribi_t::ribi)(1 << i);
		}
	}
	return heading;
}


// Around the six edges, physical_dot_x2 with d rises and falls once,
// so the nearest edge is its peak.
ribi_t::ribi hex_nearest_edge(koord d)
{
	auto along = [d](int i) { return physical_dot_x2(koord::neighbours[i % 6], d); };
	for (int i = 0; i < 6; i++) {
		if (along(i) >= along(i + 5)  &&  along(i) > along(i + 1)) {
			return (ribi_t::ribi)(1 << i);
		}
	}
	return ribi_t::none;
}


hex_corner_t::type hex_axial_rotate(hex_corner_t::type c, int steps)
{
	return (hex_corner_t::type)((((int)c + steps) % 6 + 6) % 6);
}


hex_vertex_t hex_axial_rotate(hex_vertex_t v, int steps)
{
	return { hex_axial_rotate(v.tile, steps), hex_axial_rotate(v.corner, steps) };
}


// a / n to the nearest integer, halves up, for n > 0
static sint64 round_div(sint64 a, sint64 n)
{
	const sint64 t = 2 * a + n, d = 2 * n;
	return t >= 0 ? t / d : -((d - 1 - t) / d);
}


koord hex_round(sint64 q, sint64 r, sint64 n)
{
	// Round the three cube coordinates q, r and s = -q - r on their own,
	// then give back the one that moved most, so that they sum to 0 again.
	const sint64 s = -q - r;
	sint64 rq = round_div(q, n), rr = round_div(r, n);
	const sint64 rs = round_div(s, n);
	const sint64 dq = rq * n - q, dr = rr * n - r, ds = rs * n - s;
	const sint64 aq = dq < 0 ? -dq : dq, ar = dr < 0 ? -dr : dr, as = ds < 0 ? -ds : ds;
	if(  aq > ar  &&  aq > as  ) {
		rq = -rr - rs;
	}
	else if(  ar > as  ) {
		rr = -rq - rs;
	}
	return koord((sint16)rq, (sint16)rr);
}


void koord::rotate_one_step(const map_shape_t &from)
{
	if(  (x&y)<0  ) {
		// do not rotate illegal coordinates
		return;
	}
	*this = from.rotate_tile(*this);
}


void vertex_owners(koord tile, hex_corner_t::type c, hex_vertex_t out[3])
{
	const uint8 dir_a = (uint8)(((uint8)c + 5) % 6);
	const uint8 dir_b = (uint8)c;
	out[0].tile   = tile;
	out[0].corner = c;
	out[1].tile   = tile + koord::neighbours[dir_a];
	out[1].corner = (hex_corner_t::type)(((uint8)c + 2) % 6);
	out[2].tile   = tile + koord::neighbours[dir_b];
	out[2].corner = (hex_corner_t::type)(((uint8)c + 4) % 6);
}


void vertex_neighbours(hex_vertex_t v, hex_vertex_t out[3])
{
	const hex_vertex_t cv = canonical_vertex(v);
	if (cv.corner == hex_corner_t::E) {
		out[0] = { cv.tile,                             hex_corner_t::SE };
		out[1] = { koord(cv.tile.x,     cv.tile.y - 1), hex_corner_t::SE };
		out[2] = { koord(cv.tile.x + 1, cv.tile.y - 1), hex_corner_t::SE };
	}
	else {
		out[0] = { cv.tile,                             hex_corner_t::E };
		out[1] = { koord(cv.tile.x - 1, cv.tile.y + 1), hex_corner_t::E };
		out[2] = { koord(cv.tile.x,     cv.tile.y + 1), hex_corner_t::E };
	}
}


// Canonical lex-min (tile, corner) for a world vertex.  See
// documentation/hex-vertex-storage.md — the 6-way case table below
// is a closed form of running vertex_owners() and picking the
// lex-smallest tile.
hex_vertex_t canonical_vertex(hex_vertex_t v)
{
	switch (v.corner) {
		case hex_corner_t::E:  return v;
		case hex_corner_t::SE: return v;
		case hex_corner_t::SW: return { v.tile + koord(-1,  1), hex_corner_t::E  };
		case hex_corner_t::W:  return { v.tile + koord(-1,  0), hex_corner_t::SE };
		case hex_corner_t::NW: return { v.tile + koord(-1,  0), hex_corner_t::E  };
		case hex_corner_t::NE: return { v.tile + koord( 0, -1), hex_corner_t::SE };
		default: break; // unreachable
	}
	return v;
}


uint32 vertex_slot_count(sint16 W, sint16 H)
{
	return (uint32)(W + 1) * (uint32)(H + 2) * 2u;
}


uint32 vertex_slot_index(hex_vertex_t v, sint16 W)
{
	// row-major: tile-x ranges fast with stride (W+1); shift tile
	// coords from [-1, W-1] x [-1, H] onto [0, W] x [0, H+1].
	const uint32 q = (uint32)(v.tile.x + 1);
	const uint32 r = (uint32)(v.tile.y + 1);
	const uint32 w = (uint32)(W + 1);
	const uint32 corner_bit = (v.corner == hex_corner_t::SE) ? 1u : 0u;
	return (q + r * w) * 2u + corner_bit;
}


hex_pos_t hex_vertex_pos(hex_vertex_t v)
{
	static constexpr double HEX_SQRT3 = 1.7320508075688772;
	// Per-corner offsets (R = 1) at angles c * 60° clockwise from E.
	static constexpr double OX[hex_corner_t::count] = {  1.0,  0.5, -0.5, -1.0, -0.5,  0.5 };
	static constexpr double OY[hex_corner_t::count] = {  0.0,  HEX_SQRT3 * 0.5,  HEX_SQRT3 * 0.5,  0.0, -HEX_SQRT3 * 0.5, -HEX_SQRT3 * 0.5 };
	const double cx = 1.5 * v.tile.x;
	const double cy = HEX_SQRT3 * (v.tile.y + 0.5 * v.tile.x);
	return { cx + OX[v.corner], cy + OY[v.corner] };
}


koord hex_hull_t::center() const
{
	// six times that point: 3 (lo + hi) on each axis, less the sum of all three
	const sint64 sum = (sint64)lo[0] + hi[0] + lo[1] + hi[1] + lo[2] + hi[2];
	return hex_round(3 * ((sint64)lo[0] + hi[0]) - sum, 3 * ((sint64)lo[1] + hi[1]) - sum, 6);
}


uint32 hex_hull_t::radius() const
{
	const koord k = center();
	const sint32 c[3] = { k.x, k.y, -k.x - k.y };
	sint32 d = 0;
	for(  int i=0;  i<3;  i++  ) {
		d = max(d, max(hi[i] - c[i], c[i] - lo[i]));
	}
	return (uint32)d;
}


uint32 hex_hull_t::tile_count() const
{
	// Row by row along q: r lies within its own bounds and those s = -q - r sets.
	// No row is empty, as a tile inside reaches every bound.
	uint32 n = 0;
	for(  sint32 q=lo[0];  q<=hi[0];  q++  ) {
		n += (uint32)(min((sint32)hi[1], -lo[2] - q) - max((sint32)lo[1], -hi[2] - q) + 1);
	}
	return n;
}


koord hex_hull_t::corner(uint8 i) const
{
	// The sides in order round the hexagon, high and low in turn:
	// q high, s low, r high, q low, s high, r low.
	static const uint8 axis[6] = { 0, 2, 1, 0, 2, 1 };
	i %= 6;
	const uint8 a = axis[i];
	const uint8 b = axis[(i + 1) % 6];
	sint16 c[3];
	c[a] = i % 2 == 0 ? hi[a] : lo[a];
	c[b] = i % 2 == 0 ? lo[b] : hi[b];
	c[3 - a - b] = -c[a] - c[b];
	return koord(c[0], c[1]);
}
