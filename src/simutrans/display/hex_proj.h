/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DISPLAY_HEX_PROJ_H
#define DISPLAY_HEX_PROJ_H


#include <cmath>

#include "scr_coord.h"
#include "../dataobj/koord.h"
#include "../simconst.h"
#include "../simtypes.h"


/**
 * Hex screen projection (flat-top axial → 2D screen).
 *
 * The lattice the renderer port runs on is a clean integer
 * approximation of hex iso, with unit `u = W/4` (where `W` is the
 * current tile raster width):
 *
 *     +q step (column): ( 3·u,  u)
 *     +r step (row):    (   0, 2·u)
 *
 * On screen it is NOT a regular hex tiling — adjacent tiles along the
 * +q axis are at screen distance `u·√10` while adjacent +r tiles are
 * at `2·u`, a ratio of √10/2 ≈ 1.58.  It is a regular flat-top hex
 * in orthographic projection from 35.26° elevation (y compressed by
 * 1/√3; isometric elevation, without isometric's 45° yaw).  What it
 * preserves is
 * (1) the existing `IMG_SIZE × IMG_SIZE/2` bounding box, so the
 * legacy diamond sprites overlay on the right footprint until pakset
 * art lands; (2) the iso 2:1 row/column y-ratio
 * (row-step-y = 2·column-step-y), so vertical motion and z-elevation
 * keep the angles vehicles already expect; (3) all multipliers being
 * integer fractions of `W`, so the math stays in fixed-point like
 * the rest of the renderer.  Rejected: true √3 hex widths (irrational,
 * breaks fixed-point) and a row step of `(0, u)` that keeps square
 * row spacing (halves the hex height, so sprites overlap massively).
 *
 * All helpers here take a tile `(q, r)` delta from a reference tile
 * and return screen pixel offsets; callers add fine scrolling,
 * raster-offset and z-elevation terms on top.
 */


/// Whether the lattice fits a tile raster @p W wide:
/// otherwise `u = W/4` truncates,
/// a tile spans `4·u` while its sprite stays `W` wide, and seams open.
inline bool hex_lattice_fits_raster(sint16 W) { return W % 4 == 0; }


/**
 * Sprite-canvas visible-centre anchor.
 *
 * Pakset sprites (cursor.pak, buildings, vehicles, trees) are
 * authored against the legacy "tile diamond inscribed in the bottom
 * half of a `W × W` canvas" layout: drawing at anchor `(X, Y)`
 * places the visible content centre at `(X + W/2, Y + 3W/4)`.  The
 * picker subtracts that offset on click → tile lookup; the synth
 * ground rasteriser places its `W × W/2` bbox so its centre lands
 * on the same y.  Both pin to this constant so the convention has
 * one source of truth.  Tested by
 * `tools/hex_proj_test/hex_proj_test.cc :: test_canvas_anchor_convention`.
 */
inline sint16 hex_visible_centre_y(sint16 W) { return 3 * W / 4; }


/// Screen-y lift for terrain z/corner-height units.  Matches the legacy
/// square `tile_raster_scale_y` so base-elevation, per-corner relief and
/// object z-offsets share one projection.
inline sint32 hex_height_raster_scale_y(sint32 height_steps, sint16 W)
{
	return tile_raster_scale_y(height_steps, W);
}


/// Screen-x of axial `+q` step in pixels (independent of `r`).
inline sint32 hex_screen_dx(sint32 dq, sint16 W)
{
	const sint32 u = (sint32)(W / 4);
	return dq * 3 * u;
}


/// Screen-y of an axial `(+q, +r)` step in pixels.
inline sint32 hex_screen_dy(sint32 dq, sint32 dr, sint16 W)
{
	const sint32 u = (sint32)(W / 4);
	return (dq + 2 * dr) * u;
}


/// Screen vector of a heading along @p dir, an edge or the chord of a
/// bend: the projection of its axial step, in units of `u`.
inline koord hex_heading_on_screen(ribi_t::ribi dir)
{
	const koord step(dir);
	return koord((sint16)hex_screen_dx(step.x, 4), (sint16)hex_screen_dy(step.x, step.y, 4));
}


// A heading and its reverse fall on opposite sides of both halves below.
// On a boundary, as upstream: a level heading climbs when it goes left,
// a vertical one is left when it goes down.

/// True if an object heading along @p dir moves up the screen: of two
/// such on a tile, the one further along is behind (intern_add_moving).
inline bool hex_heading_climbs_screen(ribi_t::ribi dir)
{
	const koord s = hex_heading_on_screen(dir);
	return s.y < 0  ||  (s.y == 0  &&  s.x < 0);
}


