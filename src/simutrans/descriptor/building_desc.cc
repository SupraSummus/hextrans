/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "../simdebug.h"

#include "../world/simworld.h"
#include "../obj/way/weg.h"

#include "building_desc.h"
#include "intro_dates.h"
#include "../network/checksum.h"
#include "../display/simgraph.h"
#include "../dataobj/environment.h"
#include "../simconst.h"



/**
 * How far this tile's artwork rises above its ground line, in height levels.
 *
 * The ground line is at half the cell and image coordinates run from the top
 * left, so one row of artwork reaches (cell/2 - y) above it. Each further image
 * row is drawn a whole tile higher again (gebaeude_t::display).
 *
 * Read from the base images and returned as a count of levels, so the value does
 * not change with the zoom. Computed, not stored: it is only wanted once, to seed
 * the building's single height_clearance.
 */
uint8 building_tile_desc_t::get_drawn_height() const
{
	uint8 height_levels = 0;

	const sint16 cell = gfx->get_base_tile_raster_width();
	// image pixels per height level. Not the raw tile_height from simuconf.tab:
	// pak128 says 8 and pak128.german says 16, and both are 128 wide.
	const sint16 level_h = max((sint16)1, (sint16)tile_raster_scale_y(TILE_HEIGHT_STEP, cell));

	for(  uint8 season = 0;  season < seasons;  season++  ) {
		image_array_t const* const imglist = get_optional_child<image_array_t>(0 + 2 * season);
		if(  imglist == NULL  ) {
			continue;
		}

		// topmost row holding an image, and how far the ground row reaches up
		sint16 rows  = 0;
		sint16 above = 0;
		for(  uint16 h = 0;  h < imglist->get_count();  h++  ) {
			if(  image_t const* const image = imglist->get_image(h, 0)  ) {
				rows = h + 1;
				if(  h == 0  ) {
					above = cell / 2 - image->y;
				}
			}
		}
		if(  rows == 0  ) {
			continue;
		}

		// artwork that stays below the ground line does not rise above it at all
		const sint16 levels = ((rows - 1) * cell + max((sint16)0, above)) / level_h;

		if(  levels > height_levels  ) {
			height_levels = (uint8)min(levels, (sint16)255);
		}
	}

	return height_levels;
}


void building_desc_t::calc_height_clearance()
{
	// One height for the whole building, the tallest of its tiles. The draw path
	// reads this single value for every tile: a per-tile lookup so less cache miss per tile.

	if (height_clearance != 255) {
		// this building has its height clearance set in its dat file => do not touch it
		return;
	}

	// now recaulculate
	height_clearance = 0;

	for(  uint16 i = 0;  i < (uint16)(layouts * size.x * size.y);  i++  ) {
		const uint8 h = get_tile(i)->get_drawn_height();
		if(  h > height_clearance  ) {
			height_clearance = h;
		}
	}
}


/**
 * Calculate which layout the tile belongs to from the index.
 */
uint8 building_tile_desc_t::get_layout() const
{
	koord size = get_desc()->get_size();
	return index / (size.x * size.y);
}


ribi_t::ribi building_tile_desc_t::get_facing() const
{
	return get_desc()->get_facing(get_layout());
}



ribi_t::ribi building_desc_t::get_facing(uint8 layout) const
{
	if(  has_dock_layouts()  ) {
		// bit 3 picks S or N, bit 0 the side next to it
		return ribi_t::layout_to_ribi[(layout & 8 ? 0 : 2) + (layout & 1 ? 0 : 1)];
	}
	// layouts 6 and 7 of an eight-layout city building are square-era
	// corner variants of 0 and 1
	return layout_is_side() ? ribi_t::layout_to_ribi[layout % 6] : get_through_axis(adjust_layout(layout));
}


footprint_t building_desc_t::get_footprint_facing(ribi_t::ribi facing) const
{
	// a through building has one tile, so either end of its axis will do
	uint8 edge = 0;
	while(  !(facing & (1 << edge))  ) {
		edge++;
	}
	// layout 0 faces S, with its columns next to each other towards SE
	return footprint_t(size, koord::neighbours[(edge + 5) % 6], koord::neighbours[edge], cells);
}


footprint_t building_desc_t::get_image_grid(uint8 layout, ribi_t::ribi facing) const
{
	// makeobj stores the tiles of an odd layout as a transposed grid
	return get_footprint_facing(facing).from_northmost(adjust_layout(layout) & 1);
}


