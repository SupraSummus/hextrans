/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_BRIDGE_DESC_H
#define DESCRIPTOR_BRIDGE_DESC_H


#include "skin_desc.h"
#include "image_list.h"
#include "text_desc.h"
#include "../simtypes.h"
#include "../display/simimg.h"

#include "../dataobj/ribi.h"

class tool_t;
class checksum_t;


/*
 *  BEWARE: non-standard node structure!
 *  0   Foreground-images
 *  1   Background-images
 *  2   Cursor/Icon
 *  3   Foreground-images - snow
 *  4   Background-images - snow
 */
class bridge_desc_t : public obj_desc_transport_infrastructure_t {
	friend class bridge_reader_t;

private:
	uint8  pillars_every      = 0;     // =0 off
	bool   pillars_asymmetric = false; // =0 off else leave one off for north/west slopes
	uint32 offset = 0;                 // flag, because old bridges had their name/copyright at the wrong position

	uint8 max_length = 0;        // =0 off, else maximum length
	uint8 max_height = 0;        // =0 off, else maximum length

	sint8 number_of_seasons = 0; // 0 = no seasons
	bool  clip_below;  // default is true

public:
	/*
	 * Numbering of all image pieces, see get_ribi.  Each has a
	 * single-height (`...`) and a double-height (`...2`) variant; the
	 * latter is optional.
	 *
	 * The background is drawn before the vehicles on the tile, the
	 * foreground after them: it holds what is nearer the camera than a
	 * vehicle, beside it or over it (`Emit` in the pakset's
	 * tools/threed/bridge.py).
	 */
	enum img_t {
		NS_Segment, NE_SW_Segment, NW_SE_Segment,
		N_Start, S_Start, NE_Start, SE_Start, SW_Start, NW_Start,
		N_Ramp,  S_Ramp,  NE_Ramp,  SE_Ramp,  SW_Ramp,  NW_Ramp,
		NS_Pillar, NE_SW_Pillar, NW_SE_Pillar,

		NS_Segment2, NE_SW_Segment2, NW_SE_Segment2,
		N_Start2, S_Start2, NE_Start2, SE_Start2, SW_Start2, NW_Start2,
		N_Ramp2,  S_Ramp2,  NE_Ramp2,  SE_Ramp2,  SW_Ramp2,  NW_Ramp2,
		NS_Pillar2, NE_SW_Pillar2, NW_SE_Pillar2,

		img_t_count
	};

	/*
	 * Single-height fallback for any img_t, for descs that lack the
	 * double-height set.  The 18 `*2` entries follow the 18 single
	 * ones, so subtracting `NS_Segment2` maps a double index onto its
	 * single-height twin; single ids pass through unchanged.
	 */
	static img_t single_height_of(img_t img)
	{
		return img < NS_Segment2 ? img : (img_t)(img - NS_Segment2);
	}

	/// The first image of the kind of @p img (segment, start, ramp or
	/// pillar) at its height.
	static img_t first_of_kind(img_t img)
	{
		const img_t i = single_height_of(img);
		return (img_t)(img - i + (i < N_Start ? NS_Segment : i < N_Ramp ? N_Start : i < NS_Pillar ? N_Ramp : NS_Pillar));
	}

	/*
	 * What @p img stands for: the axis of a segment or pillar, the edge
	 * of a start or ramp.  The order is fixed by the saved images of
	 * existing bridges.  The lookups below and the keys of
	 * `bridge_writer.cc` all go through this.
	 */
	static ribi_t::ribi get_ribi(img_t img)
	{
		static const ribi_t::ribi axes[3] = {
			ribi_t::north | ribi_t::south,
			ribi_t::northeast | ribi_t::southwest,
			ribi_t::northwest | ribi_t::southeast
		};
		static const ribi_t::ribi edges[6] = {
			ribi_t::north, ribi_t::south, ribi_t::northeast,
			ribi_t::southeast, ribi_t::southwest, ribi_t::northwest
		};
		const img_t first = single_height_of( first_of_kind(img) );
		const int i = single_height_of(img) - first;
		return first == N_Start  ||  first == N_Ramp ? edges[i] : axes[i];
	}

	/// The image of the kind starting at @p first that stands for @p ribi,
	/// or img_t_count if there is none.
	static img_t find(img_t first, ribi_t::ribi ribi)
	{
		for(  int i = first;  i < img_t_count  &&  first_of_kind((img_t)i) == first;  i++  ) {
			if(  get_ribi((img_t)i) == ribi  ) {
				return (img_t)i;
			}
		}
		return img_t_count;
	}

	/// The image after one 60° map rotation step: same kind and height,
	/// the axis or edge turned.
	static img_t rotate60(img_t img)
	{
		return find( first_of_kind(img), ribi_t::rotate60(get_ribi(img)) );
	}

	/*
	 * Name and Copyright used to be saved only with the Cursor
	 */
	const char *get_name() const { return get_cursor()->get_name(); }
	const char *get_copyright() const { return get_cursor()->get_copyright(); }

	skin_desc_t const* get_cursor() const { return get_child<skin_desc_t>(2 + offset); }

	image_id get_background(img_t img, uint8 season) const {
		const image_t *image = NULL;
		if(season && number_of_seasons == 1) {
			if (const image_list_t* il = get_optional_child<image_list_t>(3 + offset)) {
				image = il->get_image(img);
			}
		}
		if(image == NULL) {
			if (const image_list_t* il = get_optional_child<image_list_t>(0 + offset)) {
				image = il->get_image(img);
			}
		}
		return image != NULL ? image->get_id() : IMG_EMPTY;
	}

	image_id get_foreground(img_t img, uint8 season) const {
		const image_t *image = NULL;
		if(season && number_of_seasons == 1) {
			if (const image_list_t* il = get_optional_child<image_list_t>(4 + offset)) {
				image = il->get_image(img);
			}
		}
		if(image == NULL) {
			if (const image_list_t* il = get_optional_child<image_list_t>(1 + offset)) {
				image = il->get_image(img);
			}
		}
		return image != NULL ? image->get_id() : IMG_EMPTY;
	}

	bool is_clip_below() const { return clip_below; }

	img_t get_straight(ribi_t::ribi ribi, uint8 height) const;
	img_t get_start(slope_t::type slope) const;
	img_t get_ramp(slope_t::type slope) const;
	static img_t get_pillar(ribi_t::ribi ribi);

	/**
	 * @return true if this bridge can raise two level from flat terrain
	 */
	bool has_double_ramp() const;

	/**
	 * @return true if this bridge can start or end on a double slope
	 */
	bool has_double_start() const;

	img_t get_end(slope_t::type test_slope, slope_t::type ground_slope, slope_t::type way_slope) const;

	/**
	 * There is no way to distinguish between train bridge and tram bridge.
	 * However there are no real tram bridges possible in the game.
	 */
	waytype_t get_finance_waytype() const { return get_waytype(); }

	/**
	 * Distance of pillars (=0 for no pillars)
	 */
	uint8  get_pillar() const { return pillars_every; }

	/**
	 * skips lowest pillar on south/west slopes?
	 */
	bool  has_pillar_asymmetric() const { return pillars_asymmetric; }

	/**
	 * maximum bridge span (=0 for infinite)
	 */
	uint8  get_max_length() const { return max_length; }

	/**
	 * maximum bridge height (=0 for infinite)
	 */
	uint8  get_max_height() const { return max_height; }

	void calc_checksum(checksum_t *chk) const;
};

#endif
