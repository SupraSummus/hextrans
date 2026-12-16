/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_WAY_OBJ_DESC_H
#define DESCRIPTOR_WAY_OBJ_DESC_H


#include "image_list.h"
#include "obj_base_desc.h"
#include "skin_desc.h"
#include "way_image_keys.h"
#include "../dataobj/ribi.h"
#include "../network/checksum.h"
#include "../simdebug.h"


class tool_t;
class checksum_t;

/**
 * Way objects type description (like overhead lines).
 *
 * Child nodes:
 *  0  Name
 *  1  Copyright
 *  2  Front images on flat ways, by 6-bit hex ribi
 *  3  Back images on flat ways, by 6-bit hex ribi
 *  4  Front images on ramps, in the 54 slots of way_image_keys
 *  5  Back images on ramps, in the 54 slots of way_image_keys
 *  6  Empty, where upstream kept front images on diagonals
 *  7  Empty, where upstream kept back images on diagonals
 *  8  Skin (cursor and icon)
 *
 * A node older than version 3 holds the square lists in children 2..7,
 * which are read in the hex slots and drawn for the wrong directions.
 */
class way_obj_desc_t : public obj_desc_transport_infrastructure_t {
	friend class way_obj_reader_t;

private:

	/**
	 * Type of the object, only overheadlines_wt is currently used.
	 */
	uint8 own_wtyp;

	image_id get_slope_list_image_id(int slot, bool front) const
	{
		return slot < 0 ? IMG_EMPTY : get_child<image_list_t>(front ? 4 : 5)->get_image_id((uint16)slot);
	}

public:

	bool is_overhead_line() const { return (waytype_t)own_wtyp == overheadlines_wt; }

	// The getters of way_desc_t without seasons; way objects are drawn
	// from the slot the way under them picks (way_image_slot_t).
	image_id get_image_id(ribi_t::ribi ribi, bool front) const
	{
		return get_child<image_list_t>(front ? 2 : 3)->get_image_id(ribi);
	}

	image_id get_slope_image_id(slope_t::type slope, bool front) const
	{
		return get_slope_list_image_id(way_image_keys::slope_slot(slope), front);
	}

	image_id get_slope_half_image_id(slope_t::type slope, bool high_half, bool front) const
	{
		return get_slope_list_image_id(way_image_keys::slope_half_slot(slope, high_half), front);
	}

	/**
	* Skin: cursor (index 0) and icon (index 1)
	*/
	skin_desc_t const* get_cursor() const { return get_child<skin_desc_t>(8); }


	void calc_checksum(checksum_t *chk) const
	{
		obj_desc_transport_infrastructure_t::calc_checksum(chk);
		chk->input(own_wtyp);
	}
};

#endif