const building_tile_desc_t *building_desc_t::get_tile_at(uint8 layout, ribi_t::ribi facing, koord d) const
{
	const koord t = get_image_grid(layout, facing).tile_at(d);
	return get_tile(layout, t.x, t.y);
}


void building_desc_t::init_cells()
{
	const uint32 n = layouts * get_area();
	uint32 left_out = 0;
	bool free_corners = false;
	for(  uint32 i = 0;  i < n;  i++  ) {
		left_out += !get_tile((uint16)i)->is_in_footprint();
		free_corners |= get_tile((uint16)i)->get_free_corners() != 0;
	}
	if(  left_out > 0  ) {
		// stops, depots and docks are laid out along a way or a shore
		if(  is_transport_building()  &&  type != generic_extension  ) {
			dbg->fatal("building_desc_t::init_cells()", "%s: a stop, depot or dock may not leave out tiles of its dims", get_name());
		}
		// the tiles of layout 0 come first, in the order of its footprint
		cells = new uint8[get_area()];
		for(  sint32 i = 0;  i < get_area();  i++  ) {
			cells[i] = get_tile((uint16)i)->is_in_footprint();
		}
		const footprint_t fp = get_footprint(0);
		if(  fp.count() == 0  ||  !fp.is_convex()  ) {
			dbg->fatal("building_desc_t::init_cells()", "%s: its tiles are not a convex set", get_name());
		}
	}
	if(  (left_out > 0  ||  free_corners)  &&  !tiles_take_steps()  ) {
		dbg->fatal("building_desc_t::init_cells()", "%s: a 60 degree step of a layout is not the tiles and free corners of its turned layout", get_name());
	}
}


bool building_desc_t::tiles_take_steps() const
{
	const footprint_t fp = get_footprint(0);
	for(  uint32 i = 0;  i < fp.area();  i++  ) {
		uint8 layout = 0;
		ribi_t::ribi facing = get_facing(0);
		uint8 corners = get_tile((uint16)i)->get_free_corners();
		koord d = fp.at(i);
		for(  uint8 step = 0;  step < 5;  step++  ) {
			turn_layout(layout, facing);
			corners = hex_corner_t::rotate60(corners);
			d = hex_axial_rotate(d, 1);
			const building_tile_desc_t *tile = get_tile_at(layout, facing, d);
			if(  tile->is_in_footprint() != fp.has(i)  ||  (fp.has(i)  &&  tile->get_free_corners() != corners)  ) {
				return false;
			}
		}
	}
	return true;
}


uint8 building_desc_t::get_footprint_layouts(uint8 first[6]) const
{
	uint8 n = 0;
	for(  uint8 j = 0;  j < get_facing_layouts();  j++  ) {
		const uint8 layout = get_facing_layout(j);
		uint8 i = 0;
		koord origin;
		while(  i < n  &&  !get_footprint(first[i]).is_moved(get_footprint(layout), origin)  ) {
			i++;
		}
		if(  i == n  ) {
			first[n++] = layout;
		}
	}
	return n;
}


waytype_t building_desc_t::get_finance_waytype() const
{
	switch( get_type() )
	{
		case dock:         return water_wt;
		case flat_dock:    return water_wt;
		case depot:
		case generic_stop:
		case generic_extension:
			return (waytype_t) get_extra();
		default: return ignore_wt;
	}
}



/**
 * Mail generation level
 */
uint16 building_desc_t::get_mail_level() const
{
	switch (type) {
		default:
		case city_res:   return level;
		case city_com:   return level * 2;
		case city_ind:   return level / 2;
	}
}



/**
 * true, if this building needs a connection with a town
 */
bool building_desc_t::is_connected_with_town() const
{
	switch(get_type()) {
		case city_res:
		case city_com:
		case city_ind:     // normal town buildings (RES, COM, IND)
		case monument:     // monuments
		case townhall:     // townhalls
		case headquarters: // headquarters
		case attraction_city: // city attractions
			return true;
		default:
			return false;
	}
}



/**
 * Returns the correct tile image on that position depending on the layout
 */
