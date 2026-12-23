/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_TUNNEL_DESC_H
#define DESCRIPTOR_TUNNEL_DESC_H


#include "../dataobj/ribi.h"
#include "../display/simimg.h"
#include "../simtypes.h"
#include "obj_base_desc.h"
#include "skin_desc.h"
#include "image_array.h"
#include "way_desc.h"

/*
 * node structure:
 *  0   Name
 *  1   Copyright
 *  2   Image-list Background
 *  3   Image-list Foreground
 *  4   cursor(image 0) and icon (image 1)
 *[ 5   Image-list Background - snow ] (if present)
 *[ 6   Image-list Foreground - snow ] (if present)
 *[ 7 (or 5 if no snow image) underground way ] (if present)
 */
class tunnel_desc_t : public obj_desc_transport_infrastructure_t {
	friend class tunnel_reader_t;
	friend class tunnel_builder_t; // to convert the old tunnels to new ones

private:
	/// The portal image of @p slope, 0..5 (see get_edge), or -1 if no
	/// portal can be cut into it.
	static int slope_index(slope_t::type slope);

	/* number of seasons (0 = none, 1 = no snow/snow
	 */
	sint8 number_of_seasons;

	/* has underground way image ? ( 0 = no, 1 = yes ) [way parameter]
	 */
	uint8 has_way;

	/* Has broad portals?
	 */
	uint8 broad_portals;

public:
	/*
	 * The edge portal image @p i is cut through: the low edge of its
	 * slope, as bridge starts are named.  Upstream named the high edge,
	 * so a square-era pak draws its portals turned.  The order is the
	 * layout of compiled paks; `tunnel_writer.cc` keys the images by it.
	 */
	static ribi_t::ribi get_edge(uint8 i)
	{
		static const ribi_t::ribi edges[6] = {
			ribi_t::north, ribi_t::south, ribi_t::northeast,
			ribi_t::southeast, ribi_t::southwest, ribi_t::northwest
		};
		return edges[i];
	}

	const image_t *get_background(slope_t::type slope, uint8 season, uint8 type ) const
	{
		const uint8 n = season && number_of_seasons == 1 ? 5 : 2;
		return get_child<image_list_t>(n)->get_image(slope_index(slope) + 6 * type);
	}

	image_id get_background_id(slope_t::type slope, uint8 season, uint8 type ) const
	{
		const image_t *desc = get_background(slope, season, type );
		return desc != NULL ? desc->get_id() : IMG_EMPTY;
	}

	const image_t *get_foreground(slope_t::type slope, uint8 season, uint8 type ) const
	{
		const uint8 n = season && number_of_seasons == 1 ? 6 : 3;
		return get_child<image_list_t>(n)->get_image(slope_index(slope) + 6 * type);
	}

	image_id get_foreground_id(slope_t::type slope, uint8 season, uint8 type) const
	{
		const image_t *desc = get_foreground(slope, season, type );
		return desc != NULL ? desc->get_id() :IMG_EMPTY;
	}

	skin_desc_t const* get_cursor() const { return get_child<skin_desc_t>(4); }

	waytype_t get_finance_waytype() const;

	const way_desc_t *get_way_desc() const
	{
		if(has_way) {
			return get_optional_child<way_desc_t>(5 + number_of_seasons * 2);
		}
		return NULL;
	}

	bool has_broad_portals() const { return (broad_portals != 0); }
};

#endif
