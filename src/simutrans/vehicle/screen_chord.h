/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef VEHICLE_SCREEN_CHORD_H
#define VEHICLE_SCREEN_CHORD_H


#include <cmath>
#include <cstdlib>

#include "../dataobj/koord.h"
#include "../display/hex_proj.h"
#include "../simconst.h"
#include "../simtypes.h"
#include "../simunits.h"


/**
 * Where a moving object is drawn inside the tile it crosses.
 *
 * An object crosses a tile from the middle of the edge it enters by to the
 * middle of the edge it leaves by, along chords between such middles
 * (tile_way_t).  vehicle_base_t::get_way() tells the two edges; xoff, yoff
 * hold the middle of the first.  The functions here are the only place that
 * turns axial chords into screen offsets, through display/hex_proj.h.
 * tools/hex_chord_test checks them against it.
 */


/// Steps along the chord of a 60 degree bend: VEHICLE_STEPS_PER_TILE cos 30.
static const uint16 STEPS_PER_BEND_CHORD = 222;


/// Steps from the middle of a road to the middle of a lane, 3/16 of an edge.
static const sint32 LANE_OFFSET_STEPS = STEPS_PER_TILE_EDGE * 3 / 16;


/// Screen vector of the chord with axial @p span, in eighths of the raster
/// width.  hex_proj.h at raster width 4 (unit u = 1) gives the span in u,
/// which is the chord, half the span, in u/2 = W/8.  The longest, a straight
/// NE or SE run, is (6, +-2).
inline koord chord_screen_step(koord span)
{
	return koord((sint16)hex_screen_dx(span.x, 4), (sint16)hex_screen_dy(span.x, span.y, 4));
}


/// Offset, in the 64-unit object basis of xoff and yoff, of the middle of
/// the tile edge towards the neighbour @p edge_step.
inline koord edge_middle_offset(koord edge_step)
{
	const sint16 W = OBJECT_OFFSET_STEPS * 4;
	return koord((sint16)(hex_screen_dx(edge_step.x, W) / 2), (sint16)(hex_screen_dy(edge_step.x, edge_step.y, W) / 2));
}


/// Inverse of edge_middle_offset(): false if @p offset is no edge middle.
inline bool edge_of_middle_offset(koord offset, koord &edge_step)
{
	for(  const koord &e : koord::neighbours  ) {
		if(  edge_middle_offset(e) == offset  ) {
			edge_step = e;
			return true;
		}
	}
	return false;
}


/// Pixel offset, at raster width @p W, of an object @p s steps along the
/// chord @p step, which is @p chord_steps long.  The offset moves in whole
/// multiples of the chord's smallest lattice vector, so x and y change in
/// lockstep and the object does not wobble across its line.
inline koord chord_screen_offset(koord step, uint32 s, uint32 chord_steps, sint16 W)
{
	sint32 g = std::abs(step.x);
	for(  sint32 b = std::abs(step.y);  b != 0;  ) {
		const sint32 t = g % b;
		g = b;
		b = t;
	}
	if(  g == 0  ) {
		return koord(0, 0);
	}
	// The chord is g lattice vectors of step / g, each W / 8 pixels long
	const sint32 n = (sint32)((s * (uint32)g * (uint32)W) / (8u * chord_steps));
	return koord((sint16)(n * (step.x / g)), (sint16)(n * (step.y / g)));
}


/// Pixel offset, at raster width @p W, @p s steps to the left of an object
/// heading along the chord @p step, VEHICLE_STEPS_PER_TILE steps making the
/// distance between neighbouring tile centres.  Square to the heading on
/// the ground, which hex_proj.h draws with x stretched by the factor that
/// gives a SE and an S step the same length.
inline koord chord_left_offset(koord step, sint32 s, sint16 W)
{
	// screen of one S and one SE step, in units of W / 4
	const double s_y = hex_screen_dy(0, 1, 4);
	const double se_x = hex_screen_dx(1, 4), se_y = hex_screen_dy(1, 0, 4);
	// ground length of a screen vector (x, y) is |(x / k, y)|
	const double k = se_x / std::sqrt(s_y * s_y - se_y * se_y);
	const double len = std::sqrt((step.x / k) * (step.x / k) + (double)step.y * step.y);
	if(  len == 0.0  ) {
		return koord(0, 0);
	}
	// left of heading (x, y) on the ground is (y, -x); a tile pitch is s_y
	// in W/4, so per step it is s_y * W / (4 * VEHICLE_STEPS_PER_TILE)
	const double scale = (double)s * s_y * W / (4.0 * VEHICLE_STEPS_PER_TILE * len);
	return koord((sint16)std::lround(step.y * k * scale), (sint16)std::lround(-step.x / k * scale));
}


