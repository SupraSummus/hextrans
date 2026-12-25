/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include <stdio.h>

#include "simworld.h"
#include "../simintr.h"
#include "../simtypes.h"
#include "placefinder.h"
#include "../descriptor/building_desc.h"

/*
 * Checks if all tiles are suitable for the building to be built
 */
bool placefinder_t::is_area_ok(koord pos, climate_bits cl) const
{
	if(!welt->is_within_limits(pos)) {
		return false;
	}
	for(koord d : fp) {
		if(!is_tile_ok(pos, d, cl)) {
			return false;
		}
	}
	return true;
}

/*
 * Checks if the tile is suitable for building, used by is_area_ok()
 * This function is replaced for building types that require rules
 */
bool placefinder_t::is_tile_ok(koord /*pos*/, koord /*d*/, climate_bits /*cl*/) const
{
	return true;
}

koord placefinder_t::find_place(koord start, const footprint_t *footprints, uint8 n, climate_bits cl, uint8 *which)
{
	// without a limit the disc has to reach the far acute corner of the map from any start
	sint16 radius = max_radius > 0 ? max_radius : (sint16)min(16000, welt->get_size().x + welt->get_size().y);

	// each list starts with the places that contain start
	pos_list_wh_t *lists[6];
	assert(n <= lengthof(lists));
	for(uint8 i = 0; i < n; i++) {
		lists[i] = new pos_list_wh_t(radius, footprints[i]);
	}
	koord found = koord::invalid;
	for(bool more = true;  more  &&  found == koord::invalid;  ) {
		for(uint8 i = 0;  i < n  &&  found == koord::invalid;  i++) {
			koord rel;
			if(!lists[i]->get_next_pos(rel)) {
				more = false;
				break;
			}
			fp = footprints[i];
			if(is_area_ok(start + rel, cl)) {
				found = start + rel;
				if(which) {
					*which = i;
				}
			}
		}
		INT_CHECK("simcity 1313");
	}
	for(uint8 i = 0; i < n; i++) {
		delete lists[i];
	}
	return found;
}


koord placefinder_t::find_place(koord start, const building_desc_t *desc, climate_bits cl, uint8 *layout)
{
	uint8 first[6];
	footprint_t footprints[6];
	const uint8 n = desc->get_footprint_layouts(first);
	for(uint8 i = 0; i < n; i++) {
		// the pakset offers its layouts for the map as it was at rotation 0
		first[i] = desc->get_turned_layout(first[i], welt->get_settings().get_rotation());
		footprints[i] = desc->get_footprint(first[i]);
	}
	uint8 which = 0;
	const koord found = find_place(start, footprints, n, cl, &which);
	*layout = first[which];
	return found;
}
