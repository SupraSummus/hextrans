/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef WORLD_BUILDING_PLACEFINDER_H
#define WORLD_BUILDING_PLACEFINDER_H


#include "placefinder.h"
#include "simworld.h"

/**
 * building_placefinder_t:
 *
 * Search a free site for building using function find_place().
 */
class building_placefinder_t : public placefinder_t {
public:
	building_placefinder_t(karte_t *welt, sint16 radius = -1) : placefinder_t(welt, radius) {}

	bool is_area_ok(koord pos, climate_bits cl) const OVERRIDE {
		return welt->footprint_is_free(pos, fp, cl);
	}
};

#endif
