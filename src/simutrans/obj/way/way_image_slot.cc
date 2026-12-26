/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "way_image_slot.h"

#include "../../descriptor/way_desc.h"
#include "../../descriptor/way_obj_desc.h"
#include "../../descriptor/way_image_keys.h"
#include "../../ground/grund.h"
#include "../../utils/cbuffer.h"
#include "../gebaeude.h"


way_image_slot_t way_image_slot_t::for_way(const grund_t* gr, ribi_t::ribi ribi, bool snow)
{
	// a terminal stop faces the way's one exit, a through stop both ends of its axis or bend
	if (const gebaeude_t* stop = gr->find<gebaeude_t>()) {
		ribi |= stop->get_facing();
	}
	const slope_t::type hang = gr->get_weg_hang();
	if (hang == slope_t::flat || slope_allows_flat_way_chord(hang, ribi)) {
		return for_flat(ribi, snow);
	}
	const slope_t::type img_slope = axis_slope_for_image(hang, ribi);
	// Single-bit ribi on the slope's ramp axis -> half-slope stub.
	// The way occupies the half of the tile nearest its terminus edge;
	// the sprite covers just that half so the surface is visibly
	// "track ends on slope" instead of a full-axis crossing.  Selecting
	// by edge height (vs. min / max corner of the slope) admits both
	// narrow / wide (delta 1) and double (delta 2) ramps uniformly.
	// Engine intent is pakset-independent: a pak missing half art
	// renders blank for these stubs, the same way a missing flat
	// ribi cell does, until the pakset ships matching sprites.
	if (ribi_t::is_single(ribi) && slope_t::is_axis_ramp(img_slope)) {
		const sint8 edge_h = slope_level_edge_h(hang, ribi);
		if (edge_h >= 0) {
			return for_slope_half(img_slope, edge_h == (sint8)slope_t::max_diff(img_slope), snow);
		}
	}
	return for_slope(img_slope, snow);
}


image_id way_image_slot_t::resolve(const way_desc_t* desc, bool front) const
{
	if (kind_ == kind_t::none || desc == NULL) {
		return IMG_EMPTY;
	}
	switch (kind_) {
		case kind_t::flat:       return desc->get_image_id           ((ribi_t::ribi)(uint8)key_, snow_, front);
		case kind_t::slope:      return desc->get_slope_image_id     ((slope_t::type)     key_, snow_, front);
		case kind_t::slope_half: return desc->get_slope_half_image_id((slope_t::type)     key_, high_half_, snow_, front);
		case kind_t::none:       break;
	}
	return IMG_EMPTY;
}


// Way objects have no seasons, so the snow bit is not theirs.
image_id way_image_slot_t::resolve(const way_obj_desc_t* desc, bool front) const
{
	if (desc == NULL) {
		return IMG_EMPTY;
	}
	switch (kind_) {
		case kind_t::flat:       return desc->get_image_id           ((ribi_t::ribi)(uint8)key_, front);
		case kind_t::slope:      return desc->get_slope_image_id     ((slope_t::type)     key_, front);
		case kind_t::slope_half: return desc->get_slope_half_image_id((slope_t::type)     key_, high_half_, front);
		case kind_t::none:       break;
	}
	return IMG_EMPTY;
}


// Label format mirrors the .dat slot keys exactly: `image[<ribi_key>]`
// for the flat table, `imageup[<slope_key>]` for the slope table.
// Snow rows get `@snow`.  Slope values that fall outside the 18-slot
// table (transient mid-terraform shapes) are spelled with `raw_<int>`
// inside the brackets so they remain distinguishable instead of
// collapsing to a generic "other".
void way_image_slot_t::to_label(cbuffer_t& buf) const
{
	switch (kind_) {
		case kind_t::none:
			buf.append("none");
			return;
		case kind_t::flat:
			buf.printf("image[%s]", way_image_keys::ribi_key((uint8)key_).c_str());
			break;
		case kind_t::slope: {
			const slope_t::type sl = (slope_t::type)key_;
			if (const char* k = way_image_keys::slope_key(sl)) {
				buf.printf("imageup[%s]", k);
			}
			else {
				buf.printf("imageup[raw_%d]", (int)sl);
			}
			break;
		}
		case kind_t::slope_half: {
			const slope_t::type sl = (slope_t::type)key_;
			const int slot = way_image_keys::slope_half_slot(sl, high_half_);
			if (slot >= 0) {
				buf.printf("imageup[%s]", way_image_keys::slope_slot_keys[slot]);
			}
			else {
				buf.printf("imageup[raw_%d_%s]", (int)sl, high_half_ ? "high_half" : "low_half");
			}
			break;
		}
	}
	if (snow_) buf.append("@snow");
}
