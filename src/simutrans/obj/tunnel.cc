/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include <stdio.h>

#include "../world/simworld.h"
#include "simobj.h"
#include "../player/simplay.h"
#include "../ground/grund.h"
#include "../display/simimg.h"
#include "../builder/tunnelbauer.h"

#include "../dataobj/loadsave.h"
#include "../dataobj/translator.h"
#include "../dataobj/pakset_manager.h"

#include "../descriptor/tunnel_desc.h"

#include "leitung2.h"
#include "../builder/wegbauer.h"

#include "tunnel.h"

#ifdef MULTI_THREAD
#include "../utils/simthread.h"
static pthread_mutex_t tunnel_calc_image_mutex;
static recursive_mutex_maker_t tunnel_cim_maker(tunnel_calc_image_mutex);
#endif


tunnel_t::tunnel_t(loadsave_t* const file) : obj_no_info_t()
{
	desc = 0;
	rdwr(file);
	image = foreground_image = IMG_EMPTY;
}


tunnel_t::tunnel_t(koord3d pos, player_t *player, const tunnel_desc_t *desc) :
	obj_no_info_t(pos)
{
	assert(desc);
	this->desc = desc;
	set_owner( player );
	image = foreground_image = IMG_EMPTY;
}


waytype_t tunnel_t::get_waytype() const
{
	return desc ? desc->get_waytype() : invalid_wt;
}


/**
 * The edges over which the hillside of this portal goes on unbroken
 * to another portal of its type.
 */
ribi_t::ribi tunnel_t::get_joined_edges() const
{
	const grund_t *gr = welt->lookup(get_pos());
	ribi_t::ribi joined = ribi_t::none;
	for(  uint8 i = 0;  i < 6;  i++  ) {
		const grund_t *to = welt->lookup_kartenboden( get_pos().get_2d() + koord::neighbours[i] );
		const tunnel_t *tunnel = to ? to->find<tunnel_t>() : NULL;
		if(  tunnel  &&  tunnel->get_desc() == desc  &&  to->get_grund_hang() == gr->get_grund_hang()  ) {
			// edge i runs from corner a to b, which are a+4 and b+2 of the tile beyond
			const hex_corner_t::type a = (hex_corner_t::type)i;
			const hex_corner_t::type b = hex_axial_rotate( a, 1 );
			if(  gr->get_hoehe(a) == to->get_hoehe( hex_axial_rotate(a, 4) )  &&  gr->get_hoehe(b) == to->get_hoehe( hex_axial_rotate(b, 2) )  ) {
				joined |= ribi_t::nesw[i];
			}
		}
	}
	return joined;
}


void tunnel_t::calc_images_around(koord pos)
{
	for(  uint8 i = 0;  i < 6;  i++  ) {
		const grund_t *gr = welt->lookup_kartenboden( pos + koord::neighbours[i] );
		if(  tunnel_t *tunnel = gr ? gr->find<tunnel_t>() : NULL  ) {
			tunnel->calc_image();
		}
	}
}


void tunnel_t::calc_image()
{
#ifdef MULTI_THREAD
	pthread_mutex_lock( &tunnel_calc_image_mutex );
#endif
	const grund_t *gr = welt->lookup(get_pos());
	if(  gr->ist_karten_boden()  &&  desc  ) {
		slope_t::type hang = gr->get_grund_hang();

		// 1: joined on the right as one looks uphill, 2: on the left, 3: on both;
		// each side has two edges, one to a tile further up and one further down
		uint8 broad_type = 0;
		if(  desc->has_broad_portals()  ) {
			const ribi_t::ribi joined = get_joined_edges();
			const ribi_t::ribi right = ribi_t::rotate60( ribi_type(hang) );
			const ribi_t::ribi left = ribi_t::rotate60l( ribi_type(hang) );
			broad_type |= joined & (right | ribi_t::backward(left)) ? 1 : 0;
			broad_type |= joined & (left | ribi_t::backward(right)) ? 2 : 0;
		}

		if (weg_t* w = gr->get_weg_nr(0)) {
			w->set_image(desc->get_background_id(hang, get_pos().z >= welt->get_snowline() || welt->get_climate(get_pos().get_2d()) == arctic_climate, broad_type));
			w->set_foreground_image(desc->get_foreground_id(hang, get_pos().z >= welt->get_snowline() || welt->get_climate(get_pos().get_2d()) == arctic_climate, broad_type));
			if (weg_t* w = gr->get_weg_nr(1)) {
				if (ribi_type(hang) & ~ribi_t::upper_half) {
					// the mouth faces away from the viewer
					w->set_image(IMG_EMPTY);
					w->set_foreground_image(IMG_EMPTY);
				}
				else {
					w->apply_image_slot(way_image_slot_t::for_flat(w->get_ribi_unmasked(), false));
				}
			}
			set_image(IMG_EMPTY);
			set_foreground_image(IMG_EMPTY);
		}
		else {
			set_image(desc->get_background_id(hang, get_pos().z >= welt->get_snowline() || welt->get_climate(get_pos().get_2d()) == arctic_climate, broad_type));
			set_foreground_image(desc->get_foreground_id(hang, get_pos().z >= welt->get_snowline() || welt->get_climate(get_pos().get_2d()) == arctic_climate, broad_type));
		}
	}
	else {
		set_image( IMG_EMPTY );
		set_foreground_image( IMG_EMPTY );
	}
#ifdef MULTI_THREAD
	pthread_mutex_unlock( &tunnel_calc_image_mutex );
#endif
}



