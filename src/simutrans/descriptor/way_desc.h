/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_WAY_DESC_H
#define DESCRIPTOR_WAY_DESC_H


#include "image_list.h"
#include "obj_base_desc.h"
#include "skin_desc.h"
#include "way_image_keys.h"
#include "../dataobj/ribi.h"

class checksum_t;
class tool_t;

/**
 * Way type description. Contains all needed values to describe a
 * way type in Simutrans.
 *
 * Child nodes:
 *  0   Name
 *  1   Copyright
 *  2   Images for flat ways (indexed by ribi)
 *  3   Images for slopes
 *  4   Powerline images by axis (way_image_keys::axis_slot)
 *  5   Skin (cursor and icon)
 * if number_of_seasons == 0  (no winter images)
 *  6-8  front images of image lists 2-4
 * else
 *  6-8  winter images of image lists 2-4
 *  9-11 front images of image lists 2-4
 *  12-14 front winter images of image lists 2-4
 */
class way_desc_t : public obj_desc_transport_infrastructure_t {
	friend class way_reader_t;

private:

	/**
	 * Max weight
	 */
	uint32 max_weight;

	/**
	 * Way system type: i.e. for wtyp == track this
	 * can be used to select track system type (tramlike=7, elevated=1, ignore=255)
	 */
	uint8 styp;

	/* true, if a tile with this way should be always drawn as a thing
	*/
	uint8 draw_as_obj;

	/* number of seasons (0 = none, 1 = no snow/snow
	*/
	sint8 number_of_seasons;

	/// if true front_images lists exists as nodes
	bool front_image_lists : 1;
	bool front_images : 1;

	bool clip_below : 1; // only relevant for elevated ways

	// cached to not travese the list for each of those; hex has no
	// square diagonal or switch sprites, so the readers leave
	// diagonals, close_diagonals and switches false
	bool diagonals : 1;
	bool close_diagonals : 1;
	bool switches : 1;

	/// .dat opt-in for double-height slope builds.  Read by
	/// `way_reader_t` from version 9 nodes; older paks default false.
	bool double_slopes : 1;

	/**
	 * calculates index of image list for flat ways
	 * for winter and/or front images
	 * add +1 and +2 to get slope and powerline axis images, respectively
	 */
	uint16 image_list_base_index(bool snow, bool front) const
	{
		if (number_of_seasons == 0  ||  !snow) {
			if (front  &&  front_image_lists) {
				return (number_of_seasons == 0) ? 6 : 9;
			}
			else {
				return 2;
			}
		}
		else { // winter images
			if (front  &&  front_image_lists) {
				return 12;
			}
			else {
				return 6;
			}
		}
	}

	image_id get_river_fallback_image_id(const image_list_t *imglist, ribi_t::ribi ribi) const
	{
		// River paks are still square-art placeholders in practice:
		// the natural generator can build two-ended or bent hex ribis,
		// while the current pak128 river imagelist only has single-edge
		// slots.  Prefer the axis representative for straight river
		// runs, then any present single-edge sprite, so generated rivers
		// remain visible until real 64-slot river art lands.
		const ribi_t::ribi axis = ribi_t::straight_axis(ribi);
		if(  axis != ribi_t::none  ) {
			image_id image = imglist->get_image_id(axis);
			if(  image != IMG_EMPTY  ) {
				return image;
			}
			image = imglist->get_image_id(ribi_t::backward(axis));
			if(  image != IMG_EMPTY  ) {
				return image;
			}
		}

		for(  uint8 i = 0;  i < 6;  i++  ) {
			const ribi_t::ribi single = ribi_t::nesw[i];
			if(  (ribi & single) == 0  ) {
				continue;
			}
			const image_id image = imglist->get_image_id(single);
			if(  image != IMG_EMPTY  ) {
				return image;
			}
		}

		return imglist->get_image_id(ribi_t::none);
	}
public:

	/**
	* @return waytype used in finance stats (needed to distinguish \
	* between train track and tram track
	*/
	waytype_t get_finance_waytype() const;

	/**
	* returns the system type of this way (mostly used with rails)
	* @see systemtype_t
	*/
	systemtype_t get_styp() const { return (systemtype_t)styp; }

	bool is_tram() const { return wtyp == track_wt  &&  styp == type_tram; }

	bool is_clip_below() const { return clip_below; }

	/// Pakset imagelist is sized to `ribi_t::all + 1` slots, indexed
	/// by the full 6-bit hex ribi.  Missing slots return IMG_EMPTY
	/// and render blank.  3-way junctions reuse the same per-ribi
	/// slot as every other connectivity (the upstream extended
	/// 5-entry switch-image table didn't span the 20 hex three-way
	/// patterns and is gone).
	image_id get_image_id(ribi_t::ribi ribi, uint8 season, bool front = false) const
	{
		if (front  &&  !front_images) {
			return IMG_EMPTY;
		}
		const uint16 n = image_list_base_index(season, front);
		const image_list_t *imglist = get_child<image_list_t>(n);
		const image_id image = imglist->get_image_id(ribi);
		if(  image != IMG_EMPTY  ||  front  ||  wtyp != water_wt  ||  styp != type_river  ) {
			return image;
		}
		return get_river_fallback_image_id(imglist, ribi);
	}