/**
 * The way through a tile that is entered from the neighbour @p in and left
 * to the neighbour @p out, both none for an object that stands still.
 *
 * It leads in along one chord between edge middles and out along another,
 * and is measured from the nearer end, so the way back is the same.
 * Usually both are the chord from edge to edge.  Between edges side by side
 * that would cut across the grass, so they are the chords of two 60 degree
 * bends, to the edge beyond @p out and from the edge beyond @p in, which
 * cross at a third of their length.
 * hextrans-pak128 lays its ways there (curve_paths in
 * tools/threed/way_topology.py; roads round the turn off).
 */
class tile_way_t
{
	koord in, out;

	bool is_sharp() const { return koord_distance(in, out) == 1; }

	bool is_leaving(uint32 s) const { return 2*s >= get_steps(); }

	/// Steps along a whole chord between edges that are not side by side:
	/// a tile if they are opposite, when its span is on a hex axis.
	static uint16 chord_steps(koord span)
	{
		const bool on_axis = span.x == 0  ||  span.y == 0  ||  span.x == -span.y;
		return on_axis ? VEHICLE_STEPS_PER_TILE : STEPS_PER_BEND_CHORD;
	}

public:
	tile_way_t(koord in, koord out) : in(in), out(out) {}

	koord get_in() const { return in; }

	/// Steps to cross the tile.
	uint16 get_steps() const { return is_sharp() ? STEPS_PER_BEND_CHORD * 2 / 3 : chord_steps(out - in); }

	/// Axial span, twice its length, of the chord followed @p s steps into the tile.
	koord get_chord(uint32 s) const
	{
		const koord beyond = is_leaving(s) ? out : -in;
		return is_sharp() ? out - in + beyond : out - in;
	}

	/// Pixel offset at raster width @p W from the middle of the edge entered
	/// by to @p s steps into the tile.
	koord get_offset(uint32 s, sint16 W) const
	{
		const koord chord = get_chord(s);
		const koord step = chord_screen_step(chord);
		if(  !is_leaving(s)  ) {
			return chord_screen_offset(step, s, chord_steps(chord), W);
		}
		const uint32 to_go = get_steps() - min(s, get_steps());
		return chord_screen_offset(chord_screen_step(out - in), 1, 1, W) - chord_screen_offset(step, to_go, chord_steps(chord), W);
	}

	/// Pixel offset at raster width @p W from there to a lane @p left steps
	/// to the left of the way.  It crosses both edges where the lane of a
	/// straight way does and is parallel to the way between them: the shift
	/// goes over from that at one edge to that at the other.  Between edges
	/// side by side both count in full halfway, where the lane turns.
	koord get_left_offset(uint32 s, sint32 left, sint16 W) const
	{
		const koord at_in = chord_left_offset(chord_screen_step(-in * 2), left, W);
		const koord at_out = chord_left_offset(chord_screen_step(out * 2), left, W);
		const double t = (double)s / get_steps();
		const double k = is_sharp() ? 2.0 : 1.0;
		const double w_in = std::fmin(k * (1.0 - t), 1.0), w_out = std::fmin(k * t, 1.0);
		return koord((sint16)std::lround(w_in * at_in.x + w_out * at_out.x), (sint16)std::lround(w_in * at_in.y + w_out * at_out.y));
	}

	/// Steps to cut the inside corner of a bend on a sidewalk @p inset steps
	/// in from the side of a road as wide as the tile edge: from the distance
	/// of the inner ends of the two edges at the side to the whole way in the
	/// middle of the road.
	uint16 get_sidewalk_steps(uint16 inset) const
	{
		const uint32 half_edge = STEPS_PER_TILE_EDGE / 2;
		const uint32 inner = is_sharp() ? 0 : STEPS_PER_TILE_EDGE;
		const uint32 at = min(inset, half_edge); // not beyond the middle of the road
		return (uint16)(inner + ((get_steps() - inner) * at + half_edge / 2) / half_edge);
	}
};


#endif