const building_tile_desc_t *building_desc_t::get_tile(uint8 layout, sint16 x, sint16 y) const
{
	layout = adjust_layout(layout);
	koord dims = get_size(layout);

	if(  x < 0  ||  y < 0  ||  layout >= layouts  ||  x >= get_x(layout)  ||  y >= get_y(layout)  ) {
	dbg->fatal("building_tile_desc_t::get_tile()",
			   "invalid request for l=%d, x=%d, y=%d on building %s (l=%d, x=%d, y=%d)",
		   layout, x, y, get_name(), layouts, size.x, size.y);
	}
	return get_tile(layout * dims.x * dims.y + y * dims.x + x);
}



uint8 building_desc_t::fold_ne_sw_layout(uint8 layout)
{
	switch(layout) {
		case 4:  return 2; // NE onto N
		case 5:  return 0; // SW onto S
		default: return layout;
	}
}


/**
 * Layout normalisation. Returns number of different layouts
 */
uint8 building_desc_t::adjust_layout(uint8 layout) const
{
	if(  has_axis_layouts()  ) {
		return layout;
	}
	if(layout >= 4 && layouts <= 4) {
		layout = layout <= 5 ? fold_ne_sw_layout(layout) : layout - 4;
	}
	if(layout >= 2 && layouts <= 2) {
		// if layouts C and D are not defined, we use A and B as substitutes
		layout -= 2;
	}
	if(layout > 0 && layouts <= 1) {
		// the images of A; the footprint follows the facing, not these
		layout = 0;
	}
	return layout;
}


bool building_desc_t::offers_layout(uint8 layout) const
{
	if(  !faces_side()  ) {
		return layout < min(layouts, 4);
	}
	// the images of several tiles fit together only along the axes they were drawn for
	const ribi_t::ribi side = ribi_t::layout_to_ribi[layout];
	const ribi_t::ribi drawn = get_facing(adjust_layout(get_side_layout(side)));
	return get_area() == 1  ||  ribi_t::doubles(drawn) == ribi_t::doubles(side);
}


uint8 building_desc_t::get_facing_layouts() const
{
	uint8 n = 0;
	for(  uint8 layout = 0;  layout < 6;  layout++  ) {
		n += offers_layout(layout);
	}
	return n;
}


uint8 building_desc_t::get_facing_layout(uint8 i) const
{
	uint8 layout = 0;
	while(  !offers_layout(layout)  ||  i-- > 0  ) {
		layout++;
	}
	return layout;
}


uint8 building_desc_t::get_turned_layout(uint8 layout, uint8 steps) const
{
	ribi_t::ribi facing = get_facing(layout);
	turn_layout(layout, facing, steps);
	return layout;
}


bool building_desc_t::turn_back_to_front(uint8 &layout, koord &origin) const
{
	const uint8 turned = get_turned_layout(layout, 3);
	koord d;
	if(  !get_footprint(layout).is_moved(get_footprint(turned), d)  ) {
		return false;
	}
	layout = turned;
	origin += d;
	return true;
}


uint8 building_desc_t::get_step_turned_layout(uint8 layout, ribi_t::ribi facing) const
{
	const ribi_t::ribi turned = ribi_t::rotate60(facing);
	if(  faces_side()  ) {
		return get_side_layout(turned, get_platform_ends(layout));
	}
	uint8 ends = get_platform_ends(layout);
	uint8 side = get_platform_side(layout);
	// the first end of an axis may turn into its second
	if(  ribi_t::rotate60(ribi_t::line_start(facing)) != ribi_t::line_start(turned)  ) {
		ends = ((ends & 2) << 1) | ((ends & 4) >> 1);
		side ^= 1;
	}
	uint8 turned_layout = get_through_layout(turned);
	if(  has_platform_ends()  ) {
		turned_layout = with_platform_ends(turned_layout, ends);
	}
	// folded as the builder folds a through layout
	return adjust_layout(with_platform_side(turned_layout, side));
}


void building_desc_t::turn_layout(uint8 &layout, ribi_t::ribi &facing, uint8 steps) const
{
	for(  uint8 s = 0;  s < steps;  s++  ) {
		layout = get_step_turned_layout(layout, facing);
		facing = ribi_t::rotate60(facing);
	}
}


ribi_t::ribi building_desc_t::get_through_line(ribi_t::ribi way) const
{
	return has_bend_layouts() ? ribi_t::through_line(way) : ribi_t::doubles(way);
}


uint8 building_desc_t::get_through_layout(ribi_t::ribi x) const
{
	if(  !has_axis_layouts()  ) {
		return ribi_t::axis_to_layout(x);
	}
	return ribi_t::get_line(x) * (has_platform_ends() ? 4 : 1);
}


