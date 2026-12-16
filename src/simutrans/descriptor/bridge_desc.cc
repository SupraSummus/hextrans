/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "../simdebug.h"

#include "bridge_desc.h"
#include "ground_desc.h"
#include "../network/checksum.h"


/**
 * Returns image index of a straight piece (excluding start pieces),
 * on the axis of the straight @p ribi (single direction or axis pair).
 */
bridge_desc_t::img_t bridge_desc_t::get_straight(ribi_t::ribi ribi, uint8 height) const
{
	const ribi_t::ribi axis = ribi_t::doubles(ribi);
	assert(axis != ribi_t::none);
	const bool use_double = (height > 1)
	    && get_background(NS_Segment2, 0) != IMG_EMPTY;
	return find( use_double ? NS_Segment2 : NS_Segment, axis );
}


// ditto for pillars
bridge_desc_t::img_t bridge_desc_t::get_pillar(ribi_t::ribi ribi)
{
	const ribi_t::ribi axis = ribi_t::doubles(ribi);
	assert(axis != ribi_t::none);
	return find( NS_Pillar, axis );
}


/**
 * Returns image index of a bridge-start piece (on slope), or
 * img_t_count for a slope that is no ramp.
 *
 * A start is named for the low edge of its slope: the bridge starts
 * there and points outward through it.  Narrow and wide slopes of the
 * same edge share the image, the planar double ramp takes the `*2` one.
 */
bridge_desc_t::img_t bridge_desc_t::get_start(slope_t::type slope) const
{
	if(  !slope_t::is_axis_ramp(slope)  ) {
		return img_t_count;
	}
	return find( slope_t::is_planar_double_edge(slope) ? N_Start2 : N_Start, ribi_t::backward( ribi_type(slope) ) );
}


/**
 * Returns image index of a ramp piece, as get_start does.
 *
 * Ramp images are named for the **high** end of the ramp, opposite
 * to the bridge's outward direction.  On a slope where the south
 * corners are raised (`slope_t::north_narrow`, low edge N) the bridge points
 * north; the ramp's high end is to the south, so it's an `S_Ramp`.
 */
bridge_desc_t::img_t bridge_desc_t::get_ramp(slope_t::type slope) const
{
	if(  !slope_t::is_axis_ramp(slope)  ) {
		return img_t_count;
	}
	return find( slope_t::is_planar_double_edge(slope) ? N_Ramp2 : N_Ramp, ribi_type(slope) );
}


/**
 * returns image index for appropriate ramp or start image given ground and way slopes
 */
bridge_desc_t::img_t bridge_desc_t::get_end(slope_t::type test_slope, slope_t::type ground_slope, slope_t::type way_slope) const
{
	img_t end_image;
	if(  test_slope == slope_t::flat  ) {
		end_image = get_ramp( way_slope );
	}
	else {
		end_image = get_start( ground_slope );
	}
	return end_image;
}


/**
 * returns whether desc supports double-height ramps / starts.  During
 * the hex port the engine accepts double-height geometry whenever the
 * desc isn't explicitly capped via `max_height`, regardless of whether
 * the pakset ships matching art (single-edge art is reused; AGENTS.md
 * "Engine encoding leads the pakset").  Missing art renders empty /
 * wrong-height, but the engine builds rather than refuses.
 */
bool bridge_desc_t::has_double_ramp() const
{
	return max_height == 0  ||  max_height >= 2;
}

bool bridge_desc_t::has_double_start() const
{
	return max_height == 0  ||  max_height >= 2;
}


void bridge_desc_t::calc_checksum(checksum_t *chk) const
{
	obj_desc_transport_infrastructure_t::calc_checksum(chk);
	chk->input(pillars_every);
	chk->input(pillars_asymmetric);
	chk->input(max_length);
	chk->input(max_height);
}
