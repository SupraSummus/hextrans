/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "vehicle_base.h"

#include "road_vehicle.h"
#include "simroadtraffic.h"
#include "vehicle.h"

#include "../dataobj/environment.h"
#include "../simunits.h"
#include "../world/simworld.h"
#include "../obj/crossing.h"
#include "../simconvoi.h"
#include "../descriptor/sprite_dir.h"
#include "screen_chord.h"
#include "junction.h"


void vehicle_base_t::set_entry_offset()
{
	const koord off = edge_middle_offset(get_way().get_in());
	set_xoff((sint8)off.x);
	set_yoff((sint8)off.y);
}


// An object that had no entry_edge comes back with the edge straight behind
// it, which readers of entry_edge take as none.
void vehicle_base_t::restore_crossing()
{
	koord in;
	if(  edge_of_middle_offset(koord(get_xoff(), get_yoff()), in)  ) {
		entry_edge = ribi_type(in);
	}
	set_entry_offset();
}


uint16 vehicle_base_t::get_tile_steps(ribi_t::ribi edges)
{
	if(  !ribi_t::is_bend(edges)  ) {
		return VEHICLE_STEPS_PER_TILE;
	}
	const ribi_t::ribi one = edges & (ribi_t::ribi)(0u - edges);
	return tile_way_t(koord(one), koord((ribi_t::ribi)(edges & ~one))).get_steps();
}


// An object that turns back on its tile goes straight across it.
tile_way_t vehicle_base_t::get_way() const
{
	ribi_t::ribi in, out;
	get_crossed_edges(in, out);
	return tile_way_t(koord(in == out ? ribi_t::backward(out) : in), koord(out));
}


// Lanes are counted from the middle of the way, left positive.  Art drawn for
// the square grid has the right-hand lane in it and is moved from there.
void vehicle_base_t::add_lane_offset( int &xoff, int &yoff, sint16 raster_width, bool hex_art, bool overtaking, bool overtaken ) const
{
	const sint32 own = welt->get_settings().is_drive_left() ? LANE_OFFSET_STEPS : -LANE_OFFSET_STEPS;
	const sint32 lane = overtaking ? -own : overtaken ? own + (2*own)/5 : own;
	const koord off = get_way().get_left_offset( get_way_steps(), hex_art ? lane : lane + LANE_OFFSET_STEPS, raster_width );
	xoff += off.x;
	yoff += off.y;
}


/**
 * Checks if this vehicle must change the square upon next move
 * THIS IS ONLY THERE FOR LOADING OLD SAVES!
 */
bool vehicle_base_t::is_about_to_hop( const sint8 neu_xoff, const sint8 neu_yoff ) const
{
	const sint8 y_off_2 = 2*neu_yoff;
	const sint8 c_plus  = y_off_2 + neu_xoff;
	const sint8 c_minus = y_off_2 - neu_xoff;

	return ! (c_plus < OBJECT_OFFSET_STEPS*2  &&  c_minus < OBJECT_OFFSET_STEPS*2  &&  c_plus > -OBJECT_OFFSET_STEPS*2  &&  c_minus > -OBJECT_OFFSET_STEPS*2);
}


vehicle_base_t::vehicle_base_t():
	obj_t()
{
	entry_edge = ribi_t::none;
	image = IMG_EMPTY;
	set_flag( obj_t::is_vehicle );
	steps = 0;
	steps_next = VEHICLE_STEPS_PER_TILE - 1;
	use_calc_height = true;
	zoff_start = zoff_end = 0;
	disp_lane = 2;
}


vehicle_base_t::vehicle_base_t(koord3d pos):
	obj_t(pos)
{
	entry_edge = ribi_t::none;
	image = IMG_EMPTY;
	set_flag( obj_t::is_vehicle );
	pos_next = pos;
	steps = 0;
	steps_next = VEHICLE_STEPS_PER_TILE - 1;
	use_calc_height = true;
	zoff_start = zoff_end = 0;
	disp_lane = 2;
}