void tunnel_t::rdwr(loadsave_t *file)
{
	xml_tag_t t( file, "tunnel_t" );
	obj_t::rdwr(file);
	if(  file->is_version_atleast(99, 1) ) {
		char  buf[256];
		if(  file->is_loading()  ) {
			file->rdwr_str(buf, lengthof(buf));
			desc = tunnel_builder_t::get_desc(buf);
			if(  desc==NULL  ) {
				desc = tunnel_builder_t::get_desc(translator::compatibility_name(buf));
			}
			if(  desc==NULL  ) {
				pakset_manager_t::add_missing_paks( buf, MISSING_WAY );
			}
		}
		else {
			strcpy( buf, desc->get_name() );
			file->rdwr_str(buf,0);
		}
	}
}


bool tunnel_t::finish_rd()
{
	const grund_t *gr = welt->lookup(get_pos());
	player_t *player=get_owner();

	if(desc==NULL) {
		// find a matching desc
		if (gr->get_weg_nr(0)==NULL) {
			// no way? underground powerline
			if (gr->get_leitung()) {
				desc = tunnel_builder_t::get_tunnel_desc(powerline_wt, 1, 0);
			}
			// no tunnel -> use dummy road tunnel
			if (desc==NULL) {
				desc = tunnel_builder_t::get_tunnel_desc(road_wt, 1, 0);
			}
		}
		else {
			desc = tunnel_builder_t::get_tunnel_desc(gr->get_weg_nr(0)->get_desc()->get_wtyp(), 450, 0);
			if(  desc == NULL  ) {
				dbg->error( "tunnel_t::finish_rd()", "Completely unknown tunnel for this waytype: Lets use a rail tunnel!" );
				desc = tunnel_builder_t::get_tunnel_desc(track_wt, 1, 0);
			}
		}
	}

	if(player) {
		// change maintenance
		weg_t *weg = gr->get_weg(desc->get_waytype());
		if(weg) {
			weg->set_max_speed(desc->get_topspeed());
			player_t::add_maintenance( player, -weg->get_desc()->get_maintenance(), weg->get_desc()->get_finance_waytype());
		}
		player_t::add_maintenance( player,  desc->get_maintenance(), desc->get_finance_waytype() );
	}

	return false;
}


// correct speed and maintenance
void tunnel_t::cleanup( player_t *player2 )
{
	player_t *player = get_owner();
	if(player) {
		// inside tunnel => do nothing but change maintenance
		const grund_t *gr = welt->lookup(get_pos());
		if(gr) {
			weg_t *weg = gr->get_weg( desc->get_waytype() );
			if(weg) {
				weg->set_max_speed( weg->get_desc()->get_topspeed() );
				player_t::add_maintenance( player,  weg->get_desc()->get_maintenance(), weg->get_desc()->get_finance_waytype());
			}
			player_t::add_maintenance( player,  -desc->get_maintenance(), desc->get_finance_waytype() );
		}
	}
	player_t::book_construction_costs(player2, -desc->get_price(), get_pos().get_2d(), desc->get_finance_waytype() );
}


void tunnel_t::set_image( image_id b )
{
	mark_image_dirty( image, 0 );
	mark_image_dirty( b, 0 );
	image = b;
}


void tunnel_t::set_foreground_image( image_id b )
{
	mark_image_dirty( foreground_image, 0 );
	mark_image_dirty( b, 0 );
	foreground_image = b;
}


// returns NULL, if removal is allowed
// players can remove public owned ways
const char *tunnel_t::get_removal_error(const player_t *player)
{
	if (get_owner_nr()==PLAYER_PUBLIC_NR) {
		return NULL;
	}
	else {
		return obj_t::get_removal_error(player);
	}
}