ribi_t::ribi building_desc_t::get_through_axis(uint8 layout) const
{
	uint8 line = layout & 1;
	if(  has_axis_layouts()  ) {
		line = with_platform_side(layout, 0) / (has_platform_ends() ? 4 : 1);
	}
	return ribi_t::lines[line][0] | ribi_t::lines[line][1];
}


uint8 building_desc_t::get_side_layout(ribi_t::ribi side, uint8 ends) const
{
	const uint8 layout = ribi_t::ribi_to_layout(side);
	if(  !has_dock_layouts()  ) {
		return layout;
	}
	const uint8 folded = fold_ne_sw_layout(layout);
	return with_platform_ends(folded < 2 ? 15 - folded : 9 - folded, ends);
}


uint8 building_desc_t::get_platform_end(ribi_t::ribi facing, ribi_t::ribi edge) const
{
	if(  type == dock  ||  type == flat_dock  ) {
		const ribi_t::ribi cw = ribi_t::rotate60(facing), ccw = ribi_t::rotate60l(facing);
		if(  edge & (cw | ribi_t::rotate60(cw))  ) {
			return 4;
		}
		return edge & (ccw | ribi_t::rotate60l(ccw)) ? 2 : 0;
	}
	if(  !(edge & ribi_t::through_line(facing))  ) {
		return 0;
	}
	return edge == ribi_t::line_start(facing) ? 2 : 4;
}


uint8 building_desc_t::get_platform_ends(uint8 layout) const
{
	return has_axis_layouts() ? (layout & 3) << 1 : layout & 6;
}


uint8 building_desc_t::with_platform_ends(uint8 layout, uint8 ends) const
{
	if(  has_axis_layouts()  ) {
		return (layout & ~3) | ((ends >> 1) & 3);
	}
	return ((layout & 9) | (ends & 6)) % layouts;
}


uint8 building_desc_t::get_platform_side(uint8 layout) const
{
	switch(  layouts  ) {
		case 16: return (layout >> 3) & 1;
		case 24:
		case 72: return layout / (layouts / 2);
		default: return 0;
	}
}


uint8 building_desc_t::with_platform_side(uint8 layout, uint8 side) const
{
	switch(  layouts  ) {
		case 16: return (layout & ~8) | ((side & 1) << 3);
		case 24:
		case 72: return layout % (layouts / 2) + layouts / 2 * (side & 1);
		default: return layout;
	}
}


