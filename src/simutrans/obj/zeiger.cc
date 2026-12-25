/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

/** @file zeiger.cc object to mark tiles */

#include <stdio.h>

#include "../world/simworld.h"
#include "simobj.h"
#include "../simhalt.h"
#include "../ground/grund.h"
#include "../dataobj/environment.h"
#include "../display/simgraph.h"
#include "../display/viewport.h"
#include "zeiger.h"

zeiger_t::zeiger_t(loadsave_t *file) : obj_no_info_t(), area(koord(0,0))
{
	image = IMG_EMPTY;
	foreground_image = IMG_EMPTY;
	offset = koord(0,0);
	hex_radius = -1;
	image_offset = koord(0,0);
	rdwr(file);
}


zeiger_t::zeiger_t(koord3d pos, player_t *player) :
	obj_no_info_t(pos),
	area(koord(0,0))
{
	set_owner( player );
	image = IMG_EMPTY;
	foreground_image = IMG_EMPTY;
	offset = koord(0,0);
	hex_radius = -1;
	image_offset = koord(0,0);
}


void zeiger_t::mark_at( koord3d pos, bool marking ) const
{
	welt->mark_area( pos - offset, area, marking );
	if(  hex_radius >= 0  ) {
		welt->mark_area_hex( pos, hex_radius, marking );
	}
}


scr_coord zeiger_t::get_screen_pos() const
{
	return welt->get_viewport()->get_screen_coord( get_pos(), koord( get_xoff(), get_yoff() ) + image_offset );
}


void zeiger_t::mark_dirty( image_id img ) const
{
	if(  img != IMG_EMPTY  ) {
		// obj_t::display adds the object offsets to get_screen_pos() once more
		const int rw = gfx->get_current_tile_raster_width();
		const scr_coord p = get_screen_pos();
		gfx->mark_img_dirty( img, p.x + tile_raster_scale_x( get_xoff(), rw ), p.y + tile_raster_scale_y( get_yoff(), rw ) );
	}
}


/**
 * We want to be able to highlight the current tile.
 * Unmarks area around old and marks area around new position.
 * Use this routine to change position.
 */
void zeiger_t::change_pos(koord3d k, koord new_image_offset)
{
	if(  k != get_pos()  ||  new_image_offset != image_offset  ) {
		// remove from old position
		// and clear mark
		grund_t *gr = welt->lookup( get_pos() );
		if(gr==NULL) {
			gr = welt->lookup_kartenboden( get_pos().get_2d() );
		}
		if(gr) {
			if(  gr->get_halt().is_bound()  ) {
				gr->get_halt()->mark_unmark_coverage( false );
			}
			mark_at( get_pos(), false );
		}
		if(  !welt->is_within_limits(get_pos().get_2d())  ||  welt->is_front_edge(get_pos().get_2d())  ) {
			// the raise and lower tool actually can go to size!
			welt->set_background_dirty();
			// this removes crap form large cursors overlapping into the nirvana
		}
		mark_dirty( image );
		mark_dirty( foreground_image );
		set_flag( obj_t::dirty );

		obj_t::set_pos( k );
		image_offset = new_image_offset;
		if(  get_yoff() == Z_PLAN  ) {
			gr = welt->lookup( k );
			if(  gr == NULL  ) {
				gr = welt->lookup_kartenboden( k.get_2d() );
			}
			if(gr) {
				if(  gr->get_halt().is_bound()  &&  env_t::station_coverage_show  ) {
					gr->get_halt()->mark_unmark_coverage( true );
				}
				mark_at( k, true );
			}
		}
	}
}


void zeiger_t::set_image( image_id b )
{
	// mark dirty
	mark_dirty( image );
	mark_dirty( b );
	image = b;
}


void zeiger_t::set_foreground_image( image_id b )
{
	// mark dirty
	mark_dirty( foreground_image );
	mark_dirty( b );
	foreground_image = b;
}


void zeiger_t::set_area(const footprint_t &new_area, bool center, koord new_offset, sint16 new_hex_radius)
{
	if (center) {
		new_offset = new_area.at((sint16)(new_area.size.x/2), (sint16)(new_area.size.y/2));
	}

	if(new_area==area  &&  new_offset==offset  &&  new_hex_radius==hex_radius) {
		return;
	}
	mark_at( get_pos(), false );
	area = new_area;
	offset = new_offset;
	hex_radius = new_hex_radius;
	mark_at( get_pos(), true );
}

bool zeiger_t::has_managed_lifecycle() const {
	return true;
}
