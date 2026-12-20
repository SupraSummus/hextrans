/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "../simconst.h"

#include "../descriptor/ground_desc.h"
#include "../dataobj/loadsave.h"
#include "../descriptor/building_desc.h"
#include "../obj/gebaeude.h"
#include "../world/simworld.h"

#include "grund.h"
#include "fundament.h"


fundament_t::fundament_t(loadsave_t *file, koord pos) :
	grund_t(koord3d(pos,0))
{
	rdwr(file);
	slope = slope_t::flat;
}


fundament_t::fundament_t(koord3d pos, slope_t::type hang) :
	grund_t(pos)
{
	set_image( IMG_EMPTY );
	if(hang != slope_t::flat) {
		pos = get_pos();
		pos.z += slope_t::max_diff(hang);
		set_pos( pos );
	}
	slope = slope_t::flat;
}


// The ground as drawn, from the vertex grid and the building on it.
// Worked out on each call, not kept, so the tiles beside,
// which read it while their images are calculated, never see it stale.
static slope_t::type shown_ground(const fundament_t *gr, sint8 &height)
{
	const gebaeude_t *gb = gr->find<gebaeude_t>();
	const uint8 free_corners = gb ? gb->get_tile()->get_free_corners() : 0;
	const sint8 floor = gr->get_hoehe();
	sint8 h[hex_corner_t::count];
	for(  uint8 c = 0;  c < hex_corner_t::count;  c++  ) {
		h[c] = floor;
		if(  (free_corners >> c) & 1  ) {
			const sint8 ground = world()->lookup_hgt_nocheck(gr->get_pos().get_2d(), (hex_corner_t::type)c);
			h[c] = max((sint8)(floor - 1), min(ground, (sint8)(floor + 1)));
		}
	}
	return slope_t::from_corners(h, height);
}


sint8 fundament_t::get_shown_height() const
{
	sint8 height;
	shown_ground(this, height);
	return height;
}


slope_t::type fundament_t::get_shown_slope() const
{
	sint8 height;
	return shown_ground(this, height);
}


void fundament_t::calc_image_internal(const bool calc_only_snowline_change)
{
	set_image( ground_desc_t::get_ground_tile(this) );

	if(  !calc_only_snowline_change  ) {
		grund_t::calc_back_image( get_disp_shown_height(), get_disp_slope() );
	}
}