/// True if an object heading along @p dir moves left on screen, which
/// mirrors its disp_lane.
inline bool hex_heading_left(ribi_t::ribi dir)
{
	const koord s = hex_heading_on_screen(dir);
	return s.x < 0  ||  (s.x == 0  &&  s.y > 0);
}


/// Inverse: screen pixel offset → fractional axial `(q, r)`.  Used by
/// mouse picking; round to the nearest integer hex with
/// `hex_round_to_axial`.
inline void hex_screen_to_fractional(sint32 sx, sint32 sy, sint16 W,
                                     double &q_f, double &r_f)
{
	q_f = (double)sx * 4.0 / (3.0 * (double)W);
	r_f = ((double)sy * 4.0 / (double)W - q_f) * 0.5;
}


/// Round a fractional axial `(q_f, r_f)` to the screen-closest hex.
/// Two-stage: an initial cube-round to land within one cube step of
/// the answer, then a 7-hex screen-distance refinement (rounded hex
/// + its 6 neighbours).  The refinement is mandatory — this lattice
/// is irregular (column step 3u vs row step 2u, see file header), so
/// the cube-Voronoi cell and the screen-Voronoi cell don't match;
/// near cell boundaries the cube round can pick a hex that is
/// strictly farther in screen pixels than its neighbour.  The
/// screen-closest answer always lies within 1 cube step of the cube
/// round, so the 7-hex window is exact.  Returns axial in a `koord`
/// (`.x = q`, `.y = r`).
inline koord hex_round_to_axial(double q_f, double r_f)
{
	const double x = q_f, z = r_f, y = -x - z;
	double rx = std::round(x);
	double ry = std::round(y);
	double rz = std::round(z);
	const double dx = std::fabs(rx - x);
	const double dy = std::fabs(ry - y);
	const double dz = std::fabs(rz - z);
	if (dx > dy && dx > dz) {
		rx = -ry - rz;
	}
	else if (dy > dz) {
		ry = -rx - rz;
	}
	else {
		rz = -rx - ry;
	}

	// Refinement: scan the 7-hex window (cube-round + 6 neighbours)
	// and keep the screen-closest.  Squared screen distance from
	// fractional `(q_f, r_f)` to integer `(q, r)` in u² units is
	// `(3·dq)² + (dq + 2·dr)²` (= `hex_screen_dx/dy` with u = 1).
	auto screen_d2 = [=](double cq, double cr) {
		const double dq = cq - q_f, dr = cr - r_f;
		return (3.0 * dq) * (3.0 * dq) + (dq + 2.0 * dr) * (dq + 2.0 * dr);
	};
	double best_q = rx, best_r = rz, best_d2 = screen_d2(rx, rz);
	for (const koord &n : koord::neighbours) {
		const double d2 = screen_d2(rx + n.x, rz + n.y);
		if (d2 < best_d2) {
			best_d2 = d2;
			best_q = rx + n.x;
			best_r = rz + n.y;
		}
	}
	return koord((sint16)best_q, (sint16)best_r);
}


/// Centre-relative object-offset units for picking the nearest drawn
/// hex corner.  Object offsets use a 64-unit tile basis
/// (`tile_raster_scale_*`), so these values are raster-size
/// independent.  Match the generated hex ground/marker vertices from
/// `synth_hex_geometry`: the footprint is rasterized into a half-open
/// 64x32 bbox, so the right and bottom vertices land one pixel inside
/// the ideal lattice edge.
inline koord hex_corner_centre_offset(hex_corner_t::type c)
{
	static const koord offsets[hex_corner_t::count] = {
		koord( 31,   0), // E
		koord( 16,  15), // SE
		koord(-16,  15), // SW
		koord(-32,   0), // W
		koord(-16, -16), // NW
		koord( 16, -16), // NE
	};
	return offsets[c];
}


/// Extra screen-y bias in the 64-unit object-offset basis for the
/// legacy raise/lower arrow art.  The arrow tip is authored one
/// quarter raster below the marker-vertex frame.
static const sint16 hex_terraform_cursor_tip_y_bias = 16;


/// Object-offset units for drawing the terraform cursor at a hex
/// corner.  The cursor image is positioned through `main_view_t`'s cursor
/// path, which already resolves the tile anchor before this fine offset
/// is applied.
inline koord hex_terraform_cursor_draw_offset(hex_corner_t::type c)
{
	const koord o = hex_corner_centre_offset(c);
	return koord(o.x, o.y + hex_terraform_cursor_tip_y_bias);
}


