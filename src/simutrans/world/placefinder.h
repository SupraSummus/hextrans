/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef WORLD_PLACEFINDER_H
#define WORLD_PLACEFINDER_H


#include "../dataobj/koord.h"
#include "pos_list.h"
class karte_t;
class building_desc_t;

class placefinder_t {
protected:
	karte_t *welt;
	footprint_t fp; ///< the footprint being placed
	sint16 max_radius;

	/// Whether the footprint fits with its origin at @p pos.
	virtual bool is_area_ok(koord pos, climate_bits cl) const;

	/// Whether the tile at offset @p d of the footprint at @p pos is suitable.
	virtual bool is_tile_ok(koord pos, koord d, climate_bits cl) const;

	/// Whether offset @p d is on the edge of the footprint.
	bool is_boundary_tile(koord d) const;

	placefinder_t(karte_t *welt, sint16 _max_radius = - 1) : welt(welt), max_radius(_max_radius) {}
	virtual ~placefinder_t() {}

	/// The nearest place for any of the @p n footprints, taken in turn, and in
	/// @p which the footprint it is for.
	koord find_place(koord start, const footprint_t *footprints, uint8 n, climate_bits cl, uint8 *which);
public:
	/// The origin of a place for @p footprint near @p start, or koord::invalid.
	koord find_place(koord start, const footprint_t &footprint, climate_bits cl)
	{
		return find_place(start, &footprint, 1, cl, NULL);
	}

	/// The origin of a place for @p desc near @p start in any of its
	/// footprints (building_desc_t::get_footprint_layouts), and the layout.
	koord find_place(koord start, const building_desc_t *desc, climate_bits cl, uint8 *layout);

	/// Whether @p footprint fits with its origin at @p pos.
	bool is_place_ok(koord pos, const footprint_t &footprint, climate_bits cl)
	{
		fp = footprint;
		return is_area_ok(pos, cl);
	}
};

#endif
