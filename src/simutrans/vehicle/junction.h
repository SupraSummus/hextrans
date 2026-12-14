/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef VEHICLE_JUNCTION_H
#define VEHICLE_JUNCTION_H


#include "../dataobj/ribi.h"


/**
 * What blocks a road vehicle about to enter a tile:
 * the rule of documentation/hex-junctions.md.
 * An edge is a single ribi, bit i being the i-th edge clockwise,
 * so nothing here is hex: a tile has 6 edges, upstream's 4.
 */
class junction_rule_t
{
	int edges;
	bool drive_left;

	/// A crossing of the tile between lane points, two per edge:
	/// inbound then outbound clockwise when driving on the right.
	struct chord_t { int in, out; };

	static int index(ribi_t::ribi edge)
	{
		int i = 0;
		while(  edge > 1  ) {
			edge >>= 1;
			i++;
		}
		return i;
	}

	/// The chord from @p entry to @p exit; an edge not known goes straight on.
	/// False for a car with neither known, which has no movement.
	bool chord(ribi_t::ribi entry, ribi_t::ribi exit, chord_t &c) const
	{
		if(  !entry  &&  !exit  ) {
			return false;
		}
		const int in = entry ? index(entry) : (index(exit) + edges/2) % edges;
		const int out = exit ? index(exit) : (in + edges/2) % edges;
		c.in = 2*in + (drive_left ? 1 : 0);
		c.out = 2*out + (drive_left ? 0 : 1);
		return true;
	}

	/// Four distinct endpoints that interleave around the tile;
	/// an inbound point is never an outbound one.
	bool cross(chord_t a, chord_t b) const
	{
		const int m = 2*edges;
		const int arc = (a.out - a.in + m) % m;
		const bool in_inside = (b.in - a.in + m) % m < arc;
		const bool out_inside = (b.out - a.in + m) % m < arc;
		return a.in != b.in  &&  a.out != b.out  &&  in_inside != out_inside;
	}

public:
	junction_rule_t(int edges, bool drive_left) : edges(edges), drive_left(drive_left) {}

	/**
	 * Whether a car on the tile, crossing it from @p on_entry to @p on_exit,
	 * blocks one about to cross it from @p entry to @p exit (none where not known):
	 * their chords end in the same lane point, or the car on the tile moves and they cross.
	 */
	bool blocks(ribi_t::ribi on_entry, ribi_t::ribi on_exit, bool on_moving, ribi_t::ribi entry, ribi_t::ribi exit) const
	{
		chord_t on, about;
		if(  !chord(on_entry, on_exit, on)  ||  !chord(entry, exit, about)  ) {
			return false;
		}
		return on.out == about.out  ||  (on_moving  &&  cross(on, about));
	}
};

#endif