/// Pick the hex corner closest to a sub-tile fractional axial offset
/// `(dq, dr)` (residual after rounding to the tile centre with
/// `hex_round_to_axial`).  Uses screen distance to the drawn cursor
/// vertices, so the picked corner and displayed arrow stay aligned.
inline hex_corner_t::type hex_pick_nearest_corner(double dq, double dr)
{
	constexpr double u = 16.0; // W/4 in the 64-unit object-offset basis.
	const double sx = dq * 3.0 * u;
	const double sy = (dq + 2.0 * dr) * u;
	double best_d2 = HUGE_VAL;
	hex_corner_t::type best = hex_corner_t::E;
	for (uint8 i = 0; i < 6; i++) {
		const koord offset = hex_corner_centre_offset((hex_corner_t::type)i);
		const double dx = sx - offset.x;
		const double dy = sy - offset.y;
		const double d2 = dx * dx + dy * dy;
		if (d2 < best_d2) {
			best_d2 = d2;
			best = (hex_corner_t::type)i;
		}
	}
	return best;
}


/**
 * Render-loop iteration over the hex lattice.
 *
 * The display loops in `simview.cc` walk screen rows in `W/4`-pixel
 * y-steps and need to know, for each row `y` (in W/4 units), the
 * starting `x` (also in W/4 units) and step that visit every hex
 * centre on that row exactly once.  Hex centres on row `y` lie at
 * `x ≡ 3·y (mod 6)`, so two distinct y-rows can host hex centres:
 * even-y rows hold even-q tiles (x mod 6 == 0), odd-y rows hold
 * odd-q tiles (x mod 6 == 3).  Adjacent tiles on the same row sit
 * `6` x-units apart (= 1.5·W in pixels).  The constants below name
 * those steps so the loop and the visible-tile bbox calc agree on
 * one source.
 *
 * Recovery of `(q, r)` from `(x, y)`: `q = x/3` (exact because x is
 * a multiple of 3 by construction), `r = (y - q)/2` (exact because
 * `y - q` is even by construction, since q has the same parity as y).
 */

/// Smallest valid render-loop x for a given screen row `y`, in W/4
/// units.  Picks the largest x ≤ -3 with the right phase, leaving at
/// least one tile of margin to the left of the strip.
inline sint16 hex_render_x_start(sint16 y)
{
	return (y & 1) ? -3 : -6;
}

/// Step between adjacent hex centres on the same screen row, in W/4
/// units.  The render loop increments `x` by this amount.
inline sint16 hex_render_x_step()
{
	return 6;
}


/// Strip-clipped variant of `hex_render_x_start`: smallest x (in W/4
/// units) on row `y` such that the corresponding tile's right edge
/// `xpos + W` is past `lt_x`, where `xpos = x*(W/4) + const_x_off`.
/// Same phase as `hex_render_x_start(y)` (so `q = x/3` and `r = (y-q)/2`
/// stay exact).  Used by the multi-thread render loop to skip
/// iterations that would draw entirely to the left of the strip.
/// Clamped from below by `hex_render_x_start(y)` so callers whose
/// `lt_x` falls left of the global margin still get the conservative
/// start.
inline sint32 hex_render_x_start_clipped(sint16 y, sint32 lt_x,
                                         sint32 const_x_off, sint16 W)
{
	const sint32 u = W / 4;
	// smallest x with x*u + const_x_off + W > lt_x
	//   <=> x*u > lt_x - const_x_off - W
	//   <=> x > rhs / u
	const sint32 rhs = lt_x - const_x_off - (sint32)W;
	// floor(rhs / u) for positive `u` (C++ integer division
	// truncates toward zero, not toward -inf).
	sint32 x = rhs / u;
	if (rhs < 0 && rhs % u != 0) {
		x -= 1;
	}
	x += 1;
	// Bump to the right phase: x ≡ 3*y (mod 6), i.e. 0 for even y, 3
	// for odd y.
	const sint32 phase = (y & 1) ? 3 : 0;
	sint32 mod = x % 6;
	if (mod < 0) mod += 6;
	x += (phase - mod + 6) % 6;
	// Don't undershoot the global start (callers with lt_x far left
	// of screen — e.g. thread 0's pre-padded strip).
	const sint32 global = hex_render_x_start(y);
	if (x < global) {
		x = global;
	}
	return x;
}


