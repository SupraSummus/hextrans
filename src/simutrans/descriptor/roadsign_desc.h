/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_ROADSIGN_DESC_H
#define DESCRIPTOR_ROADSIGN_DESC_H


#include "obj_base_desc.h"
#include "image_list.h"
#include "skin_desc.h"
#include "../dataobj/ribi.h"
#include "way_image_keys.h"
#include "../simtypes.h"
#include "../network/checksum.h"


/**
 * Road signs
 *
 * Child nodes:
 *  0   Name
 *  1   Copyright
 *  2   Image list
 *  3   Cursor and icon
 *  4.. Optional image lists, see list_t
 */
class roadsign_desc_t : public obj_desc_transport_infrastructure_t {
	friend class roadsign_reader_t;

private:
	uint16 flags;

	sint8 offset_left; // default 14

	uint16 min_speed; // 0 = no min speed

public:
	/// the optional image lists behind the cursor child
	enum list_t {
		LIST_FRONT,       ///< drawn before the vehicles, see get_front_image_id
		LIST_LEFT,        ///< drive-on-left: with it, this and the next replace the image list and the front list as a whole
		LIST_LEFT_FRONT,
		LIST_LIGHT,       ///< a traffic light's, see get_light_image_id
		LIST_LIGHT_LEFT,  ///< drive-on-left light list
		LISTS
	};

private:
	// child of each optional list, 0 for none; set from the node version and
	// the number of children when loading, so not part of the checksum
	uint8 list_child[LISTS] = {};

	// node versions up to 6 have the square grid's four directions per state,
	// see place()
	bool square = false;

	// places of an edge, one per lean; before node version 8 only the straight one
	uint8 leans = 3;

public:
	enum types {
		NONE                  = 0,
		ONE_WAY               = 1U << 0,
		CHOOSE_SIGN           = 1U << 1,
		PRIVATE_ROAD          = 1U << 2,
		SIGN_SIGNAL           = 1U << 3,
		SIGN_PRE_SIGNAL       = 1U << 4,
		ONLY_BACKIMAGE        = 1U << 5,
		SIGN_LONGBLOCK_SIGNAL = 1U << 6,
		END_OF_CHOOSE_AREA    = 1U << 7,
		SIGN_PRIORITY_SIGNAL  = 1U << 8
	};

	/// image @p index of the image list, by its raw position
	image_id get_image_id(uint16 index) const
	{
		image_t const* const image = get_child<image_list_t>(2)->get_image(index);
		return image != NULL ? image->get_id() : IMG_EMPTY;
	}

	/**
	 * How far clockwise, in steps of 30 degrees, a way with the edges @p way
	 * heads off the axis of its single edge @p dir where it leaves over it:
	 * -1 on a bend that turns clockwise to the edge, 1 on a counter-clockwise
	 * one. A sharp bend is drawn with the same line at the edge as a wide one.
	 */
	static sint8 get_lean(ribi_t::ribi dir, ribi_t::ribi way)
	{
		if(  !ribi_t::is_bend(way)  ) {
			return 0;
		}
		const ribi_t::ribi next = ribi_t::rotate60(dir);
		return way & (next | ribi_t::rotate60(next)) ? -1 : 1;
	}

	/*
	 * The image list has a row of places for every state: the six edges a
	 * sign can face, in ribi bit order, each with its three leans, or for a
	 * private way sign the three axes its gate can close, in
	 * way_image_keys::axis_index order. The front and drive-on-left lists
	 * repeat that layout.
	 *
	 * Node versions up to 6 have the square grid's four directions, or a
	 * gate's two axes, instead; see place().
	 */
	uint8 get_places() const
	{
		if(  is_private_way()  ) {
			return square ? 2 : 3;
		}
		return square ? 4 : 6*leans;
	}

	uint16 get_states() const { return get_count() / get_places(); }

private:
	/// the place of the single edge @p dir with @p lean, or of the straight axis @p dir, in a row
	uint8 place(ribi_t::ribi dir, sint8 lean) const
	{
		if(  is_private_way()  ) {
			// SE-NW as W-E, S-N and SW-NE as N-S
			static const uint8 square_axis[3] = { 1, 0, 0 };
			const int axis = way_image_keys::axis_index( dir );
			return square ? square_axis[axis] : axis;
		}
		// SE, S, SW, NW, N and NE as E, S, S, W, N and N
		static const uint8 square_edge[6] = { 3, 1, 1, 2, 0, 0 };
		uint8 edge = 0;
		while(  edge < 5  &&  !((dir >> edge) & 1)  ) {
			edge++;
		}
		if(  square  ) {
			return square_edge[edge];
		}
		return leans == 1 ? edge : leans*edge + 1 + lean;
	}

