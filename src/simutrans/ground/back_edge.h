/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef GROUND_BACK_EDGE_H
#define GROUND_BACK_EDGE_H

#include <array>

#include "../simtypes.h"


/// The screen-up edges of a tile, shared with its NW, N and NE neighbours, in this order.
static const uint8 back_wall_count = 3;


/// What a tile draws on one of its back edges.
struct back_edge_t
{
	enum { nothing = 0, fence = 11 };

	/// `nothing`, `fence`, or between them the index of a wall image
	/// (`ground_desc_t::get_back_wall_image`)
	uint8 image : 7;

	/// drawn as built, not as natural ground
	uint8 artificial : 1;

	bool is_wall() const { return image != nothing  &&  image != fence; }
};

typedef std::array<back_edge_t, back_wall_count> back_edges_t;


#endif