void vehicle_base_t::rotate_one_step()
{
	obj_t::rotate_one_step();
	direction = ribi_t::rotate60(direction );
	entry_edge = ribi_t::rotate60(entry_edge);
	pos_next.rotate_one_step( welt->get_map_shape() );
	set_entry_offset();
}


void vehicle_base_t::leave_tile()
{
	grund_t* gr = welt->lookup(get_pos());

	// first: release crossing
	if (gr) {
		if (crossing_t* cr = gr->get_crossing()) {
			grund_t* gr2 = welt->lookup(pos_next);
			bool release = gr2==NULL ||  gr2 == gr;
			if (!release) {
				// check if we stay on crossing
				if (crossing_t* cr2 = gr2->get_crossing()) {
					// only release if new crossing ahead
					release = (cr->get_logic() != cr2->get_logic());
				}
			}
			if (release) {
				cr->release_crossing(this);
			}
			else {
				// release when no longer a crossing
				cr->release_crossing(this);
			}
		}
	}

	// then remove from ground (or search whole map, if failed)
	if(!get_flag(not_on_map)  &&  (gr==NULL  ||  !gr->obj_remove(this)) ) {

		// was not removed (not found?)
		dbg->error("vehicle_base_t::leave_tile()", "%s %p could not be removed from (%s)", get_name(), (void *)this, get_pos().get_str());
		DBG_MESSAGE("vehicle_base_t::leave_tile()", "checking all plan squares");

		// check, whether it is on another height ...
		const planquadrat_t *pl = welt->access( get_pos().get_2d() );
		if(  pl  ) {
			gr = pl->get_boden_von_obj(this);
			if(  gr  ) {
				gr->obj_remove(this);
				dbg->warning("vehicle_base_t::leave_tile()", "Removed %s %p from (%s)", get_name(), (void *)this, get_pos().get_str());
			}
			return;
		}

		bool ok = false;

		welt->for_each_tile( [&](koord k) {
			grund_t *gr = welt->access_nocheck( k )->get_boden_von_obj(this);
			if(gr && gr->obj_remove(this)) {
				dbg->warning("vehicle_base_t::leave_tile()", "Removed %s %p from (%s)", get_name(), (void *)this, k.get_str());
				ok = true;
			}
		} );

		if(!ok) {
			dbg->error("vehicle_base_t::leave_tile()", "%s %p was not found on any map square!", get_name(), (void *)this);
		}
	}
}


void vehicle_base_t::enter_tile(grund_t* gr)
{
	if(!gr) {
		dbg->error("vehicle_base_t::enter_tile()","'%s' new position (%i,%i,%i)!",get_name(), get_pos().x, get_pos().y, get_pos().z );
		gr = welt->lookup_kartenboden(get_pos().get_2d());
		set_pos( gr->get_pos() );
	}
	gr->obj_add(this);
}


/* THE routine for moving vehicles
 * it will drive on as log as it can
 * @return the distance actually traveled
 */