/**
 * Visit the hexes of a screen rectangle of the render lattice, back to
 * front.
 *
 * Calls `visit(koord(dq, dr))` for every hex whose centre lies on a
 * row `y` in `[y_min, y_max]` at an `x` in `[x_min, x_max]`, both in
 * the W/4 units of the render loop and relative to a reference hex at
 * `(0, 0)`, so `x = 3*dq` and `y = dq + 2*dr`.  The order is the one
 * `main_view_t::display_region` draws in: rows top to bottom, left to
 * right within a row, so a hex drawn later may overlap one drawn
 * earlier and never the other way round.  Small views of the world,
 * which centre one tile and draw a few around it, take their tile list
 * from here instead of the square lattice's two interleaved diagonals.
 */
template<class Visit>
inline void hex_for_each_in_rows(sint32 y_min, sint32 y_max,
                                 sint32 x_min, sint32 x_max, Visit visit)
{
	for (sint32 y = y_min; y <= y_max; y++) {
		// Smallest x >= x_min with x = 3*y (mod 6), the phase of row y.
		const sint32 phase = (y & 1) ? 3 : 0;
		sint32 mod = (phase - x_min) % 6;
		if (mod < 0) mod += 6;
		for (sint32 x = x_min + mod; x <= x_max; x += hex_render_x_step()) {
			const sint32 q = x / 3;
			visit(koord((sint16)q, (sint16)((y - q) / 2)));
		}
	}
}


/**
 * Hex way axes (3 total).
 *
 * Each axis pairs two opposite hex edges; a way running through that
 * pair lies along the axis.  Per AGENTS.md → "Direction naming
 * convention" the 6 hex edges are N, NE, SE, S, SW, NW:
 *
 *     NS    : N edge ↔ S edge
 *     NE_SW : NE edge ↔ SW edge
 *     NW_SE : NW edge ↔ SE edge
 *
 * Used by the depth-clip plane spec below.
 */
struct hex_way_axis_t {
	enum type : uint8 {
		NS    = 0,
		NE_SW = 1,
		NW_SE = 2,
		count = 3
	};
};


/**
 * Depth-clip plane spec for the hex sprite Back/Front layer split.
 *
 * Pakset bridges and other multi-layer way assets are sliced into a
 * Back layer (drawn before vehicles) and a Front layer (drawn after
 * vehicles).  Under the legacy square dimetric pak128 convention
 * "the east-facing (+x) side of an NS bridge is `FrontImage`"; the
 * hex equivalent needs a per-axis spec because the depth split
 * rotates with the way.
 *
 * The plane is the **vertical world plane containing the way axis
 * line through the tile centre**.  Pixels of way / bridge geometry
 * with `n_A · p > 0` go to Front; the rest (including the deck on
 * the axis) go to Back, matching the "Back drawn with the way"
 * convention.  Other tile-centred objects (signs, lights, …) are
 * not bound by this spec — they have their own draw-order contracts.
 *
 * Front-side rule.  Front is the south half (smaller world-y) of
 * the axis line.  N-S has its endpoints on the south/north edges so
 * the rule degenerates; tie-break with +x = Front, matching pak128's
 * existing NS bridge convention.  In world coords (bakers' basis:
 * +x east, +y north, hex tile centred at origin, corners at radius
 * 0.5):
 *
 *     N-S    Front-side normal n = ( 1,         0    )
 *     NE-SW                      = ( 1, -sqrt(3) ) / 2
 *     NW-SE                      = (-1, -sqrt(3) ) / 2
 *
 * Equivalent integer axial form (bakers' axial basis: column step
 * `(0.75, -sqrt(3)/4)`, row step `(0, -sqrt(3)/2)` in world).  A
 * neighbour at axial offset `(dq, dr)` is on Front iff `n_q*dq +
 * n_r*dr > 0`:
 *
 *     N-S    axial co-vector = (1, 0)
 *     NE-SW                  = (1, 1)
 *     NW-SE                  = (0, 1)
 *
 * Caveat under the no-yaw hex camera (yaw = 0, pitch only — see
 * `hextrans-pak128/tools/threed/render.py::world_to_screen_hex`): for
 * the N-S axis the Front and Back halves project to disjoint
 * screen-x ranges at the same screen-z, so the split has no visible
 * draw-order effect for pure N-S geometry.  For NE-SW and NW-SE the
 * axis tilts off the camera-forward direction and the split bisects
 * screen-y, so it's a real depth split.  N-S still needs the symbol
 * for .dat-key disambiguation and for sub-tile classification of
 * geometry that straddles the axis.
 *
 * Pak-side mirror: `hextrans-pak128/tools/threed/hex_synth.py`
 * (`HEX_DEPTH_CLIP_NORMAL`, `front_back_split`).
 */


#endif