	/// a gap in front of a later list is written as an empty one
	bool has_list(list_t list) const
	{
		return list_child[list]  &&  get_child<image_list_t>(list_child[list])->get_count() > 0;
	}

	// one image of one optional list, or IMG_EMPTY when the list or the image is missing
	image_id list_image(list_t list, uint16 index) const
	{
		return has_list(list) ? get_child<image_list_t>(list_child[list])->get_image_id(index) : IMG_EMPTY;
	}

	list_t front_list(bool left) const { return left  &&  has_left_images() ? LIST_LEFT_FRONT : LIST_FRONT; }

public:
	bool has_left_images() const { return has_list(LIST_LEFT); }

	/// image of the single edge @p dir with @p lean, or of the axis @p dir, in @p state
	image_id get_image_id(uint16 state, ribi_t::ribi dir, sint8 lean, bool left) const
	{
		const uint16 index = state * get_places() + place( dir, lean );
		return left  &&  has_left_images() ? list_image( LIST_LEFT, index ) : get_image_id( index );
	}

	/// as get_image_id, for the front list: when a pak provides it, the image list is drawn behind the vehicles and this one before them
	image_id get_front_image_id(uint16 state, ribi_t::ribi dir, sint8 lean, bool left) const
	{
		return list_image( front_list(left), state * get_places() + place( dir, lean ) );
	}

	bool has_front_images(bool left) const { return has_list( front_list(left) ); }

	/// a traffic light goes through 0 N-S, 1 NW-SE and 2 NE-SW green, then the same three yellow
	enum { LIGHT_STATES = 6, LIGHT_SLOTS = ribi_t::all + 1 };

	/**
	 * A traffic light stands on a junction and is drawn as two images: the
	 * arms in ribi_t::lower_half before the vehicles, those in
	 * ribi_t::upper_half behind them. An image shows the arms of its half
	 * that the junction has, in the colours of the state, so the light list
	 * is keyed by ribi as the images of a way are: LIGHT_SLOTS for every
	 * state, of which only the sets within one half have an image.
	 *
	 * A light of a node version up to 6 has square-grid art in the image
	 * list instead, which roadsign_t::calc_image folds the hex junction onto.
	 */
	image_id get_light_image_id(uint8 state, ribi_t::ribi half_arms, bool left) const
	{
		return list_image( left  &&  has_list(LIST_LIGHT_LEFT) ? LIST_LIGHT_LEFT : LIST_LIGHT, LIGHT_SLOTS*state + half_arms );
	}

	bool has_light_images() const { return has_list(LIST_LIGHT); }

	uint16 get_count() const { return get_child<image_list_t>(2)->get_count(); }

	skin_desc_t const* get_cursor() const { return get_child<skin_desc_t>(3); }

	uint16 get_min_speed() const { return min_speed; }

	bool is_single_way() const { return (flags & ONE_WAY) != 0; }

	bool is_private_way() const { return (flags & PRIVATE_ROAD) != 0; }

	bool is_choose_sign() const { return (flags & CHOOSE_SIGN) != 0; }

	//  return true for signal
	bool is_simple_signal() const { return (flags & (
		SIGN_SIGNAL |
		SIGN_PRE_SIGNAL |
		SIGN_PRIORITY_SIGNAL |
		SIGN_LONGBLOCK_SIGNAL |
		CHOOSE_SIGN)) == SIGN_SIGNAL; }

	//  return true for presignal
	bool is_pre_signal() const { return (flags & SIGN_PRE_SIGNAL) != 0; }

	//  return true for priority signal
	bool is_priority_signal() const { return (flags & SIGN_PRIORITY_SIGNAL) != 0; }

	//  return true for single track section signal
	bool is_longblock_signal() const { return (flags & SIGN_LONGBLOCK_SIGNAL) != 0; }

	bool is_end_choose_signal() const { return (flags & END_OF_CHOOSE_AREA) != 0; }

	bool is_signal_type() const
	{
		return (flags&(
				SIGN_SIGNAL |
				SIGN_PRE_SIGNAL |
				SIGN_PRIORITY_SIGNAL |
				SIGN_LONGBLOCK_SIGNAL)
			) != 0;
	}

	//  return true for a traffic light
	bool is_traffic_light() const { return !is_signal_type()  &&  (has_light_images()  ||  (square  &&  get_count() > 4)); }

	uint16 get_flags() const { return flags; }

	sint8 get_offset_left() const { return offset_left; }

	void calc_checksum(checksum_t *chk) const
	{
		obj_desc_transport_infrastructure_t::calc_checksum(chk);
		chk->input(flags);
		chk->input(min_speed);
	}
};

ENUM_BITSET(roadsign_desc_t::types)

#endif