uint32 vehicle_base_t::do_drive(uint32 distance)
{

	uint32 steps_to_do = distance >> YARDS_PER_VEHICLE_STEP_SHIFT;

	if(  steps_to_do == 0  ) {
		// ok, we will not move in this steps
		return 0;
	}
	// ok, so moving ...
	if(  !get_flag(obj_t::dirty)  ) {
		mark_image_dirty( image, 0 );
		set_flag( obj_t::dirty );
	}

	grund_t *gr = NULL; // if hopped, then this is new position

	uint32 steps_target = steps_to_do + steps;

	uint32 distance_travelled; // Return value

	const bool was_leaving = 2*steps > steps_next;
	bool hopped = false;

	if(  steps_target > steps_next  ) {
		// We are going far enough to hop.

		// We'll be adding steps_next+1 for each hop, as if we
		// started at the beginning of this tile, so for an accurate
		// count of steps done we must subtract the location we started with.
		sint32 steps_done = -steps;

		// Hop as many times as possible.
		while(  steps_target > steps_next  &&  (gr = hop_check())  ) {
			// now do the update for hopping
			steps_target -= steps_next+1;
			steps_done += steps_next+1;
			entry_edge = ribi_type(gr->get_pos(), get_pos());
			hop(gr);
			hopped = true;
			use_calc_height = true;

			set_entry_offset();
		}

		if(  steps_next == 0  ) {
			// only needed for aircrafts, which can turn on the same tile
			// the indicate the turn with this here
			steps_next = VEHICLE_STEPS_PER_TILE - 1;
			steps_target = VEHICLE_STEPS_PER_TILE - 1;
			steps_done -= VEHICLE_STEPS_PER_TILE - 1;
		}

		// Update internal status, how far we got within the tile.
		if(  steps_target <= steps_next  ) {
			steps = steps_target;
		}
		else {
			// could not go as far as we wanted (hop_check failed) => stop at end of tile
			steps = steps_next;
		}

		steps_done += steps;
		distance_travelled = steps_done << YARDS_PER_VEHICLE_STEP_SHIFT;

	}
	else {
		// Just travel to target, it's on same tile
		steps = steps_target;
		distance_travelled = distance & YARDS_VEHICLE_STEP_MASK; // round down to nearest step
	}

	// The image changes halfway on a 120 degree bend.  Comparing get_sprite_dir()
	// before and after shows in the frame time, this runs for every vehicle.
	if(  hopped  ||  (2*steps > steps_next) != was_leaving  ) {
		calc_image();
	}
	if(use_calc_height) {
		calc_height(gr);
	}
	// remaining steps
	return distance_travelled;
}


// to make smaller steps than the tile granularity, we have to use this trick
void vehicle_base_t::get_screen_offset( int &xoff, int &yoff, const sint16 raster_width ) const
{
	const koord off = get_way().get_offset( get_way_steps(), raster_width );
	xoff += off.x;
	yoff += off.y + (get_hoff(raster_width))/(4*16);
}


ribi_t::dir vehicle_base_t::get_sprite_dir() const
{
	return sprite_dir_of(hex_heading(get_way().get_chord(get_way_steps())));
}


// Steps to cross the tile cur, from the edge towards prev to the edge
// towards next.  The two-tile chord prev -> next cannot tell a 120 degree bend
// from a single step, both are one edge long.
uint8 vehicle_base_t::calc_steps_next(const koord3d& prev, const koord3d& cur, const koord3d& next)
{
	const ribi_t::ribi edges = ribi_type(cur.get_2d(), prev.get_2d()) | ribi_type(cur.get_2d(), next.get_2d());
	return (uint8)(get_tile_steps(edges) - 1);
}


// calcs new direction and applies it to the vehicles
ribi_t::ribi vehicle_base_t::calc_set_direction(const koord3d& prev, const koord3d& cur, const koord3d& next)
{
	const ribi_t::ribi direction = calc_direction(prev, next);

	steps_next = calc_steps_next(prev, cur, next);
	return direction;
}


