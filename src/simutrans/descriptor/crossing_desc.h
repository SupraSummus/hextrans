/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_CROSSING_DESC_H
#define DESCRIPTOR_CROSSING_DESC_H


#include "obj_base_desc.h"
#include "image.h"
#include "image_list.h"
#include "../simtypes.h"
#include "way_image_keys.h"
#include "../network/checksum.h"


class checksum_t;

/**
 * Child nodes:
 *  0   Name
 *  1   Copyright
 *  2.. Image-lists, see get_image
 */
class crossing_desc_t : public obj_desc_timelined_t {
	friend class crossing_reader_t;

private:
	waytype_t waytype1;
	waytype_t waytype2;

	sint8 sound;

	uint32 closed_animation_time;
	uint32 open_animation_time;

	sint32 topspeed1; // the topspeed depeds strongly on the crossing ...
	sint32 topspeed2;

	// version 3 of the node: the image lists are keyed by hex axis pair
	bool hex_images;

	/* The image lists for open, front open, closed and front closed.
	 *
	 * With hex images, each of the four is an AXES x AXES table indexed by
	 * the axis_index of way 0 and of way 1. Two ways on one axis do not
	 * cross, so the diagonal is empty.
	 *
	 * Square-grid art has two lists for each, way 0 on N-S and on E-W:
	 * open_ns, open_ew, front_open_ns, ... The NE-SW and NW-SE axes both
	 * take the E-W list.
	 */
	image_t const *get_image(uint8 list, ribi_t::ribi way0, ribi_t::ribi way1, uint16 phase) const
	{
		using namespace way_image_keys;
		const int a0 = axis_index(way0);
		const int a1 = axis_index(way1);
		if(  a0 < 0  ||  a1 < 0  ||  a0 == a1  ) {
			return NULL;
		}
		const uint16 n = hex_images ? 2 + AXES*AXES*list + AXES*a0 + a1
		                            : 2 + 2*list + (ribi_t::straight_axis(way0) != ribi_t::north);
		image_list_t const* const imglist = get_optional_child<image_list_t>(n);
		return imglist ? imglist->get_image(phase) : NULL;
	}

public:
	/// way0 and way1 are the ribis of the ways of get_waytype(0) and (1)
	const image_t *get_background(ribi_t::ribi way0, ribi_t::ribi way1, bool open, uint16 phase) const
	{
		return get_image( open ? 0 : 2, way0, way1, phase );
	}

	const image_t *get_foreground(ribi_t::ribi way0, ribi_t::ribi way1, bool open, uint16 phase) const
	{
		return get_image( open ? 1 : 3, way0, way1, phase );
	}

	waytype_t get_waytype(int i) const { return i==0? waytype1 : waytype2; }
	sint32 get_maxspeed(int i) const { return i==0 ? topspeed1 : topspeed2; }
	uint32 get_animation_time(bool open) const { return open ? open_animation_time : closed_animation_time; }

	sint8 get_sound() const { return sound; }

	void calc_checksum(checksum_t *chk) const
	{
		chk->input(waytype1);
		chk->input(waytype2);
		chk->input(closed_animation_time);
		chk->input(open_animation_time);
		chk->input(topspeed1);
		chk->input(topspeed2);
		chk->input(intro_date);
		chk->input(retire_date);
	}
};

#endif