void building_desc_t::calc_checksum(checksum_t *chk) const
{
	obj_desc_timelined_t::calc_checksum(chk);
#if MSG_LEVEL>0
	switch(type) {
		case city_res:     PAKSET_INFO("type=","res"); break;
		case city_com:     PAKSET_INFO("type=","com"); break;
		case city_ind:     PAKSET_INFO("type=","ind"); break;
		case attraction_land:
		case attraction_city:
		                   PAKSET_INFO("type=","cur"); break;
		case townhall:     PAKSET_INFO("type=","tow"); break;
		case monument:     PAKSET_INFO("type=","mon"); break;
		case headquarters: PAKSET_INFO("type=","hq"); break;
		case dock:         PAKSET_INFO("type=","harbour"); break;
		case flat_dock:    PAKSET_INFO("type=","dock"); break;
		case factory:      break;
		case generic_stop: PAKSET_INFO("type=","stop"); break;
		case generic_extension: PAKSET_INFO("type=","extension"); break;
		case depot:        PAKSET_INFO("type=","depot"); break;
		case others:       PAKSET_INFO("type=","any"); break;
		default:
			break;
	}
	// extra_data and level
	switch(type) {
		case city_res:
		case city_com:
		case city_ind:
			if(extra_data) PAKSET_INFO("clusters=","%d",extra_data);
			// fallthrough
		case attraction_land:
		case factory:
			if(preservation_year_month!=DEFAULT_RETIRE_YEAR*12) {
				PAKSET_INFO("preservation_year=","%d",preservation_year_month/12);
				if(preservation_year_month%12) PAKSET_INFO("preservation_month=","%d",(preservation_year_month%12)+1);
			}
			//PAKSET_INFO("level=","%d",level);
			break;
		case attraction_city:
		case townhall:
			PAKSET_INFO("passengers=","%d",level);
			PAKSET_INFO("build_time=","%d",extra_data);
			break;
		case monument:
			PAKSET_INFO("passengers=","%d",level);
			break;
		case headquarters:
			PAKSET_INFO("passengers=","%d",level);
			PAKSET_INFO("hq_level=","%d",extra_data);
			break;
		case dock:
		case flat_dock:
		case generic_stop:
		case generic_extension:
			PAKSET_INFO("capacity=","%d",capacity);
			if(enables&1) PAKSET_INFO("enables_pax=","1");
			if(enables&2) PAKSET_INFO("enables_post=","1");
			if(enables&4) PAKSET_INFO("enables_ware=","1");
			if(allow_underground) PAKSET_INFO("allow_underground=","1");
			// fallthrough
		case depot:
			PAKSET_INFO("waytype=","%s",weg_t::waytype_to_string((waytype_t)extra_data));
			break;
		case others:
		default:
			break;
	}
	if(distribution_weight!=100  &&  type!=factory) PAKSET_INFO("chance=","%d",distribution_weight);
	if(animation_time!=300) PAKSET_INFO("animation_time=","%d",animation_time);
	if(size.x*size.y*layouts>1) PAKSET_INFO("dims=","%d,%d,%d",size.x,size.y,layouts);
	if(flags&FLAG_NO_INFO) PAKSET_INFO("noinfo=","1");
	if(flags&FLAG_NO_PIT) PAKSET_INFO("noconstruction=","1");
	if(flags&FLAG_NEED_GROUND) PAKSET_INFO("needs_ground=","1");
	// climates are missing ...
#endif
	chk->input((uint8)type);
	chk->input(animation_time);
	chk->input(extra_data);
	chk->input(size.x);
	chk->input(size.y);
	chk->input((uint8)flags);
	chk->input(level);
	chk->input(layouts);
	chk->input(enables);
	chk->input(distribution_weight);
	chk->input((uint8)allowed_climates);
	chk->input(maintenance);
	chk->input(price);
	chk->input(capacity);
	chk->input(allow_underground);
	// now check the layout
	for(uint8 i=0; i<layouts; i++) {
		sint16 b=get_x(i);
		for(sint16 x=0; x<b; x++) {
			sint16 h=get_y(i);
			for(sint16 y=0; y<h; y++) {
				if (get_tile(i,x,y)  &&  get_tile(i,x,y)->has_image()) {
					chk->input((sint16)(x+y+i));
				}
				if (get_tile(i,x,y)  &&  !get_tile(i,x,y)->is_in_footprint()) {
					chk->input((sint16)(-1-(x+y+i)));
				}
			}
		}
	}
	chk->input(preservation_year_month);
}


/**
* get functions - see building_desc.h for variable information
*/

sint32 building_desc_t::get_maintenance(karte_t *world) const
{
	if(  maintenance == PRICE_MAGIC  ) {
		return world->get_settings().maint_building*get_level();
	}
	else {
		return maintenance;
	}
}


sint32 building_desc_t::get_price(karte_t *world) const
{
	if(  price == PRICE_MAGIC  ) {
		settings_t const& s = world->get_settings();
		switch (get_type()) {
			case dock:
			case flat_dock:
				return -s.cst_multiply_dock * get_level();

			case generic_extension:
				return -s.cst_multiply_post * get_level();

			case generic_stop:
				switch(get_extra()) {
					case road_wt:        return -s.cst_multiply_roadstop * get_level();
					case track_wt:
					case monorail_wt:
					case maglev_wt:
					case narrowgauge_wt:
					case tram_wt:        return -s.cst_multiply_station * get_level();
					case water_wt:       return -s.cst_multiply_dock * get_level();
					case air_wt:         return -s.cst_multiply_airterminal * get_level();
					case 0:              return -s.cst_multiply_post * get_level();
					default:             return 0;
				}
			case depot:
				switch(get_extra()) {
					case road_wt:        return -s.cst_depot_road;
					case track_wt:
					case monorail_wt:
					case tram_wt:
					case maglev_wt:
					case narrowgauge_wt: return -s.cst_depot_rail;
					case water_wt:       return -s.cst_depot_ship;
					case air_wt:         return -s.cst_depot_air;
					default:             return 0;
				}
			case headquarters:
				return -s.cst_multiply_headquarter * get_level();
			default:
				return -s.cst_multiply_remove_haus * get_level();
		}
	}
	else {
		return price;
	}
}