// this routine calculates the new height
// beware of bridges, tunnels, slopes, ...
void vehicle_base_t::calc_height(grund_t *gr)
{
	use_calc_height = false;   // assume, we are only needed after next hop
	zoff_start = zoff_end = 0; // assume flat way

	if(gr==NULL) {
		gr = welt->lookup(get_pos());
	}
	if(gr==NULL) {
		// slope changed below a moving thing?!?
		return;
	}
	else if(gr->ist_tunnel()  &&  gr->ist_karten_boden()) {
		// tunnel portals: maybe need hiding after half tile
		use_calc_height = true; // to avoid errors if underground mode is switched
		if(  grund_t::underground_mode == grund_t::ugm_none  ||
			(grund_t::underground_mode == grund_t::ugm_level  &&  gr->get_hoehe() < grund_t::underground_level)
		) {
			// need hiding? One of the few uses of XOR: not half driven XOR exiting => not hide!
			ribi_t::ribi hang_ribi = ribi_type( gr->get_grund_hang() );
			if((steps<(steps_next/2))  ^  ((hang_ribi&direction)!=0)  ) {
				set_image(IMG_EMPTY);
			}
			else {
				calc_image();
			}
		}
	}
	else {
		// force a valid image above ground, with special handling of tunnel entraces
		if(  get_image()==IMG_EMPTY  ) {
			if(  !gr->ist_tunnel()  &&  gr->ist_karten_boden()  ) {
				calc_image();
			}
		}

		// get_hoff() blends zoff_end where the tile is entered into zoff_start where it is left
		sint8 h_in, h_out;
		calc_way_edge_heights(gr, h_in, h_out);
		const sint8 lift = (gr->get_weg_yoff() * 2) / TILE_HEIGHT_STEP;
		zoff_start = 2*h_out + lift;
		zoff_end   = 2*h_in  + lift;
	}
}


void vehicle_base_t::get_crossed_edges(ribi_t::ribi &in, ribi_t::ribi &out) const
{
	in  = entry_edge;
	out = ribi_type(get_pos(), pos_next);
	if(  out == ribi_t::none  ) {
		// its route ends here, and its direction tells by which edge it would leave
		for(  const koord &e : koord::neighbours  ) {
			if(  calc_direction(koord(in), e) == direction  ) {
				out = ribi_type(e);
			}
		}
	}
	if(  in == ribi_t::none  ) {
		in = ribi_t::backward(out);
	}
	if(  out == ribi_t::none  ) {
		out = ribi_t::backward(in);
	}
}


void vehicle_base_t::calc_way_edge_heights(const grund_t *gr, sint8 &h_in, sint8 &h_out) const
{
	ribi_t::ribi in, out;
	get_crossed_edges(in, out);
	const slope_t::type hang = gr->get_weg_hang();
	h_in  = slope_way_h_at_edge(hang, in);
	h_out = slope_way_h_at_edge(hang, out);
}


sint16 vehicle_base_t::get_hoff(const sint16 raster_width) const
{
	sint16 h_start = -(sint8)TILE_HEIGHT_STEP * (sint8)zoff_start;
	sint16 h_end   = -(sint8)TILE_HEIGHT_STEP * (sint8)zoff_end;
	return ((h_start*steps + h_end*(256-steps))*raster_width) >> 9;
}


// The rule of documentation/hex-junctions.md.
vehicle_base_t *vehicle_base_t::no_cars_blocking( const grund_t *gr, const convoi_t *cnv, ribi_t::ribi entry, ribi_t::ribi exit )
{
	const junction_rule_t rule( 6, welt->get_settings().is_drive_left() );
	for(  uint8 pos=1;  pos<(uint8)gr->obj_count();  pos++  ) {
		vehicle_base_t* const v = obj_cast<vehicle_base_t>(gr->obj_bei(pos));
		if(  !v  ||  v->get_typ()==obj_t::pedestrian  ||  v->get_waytype()!=road_wt  ) {
			continue;
		}
		bool other_moving = false;
		if(  road_vehicle_t const* const at = obj_cast<road_vehicle_t>(v)  ) {
			if(  cnv == at->get_convoi()  ) {
				continue; // ourself
			}
			other_moving = at->get_convoi()->get_akt_speed() > kmh_to_speed(1);
		}
		else if(  private_car_t const* const sa = obj_cast<private_car_t>(v)  ) {
			other_moving = sa->get_current_speed() > 1;
		}
		if(  rule.blocks( v->entry_edge, ribi_type(gr->get_pos(), v->get_pos_next()), other_moving, entry, exit )  ) {
			return v;
		}
	}
	return NULL;
}