	/// Slope-up sprite lookup.  Pakset imagelist holds 54 slots: first
	/// 18 are full-axis crossings (6 narrow, 6 wide, 6 double, each
	/// clockwise from north); next 18 are low-half stubs (way terminates
	/// on the slope's low edge, sprite covers only the half of the tile
	/// near that edge); last 18 are high-half stubs in the same order.
	/// Anything else (flat, all_up sentinels, non-buildable values)
	/// returns IMG_EMPTY.  Pre-half-slope paksets ship 12 or 18 entries;
	/// the extra slots fall through to image_list_t::get_image_id's
	/// out-of-range IMG_EMPTY return, same as a pak that ships the
	/// keys but leaves them blank.
	image_id get_slope_image_id(slope_t::type slope, uint8 season, bool front = false) const
	{
		if (front  &&  !front_images) {
			return IMG_EMPTY;
		}
		const uint16 n = image_list_base_index(season, front) + 1;
		uint16 nr;
		switch(slope) {
			case slope_t::north_narrow:     nr = 0;  break;
			case slope_t::northeast_narrow: nr = 1;  break;
			case slope_t::southeast_narrow: nr = 2;  break;
			case slope_t::south_narrow:     nr = 3;  break;
			case slope_t::southwest_narrow: nr = 4;  break;
			case slope_t::northwest_narrow: nr = 5;  break;
			case slope_t::north_wide:     nr = 6;  break;
			case slope_t::northeast_wide: nr = 7;  break;
			case slope_t::southeast_wide: nr = 8;  break;
			case slope_t::south_wide:     nr = 9;  break;
			case slope_t::southwest_wide: nr = 10; break;
			case slope_t::northwest_wide: nr = 11; break;
			case slope_t::north_double:     nr = 12; break;
			case slope_t::northeast_double: nr = 13; break;
			case slope_t::southeast_double: nr = 14; break;
			case slope_t::south_double:     nr = 15; break;
			case slope_t::southwest_double: nr = 16; break;
			case slope_t::northwest_double: nr = 17; break;
			default:
				return IMG_EMPTY;
		}
		return get_child<image_list_t>(n)->get_image_id(nr);
	}

	/// Half-slope sprite lookup.  When a way ends on an axis slope —
	/// single-bit ribi on the slope's ramp axis — the renderer picks
	/// this slot instead of the full crossing sprite.  @p high_half
	/// selects whether the stub sits on the slope's high or low edge.
	image_id get_slope_half_image_id(slope_t::type slope, bool high_half, uint8 season, bool front = false) const
	{
		if (front  &&  !front_images) {
			return IMG_EMPTY;
		}
		const int slot = way_image_keys::slope_half_slot(slope, high_half);
		if (slot < 0) {
			return IMG_EMPTY;
		}
		const uint16 n = image_list_base_index(season, front) + 1;
		return get_child<image_list_t>(n)->get_image_id((uint16)slot);
	}

	/// Powerline span on the axis of the straight @p axis, over a way
	/// or without a mast.
	image_id get_axis_image_id(ribi_t::ribi axis, bool crossing, uint8 season) const
	{
		const int slot = way_image_keys::axis_slot(axis, crossing);
		if (slot < 0) {
			return IMG_EMPTY;
		}
		const uint16 n = image_list_base_index(season, false) + 2;
		return get_child<image_list_t>(n)->get_image_id((uint16)slot);
	}

	/// Upstream diagonal and close-diagonal sprites (a square diagonal,
	/// whole or as two half-tile images).  Hex has no diagonals, so
	/// `close_diagonals` stays false and these are tripwires.
	image_id get_diagonal_image_id(ribi_t::ribi ribi, uint8 season, bool front = false) const;
	image_id get_close_diagonal_image_id(uint8 nr, uint8 season, bool front = false) const;

	/// True iff the .dat declares `has_double_slopes=1`.  Lets a way
	/// opt into double-height slope builds independently of which
	/// slope sprites the pakset shipped.  Stored on-disk from
	/// `way_desc` save version 9; older nodes default to `false`.
	bool has_double_slopes() const { return double_slopes; }

	// quick query functions; the square diagonal and switch sprite
	// families do not exist under hex, so these are always false
	bool has_diagonal_image() const { return diagonals; }
	bool has_close_diagonal_image() const { return close_diagonals; }
	bool has_switch_image() const {	return switches; }

	/* true, if this tile is to be drawn as a normal thing */
	bool is_draw_as_obj() const { return draw_as_obj; }

	/**
	* Skin: cursor (index 0) and icon (index 1)
	*/
	const skin_desc_t * get_cursor() const
	{
		return get_child<skin_desc_t>(5);
	}

	void calc_checksum(checksum_t *chk) const;
};

#endif
