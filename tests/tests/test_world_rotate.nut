//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//


//
// Tests for map rotation (karte_t::rotate).
//
// Scripts see the world as it was at rotation 0: coordinates,
// directions, slopes and building layouts come back through
// script_api::coordinate_transform_t.  So a snapshot of the world taken
// through the script API must not change when the map turns.
//


// moving or transient things whose state is not part of the snapshot
local rotate_skip_types = [ mo_pointer, mo_cloud, mo_car, mo_city_car, mo_pedestrian ]


// coord's _tostring prints the world position (see coord_to_string); the
// snapshot wants the script's
function rotate_str(c)
{
	return "z" in c ? c.x + "," + c.y + "," + c.z : c.x + "," + c.y
}


function rotate_snapshot_tile(t)
{
	local s = "z=" + t.z + " slope=" + t.get_slope()
	if (t.is_bridge()) s += " bridge"
	if (t.is_tunnel()) s += " tunnel"
	if (t.is_water()) s += " water"
	local text = t.get_text()
	if (text != null) s += " text=" + text
	foreach (wt in [wt_road, wt_rail, wt_water, wt_monorail, wt_maglev, wt_tram, wt_narrowgauge, wt_air]) {
		local w = t.get_way(wt)
		if (w != null) {
			s += " way" + wt + "=" + w.get_desc().get_name() + "/" + w.get_dirs() + "/" + w.get_dirs_masked()
		}
	}
	local objs = []
	foreach (o in t.get_objects()) {
		local typ = o.get_type()
		if (rotate_skip_types.find(typ) != null) {
			continue
		}
		local owner = o.get_owner()
		local os = "obj" + typ + "=" + o.get_name() + "@" + (owner ? owner.nr : -1)
		if (typ == mo_building) {
			os += "/layout" + o.get_layout()
		}
		objs.append(os)
	}
	objs.sort()
	foreach (os in objs) {
		s += " " + os
	}
	return s
}


// The squares of the map in scan order; the bounding box of a W x H x D
// hexagon also holds off-map cells, which have none.
function rotate_squares()
{
	local out = []
	local size = world.get_size()
	for (local y = 0; y < size.y; y++) {
		for (local x = 0; x < size.x; x++) {
			local sq = square_x(x, y)
			if (sq.is_valid()) {
				out.append(sq)
			}
		}
	}
	return out
}


// What a script can see of the map, one line per square, without what moves.
function rotate_snapshot()
{
	local out = []
	local size = world.get_size()
	out.append("size=" + size.x + "," + size.y)
	foreach (sq in rotate_squares()) {
		local g = sq.get_ground_tile()
		local line = "(" + rotate_str(sq) + ") climate=" + sq.get_climate()
		for (local z = g.z - 4; z <= g.z + 4; z++) {
			local t = sq.get_tile_at_height(z)
			if (t != null) {
				line += " [" + rotate_snapshot_tile(t) + "]"
			}
		}
		local h = sq.get_halt()
		if (h != null) {
			line += " halt=" + h.get_name()
		}
		out.append(line)
	}
	// the lines above read the tiles, not the vertex grid under them
	out.append("terrain faults:" + aitest_terrain_faults(coord(0, 0), coord(size.x - 1, size.y - 1)))
	// not the city's axial box (get_pos_nw, get_pos_se), which is measured
	// again from the buildings in the turned frame
	foreach (city in city_list_x()) {
		out.append("city " + city.get_name() + " at " + rotate_str(city.get_pos()))
	}
	foreach (fab in factory_list_x()) {
		local tiles = fab.get_tile_list().map(@(t) rotate_str(t))
		tiles.sort()
		local line = "factory " + fab.get_name() + " at " + rotate_str(fab)
		foreach (t in tiles) {
			line += " " + t
		}
		out.append(line)
	}
	return out
}


function rotate_convoys()
{
	local out = []
	foreach (cnv in world.get_convoy_list()) {
		local line = "convoy " + cnv.get_name() + " at " + rotate_str(cnv.get_pos()) + " depot " + rotate_str(cnv.get_home_depot())
		foreach (e in cnv.get_schedule().entries) {
			line += " stop " + e.x + "," + e.y + "," + e.z
		}
		out.append(line)
	}
	return out
}


// removes every way of waytype wt on the ground, one tile at a time
function rotate_remove_ways(pl, wt)
{
	foreach (sq in rotate_squares()) {
		local tile = sq.get_ground_tile()
		if (tile.get_way(wt) != null) {
			local p = coord3d(sq.x, sq.y, tile.z)
			ASSERT_EQUAL(command_x(tool_remove_way).work(pl, p, p, "" + wt), null)
		}
	}
}


// removes the city: the townhall takes its buildings along, then all roads
function rotate_remove_city(pl)
{
	foreach (city in city_list_x()) {
		local cp = city.get_pos()
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(cp.x, cp.y, square_x(cp.x, cp.y).get_ground_tile().z)), null)
	}
	rotate_remove_ways(pl, wt_road)
}


function ASSERT_SNAPSHOT_EQUAL(act, exp)
{
	ASSERT_EQUAL(act.len(), exp.len())
	foreach (i, line in exp) {
		ASSERT_EQUAL(act[i], line)
	}
}


// Turns the map; scripts must see the same world as before.
function rotate_unseen(steps)
{
	local before = rotate_snapshot()
	// The world steps on while a script reads the whole map, and convoys move.
	// The time slice after sleep() is long enough to read them twice.
	sleep()
	local convoys = rotate_convoys()
	ASSERT_TRUE(debug.rotate_map(steps))
	ASSERT_SNAPSHOT_EQUAL(rotate_convoys(), convoys)
	ASSERT_SNAPSHOT_EQUAL(rotate_snapshot(), before)
}


// Waits until the bus of test_world_rotate_roundtrip has served both stops.
function rotate_wait_bus(pl)
{
	local far_halt = halt_x.get_halt(coord3d(6, 3, 0), pl)
	local near_halt = halt_x.get_halt(coord3d(6, 8, 0), pl)
	local far_visits = far_halt.get_convoys()[0]
	local near_visits = near_halt.get_convoys()[0]
	while (far_halt.get_convoys()[0] == far_visits  ||  near_halt.get_convoys()[0] == near_visits) {
		sleep()
	}
}


function test_world_rotate_roundtrip()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local rail = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	local power = way_desc_x.get_available_ways(wt_power, st_flat)[0]
	local oneway = sign_desc_x.get_available_signs(wt_road).filter(@(idx, sign) sign.is_one_way())[0]
	local signal = sign_desc_x.get_available_signs(wt_rail).filter(@(idx, sign) sign.is_signal())[0]
	local bridge_desc = bridge_desc_x.get_available_bridges(wt_road)[0]
	local tunnel_desc = tunnel_desc_x.get_available_tunnels(wt_road)[0]

	// every position lies in map_shape_contains(9, 7, 5, x, y), so the
	// scene fits the hexagon fixture of tools/test.py --map as well

	// a road tunnel through a ridge, S axis: portals at (2,3) and (2,8)
	TUNNEL_RIDGE(pl, 2, 4, 7, true)
	ASSERT_EQUAL(command_x(tool_build_tunnel).work(pl, coord3d(2, 3, 0), tunnel_desc.get_name()), null)
	// a road bridge between two ramps, S axis, raised at the corners:
	// set_slope would leave the neighbours below them (TODO.md)
	ASSERT_EQUAL(command_x.grid_raise(pl, coord3d(4, 3, 0)), null)              // (4,3).NW
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(4, 2, 0), 1), null) // (4,3).NE
	ASSERT_EQUAL(command_x.grid_raise(pl, coord3d(4, 7, 0)), null)              // (4,6).SW
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(4, 6, 0), 1), null) // (4,6).SE
	ASSERT_EQUAL(command_x.build_bridge_at(pl, coord3d(4, 3, 0), bridge_desc), null)
	// a bus line on the S axis: two stops and a depot
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(6, 3, 0), coord3d(6, 9, 0), road, true), null)
	ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(6, 3, 0), "BusStop"), null)
	ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(6, 8, 0), "BusStop"), null)
	ASSERT_EQUAL(command_x.build_depot(pl, coord3d(6, 9, 0), building_desc_x("CarDepot")), null)
	// roads on the SE and NE axes, a one-way sign on the first
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(0, 10, 0), coord3d(4, 10, 0), road, true), null)
	ASSERT_EQUAL(command_x.build_sign_at(pl, coord3d(2, 10, 0), oneway), null)
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(7, 6, 0), coord3d(10, 3, 0), road, true), null)
	// rails on the S and SE axes, a signal on the first
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(12, 0, 0), coord3d(12, 4, 0), rail, true), null)
	ASSERT_EQUAL(command_x.build_sign_at(pl, coord3d(12, 2, 0), signal), null)
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(0, 9, 0), coord3d(4, 9, 0), rail, true), null)
	// a powerline
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(0, 4, 0), coord3d(0, 7, 0), power, true), null)
	// a raised tile with sloped neighbours
	raise_hex_tile(pl, 11, 6, 0)
	// a 3x3 factory in a turned layout (on any climate: the hexagon
	// fixture's are mixed), a city and a label
	ASSERT_EQUAL(build_factory(pl, coord3d(8, 0, 0), 1, 0, 1024, "Aufwindkraftwerk"), null)
	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(8, 8, 0), "0"), null)
	label_x.create(coord(5, 0), pl, "rotate")

	// a bus shuttling between the stops
	local depot = depot_x(6, 9, 0)
	depot.append_vehicle(pl, convoy_x(0), vehicle_desc_x("Buessig"))
	local cnv = depot.get_convoy_list()[0]
	cnv.change_schedule(pl, schedule_x(wt_road, [ schedule_entry_x(coord3d(6, 8, 0), 0, 0), schedule_entry_x(coord3d(6, 3, 0), 0, 0) ]))
	depot.start_all_convoys(pl)
	while (cnv.get_traveled_distance()[0] == 0  ||  cnv.is_in_depot()) {
		sleep()
	}

	rotate_unseen(3)
	rotate_unseen(3)

	// the game keeps running in the turned world
	ASSERT_TRUE(debug.rotate_map(3))
	rotate_wait_bus(pl)
	rotate_unseen(3)

	// single steps, all the way round
	for (local i = 0; i < 6; i++) {
		rotate_unseen(1)
	}

	// and the game running one step round
	ASSERT_TRUE(debug.rotate_map(1))
	rotate_wait_bus(pl)
	rotate_unseen(5)

	// clean up
	cnv.destroy(pl)
	NEXT_STEP() // make sure the convoy is destroyed
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(6, 9, 0)), null)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(6, 3, 0)), null)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(6, 8, 0)), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(0, 4, 0), coord3d(0, 7, 0), "" + wt_power), null)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 3, 0)), null)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(2, 3, 0)), null)
	TUNNEL_RIDGE(pl, 2, 4, 7, false)
	lower_hex_tile(pl, 11, 6, 0)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(5, 0, 0)), null)
	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(8, 0, 0)), null)
	rotate_remove_city(public_pl)
	rotate_remove_ways(public_pl, wt_rail)
	// the ramps, once the roads the bridge laid on their neighbours are gone
	ASSERT_EQUAL(command_x.grid_lower(pl, coord3d(4, 3, 1)), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(4, 2, 1), 1), null)
	ASSERT_EQUAL(command_x.grid_lower(pl, coord3d(4, 7, 1)), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(4, 6, 1), 1), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// The tiles of the house at `site`, as the script sees them, with their layouts.
function rotate_house_tiles(site)
{
	local house = tile_x(site.x, site.y, site.z).find_object(mo_building)
	ASSERT_TRUE(house != null)
	local tiles = []
	foreach (t in house.get_tile_list()) {
		tiles.append(rotate_str(t) + "/layout" + t.find_object(mo_building).get_layout())
	}
	tiles.sort()
	return tiles
}


// After each 60° step, TEST_RES_3x2 facing NE, which it has no images for,
// stands where building it anew puts it.
function test_world_rotate_house_turned()
{
	local public_pl = player_x(1)
	local site = coord3d(10, 6, 0)

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(3, 3, 0), "0"), null)
	ASSERT_EQUAL(command_x(tool_build_house).work(public_pl, site, "14TEST_RES_3x2"), null)
	local before = rotate_house_tiles(site)
	ASSERT_EQUAL(before.len(), 6)
	for (local i = 0; i < 6; i++) {
		ASSERT_TRUE(debug.rotate_map(1))
		ASSERT_SNAPSHOT_EQUAL(rotate_house_tiles(site), before)
		ASSERT_EQUAL(command_x(tool_remover).work(public_pl, site), null)
		ASSERT_EQUAL(command_x(tool_build_house).work(public_pl, site, "14TEST_RES_3x2"), null)
		ASSERT_SNAPSHOT_EQUAL(rotate_house_tiles(site), before)
	}

	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, site), null)
	clear_townhall_and_roads(public_pl, 3, 3)
	RESET_ALL_PLAYER_FUNDS()
}
