//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//


//
// test for halts/stops
//


function test_halt_build_rail_single_tile()
{
	local pl = player_x(0)
	local setslope = command_x.set_slope
	local stationbuilder = command_x(tool_build_station)
	local wayremover = command_x(tool_remove_way)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0] // road because it has double slopes available
	local station_desc = building_desc_x.get_available_stations(building_desc_x.station, wt_road, {} )[0]
	local bridge_desc = bridge_desc_x.get_available_bridges(wt_road)[0]

	// preconditions
	ASSERT_TRUE(road_desc != null)
	ASSERT_TRUE(station_desc != null)
	ASSERT_TRUE(bridge_desc != null)

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	local pos = coord3d(4, 2, 0)

	{
		foreach (sl in interesting_slopes()) {
			ASSERT_EQUAL(setslope(pl, pos, sl), sl != slope.flat ? null : "")
			ASSERT_EQUAL(stationbuilder.work(pl, pos, station_desc.get_name()), "No suitable way on the ground!")

			ASSERT_EQUAL(pl.get_current_maintenance(), 0)
			ASSERT_EQUAL(tile_x(pos.x, pos.y, pos.z).find_object(mo_building), null)
		}
	}

	ASSERT_EQUAL(setslope(pl, pos, slope.flat), null)

	// cannot build on non-flat tile
	{
		foreach (sl in interesting_slopes()) {
			if (sl == slope.flat) continue
			ASSERT_EQUAL(setslope(pl, pos, sl), null)

			// `slope.to_dir` returns a direction for any sloped shape
			// (including single-corner raises and the legacy east/west
			// diagonals); `slope.is_way` adds the way-buildability gate.
			local d = slope.to_dir(sl)
			if (slope.is_way(sl) && d != dir.none) {
				RESET_ALL_PLAYER_FUNDS()

				local c = dir.to_coord(dir.backward(d))
				local adjacent = pos + coord3d(c.x, c.y, 0)
				ASSERT_EQUAL(command_x.build_way(pl, adjacent, pos, road_desc, true), null)
				local old_maintenance = pl.get_current_maintenance()

				ASSERT_EQUAL(stationbuilder.work(pl, pos, station_desc.get_name()), "No suitable way on the ground!")
				ASSERT_EQUAL(pl.get_current_maintenance(), old_maintenance)
				ASSERT_EQUAL(tile_x(pos.x, pos.y, pos.z).find_object(mo_building), null)

				ASSERT_EQUAL(wayremover.work(pl, pos, adjacent, "" + wt_road), null)
			}
		}
	}

	ASSERT_EQUAL(setslope(pl, pos, slope.flat), null)

	// build on bridge
	{
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 0), slope.south_narrow), null)
		ASSERT_EQUAL(setslope(pl, coord3d(3, 4, 0), slope.north_narrow), null)
		ASSERT_EQUAL(command_x.build_bridge_at(pl, coord3d(3, 2, 0), bridge_desc), null)

		local old_maintenance = pl.get_current_maintenance()

		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(3, 3, 1), station_desc.get_name()), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(3, 3, 1)), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maintenance)

		// note z = 0 instead of 1
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(3, 2, 0), station_desc.get_name()), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(3, 2, 0)), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maintenance)

		// note z = 0 instead of 1
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(3, 4, 0), station_desc.get_name()), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(3, 4, 0)), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maintenance)

		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(3, 4, 0)), null)
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 0), slope.flat), null)
		ASSERT_EQUAL(setslope(pl, coord3d(3, 4, 0), slope.flat), null)

		ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	}

	// clean up
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_harbour()
{
	local pl = player_x(0)
	local stationbuilder = command_x(tool_build_station)
	local station_desc = building_desc_x.get_available_stations(building_desc_x.harbour, wt_water, good_desc_x.passenger)[0] // FIXME: null instead of pax fails
	local setclimate = command_x(tool_set_climate)
	local setslope = command_x.set_slope

	// build harbour on flat land: should fail
	{
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 3, 0), station_desc.get_name()), "Dock must be built on single slope!")
		ASSERT_EQUAL(tile_x(4, 3, 0).find_object(mo_building), null)
	}

	// build harbour on sloped land (not adjacent to water): should fail
	{
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0), slope.south_narrow), null)

		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 2, 0), station_desc.get_name()), "No suitable ground!")
		ASSERT_EQUAL(tile_x(4, 2, 0).find_object(mo_building), null)
	}

	// build harbour on sloped land adjacent to water: should succeed
	{
		ASSERT_EQUAL(setclimate.work(player_x(1), coord3d(4, 3, 0), coord3d(4, 3, 0), "" + cl_water), null)
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 2, 0), station_desc.get_name()), null)

		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 3, 0)), null)

		ASSERT_EQUAL(pl.get_current_maintenance(), 0)
		ASSERT_EQUAL(tile_x(4, 2, 0).find_object(mo_building), null)

		ASSERT_EQUAL(setclimate.work(player_x(1), coord3d(4, 3, 0), coord3d(4, 3, 0), "" + cl_mediterran), null)
	}

	// clean up
	ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0), slope.all_down_slope), null)
	RESET_ALL_PLAYER_FUNDS()
}


// A dock lies on its slope and lays no floor,
// so a way over it at the height of the raised corners is not in its way.
function test_halt_build_harbour_below_elevated_way()
{
	local pl = player_x(0)
	local shore = coord3d(4, 2, 0)
	local elevated = way_desc_x.get_available_ways(wt_monorail, st_elevated)[0]
	local above = coord3d(4, 1, 1)

	// four corners up, the edge to the water down
	raise_hex_tile(pl, 4, 1, 0)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, shore, hex_corner.E), null)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, shore, hex_corner.W), null)
	ASSERT_EQUAL(command_x.build_way(pl, above, shore, elevated, true), null)
	ASSERT_FALSE(square_x(4, 2).get_tile_at_height(1).is_empty())
	set_dock_water(pl, shore, dir.south, 1, cl_water)

	ASSERT_EQUAL(command_x(tool_build_station).work(pl, shore, "TEST_DOCK_1x1"), null)
	ASSERT_TRUE(tile_x(4, 2, 0).find_object(mo_building) != null)

	ASSERT_EQUAL(command_x(tool_remover).work(pl, shore), null)
	set_dock_water(pl, shore, dir.south, 1, cl_mediterran)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(4, 1, 2), coord3d(4, 2, 1), "" + wt_monorail), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, shore, hex_corner.E), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, shore, hex_corner.W), null)
	lower_hex_tile(pl, 4, 1, 0)
	RESET_ALL_PLAYER_FUNDS()
}


// The six directions a dock can face, in layout order: [direction to the
// water, shore slope with that edge low, layout of a lone dock with 16
// layouts].  Its images know S, SE, N and NW; NE and SW fold onto N and S.
function dock_faces()
{
	return [
		[dir.south,     slope.south_narrow,     15],
		[dir.southeast, slope.southeast_narrow, 14],
		[dir.north,     slope.north_narrow,      7],
		[dir.northwest, slope.northwest_narrow,  6],
		[dir.northeast, slope.northeast_narrow,  7],
		[dir.southwest, slope.southwest_narrow, 15],
	]
}


// Turn the `n` tiles in front of the shore tile `k`, along `face`, into
// water (`climate` = cl_water) or back into land (cl_mediterran).
function set_dock_water(pl, k, face, n, climate)
{
	local v = dir.to_coord(face)
	for (local i = 1; i <= n; i++) {
		local t = coord3d(k.x + v.x * i, k.y + v.y * i, 0)
		ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), t, t, "" + climate), null)
	}
}


// Number of buildings within 4 tiles of `k`.
function count_buildings_around(k)
{
	local n = 0
	for (local x = k.x - 4; x <= k.x + 4; x++) {
		for (local y = k.y - 4; y <= k.y + 4; y++) {
			if (square_x(x, y).get_ground_tile().find_object(mo_building) != null) n++
		}
	}
	return n
}


// The dock of `len` + 1 tiles that starts at the shore tile `k` and runs along
// `face` is the only building around `k`, and every tile of it has `layout`.
function ASSERT_DOCK_LINE(k, face, len, layout)
{
	local v = dir.to_coord(face)
	for (local i = 0; i <= len; i++) {
		local b = square_x(k.x + v.x * i, k.y + v.y * i).get_ground_tile().find_object(mo_building)
		ASSERT_TRUE(b != null)
		ASSERT_EQUAL(b.get_layout(), layout)
	}
	ASSERT_EQUAL(count_buildings_around(k), len + 1)
}


// A harbour on a shore slope of each hex direction builds along the line of
// water the slope faces.  pak64's rampShipStop (1 tile, 4 layouts),
// FreightShipStop (1 tile, 16 layouts), ShipStop (2 tiles) and LargeShipStop
// (4 tiles) cover the footprint going back to the shore tile for N, NE and
// NW, and the NE and SW faces, whose images are those of N and S.
function test_halt_build_harbour_all_directions()
{
	local pl = player_x(0)
	local k = coord3d(8, 8, 0)

	foreach (name in ["rampShipStop", "FreightShipStop", "ShipStop", "LargeShipStop"]) {
		local len = building_desc_x(name).get_size(0).y - 1

		foreach (side, f in dock_faces()) {
			local face = f[0]
			local layout = name == "FreightShipStop" ? f[2] : side
			set_dock_water(pl, k, face, max(len, 1), cl_water)
			ASSERT_EQUAL(command_x.set_slope(pl, k, f[1]), null)

			ASSERT_EQUAL(command_x(tool_build_station).work(pl, k, name), null)
			ASSERT_DOCK_LINE(k, face, len, layout)

			ASSERT_EQUAL(command_x(tool_remover).work(pl, k), null)
			ASSERT_EQUAL(count_buildings_around(k), 0)

			ASSERT_EQUAL(command_x.set_slope(pl, k, slope.flat), null)
			set_dock_water(pl, k, face, max(len, 1), cl_mediterran)
			RESET_ALL_PLAYER_FUNDS()
		}
	}
}


// Two FreightShipStops (16 layouts) on two shore tiles that meet beside
// S water, a narrow and a wide slope, join their platforms along the shore,
// whether it runs NE-SW or NW-SE, its mirror image.
// A step of the map turns their ends as building them there would.
function test_halt_build_harbour_line()
{
	local pl = player_x(0)
	local layout = function(k) {
		return square_x(k.x, k.y).get_ground_tile().find_object(mo_building).get_layout()
	}

	// b lies counterclockwise of the water from a
	foreach (shore in [
		[coord3d(8, 8, 0), slope.south_narrow, coord3d(9, 7, 0), slope.south_wide],
		[coord3d(8, 8, 0), slope.south_wide,   coord3d(9, 8, 0), slope.south_narrow],
	]) {
		local a = shore[0]
		local b = shore[2]
		foreach (k in [a, b]) {
			set_dock_water(pl, k, dir.south, 1, cl_water)
		}
		ASSERT_EQUAL(command_x.set_slope(pl, a, shore[1]), null)
		ASSERT_EQUAL(command_x.set_slope(pl, b, shore[3]), null)

		ASSERT_EQUAL(command_x(tool_build_station).work(pl, a, "FreightShipStop"), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, b, "FreightShipStop"), null)
		// 9 faces S, 4 is the end clockwise of the water, 2 the other
		ASSERT_EQUAL(layout(a), 9 + 4)
		ASSERT_EQUAL(layout(b), 9 + 2)

		for (local i = 0; i < 6; i++) {
			ASSERT_TRUE(debug.rotate_map(1))
			local turned = [layout(a), layout(b)]
			ASSERT_EQUAL(command_x(tool_remover).work(pl, b), null)
			ASSERT_EQUAL(layout(a) & 6, 6)
			ASSERT_EQUAL(command_x(tool_build_station).work(pl, b, "FreightShipStop"), null)
			ASSERT_EQUAL(layout(a), turned[0])
			ASSERT_EQUAL(layout(b), turned[1])
		}

		foreach (k in [a, b]) {
			ASSERT_EQUAL(command_x(tool_remover).work(pl, k), null)
		}
		ASSERT_EQUAL(count_buildings_around(a), 0)
		foreach (k in [a, b]) {
			ASSERT_EQUAL(command_x.set_slope(pl, k, slope.flat), null)
		}
		foreach (k in [a, b]) {
			set_dock_water(pl, k, dir.south, 1, cl_mediterran)
		}
	}
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_near_water()
{
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_water), null)

	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 3, 0), "LakeShipStop"), null)
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_mediterran), null)
	ASSERT_EQUAL(command_x(tool_remover).work(player_x(0), coord3d(4, 3, 0)), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_near_water_multiple_rotations()
{
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_water), null)
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(3, 3, 0), coord3d(3, 3, 0), "" + cl_water), null)

	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 3, 0), "LakeShipStop"), "More than one possibility to build this dock found.")
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_mediterran), null)
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(3, 3, 0), coord3d(3, 3, 0), "" + cl_mediterran), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_near_water_fixed_rotation_valid()
{
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_water), null)

	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 3, 0), "LakeShipStop,2"), null)
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_mediterran), null)
	ASSERT_EQUAL(command_x(tool_remover).work(player_x(0), coord3d(4, 3, 0)), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_near_water_fixed_rotation_invalid()
{
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_water), null)

	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 3, 0), "LakeShipStop,1"), "No suitable ground!")
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_mediterran), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_outside_map()
{
	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(-1, -1, 0), "LakeShipStop"), "")
	}

	// clean up
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_near_map_border_auto_rotation()
{
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 1, 0), coord3d(4, 1, 0), "" + cl_water), null)

	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 0, 0), "LakeShipStop"), null)
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 1, 0), coord3d(4, 0, 0), "" + cl_mediterran), null)
	ASSERT_EQUAL(command_x(tool_remover).work(player_x(0), coord3d(4, 0, 0)), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_near_map_border_fixed_rotation()
{
	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 0, 0), "LakeShipStop,2"), "No suitable ground!")
	}

	// clean up
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_on_bridge()
{
	ASSERT_EQUAL(command_x.set_slope(player_x(0), coord3d(4, 2, 0), slope.south_narrow), null)
	ASSERT_EQUAL(command_x.set_slope(player_x(0), coord3d(4, 4, 0), slope.north_narrow), null)
	ASSERT_EQUAL(command_x(tool_build_bridge).work(player_x(0), coord3d(4, 2, 0), coord3d(4, 4, 0), "Schiffhebewerk"), null)

	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 3, 1), "LakeShipStop"), "")
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remover).work(player_x(0), coord3d(4, 2, 0)), null)
	ASSERT_EQUAL(command_x.set_slope(player_x(0), coord3d(4, 2, 0), slope.flat), null)
	ASSERT_EQUAL(command_x.set_slope(player_x(0), coord3d(4, 4, 0), slope.flat), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_on_slope()
{
	ASSERT_EQUAL(command_x.set_slope(player_x(0), coord3d(4, 2, 0), slope.north_narrow), null)

	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 2, 0), "LakeShipStop"), "No suitable ground!")
	}

	// clean up
	ASSERT_EQUAL(command_x.set_slope(player_x(0), coord3d(4, 2, 0), slope.flat), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_near_cliff()
{
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_water), null)
	ASSERT_EQUAL(command_x.set_slope(player_x(0), coord3d(4, 3, 0), slope.all_up_slope), null)

	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 3, 1), "LakeShipStop"), "No suitable ground!")
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_mediterran), null)
	ASSERT_EQUAL(command_x.set_slope(player_x(0), coord3d(4, 3, 1), slope.all_down_slope), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_in_water()
{
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_water), null)

	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 2, 0), "LakeShipStop"), "No suitable ground!")
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(4, 2, 0), coord3d(4, 2, 0), "" + cl_mediterran), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_flat_dock_occupied()
{
	ASSERT_EQUAL(command_x(tool_add_city).work(player_x(1), coord3d(8, 8, 0), "0"), null)
	ASSERT_EQUAL(command_x(tool_build_house).work(player_x(1), coord3d(4, 2, 0), "11RES_01_23"), null)

	{
		ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(4, 2, 0), "LakeShipStop"), "No suitable ground!")
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remover).work(player_x(1), coord3d(4, 2, 0)), null)
	ASSERT_EQUAL(command_x(tool_remover).work(player_x(1), coord3d(8, 8, 0)), null); // remove city
	clear_seed_roads(player_x(1), 8, 8); // founding road seeds on a random hex face
	RESET_ALL_PLAYER_FUNDS();
}


// A flat dock on a beach facing each hex direction: LakeShipStop is one tile,
// TEST_FLAT_DOCK_1x3 (tests/test-pak) three.  The long one builds along the
// line of water, for N, NE and NW with the building starting at the far end.
function test_halt_build_flat_dock_all_directions()
{
	local pl = player_x(0)
	local k = coord3d(8, 8, 0)

	foreach (name in ["LakeShipStop", "TEST_FLAT_DOCK_1x3"]) {
		local len = building_desc_x(name).get_size(0).y - 1

		foreach (side, f in dock_faces()) {
			local face = f[0]
			set_dock_water(pl, k, face, max(len, 1), cl_water)

			ASSERT_EQUAL(command_x(tool_build_station).work(pl, k, name), null)
			ASSERT_DOCK_LINE(k, face, len, side)

			ASSERT_EQUAL(command_x(tool_remover).work(pl, k), null)
			ASSERT_EQUAL(count_buildings_around(k), 0)

			set_dock_water(pl, k, face, max(len, 1), cl_mediterran)
			RESET_ALL_PLAYER_FUNDS()
		}
	}
}


// A flat dock's parameter names the side its water lies on,
// also for TEST_FLAT_DOCK_16L (tests/test-pak), whose layouts name images.
function test_halt_build_flat_dock_fixed_sides()
{
	local pl = player_x(0)
	local k = coord3d(8, 8, 0)

	foreach (f in dock_faces()) {
		set_dock_water(pl, k, f[0], 1, cl_water)
	}
	foreach (side, f in dock_faces()) {
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, k, "TEST_FLAT_DOCK_16L," + side), null)
		ASSERT_DOCK_LINE(k, f[0], 0, f[2])
		ASSERT_EQUAL(command_x(tool_remover).work(pl, k), null)
	}
	foreach (f in dock_faces()) {
		set_dock_water(pl, k, f[0], 1, cl_mediterran)
	}
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_air()
{
	local pl = player_x(0)
	local runway = way_desc_x.get_available_ways(wt_air, st_runway)[0]
	local taxiway = way_desc_x.get_available_ways(wt_air, st_flat)[0]
	local airhalt = building_desc_x("AirStop")

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(5, 5, 0), coord3d(5, 7, 0), runway, true), null)

	// air halts must be on taxiways (contrary to the untranslated error message)
	{
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(5, 5, 0), airhalt), "Flugzeughalt muss auf\nRunway liegen!\n")
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(5, 6, 0), airhalt), "Flugzeughalt muss auf\nRunway liegen!\n")
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(5, 7, 0), airhalt), "Flugzeughalt muss auf\nRunway liegen!\n")
	}

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(5, 6, 0), coord3d(3, 6, 0), taxiway, true), null)

	// not in the middle of a taxiway
	{
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 6, 0), airhalt), "No terminal station here!")
	}

	// end of taxiway -> success
	{
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(3, 6, 0), airhalt), null)

		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(3, 6, 0)), null)
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(3, 6, 0), coord3d(5, 6, 0), "" + wt_air), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(5, 5, 0), coord3d(5, 7, 0), "" + wt_air), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_multi_tile()
{
	local pl = player_x(0)
	local road = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local station_desc = building_desc_x.get_available_stations(building_desc_x.station, wt_road, {})[0]
	local bridge_desc = bridge_desc_x.get_available_bridges(wt_road)[0]

	// 2 adjacent tiles
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 1, 0), coord3d(2, 3, 0), road, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 1, 0), coord3d(3, 3, 0), road, true), null)

		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(2, 2, 0), station_desc.get_name()), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(3, 2, 0), station_desc.get_name()), null)

		local halt = halt_x.get_halt(coord3d(2, 2, 0), pl)
		ASSERT_TRUE(halt != null)
		ASSERT_EQUAL(tile_x(2, 2, 0).get_halt().get_name(), tile_x(3, 2, 0).get_halt().get_name()) // check that this is really the same halt
		ASSERT_EQUAL(halt.get_owner().get_name(), pl.get_name())
		ASSERT_EQUAL(halt.is_connected(halt, good_desc_x.passenger), 1)
		ASSERT_TRUE(halt.accepts_good(good_desc_x.passenger))
		ASSERT_FALSE(halt.accepts_good(good_desc_x.mail))

		ASSERT_EQUAL(halt.get_arrived()[0], 0)
		ASSERT_EQUAL(halt.get_departed()[0], 0)
		ASSERT_EQUAL(halt.get_waiting()[0], 0)
		ASSERT_EQUAL(halt.get_happy()[0], 0)
		ASSERT_EQUAL(halt.get_unhappy()[0], 0)
		ASSERT_EQUAL(halt.get_noroute()[0], 0)
		ASSERT_EQUAL(halt.get_convoys()[0], 0)
		ASSERT_EQUAL(halt.get_walked()[0], 0)
		ASSERT_EQUAL(halt.get_convoy_list().get_count(), 0)
		ASSERT_EQUAL(halt.get_line_list().get_count(), 0)
		ASSERT_EQUAL(halt.get_factory_list().len(), 0)

		local tile_list = halt.get_tile_list()
		local expected_tiles = [ tile_x(2, 2, 0), tile_x(3, 2, 0) ]

		foreach (t in tile_list) {
			ASSERT_TRUE(t.find_object(mo_building) != null)

			// expected_tiles.find(t) != null won't work
			ASSERT_EQUAL(expected_tiles.filter(@(idx, val) t.x == val.x && t.y == val.y && t.z == val.z).len(), 1)
		}

		ASSERT_EQUAL(halt.get_freight_to_dest(good_desc_x.passenger, coord(2, 2)), 0)
		ASSERT_EQUAL(halt.get_freight_to_halt(good_desc_x.passenger, halt), 0)

		// this also depends on the separate_halt_capacities setting
		ASSERT_EQUAL(halt.get_capacity(good_desc_x.passenger), 64)
		ASSERT_EQUAL(halt.get_capacity(good_desc_x.mail), 0)
		ASSERT_EQUAL(halt.get_capacity(good_desc_x("Kohle")), 0)
		ASSERT_EQUAL(halt.get_capacity(good_desc_x("nonexistent")), 0)

		ASSERT_EQUAL(halt.get_connections(good_desc_x.passenger).len(), 0)
		ASSERT_EQUAL(halt.get_connections(good_desc_x.mail).len(), 0)

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(2, 1, 0), coord3d(2, 3, 0), "" + wt_road), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(3, 1, 0), coord3d(3, 3, 0), "" + wt_road), null)
		RESET_ALL_PLAYER_FUNDS()
	}

	// 2 tiles on top of each other
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 4, 0), coord3d(4, 4, 0), road, true), null)
		ASSERT_EQUAL(command_x(tool_build_bridge).work(pl, coord3d(3, 3, 0), coord3d(3, 5, 0), bridge_desc.get_name()), null)

		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(3, 4, 0), station_desc.get_name()), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(3, 4, 1), station_desc.get_name()), null)

		local lower_halt = halt_x.get_halt(coord3d(3, 4, 0), pl)
		local upper_halt = halt_x.get_halt(coord3d(3, 4, 1), pl)

		ASSERT_EQUAL(lower_halt.get_name(), upper_halt.get_name())
		ASSERT_EQUAL(lower_halt.get_tile_list().len(), 2)

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(2, 4, 0), coord3d(4, 4, 0), "" + wt_road), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(3, 2, 0), coord3d(3, 6, 0), "" + wt_road), null)
	}

	RESET_ALL_PLAYER_FUNDS()

	local old_cash = pl.get_cash()[0]
	ASSERT_EQUAL(old_cash, 200*1000)

	// 16x16 station
	{
		for (local x = 0; x < 16; ++x) {
			ASSERT_EQUAL(command_x.build_way(pl, coord3d(x, 0, 0), coord3d(x, 15, 0), road, true), null)
			for (local y = 0; y < 16; ++y) {
				ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(x, y, 0), station_desc.get_name()), null)
			}
		}

		ASSERT_EQUAL(pl.get_current_maintenance(), 16*16*(road.get_maintenance() + station_desc.get_maintenance()))
		ASSERT_EQUAL(pl.get_cash()[0]*100, old_cash*100 - 16*16*(road.get_cost() + station_desc.get_cost()))

		local halt = halt_x.get_halt(coord3d(0, 0, 0), pl)
		ASSERT_TRUE(halt != null)
		ASSERT_TRUE(halt.accepts_good(good_desc_x.passenger))
		ASSERT_FALSE(halt.accepts_good(good_desc_x.mail))
		ASSERT_EQUAL(halt.is_connected(halt, good_desc_x.passenger), 1)
		ASSERT_EQUAL(halt.is_connected(halt, good_desc_x.mail), 1)

		for (local x = 0; x < 16; ++x) {
			ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(x, 0, 0), coord3d(x, 15, 0), "" + wt_road), null)
		}

		ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	}

	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_terminal_stop_all_directions()
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local centre = coord3d(4, 4, 0)

	// CarStop is pak64's 4-layout terminal stop; the road's far tile
	// is a dead end facing back along d
	foreach (d in dir.nsew) {
		local tip = centre + dir.to_coord(d)
		ASSERT_EQUAL(command_x.build_way(pl, centre, tip, road_desc, true), null)
		local road = tile_x(tip.x, tip.y, tip.z).get_way(wt_road)
		local dead_end = road.get_image_slot_id()
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, tip, "CarStop"), null)
		ASSERT_EQUAL(road.get_image_slot_id(), dead_end)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, centre, tip, "" + wt_road), null)
	}

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// A track that ends at a through stop, and the way object over it, look like
// the through track before it, and like a dead end again without the stop.
function test_halt_track_end_reaches_platform_end()
{
	local pl = player_x(0)
	local rail = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	local station = building_desc_x.get_available_stations(building_desc_x.station, wt_rail, good_desc_x.passenger)[0]
	local centre = coord3d(5, 5, 0)
	// the slot too, as pak64 has no image of its own for every one
	local look = function(k) {
		local t = tile_x(k.x, k.y, k.z)
		local track = t.get_way(wt_rail)
		return track.get_image_slot_id() + "/" + track.get_image() + "/" + t.find_object(mo_wayobj).get_image()
	}

	foreach (d in dir.nsew) {
		local from = centre + dir.to_coord(dir.backward(d))
		local tip = centre + dir.to_coord(d)
		ASSERT_EQUAL(command_x.build_way(pl, from, tip, rail, true), null)
		ASSERT_EQUAL(command_x.build_wayobj(pl, from, tip, wayobj_desc_x("test_wayobj_hex")), null)
		local dead_end = look(tip)
		ASSERT_TRUE(dead_end != look(centre))

		ASSERT_EQUAL(command_x(tool_build_station).work(pl, tip, station.get_name()), null)
		ASSERT_EQUAL(look(tip), look(centre))

		ASSERT_EQUAL(command_x(tool_remover).work(pl, tip), null)
		ASSERT_EQUAL(look(tip), dead_end)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, from, tip, "" + wt_rail), null)
	}

	RESET_ALL_PLAYER_FUNDS()
}


// building_desc_t::adjust_layout folds layouts 4 / 5 (NE / SW) onto 2 / 0
// (N / S) for a descriptor with 4 or fewer layouts, so the stored layout
// of a NE or SW terminal stop reads as an N or S one.  The road builder
// must take the direction from the way instead: the road along the stop's
// own axis stays buildable, a road from any other side is refused.
function test_halt_terminal_stop_third_axis()
{
	local pl = player_x(0)
	local roads = get_slow_and_fast_road()
	local stop = coord3d(8, 8, 0)

	foreach (face in [dir.northeast, dir.southwest]) {
		// dead end whose only exit is `face`
		local out = stop + dir.to_coord(face)
		ASSERT_EQUAL(command_x.build_way(pl, stop, out, roads[0], true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, stop, "CarStop"), null)
		ASSERT_EQUAL(way_dirs_at(stop, wt_road), face)

		// upgrade the road into the stop along its axis
		ASSERT_EQUAL(command_x.build_way(pl, stop, out, roads[1], true), null)
		ASSERT_EQUAL(tile_x(stop.x, stop.y, stop.z).get_way(wt_road).get_desc().get_name(), roads[1].get_name())
		ASSERT_EQUAL(way_dirs_at(stop, wt_road), face)
		ASSERT_EQUAL(way_dirs_at(out, wt_road), dir.backward(face))

		// no road from the other five sides, the stop stays a dead end
		foreach (d in dir.nsew) {
			if (d == face) continue
			local side = stop + dir.to_coord(d)
			ASSERT_EQUAL(command_x.build_way(pl, side, stop, roads[0], true), "A building blocks the construction")
			ASSERT_EQUAL(way_dirs_at(stop, wt_road), face)
			ASSERT_EQUAL(way_dirs_at(side, wt_road), 0)
		}

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, stop, out, "" + wt_road), null)
	}

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// TEST_TERMINAL_6L (tests/test-pak) has a layout for every hex side, so
// unlike CarStop it keeps facing NE or SW after its road is gone: only
// its own side takes a road again.
function test_halt_terminal_stop_six_layouts()
{
	local pl = player_x(0)
	local road = get_slow_and_fast_road()[0]
	local stop = coord3d(8, 8, 0)
	local layouts = [[dir.south, 0], [dir.southeast, 1], [dir.north, 2],
		[dir.northwest, 3], [dir.northeast, 4], [dir.southwest, 5]]

	foreach (f in layouts) {
		local face = f[0]
		local out = stop + dir.to_coord(face)
		ASSERT_EQUAL(command_x.build_way(pl, stop, out, road, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, stop, "TEST_TERMINAL_6L"), null)
		ASSERT_EQUAL(tile_x(stop.x, stop.y, stop.z).find_object(mo_building).get_layout(), f[1])

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, out, out, "" + wt_road), null)
		ASSERT_EQUAL(way_dirs_at(stop, wt_road), 0)
		foreach (d in dir.nsew) {
			if (d == face) continue
			local side = stop + dir.to_coord(d)
			ASSERT_EQUAL(command_x.build_way(pl, side, stop, road, true), "A building blocks the construction")
		}
		ASSERT_EQUAL(command_x.build_way(pl, out, stop, road, true), null)
		ASSERT_EQUAL(way_dirs_at(stop, wt_road), face)

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, stop, out, "" + wt_road), null)
	}

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// A 12-layout through stop: layout 4 * axis + its platform ends, on each
// of the three axes, which the 8- and 16-layout encodings cannot tell.
function test_halt_through_stop_twelve_layouts()
{
	local pl = player_x(0)
	local road = get_slow_and_fast_road()[0]
	local mid = coord3d(8, 8, 0)
	local layout = function(k) {
		return tile_x(k.x, k.y, k.z).find_object(mo_building).get_layout()
	}

	foreach (axis, d in [dir.south, dir.southeast, dir.southwest]) {
		local v = dir.to_coord(d)
		ASSERT_EQUAL(command_x.build_way(pl, mid - v - v, mid + v + v, road, true), null)

		// a lone stop shows both ends of its platform
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, mid, "TEST_STOP_12L"), null)
		ASSERT_EQUAL(layout(mid), 4 * axis + 3)

		// three in a row: none in the middle, one at each end;
		// v points S, SE or SW, which is bit 0
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, mid - v, "TEST_STOP_12L"), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, mid + v, "TEST_STOP_12L"), null)
		ASSERT_EQUAL(layout(mid), 4 * axis)
		ASSERT_EQUAL(layout(mid + v), 4 * axis + 1)
		ASSERT_EQUAL(layout(mid - v), 4 * axis + 2)

		// removing one end gives its neighbour that end back
		ASSERT_EQUAL(command_x(tool_remover).work(pl, mid + v), null)
		ASSERT_EQUAL(layout(mid), 4 * axis + 1)

		ASSERT_EQUAL(command_x(tool_remover).work(pl, mid), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, mid - v), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, mid - v - v, mid + v + v, "" + wt_road), null)
	}

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_through_stop_platform_sides()
{
	local pl = player_x(0)
	local rail = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	local mid = coord3d(8, 8, 0)
	local layout = function(k) {
		return tile_x(k.x, k.y, k.z).find_object(mo_building).get_layout()
	}

	// at each of the six rotations of the map
	for (local turn = 0; turn < 6; turn++) {
		// v runs along the track towards S, SE or SW; the parallel track goes
		// through p, the neighbour of mid 60 degrees round from v
		foreach (axis, d in [[dir.south, dir.southeast], [dir.southeast, dir.northeast], [dir.southwest, dir.south]]) {
			local v = dir.to_coord(d[0])
			local p = mid + dir.to_coord(d[1])
			ASSERT_EQUAL(command_x.build_way(pl, mid - v - v, mid + v + v, rail, true), null)
			ASSERT_EQUAL(command_x.build_way(pl, p - v - v, p + v + v, rail, true), null)

			// a lone stop takes side 0; 12 more is the other side
			ASSERT_EQUAL(command_x(tool_build_station).work(pl, mid, "TEST_STOP_24L"), null)
			ASSERT_EQUAL(layout(mid), 4 * axis + 3)

			// one on the parallel track mirrors them, though it touches two
			ASSERT_EQUAL(command_x(tool_build_station).work(pl, mid - v, "TEST_STOP_24L"), null)
			ASSERT_EQUAL(command_x(tool_build_station).work(pl, mid + v, "TEST_STOP_24L"), null)
			ASSERT_EQUAL(command_x(tool_build_station).work(pl, p, "TEST_STOP_24L"), null)
			ASSERT_EQUAL(layout(p), 12 + 4 * axis + 3)

			// one further along that track keeps its side
			ASSERT_EQUAL(command_x(tool_build_station).work(pl, p + v, "TEST_STOP_24L"), null)
			ASSERT_EQUAL(layout(p + v), 12 + 4 * axis + 1)

			// the rotate tool moves the platform across the track
			ASSERT_EQUAL(command_x(tool_rotate_building).work(pl, mid), null)
			ASSERT_EQUAL(layout(mid), 12 + 4 * axis)

			foreach (k in [mid - v, mid, mid + v, p, p + v]) {
				ASSERT_EQUAL(command_x(tool_remover).work(pl, k), null)
			}
			ASSERT_EQUAL(command_x(tool_remove_way).work(pl, mid - v - v, mid + v + v, "" + wt_rail), null)
			ASSERT_EQUAL(command_x(tool_remove_way).work(pl, p - v - v, p + v + v, "" + wt_rail), null)
		}
		ASSERT_TRUE(debug.rotate_map(1))
	}

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// A step of the map turns a platform as building it there would: an end
// tile taken away and built again leaves the layouts as the step left them.
function test_halt_through_stop_turned()
{
	local pl = player_x(0)
	local rail = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	local mid = coord3d(8, 8, 0)
	local layout = function(k) {
		return tile_x(k.x, k.y, k.z).find_object(mo_building).get_layout()
	}

	foreach (d in [dir.south, dir.southeast, dir.southwest]) {
		local v = dir.to_coord(d)
		local platform = [mid - v, mid, mid + v]
		ASSERT_EQUAL(command_x.build_way(pl, mid - v - v, mid + v + v, rail, true), null)
		foreach (k in platform) {
			ASSERT_EQUAL(command_x(tool_build_station).work(pl, k, "TEST_STOP_24L"), null)
		}

		for (local i = 0; i < 6; i++) {
			ASSERT_TRUE(debug.rotate_map(1))
			local turned = platform.map(layout)
			ASSERT_EQUAL(command_x(tool_remover).work(pl, mid + v), null)
			ASSERT_EQUAL(command_x(tool_build_station).work(pl, mid + v, "TEST_STOP_24L"), null)
			foreach (j, k in platform) {
				ASSERT_EQUAL(layout(k), turned[j])
			}
		}

		foreach (k in platform) {
			ASSERT_EQUAL(command_x(tool_remover).work(pl, k), null)
		}
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, mid - v - v, mid + v + v, "" + wt_rail), null)
	}

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// A 9-layout through stop has one for each line of ribi_t::lines.
// On the six bends among them any other through stop is refused.
function test_halt_bend_stop_all_lines()
{
	local pl = player_x(0)
	local road = get_slow_and_fast_road()[0]
	local mid = coord3d(8, 8, 0)
	local build = @(name) command_x(tool_build_station).work(pl, mid, name)
	local lines = [
		[dir.south, dir.north], [dir.southeast, dir.northwest], [dir.southwest, dir.northeast],
		[dir.southeast, dir.north], [dir.south, dir.northeast], [dir.southwest, dir.southeast],
		[dir.northwest, dir.south], [dir.north, dir.southwest], [dir.northeast, dir.northwest],
	]

	foreach (layout, ends in lines) {
		local tiles = [mid + dir.to_coord(ends[0]), mid, mid + dir.to_coord(ends[1])]
		build_way_along(tiles, road)
		if (layout >= 3) {
			ASSERT_EQUAL(build("BusStop"), "No through station here!")
			ASSERT_EQUAL(build("TEST_STOP_12L"), "No through station here!")
			ASSERT_EQUAL(command_x.build_station(pl, mid, building_desc_x("BusStop"), 0), "No through station here!")
		}
		ASSERT_EQUAL(build("TEST_STOP_9L"), null)
		ASSERT_EQUAL(tile_x(mid.x, mid.y, mid.z).find_object(mo_building).get_layout(), layout)

		// the road goes on through its two ends only
		foreach (d in hex_edges) {
			local open = ends.find(d) != null
			ASSERT_EQUAL(command_x.build_way(pl, mid + dir.to_coord(d), mid, road, true), open ? null : "A building blocks the construction")
		}

		remove_from([mid])
		remove_way_along(tiles, wt_road)
	}

	// no line follows a 120 degree bend
	for (local i = 0; i < 6; i++) {
		local tiles = [mid + dir.to_coord(hex_edges[i]), mid, mid + dir.to_coord(hex_edges[(i + 1) % 6])]
		build_way_along(tiles, road)
		ASSERT_EQUAL(build("TEST_STOP_9L"), "No through station here!")
		remove_way_along(tiles, wt_road)
	}

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// A one-sided platform along a chord stays on its side of the track, though
// the first ends of its tiles alternate, and is mirrored on the track beside it.
// Turning the map changes neither, nor what a tile is built as.
function test_halt_bend_stop_platform()
{
	local pl = player_x(0)
	local rail = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	local layout = @(k) tile_x(k.x, k.y, k.z).find_object(mo_building).get_layout()

	for (local i = 0; i < 6; i++) {
		local track = chord_tiles(coord3d(8, 8, 0), i, 2)
		local beside = track.map(@(k) k + dir.to_coord(hex_edges[(i + 2) % 6]))
		// from the middle: the first end is ahead there, and behind on the next tiles
		local platform = [track[2], track[1], track[3]]
		local mirrored = [beside[2], beside[1], beside[3]]
		local middle = 4 * (3 + i)
		local next = 4 * (3 + (i + 3) % 6)

		build_way_along(track, rail)
		build_way_along(beside, rail)
		build_stops(platform, "TEST_STOP_72L")
		build_stops(mirrored, "TEST_STOP_72L")

		for (local turn = 0; turn < 6; turn++) {
			foreach (k, expected in [middle, 36 + next + 1, 36 + next + 2]) {
				ASSERT_EQUAL(layout(platform[k]), expected)
				ASSERT_EQUAL(layout(mirrored[k]), (expected + 36) % 72)
			}
			// removing an end gives its neighbour that end back
			remove_from([platform[2]])
			ASSERT_EQUAL(layout(platform[0]), middle + 1)
			ASSERT_TRUE(debug.rotate_map(1))
			build_stops([platform[2]], "TEST_STOP_72L")
		}

		remove_from(platform)
		remove_from(mirrored)
		remove_way_along(track, wt_rail)
		remove_way_along(beside, wt_rail)
	}

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// A platform runs on from a bend onto an axis, on the same side of the track.
function test_halt_bend_stop_joins_axis()
{
	local pl = player_x(0)
	local rail = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	local bend = coord3d(8, 8, 0)
	local axis = bend + dir.to_coord(dir.southwest)
	local tiles = [bend + dir.to_coord(dir.southeast), bend, axis, axis + dir.to_coord(dir.southwest)]
	local layout = @(k) tile_x(k.x, k.y, k.z).find_object(mo_building).get_layout()

	build_way_along(tiles, rail)
	build_stops([bend, axis], "TEST_STOP_72L")
	// both are left of the way from SW: open to SE, and to SW
	ASSERT_EQUAL(layout(bend), 4 * 5 + 2)
	ASSERT_EQUAL(layout(axis), 4 * 2 + 1)

	remove_from([bend, axis])
	remove_way_along(tiles, wt_rail)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// BusStop is pak64's 2-layout through stop.  On a NE-SW road it has to
// stay passable along the road and closed to the four sides.
function test_halt_through_stop_third_axis()
{
	local pl = player_x(0)
	local roads = get_slow_and_fast_road()
	local mid = coord3d(8, 8, 0)
	local sw = mid + dir.to_coord(dir.southwest)
	local ne = mid + dir.to_coord(dir.northeast)

	ASSERT_EQUAL(command_x.build_way(pl, sw, ne, roads[0], true), null)
	ASSERT_EQUAL(command_x(tool_build_station).work(pl, mid, "BusStop"), null)
	ASSERT_EQUAL(way_dirs_at(mid, wt_road), dir.northeast_southwest)

	// extend the road through the platform at both ends
	local far_sw = sw + dir.to_coord(dir.southwest)
	local far_ne = ne + dir.to_coord(dir.northeast)
	ASSERT_EQUAL(command_x.build_way(pl, far_sw, far_ne, roads[1], true), null)
	ASSERT_EQUAL(way_dirs_at(far_sw, wt_road), dir.northeast)
	ASSERT_EQUAL(way_dirs_at(sw, wt_road), dir.northeast_southwest)
	ASSERT_EQUAL(way_dirs_at(mid, wt_road), dir.northeast_southwest)
	ASSERT_EQUAL(way_dirs_at(ne, wt_road), dir.northeast_southwest)
	ASSERT_EQUAL(way_dirs_at(far_ne, wt_road), dir.southwest)
	ASSERT_EQUAL(tile_x(mid.x, mid.y, mid.z).get_way(wt_road).get_desc().get_name(), roads[1].get_name())

	// no road from the sides
	foreach (d in [dir.southeast, dir.south, dir.northwest, dir.north]) {
		local side = mid + dir.to_coord(d)
		ASSERT_EQUAL(command_x.build_way(pl, side, mid, roads[0], true), "A building blocks the construction")
		ASSERT_EQUAL(way_dirs_at(mid, wt_road), dir.northeast_southwest)
		ASSERT_EQUAL(way_dirs_at(side, wt_road), 0)
	}

	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, far_sw, far_ne, "" + wt_road), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// A stop whose road is gone has no way to read its direction from and
// falls back to the stored layout.  That is exact for the directions
// adjust_layout does not fold (S, SE, N, NW for a terminal stop, N-S and
// SE-NW for a through one).  A NE or SW terminal stop folds onto N or S
// and loses its direction together with its road.
function test_halt_stop_reconnect_after_road_removed()
{
	local pl = player_x(0)
	local road = get_slow_and_fast_road()[0]
	local stop = coord3d(8, 8, 0)

	// terminal: only the stop's own side takes a road again
	foreach (face in [dir.south, dir.southeast, dir.north, dir.northwest]) {
		local out = stop + dir.to_coord(face)
		ASSERT_EQUAL(command_x.build_way(pl, stop, out, road, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, stop, "CarStop"), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, out, out, "" + wt_road), null)
		ASSERT_EQUAL(way_dirs_at(stop, wt_road), 0)

		foreach (d in dir.nsew) {
			if (d == face) continue
			local side = stop + dir.to_coord(d)
			ASSERT_EQUAL(command_x.build_way(pl, side, stop, road, true), "A building blocks the construction")
		}
		ASSERT_EQUAL(command_x.build_way(pl, out, stop, road, true), null)
		ASSERT_EQUAL(way_dirs_at(stop, wt_road), face)

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, stop, out, "" + wt_road), null)
	}

	// through: only the stop's own axis takes a road again
	foreach (axis in [[dir.south, dir.north], [dir.southeast, dir.northwest]]) {
		local far = stop + dir.to_coord(axis[0])
		local near = stop + dir.to_coord(axis[1])
		ASSERT_EQUAL(command_x.build_way(pl, far, near, road, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, stop, "BusStop"), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, far, far, "" + wt_road), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, near, near, "" + wt_road), null)
		ASSERT_EQUAL(way_dirs_at(stop, wt_road), 0)

		foreach (d in dir.nsew) {
			if (d == axis[0] || d == axis[1]) continue
			local side = stop + dir.to_coord(d)
			ASSERT_EQUAL(command_x.build_way(pl, side, stop, road, true), "A building blocks the construction")
		}
		ASSERT_EQUAL(command_x.build_way(pl, far, near, road, true), null)
		ASSERT_EQUAL(way_dirs_at(stop, wt_road), axis[0] | axis[1])

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, far, near, "" + wt_road), null)
	}

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// Tile layouts of three adjacent stops with 16 layouts (pak64's GCGTrainStop) on a
// rail line along `ends` = [lower end, upper end]: first the stops [lower,
// middle, upper] after the middle one was built first, then [lower, upper]
// once the middle one is removed.  A 16-layout stop's layout has an end bit
// for every side no other stop continues the platform on, so the layouts tell
// whether the stops found each other along the line.
function platform_layouts(ends)
{
	local pl = player_x(0)
	local rail = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	local step = dir.to_coord(ends[1])
	local tiles = []
	for (local i = -2; i <= 2; i++) {
		tiles.append(coord3d(8 + step.x * i, 8 + step.y * i, 0))
	}
	local layout_at = @(t) tile_x(t.x, t.y, t.z).find_object(mo_building).get_layout()

	ASSERT_EQUAL(command_x.build_way(pl, tiles[0], tiles[4], rail, true), null)
	foreach (i in [2, 1, 3]) {
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, tiles[i], "GCGTrainStop"), null)
	}
	local built = [layout_at(tiles[1]), layout_at(tiles[2]), layout_at(tiles[3])]

	ASSERT_EQUAL(command_x(tool_remover).work(pl, tiles[2]), null)
	local cut = [layout_at(tiles[1]), layout_at(tiles[3])]

	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, tiles[0], tiles[4], "" + wt_rail), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()

	return { built = built, cut = cut }
}


// The stored layout of a through stop has a bit for the N-S / SE-NW axis
// only, so a platform on the NE-SW axis has to find its neighbours along
// the way instead: building the middle stop first and the ends after, then
// removing the middle one, it has to end up with the layouts of the same
// platform on the SE-NW axis.
function test_halt_platform_end_layouts_third_axis()
{
	local reference = platform_layouts([dir.southeast, dir.northwest])
	local third = platform_layouts([dir.southwest, dir.northeast])

	// the reference is a real platform: the ends differ from the middle,
	// and from what they show once the middle is gone
	ASSERT_TRUE(reference.built[0] != reference.built[1])
	ASSERT_TRUE(reference.built[2] != reference.built[1])
	ASSERT_TRUE(reference.cut[0] != reference.built[0])
	ASSERT_TRUE(reference.cut[1] != reference.built[2])

	for (local i = 0; i < 3; i++) {
		ASSERT_EQUAL(third.built[i], reference.built[i])
	}
	for (local i = 0; i < 2; i++) {
		ASSERT_EQUAL(third.cut[i], reference.cut[i])
	}
}


function test_halt_build_multi_mode()
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local rail_desc = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	local pax_stop    = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local pax_station = building_desc_x.get_available_stations(building_desc_x.station, wt_rail, good_desc_x.passenger)[0]

	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 3, 0), coord3d(4, 4, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(5, 3, 0), coord3d(5, 4, 0), rail_desc, true), null)

		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(4, 4, 0), pax_stop.get_name()), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(5, 4, 0), pax_station.get_name()), null)

		ASSERT_EQUAL(halt_x.get_halt(coord3d(4, 4, 0), pl).get_name(), halt_x.get_halt(coord3d(5, 4, 0), pl).get_name())

		local halt = halt_x.get_halt(coord3d(4, 4, 0), pl)
		ASSERT_EQUAL(halt.get_capacity(good_desc_x.passenger), 64)
		ASSERT_TRUE(halt.accepts_good(good_desc_x.passenger))

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(4, 4, 0), coord3d(4, 3, 0), "" + wt_road), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(5, 4, 0), coord3d(5, 3, 0), "" + wt_rail), null)
	}

	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_multi_player()
{
	local pl = player_x(0)
	local public_pl = player_x(1)

	// create another player
	local pl2 = create_company(2)
	ASSERT_EQUAL(pl2.is_active(), true)

	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halt  = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]

	{
		ASSERT_EQUAL(command_x.build_way(public_pl, coord3d(4, 4, 0), coord3d(3, 4, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl,        coord3d(4, 4, 0), pax_halt.get_name()), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl2, coord3d(3, 4, 0), pax_halt.get_name()), null)

		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 4, 0), pl) != null)
		ASSERT_TRUE(halt_x.get_halt(coord3d(3, 4, 0), pl) == null)

		local my_halt = halt_x.get_halt(coord3d(4, 4, 0), pl)
		local my2_halt = halt_x.get_halt(coord3d(3, 4, 0), pl2)
		ASSERT_TRUE(my_halt != null)
		ASSERT_TRUE(my2_halt != null)

		ASSERT_TRUE(my_halt.get_name() != my2_halt.get_name())
		ASSERT_EQUAL(my_halt.get_tile_list().len(), 1)
		ASSERT_EQUAL(my2_halt.get_tile_list().len(), 1)

		ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, coord3d(4, 4, 0), coord3d(3, 4, 0), "" + wt_road), null)
	}

	// now joint by tool
	{
		ASSERT_EQUAL(command_x.build_way(public_pl, coord3d(4, 4, 0), coord3d(3, 4, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl,        coord3d(4, 4, 0), pax_halt.get_name()), null)
		local my_halt = halt_x.get_halt(coord3d(4, 4, 0), pl)
		ASSERT_TRUE(my_halt != null)
		ASSERT_FALSE(my_halt.can_use_halt(pl2))
		
		// now building second halt => should autojoin
		ASSERT_EQUAL(command_x(tool_build_station).work(pl2, coord3d(3, 4, 0), pax_halt.get_name()), null)
		local my_halt2 = halt_x.get_halt(coord3d(3, 4, 0), pl2)
		ASSERT_TRUE(my_halt2 != null)
		ASSERT_FALSE(my_halt2.can_use_halt(pl))

		ASSERT_TRUE(my_halt.get_name() != my_halt2.get_name())
		ASSERT_EQUAL(my_halt.get_tile_list().len(), 1)
		ASSERT_EQUAL(my_halt2.get_tile_list().len(), 1)
		
		my_halt.set_permissions(my_halt,4+1);
		ASSERT_EQUAL(my_halt.get_permissions(), 5)
		ASSERT_TRUE(my_halt.can_use_halt(pl2))

		local mergehalt  = command_x(tool_merge_stop)
		ASSERT_EQUAL(mergehalt.work(pl2, coord3d(4, 4, 0), coord3d(3, 4, 0), ""), null)

		// since the halthandle may have become invalid after merge
		my_halt = halt_x.get_halt(coord3d(4, 4, 0), pl)
		ASSERT_TRUE(my_halt != null)
		my_halt2 = halt_x.get_halt(coord3d(3, 4, 0), pl2)
		ASSERT_TRUE(my_halt2 != null)

		ASSERT_TRUE(my_halt.get_name() == my_halt2.get_name())
		ASSERT_EQUAL(my_halt.get_tile_list().len(), 2)
		ASSERT_EQUAL(my_halt2.get_tile_list().len(), 2)

		ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, coord3d(4, 4, 0), coord3d(3, 4, 0), "" + wt_road), null)
	}

	// now autojoing
	{
		ASSERT_EQUAL(command_x.build_way(public_pl, coord3d(4, 4, 0), coord3d(3, 4, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl,        coord3d(4, 4, 0), pax_halt.get_name()), null)
		local my_halt = halt_x.get_halt(coord3d(4, 4, 0), pl)
		ASSERT_TRUE(my_halt != null)
		my_halt.set_permissions(my_halt,4+1);
		ASSERT_EQUAL(my_halt.get_permissions(), 5)
		ASSERT_TRUE(my_halt.can_use_halt(pl2))

		// now building second halt => should autojoin
		ASSERT_EQUAL(command_x(tool_build_station).work(pl2, coord3d(3, 4, 0), pax_halt.get_name()), null)
		local pub_halt = halt_x.get_halt(coord3d(3, 4, 0), pl)
		ASSERT_TRUE(pub_halt != null)

		ASSERT_TRUE(my_halt.get_name() == pub_halt.get_name())
		ASSERT_EQUAL(my_halt.get_tile_list().len(), 2)
		ASSERT_EQUAL(pub_halt.get_tile_list().len(), 2)

		remove_company(pl2)
		ASSERT_EQUAL(my_halt.get_tile_list().len(), 1)

		ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, coord3d(4, 4, 0), coord3d(3, 4, 0), "" + wt_road), null)
	}

	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_separate()
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halt  = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]

	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(5, 4, 0), coord3d(3, 4, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(5, 4, 0), pax_halt.get_name()), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(3, 4, 0), pax_halt.get_name()), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(4, 4, 0), pax_halt.get_name()), null)

		local halt3 = halt_x.get_halt(coord3d(3, 4, 0), pl)
		local halt4 = halt_x.get_halt(coord3d(4, 4, 0), pl)
		local halt5 = halt_x.get_halt(coord3d(5, 4, 0), pl)

		ASSERT_TRUE(halt3 != null)
		ASSERT_TRUE(halt4 != null)
		ASSERT_TRUE(halt5 != null)

		ASSERT_TRUE(halt3.get_name() != halt5.get_name())
		ASSERT_TRUE(halt4.get_name() == halt5.get_name())
		ASSERT_TRUE(halt4.get_name() != halt3.get_name())

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(5, 4, 0), coord3d(3, 4, 0), "" + wt_road), null)
	}

	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_near_factory()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halt     = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local freight_halt = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x("Kohle"))[0]
	local remover = command_x(tool_remover)

	// build coal mine + coal power plant, then link them
	ASSERT_EQUAL(build_factory(pl, coord3d(0, 0, 0), 1, 0, 1024, "Kohlegrube"), null)

	{
		// also depends on station catchment area size
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 4, 0), coord3d(4, 3, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(4, 4, 0), pax_halt.get_name()), null)

		local halt = halt_x.get_halt(coord3d(4, 4, 0), pl)
		ASSERT_TRUE(halt != null)
		ASSERT_EQUAL(halt.get_factory_list().len(), 1)
		ASSERT_EQUAL(halt.get_factory_list()[0].get_name(), "Coal mine")

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(4, 4, 0), coord3d(4, 3, 0), "" + wt_road), null)
	}

	{
		// catchment is the hex disc, not the axial square: (5, 5) is only
		// 3 axial steps from the mine's corner tile (2, 2), but 6 hex
		// steps (third-axis offset), so with coverage 4 it must not link
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(5, 5, 0), coord3d(5, 4, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(5, 5, 0), pax_halt.get_name()), null)

		local halt = halt_x.get_halt(coord3d(5, 5, 0), pl)
		ASSERT_TRUE(halt != null)
		ASSERT_EQUAL(halt.get_factory_list().len(), 0)

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(5, 5, 0), coord3d(5, 4, 0), "" + wt_road), null)
	}

	ASSERT_EQUAL(remover.work(public_pl, coord3d(0, 0, 0)), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_near_factories()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halt     = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local freight_halt = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x("Kohle"))[0]
	local remover = command_x(tool_remover)

	// build coal mine + coal power plant, then link them
	ASSERT_EQUAL(build_factory(pl, coord3d(0, 0, 0), 1, 0, 1024, "Kohlegrube"), null)
	ASSERT_EQUAL(build_factory(pl, coord3d(6, 6, 0), 1, 0, 1024, "Kohlekraftwerk"), null)
	ASSERT_EQUAL(command_x(tool_link_factory).work(pl, coord3d(0, 0, 0), coord3d(6, 6, 0), ""), null)

	{
		// also depends on station catchment area size
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 4, 0), coord3d(4, 3, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(4, 4, 0), pax_halt.get_name()), null)

		local halt = halt_x.get_halt(coord3d(4, 4, 0), pl)
		ASSERT_TRUE(halt != null)
		ASSERT_EQUAL(halt.get_factory_list().len(), 2)
		ASSERT_EQUAL(halt.get_factory_list()[0].get_name(), "Coal power station")
		ASSERT_EQUAL(halt.get_factory_list()[1].get_name(), "Coal mine")

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(4, 4, 0), coord3d(4, 3, 0), "" + wt_road), null)
	}

	// this only works with catchment area size of 4
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(0, 7, 0), coord3d(1, 7, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(1, 7, 0), pax_halt.get_name()), null)

		local halt = halt_x.get_halt(coord3d(1, 7, 0), pl)
		ASSERT_TRUE(halt != null)
		ASSERT_EQUAL(halt.get_factory_list().len(), 0)

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(0, 7, 0), coord3d(1, 7, 0), "" + wt_road), null)
	}


	ASSERT_EQUAL(remover.work(public_pl, coord3d(0, 0, 0)), null)
	ASSERT_EQUAL(remover.work(public_pl, coord3d(6, 6, 0)), null)
	RESET_ALL_PLAYER_FUNDS()
}


// The per-square halt lists — the passenger/mail catchment — hold the hex
// disc koord_distance <= coverage (4 here), not the axial square: (2, 2)
// is already on the rim (a 60°-pair sum), (-4, 4) is too (120°-pair sum),
// and (3, 3) is outside at 6 steps despite |dx|, |dy| <= 4.
function test_halt_coverage_is_hex_disc()
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halt = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(7, 7, 0), coord3d(7, 6, 0), road_desc, true), null)
	ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(7, 7, 0), pax_halt.get_name()), null)

	foreach (rim in [[4, 0], [0, 4], [-4, 4], [2, 2], [-2, -2]]) {
		ASSERT_EQUAL(square_x(7 + rim[0], 7 + rim[1]).get_halt_list().len(), 1)
	}
	foreach (outside in [[3, 3], [-3, -3], [5, 0], [-1, 5]]) {
		ASSERT_EQUAL(square_x(7 + outside[0], 7 + outside[1]).get_halt_list().len(), 0)
	}

	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(7, 7, 0), coord3d(7, 6, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


// Station building has an explicit `ist_tunnel() && ist_karten_boden()`
// reject, so the 6-mouth scaffold fails on every mouth (as does
// `test_depot_build_on_tunnel_entrance`).
function test_halt_build_on_tunnel_entrance()
{
	local pl = player_x(0)
	local rail_tunnel = tunnel_desc_x.get_available_tunnels(wt_rail)[0]
	local station_desc = building_desc_x.get_available_stations(building_desc_x.station, wt_rail, good_desc_x.passenger)[0]
	local mouths = raise_hex_hill_with_six_mouths(pl, 4, 2, 0, rail_tunnel)

	foreach (p in mouths) {
		ASSERT_EQUAL(command_x.build_station(pl, p, station_desc), "No suitable way on the ground!")
	}

	local remover = command_x(tool_remover)
	remover.set_flags(2)
	ASSERT_EQUAL(remover.work(pl, mouths[0]), null)
	remover.set_flags(0)
	foreach (p in mouths) {
		ASSERT_TRUE(tile_x(p.x, p.y, 0).find_object(mo_tunnel) == null)
	}

	lower_hex_tile(pl, 4, 2, 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_on_bridge_end()
{
	local pl = player_x(0)
	local rail_bridge = bridge_desc_x.get_available_bridges(wt_rail)[0]
	local setslope = command_x.set_slope
	local station_desc = building_desc_x.get_available_stations(building_desc_x.station, wt_rail, good_desc_x.passenger)[0]

	// north-south direction
	{
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0), slope.south_narrow), null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 4, 0), slope.north_narrow), null)

		ASSERT_EQUAL(command_x.build_bridge_at(pl, coord3d(4, 2, 0), rail_bridge), null)
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 2, 0), station_desc), null)
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 4, 0), station_desc), null)

		// tool_remover removes halt first, then bridge, then depot (depot is automatically removed when destroying bridge)
		// So here we have to remove things on the tile twice (contrary to test_depot_build_on_bridge_end)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 2, 0)), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 2, 0)), null)

		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0), slope.flat), null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 4, 0), slope.flat), null)
	}

	// NW-SE direction (formerly "east-west" under square geometry; the
	// (3,3)→(5,3) vector is 2 × SE-neighbour step, so the bridge sits
	// on the hex NW-SE axis with low edges facing each other)
	{
		ASSERT_EQUAL(setslope(pl, coord3d(3, 3, 0), slope.southeast_narrow), null)
		ASSERT_EQUAL(setslope(pl, coord3d(5, 3, 0), slope.northwest_narrow), null)

		ASSERT_EQUAL(command_x.build_bridge_at(pl, coord3d(3, 3, 0), rail_bridge), null)
		ASSERT_EQUAL(command_x.build_depot(pl, coord3d(3, 3, 0), get_depot_by_wt(wt_rail)), null)
		ASSERT_EQUAL(command_x.build_depot(pl, coord3d(5, 3, 0), get_depot_by_wt(wt_rail)), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(3, 3, 0)), null)

		ASSERT_EQUAL(setslope(pl, coord3d(3, 3, 0), slope.flat), null)
		ASSERT_EQUAL(setslope(pl, coord3d(5, 3, 0), slope.flat), null)
	}

	// clean up
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_on_depot()
{
	local pl = player_x(0)
	local rail_desc = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	local station_desc = building_desc_x.get_available_stations(building_desc_x.station, wt_rail, good_desc_x.passenger)[0]
	local depot = get_depot_by_wt(wt_rail)

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), rail_desc, true), null)
	ASSERT_EQUAL(command_x.build_depot(pl, coord3d(4, 2, 0), depot), null)

	{
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 2, 0), station_desc), "No suitable ground!")
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 2, 0)), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_rail), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_station_invalid_param()
{
	// null default_param
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(0, 0, 0), null), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Error during initializing tool")
		}
		ASSERT_TRUE(error_caught)
	}

	// empty default_param
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(0, 0, 0), ""), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Error during initializing tool")
		}
		ASSERT_TRUE(error_caught)
	}

	// rotation information not a number
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(0, 0, 0), "foo,bar"), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Error during initializing tool")
		}
		ASSERT_TRUE(error_caught)
	}

	// rotation information number out of range 1
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(0, 0, 0), "foo,16"), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Error during initializing tool")
		}
		ASSERT_TRUE(error_caught)
	}

	// rotation information number out of range 2
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(0, 0, 0), "foo,-2"), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Error during initializing tool")
		}
		ASSERT_TRUE(error_caught)
	}

	// rotation information number out of range 3 (out of sint8 range)
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_build_station).work(player_x(0), coord3d(0, 0, 0), "foo,1000"), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Error during initializing tool")
		}
		ASSERT_TRUE(error_caught)
	}

	// clean up
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_station_extension()
{
	local pl = player_x(0)
	local setslope = command_x.set_slope
	local stationbuilder = command_x(tool_build_station)
	local wayremover = command_x(tool_remove_way)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0] // road because it has double slopes available
	local station_desc = building_desc_x.get_available_stations(building_desc_x.station, wt_road, {})[0]
	local stext_desc = building_desc_x.get_available_stations(building_desc_x.station_extension, wt_rail, good_desc_x.passenger)[0]
	local bridge_desc = bridge_desc_x.get_available_bridges(wt_road)[0]

	ASSERT_TRUE(station_desc != null)
	ASSERT_TRUE(stext_desc != null)
	ASSERT_TRUE(bridge_desc != null)
	ASSERT_TRUE(road_desc != null)

	// build station extension without station: should fail
	{
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 3, 0), stext_desc.get_name()), "Post muss neben\nHaltestelle\nliegen!\n")

		ASSERT_EQUAL(pl.get_current_maintenance(), 0)
		ASSERT_EQUAL(tile_x(4, 3, 0).find_object(mo_building), null)
	}

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), road_desc, true), null)
	ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 3, 0), station_desc.get_name()), null)
	local old_maintenance = pl.get_current_maintenance()

	// build station extension next to station: should succeed
	{
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(5, 3, 0), stext_desc.get_name()), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(5, 3, 0)), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maintenance)

		// and diagonal
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(5, 2, 0), stext_desc.get_name()), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(5, 2, 0)), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maintenance)
	}

	// build station extension on raised tile: should succeed
	{
		ASSERT_EQUAL(setslope(pl, coord3d(5, 3, 0), slope.all_up_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(5, 3, 1), slope.all_up_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(5, 3, 2), slope.all_up_slope), null)

		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(5, 3, 3), stext_desc.get_name()), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(5, 3, 3)), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maintenance)

		// up slope is automatically removed, from the grid too
		ASSERT_EQUAL(square_x(5, 3).get_tile_at_height(1), null)
		ASSERT_EQUAL(square_x(5, 3).get_tile_at_height(2), null)
		ASSERT_EQUAL(aitest_terrain_faults(coord(3, 1), coord(7, 5)), "")
	}

	{
		// diagonal too
		ASSERT_EQUAL(setslope(pl, coord3d(5, 2, 0), slope.all_up_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(5, 2, 1), slope.all_up_slope), null)

		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(5, 2, 2), stext_desc.get_name()), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(5, 2, 2)), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maintenance)

		// up slope is automatically removed, from the grid too
		ASSERT_EQUAL(square_x(5, 2).get_tile_at_height(1), null)
		ASSERT_EQUAL(square_x(5, 2).get_tile_at_height(2), null)
		ASSERT_EQUAL(aitest_terrain_faults(coord(3, 1), coord(7, 5)), "")
	}

	ASSERT_EQUAL(wayremover.work(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_road), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	// clean up
	RESET_ALL_PLAYER_FUNDS()
}


// A layout given to the station tool names a side, of six, also for
// pak64's one-tile MHzSmallStation, which has images for four.
function test_halt_station_extension_four_layouts_six_sides()
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local station_desc = building_desc_x.get_available_stations(building_desc_x.station, wt_road, {})[0]
	local stationbuilder = command_x(tool_build_station)
	local ext = coord3d(5, 3, 0)

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), road_desc, true), null)
	ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 3, 0), station_desc.get_name()), null)

	foreach (l in [0, 1, 2, 3, 4, 5, 6]) {
		ASSERT_EQUAL(stationbuilder.work(pl, ext, "MHzSmallStation," + l), null)
		ASSERT_EQUAL(tile_x(ext.x, ext.y, ext.z).find_object(mo_building).get_layout(), l % 6)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, ext), null)
	}

	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 3, 0)), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


// A station building of several tiles faces a side, not an axis, even with
// only two layouts, as pak64's VictorianStation (2x1) has.
function test_halt_station_extension_two_layouts_six_sides()
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local station_desc = building_desc_x.get_available_stations(building_desc_x.station, wt_road, {})[0]
	local stationbuilder = command_x(tool_build_station)
	local ext = coord3d(7, 5, 0)
	// where layouts S, SE, N, NW, NE and SW have their second tile
	local second = [dir.southeast, dir.northeast, dir.northwest, dir.southwest, dir.north, dir.south]

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 7, 0), coord3d(6, 5, 0), road_desc, true), null)
	ASSERT_EQUAL(stationbuilder.work(pl, coord3d(6, 5, 0), station_desc.get_name()), null)

	foreach (l, d in second) {
		if (d == dir.northwest) {
			continue // the stop is there
		}
		ASSERT_EQUAL(stationbuilder.work(pl, ext, "VictorianStation," + l), null)
		local other = ext + dir.to_coord(d)
		foreach (t in [ext, other]) {
			ASSERT_EQUAL(tile_x(t.x, t.y, 0).find_object(mo_building).get_layout(), l)
		}
		assert_turns_with_map()
		ASSERT_EQUAL(command_x(tool_remover).work(pl, ext), null)
		ASSERT_TRUE(tile_x(other.x, other.y, 0).find_object(mo_building) == null)
	}

	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(6, 5, 0)), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(4, 7, 0), coord3d(6, 5, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


// The 3x3 axial square around a stop holds two tiles that are not hex
// neighbours: (1,1) and (-1,-1) are two steps away.  (1,-1) and (-1,1) are.
function test_halt_stop_join_hex_neighbours_only()
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halt  = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local wayremover = command_x(tool_remove_way)

	// dx, dy, joins the stop at (4, 4)
	local cases = [ [1, 1, false], [-1, -1, false], [1, -1, true], [-1, 1, true] ]

	foreach (c in cases) {
		local k = coord3d(4 + c[0], 4 + c[1], 0)

		// each stop has its own one-tile road so that no way joins them
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 4, 0), coord3d(4, 3, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, k, coord3d(k.x, k.y - 1, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(4, 4, 0), pax_halt.get_name()), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, k, pax_halt.get_name()), null)

		local centre = halt_x.get_halt(coord3d(4, 4, 0), pl)
		local other  = halt_x.get_halt(k, pl)
		ASSERT_TRUE(centre != null)
		ASSERT_TRUE(other != null)
		if (c[2]) {
			ASSERT_EQUAL(other.get_name(), centre.get_name())
			ASSERT_EQUAL(centre.get_tile_list().len(), 2)
		}
		else {
			ASSERT_TRUE(other.get_name() != centre.get_name())
			ASSERT_EQUAL(centre.get_tile_list().len(), 1)
			ASSERT_EQUAL(other.get_tile_list().len(), 1)
		}

		ASSERT_EQUAL(wayremover.work(pl, coord3d(4, 4, 0), coord3d(4, 3, 0), "" + wt_road), null)
		ASSERT_EQUAL(wayremover.work(pl, k, coord3d(k.x, k.y - 1, 0), "" + wt_road), null)
	}

	RESET_ALL_PLAYER_FUNDS()
}


// A station extension joins the halt next to it, and tiles at the axial
// corners (1,1) and (-1,-1) of the footprint are not next to it.
function test_halt_station_extension_hex_neighbours_only()
{
	local pl = player_x(0)
	local stationbuilder = command_x(tool_build_station)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local station_desc = building_desc_x.get_available_stations(building_desc_x.station, wt_road, {})[0]
	local stext_desc = building_desc_x.get_available_stations(building_desc_x.station_extension, wt_rail, good_desc_x.passenger)[0]

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), road_desc, true), null)
	ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 3, 0), station_desc.get_name()), null)

	// auto rotation, then the pre-selected rotation path
	foreach (suffix in ["", ",0"]) {
		local name = stext_desc.get_name() + suffix

		// (1,1) and (-1,-1) from the stop are not hex neighbours
		foreach (k in [coord3d(5, 4, 0), coord3d(3, 2, 0)]) {
			ASSERT_EQUAL(stationbuilder.work(pl, k, name), "Post muss neben\nHaltestelle\nliegen!\n")
			ASSERT_EQUAL(tile_x(k.x, k.y, 0).find_object(mo_building), null)
		}

		// (1,-1) and (-1,1) are
		foreach (k in [coord3d(5, 2, 0), coord3d(3, 4, 0)]) {
			ASSERT_EQUAL(stationbuilder.work(pl, k, name), null)
			ASSERT_TRUE(tile_x(k.x, k.y, 0).find_object(mo_building) != null)
			ASSERT_EQUAL(halt_x.get_halt(coord3d(4, 3, 0), pl).get_tile_list().len(), 2)
			ASSERT_EQUAL(command_x(tool_remover).work(pl, k), null)
		}
	}

	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


// A two-tile station building beside a stop turns a long side to it,
// not an end, whichever side of the stop it is built on.
function test_halt_station_building_long_side_to_stop()
{
	local pl = player_x(0)
	local stationbuilder = command_x(tool_build_station)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local station_desc = building_desc_x.get_available_stations(building_desc_x.station, wt_road, {})[0]
	local stop = coord3d(4, 3, 0)

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), road_desc, true), null)
	ASSERT_EQUAL(stationbuilder.work(pl, stop, station_desc.get_name()), null)

	// the four neighbours of the stop off the road
	foreach (k in [coord3d(5, 3, 0), coord3d(5, 2, 0), coord3d(3, 3, 0), coord3d(3, 4, 0)]) {
		ASSERT_EQUAL(stationbuilder.work(pl, k, "VictorianStation"), null)
		local tiles = halt_x.get_halt(stop, pl).get_tile_list()
		ASSERT_EQUAL(tiles.len(), 3)
		foreach (t in tiles) {
			// the far tile does not lie on the line from the stop through k
			ASSERT_TRUE(t.x - k.x != k.x - stop.x  ||  t.y - k.y != k.y - stop.y)
		}
		ASSERT_EQUAL(command_x(tool_remover).work(pl, k), null)
	}

	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


// Making a stop public merges it into a public halt next to it, which the
// axial corners (1,1) and (-1,-1) are not.
function test_halt_make_public_merges_hex_neighbours_only()
{
	local pl        = player_x(0)
	local public_pl = player_x(1)
	local pax_halt  = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local makepublic = command_x(tool_make_stop_public)
	local wayremover = command_x(tool_remove_way)

	// dx, dy, merges into the public halt at (4, 4)
	local cases = [ [1, 1, false], [-1, -1, false], [1, -1, true], [-1, 1, true] ]

	foreach (c in cases) {
		local k = coord3d(4 + c[0], 4 + c[1], 0)

		ASSERT_EQUAL(command_x.build_way(public_pl, coord3d(4, 4, 0), coord3d(4, 3, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, k, coord3d(k.x, k.y - 1, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x.build_station(pl, k, pax_halt), null)
		ASSERT_EQUAL(command_x.build_station(public_pl, coord3d(4, 4, 0), pax_halt), null)

		// the public player cannot use pl's halt, so they start out apart
		// (pl could use a public halt, so pl's stop goes first)
		ASSERT_TRUE(halt_x.get_halt(k, pl).get_name() != halt_x.get_halt(coord3d(4, 4, 0), public_pl).get_name())

		// the public player takes pl's stop over, next to its own halt
		ASSERT_EQUAL(makepublic.work(public_pl, k), null)

		local centre = halt_x.get_halt(coord3d(4, 4, 0), public_pl)
		local other  = halt_x.get_halt(k, public_pl)
		ASSERT_TRUE(centre != null)
		ASSERT_TRUE(other != null)
		if (c[2]) {
			ASSERT_EQUAL(other.get_name(), centre.get_name())
			ASSERT_EQUAL(centre.get_tile_list().len(), 2)
		}
		else {
			ASSERT_TRUE(other.get_name() != centre.get_name())
			ASSERT_EQUAL(centre.get_tile_list().len(), 1)
		}

		ASSERT_EQUAL(wayremover.work(public_pl, coord3d(4, 4, 0), coord3d(4, 3, 0), "" + wt_road), null)
		ASSERT_EQUAL(wayremover.work(public_pl, k, coord3d(k.x, k.y - 1, 0), "" + wt_road), null)
	}

	RESET_ALL_PLAYER_FUNDS()
}


// A new stop is named after a townhall, monument or attraction within two
// steps.  The old table of 24 offsets reached (2,2), (2,1), (1,2) and their
// opposites, which are three or four steps away.
function test_halt_name_from_building_within_two_steps()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halt  = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local wayremover = command_x(tool_remove_way)
	local townhall = coord3d(8, 8, 0)

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, townhall, "0"), null)

	// dx, dy of the stop from the townhall, and whether it is named after it
	// (all outside the 3x3 ring around the townhall, where the city's seed road lies)
	local cases = [
		[ 2, -2, true], [-2,  2, true], [ 2,  0, true], [ 0,  2, true], [-2, 0, true],
		[ 2,  2, false], [-2, -2, false], [ 2,  1, false], [-2, -1, false], [ 1, 2, false], [-1, -2, false]
	]

	foreach (c in cases) {
		local k = coord3d(townhall.x + c[0], townhall.y + c[1], 0)
		// a road leading away from the townhall, so nothing joins the seed roads
		local end = coord3d(k.x, k.y + (c[1] < 0 ? -1 : 1), 0)

		ASSERT_EQUAL(command_x.build_way(pl, k, end, road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, k, pax_halt.get_name()), null)

		local name = halt_x.get_halt(k, pl).get_name()
		ASSERT_EQUAL(name.find("Town Hall") != null, c[2])

		ASSERT_EQUAL(wayremover.work(pl, k, end, "" + wt_road), null)
	}

	clear_townhall_and_roads(public_pl, townhall.x, townhall.y)
	RESET_ALL_PLAYER_FUNDS()
}


// A stop in the suburbs is named after its direction from the town, one of
// the six hex edge directions: flat-top hexes have no due east or west
// neighbour.  The stops lie 5 steps out, past the town's bounding box and the
// 2 tile margin the naming adds, but within 6 more.  (5, -2) and (-5, 2)
// have the signs of the NE and SW corners of an axial square, yet lie in
// the SE and NW sectors on the map.
function test_halt_name_has_hex_direction()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halt  = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local wayremover = command_x(tool_remove_way)
	local townhall = coord3d(8, 8, 0)

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, townhall, "0"), null)

	// dq, dr of the stop from the townhall, and the word in its name
	local cases = [
		[ 5,  0, "Southeast"], [ 0,  5, "South"], [-5,  5, "Southwest"],
		[-5,  0, "Northwest"], [ 0, -5, "North"], [ 5, -5, "Northeast"],
		[ 5, -2, "Southeast"], [-5,  2, "Northwest"]
	]

	foreach (c in cases) {
		local k = coord3d(townhall.x + c[0], townhall.y + c[1], 0)
		// a road leading away from the town
		local end = coord3d(k.x, k.y + (c[1] > 0 ? 1 : -1), 0)
		ASSERT_EQUAL(command_x.build_way(pl, k, end, road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, k, pax_halt.get_name()), null)

		local name = halt_x.get_halt(k, pl).get_name()
		ASSERT_TRUE(name.find(" " + c[2] + " ") != null)

		ASSERT_EQUAL(wayremover.work(pl, k, end, "" + wt_road), null)
	}

	clear_townhall_and_roads(public_pl, townhall.x, townhall.y)
	RESET_ALL_PLAYER_FUNDS()
}


// A stop is named for the town centre or a suburb
// by its hex distance from the town's buildings,
// the same on all sides of a town of one tile.
function test_halt_name_zone_is_a_disc()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halt  = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local wayremover = command_x(tool_remove_way)
	local townhall = coord3d(8, 8, 0)
	local steps = [coord(1, 0), coord(0, 1), coord(-1, 1), coord(-1, 0), coord(0, -1), coord(1, -1)]
	local compass = [" Southeast ", " South ", " Southwest ", " Northwest ", " North ", " Northeast "]

	// the townhall is the town's only building, and the area is grown by two
	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, townhall, "0"), null)

	// steps from the townhall, and whether the name is a suburb's,
	// which names the direction from the town
	foreach (c in [[3, false], [4, true]]) {
		local n = c[0], suburb = c[1]
		for (local dq = -n; dq <= n; dq++) {
			for (local dr = -n; dr <= n; dr++) {
				if (coord_distance(coord(0, 0), coord(dq, dr)) != n) {
					continue
				}
				local k = coord3d(townhall.x + dq, townhall.y + dr, 0)
				// a road leading away from the town
				local end = null
				foreach (s in steps) {
					if (end == null  &&  coord_distance(coord(0, 0), coord(dq + s.x, dr + s.y)) > n) {
						end = coord3d(k.x + s.x, k.y + s.y, 0)
					}
				}
				ASSERT_EQUAL(command_x.build_way(pl, k, end, road_desc, true), null)
				ASSERT_EQUAL(command_x(tool_build_station).work(pl, k, pax_halt.get_name()), null)

				local name = halt_x.get_halt(k, pl).get_name()
				local has_direction = false
				foreach (word in compass) {
					has_direction = has_direction  ||  name.find(word) != null
				}
				ASSERT_EQUAL(has_direction, suburb)

				ASSERT_EQUAL(wayremover.work(pl, k, end, "" + wt_road), null)
			}
		}
	}

	clear_townhall_and_roads(public_pl, townhall.x, townhall.y)
	RESET_ALL_PLAYER_FUNDS()
}


// A new stop within the catchment of a factory is named after it
// ("<city> <factory> yard"), one out of reach is not.
function test_halt_name_from_factory()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halt  = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local wayremover = command_x(tool_remove_way)
	local townhall = coord3d(3, 3, 0)
	local mine = coord3d(10, 10, 0)

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, townhall, "0"), null)
	ASSERT_EQUAL(build_factory(public_pl, mine, 1, 0, 1024, "Kohlegrube"), null)
	local city_name = city_x(townhall.x, townhall.y).get_name()

	// the mine's corner with the smallest q and r, wherever the build tool
	// anchored its 3x3 footprint
	local bx = 99, by = 99
	foreach (t in factory_x(mine.x, mine.y).get_tile_list()) {
		bx = min(bx, t.x)
		by = min(by, t.y)
	}

	// stop, and the way leading away from the mine
	local cases = [
		[coord3d(bx - 2, by, 0), coord3d(bx - 2, by - 1, 0), true],
		[coord3d(bx, by - 4, 0), coord3d(bx, by - 5, 0), true],
		[coord3d(bx - 4, by - 2, 0), coord3d(bx - 4, by - 3, 0), false]
	]

	foreach (c in cases) {
		ASSERT_EQUAL(command_x.build_way(pl, c[0], c[1], road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, c[0], pax_halt.get_name()), null)

		local halt = halt_x.get_halt(c[0], pl)
		ASSERT_EQUAL(halt.get_factory_list().len(), c[2] ? 1 : 0)
		local name = halt.get_name()
		ASSERT_EQUAL(name.find(city_name) == 0, true)
		ASSERT_EQUAL(name.find("Coal mine") != null, c[2])

		ASSERT_EQUAL(wayremover.work(pl, c[0], c[1], "" + wt_road), null)
	}

	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, mine), null)
	clear_townhall_and_roads(public_pl, townhall.x, townhall.y)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_upgrade_downgrade()
{
	local pl = player_x(0)
	local stationbuilder = command_x(tool_build_station)
	local wayremover = command_x(tool_remove_way)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local pax_halts  = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)
	pax_halts.sort(@(a, b) a.get_capacity() <=> b.get_capacity())

	ASSERT_TRUE(pax_halts.len() >= 2)
	local small_halt = pax_halts[0]
	local big_halt = pax_halts[1]
	local pos = coord3d(3, 3, 0)

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), road_desc, true), null)

	// upgrade station
	{
		ASSERT_EQUAL(stationbuilder.work(pl, pos, small_halt.get_name()), null)
		local halt = halt_x.get_halt(pos, pl)
		ASSERT_TRUE(halt != null)
		local old_capacity = halt.get_capacity(good_desc_x.passenger)
		local old_maint = pl.get_current_maintenance()
		ASSERT_EQUAL(stationbuilder.work(pl, pos, big_halt.get_name()), null)

		ASSERT_TRUE(halt.is_valid())
		ASSERT_TRUE(halt.accepts_good(good_desc_x.passenger))
		ASSERT_TRUE(halt.get_capacity(good_desc_x.passenger) > old_capacity)
		ASSERT_EQUAL(halt.get_tile_list().len(), 1)
		ASSERT_TRUE(pl.get_current_maintenance() > old_maint)
		ASSERT_EQUAL(pl.get_current_maintenance() - old_maint, big_halt.get_maintenance() - small_halt.get_maintenance())
	}

	// upgrade station to same level
	{
		local halt = halt_x.get_halt(pos, pl)
		local old_capacity = halt.get_capacity(good_desc_x.passenger)
		local old_maint = pl.get_current_maintenance()
		local old_cash = pl.get_current_cash()
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(3, 3, 0), big_halt.get_name()), null)

		ASSERT_TRUE(halt.is_valid())
		ASSERT_TRUE(halt.accepts_good(good_desc_x.passenger))
		ASSERT_EQUAL(halt.get_capacity(good_desc_x.passenger), old_capacity)
		ASSERT_EQUAL(halt.get_tile_list().len(), 1)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint)
	}

	// downgrade without ctrl, should fail
	{
		local halt = halt_x.get_halt(pos, pl)
		local old_capacity = halt.get_capacity(good_desc_x.passenger)
		local old_maint = pl.get_current_maintenance()
		local old_cash = pl.get_current_cash()
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(3, 3, 0), small_halt.get_name()), "Upgrade must have\na higher level")

		ASSERT_TRUE(halt.is_valid())
		ASSERT_TRUE(halt.accepts_good(good_desc_x.passenger))
		ASSERT_EQUAL(halt.get_capacity(good_desc_x.passenger), old_capacity)
		ASSERT_EQUAL(halt.get_tile_list().len(), 1)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint)
	}

	// downgrade with ctrl
	{
		local halt = halt_x.get_halt(pos, pl)
		local old_capacity = halt.get_capacity(good_desc_x.passenger)
		local old_maint = pl.get_current_maintenance()
		local old_cash = pl.get_current_cash()

		stationbuilder.set_flags(2) // ctrl
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(3, 3, 0), small_halt.get_name()), null)

		ASSERT_TRUE(halt.is_valid())
		ASSERT_TRUE(halt.accepts_good(good_desc_x.passenger))
		ASSERT_TRUE(halt.get_capacity(good_desc_x.passenger) < old_capacity)
		ASSERT_EQUAL(halt.get_tile_list().len(), 1)
		ASSERT_TRUE(pl.get_current_maintenance() < old_maint)
		ASSERT_EQUAL(pl.get_current_maintenance() - old_maint, small_halt.get_maintenance() - big_halt.get_maintenance())
	}

	// clean up
	ASSERT_EQUAL(wayremover.work(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_make_public_single()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local stationbuilder = command_x(tool_build_station)
	local wayremover = command_x(tool_remove_way)
	local pax_halt   = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local road_desc  = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local makepublic = command_x(tool_make_stop_public)

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), road_desc, true), null)
	ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 3, 0), pax_halt), null)

	// invalid pos
	{
		local old_cash = pl.get_current_cash()
		local old_maint = pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(-1, -1, -1)), "No suitable ground!")

		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint)
	}

	// no stop under cursor
	{
		local old_cash = pl.get_current_cash()
		local old_maint = pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(3, 2, 0)), null)

		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint)
	}

	// valid stop - Making the stop public also makes the road under it public
	{
		local old_cash = pl.get_current_cash()
		local old_maint = pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 3, 0)), null)
		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)
		ASSERT_EQUAL(halt_x.get_halt(coord3d(4, 3, 0), public_pl).get_owner().get_name(), public_pl.get_name())

		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint - 1*pax_halt.get_maintenance() - 1*road_desc.get_maintenance())
		ASSERT_EQUAL(pl.get_current_cash()*100, old_cash*100 - 60 * (1*pax_halt.get_maintenance() + 1*road_desc.get_maintenance()) )
		ASSERT_EQUAL(public_pl.get_current_maintenance(), 1*pax_halt.get_maintenance() + 1*road_desc.get_maintenance())
	}

	// already public - should have no effect
	{
		local old_cash  = pl.get_current_cash()
		local old_maint = pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 3, 0)), "Das Feld gehoert\neinem anderen Spieler\n")
		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)
		ASSERT_EQUAL(halt_x.get_halt(coord3d(4, 3, 0), public_pl).get_owner().get_name(), public_pl.get_name())

		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint)
		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
	}

	// same for public player
	{
		local old_cash  = public_pl.get_current_cash()
		local old_maint = public_pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(public_pl, coord3d(4, 3, 0)), "Das Feld gehoert\neinem anderen Spieler\n")
		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)

		ASSERT_EQUAL(public_pl.get_current_maintenance(), old_maint)
		ASSERT_EQUAL(public_pl.get_current_cash(), old_cash)
	}

	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(4, 3, 0)), null)
	ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 3, 0), pax_halt), null)

	// If public player uses this tool, he pays for it
	{
		local old_cash  = public_pl.get_current_cash()
		local old_maint = public_pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 3, 0)), null)

		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)
		ASSERT_EQUAL(halt_x.get_halt(coord3d(4, 3, 0), public_pl).get_owner().get_name(), public_pl.get_name())

		// only halt maintenance because the road is already public
		ASSERT_EQUAL(public_pl.get_current_cash()*100, 100*old_cash + 60 * pax_halt.get_maintenance())
		ASSERT_EQUAL(public_pl.get_current_maintenance(), old_maint + pax_halt.get_maintenance())
	}

	ASSERT_EQUAL(wayremover.work(public_pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_road), null)
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), road_desc, true), null)
	ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 3, 0), pax_halt), null)

	// Public player can make halts of other players public even if road underneath is not public
	{
		local old_cash  = public_pl.get_current_cash()
		local old_maint = public_pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 3, 0)), null)

		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)
		ASSERT_EQUAL(halt_x.get_halt(coord3d(4, 3, 0), public_pl).get_owner().get_name(), public_pl.get_name())

		// halt + road maintenance
		ASSERT_EQUAL(public_pl.get_current_cash()*100, 100*old_cash + 60 * pax_halt.get_maintenance())
		ASSERT_EQUAL(public_pl.get_current_maintenance(), old_maint + pax_halt.get_maintenance() + road_desc.get_maintenance())
	}

	ASSERT_EQUAL(wayremover.work(public_pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


// Regression test for the shared-halt ownership bug (forum topic 23970):
// making a stop public must only convert the initiating player's tiles, never the
// tiles of a co-owner of the same (public) halt.
function test_halt_make_public_shared()
{
	local pl        = player_x(0)
	local public_pl = player_x(1)
	local pax_halt  = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local makepublic = command_x(tool_make_stop_public)
	local wayremover = command_x(tool_remove_way)

	// second company that will co-own the halt
	local pl2 = create_company(2)
	SET_PLAYER_FUNDS(pl2, 200000 * 100)

	// a public road, so that stations of different players may be built along it
	ASSERT_EQUAL(command_x.build_way(public_pl, coord3d(4, 1, 0), coord3d(4, 5, 0), road_desc, true), null)

	// pl0 builds a station and turns the halt public, so other players may join it
	ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 3, 0), pax_halt), null)
	ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 3, 0)), null)

	// pl0 and pl2 each add a private station tile that joins the now public halt
	ASSERT_EQUAL(command_x.build_station(pl,  coord3d(4, 2, 0), pax_halt), null)
	ASSERT_EQUAL(command_x.build_station(pl2, coord3d(4, 4, 0), pax_halt), null)

	// verify the setup: one shared halt with three different tile owners
	ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)
	ASSERT_EQUAL(building_x(4, 3, 0).get_owner().nr, public_pl.nr)
	ASSERT_EQUAL(building_x(4, 2, 0).get_owner().nr, pl.nr)
	ASSERT_EQUAL(building_x(4, 4, 0).get_owner().nr, pl2.nr)

	// pl0 makes the shared halt public again via its own tile
	{
		local pl2_maint = pl2.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 2, 0)), null)

		// pl0's own tile is now public ...
		ASSERT_EQUAL(building_x(4, 2, 0).get_owner().nr, public_pl.nr)
		// ... but pl2's tile must be left untouched (this is the bug being fixed)
		ASSERT_EQUAL(building_x(4, 4, 0).get_owner().nr, pl2.nr)
		ASSERT_EQUAL(pl2.get_current_maintenance(), pl2_maint)
	}

	// cleanup
	remove_company(pl2)
	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(4, 2, 0)), null)
	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(4, 3, 0)), null)
	ASSERT_EQUAL(wayremover.work(public_pl, coord3d(4, 1, 0), coord3d(4, 5, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_make_public_multi_tile()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local stationbuilder = command_x(tool_build_station)
	local wayremover = command_x(tool_remove_way)
	local pax_halt   = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]
	local road_desc  = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local makepublic = command_x(tool_make_stop_public)

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 5, 0), road_desc, true), null)
	ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 3, 0), pax_halt), null)
	ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 4, 0), pax_halt), null)

	// valid stop - Making the stop public also makes the road under it public
	{
		local old_cash = pl.get_current_cash()
		local old_maint = pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 3, 0)), null)
		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)
		ASSERT_EQUAL(halt_x.get_halt(coord3d(4, 3, 0), public_pl).get_owner().get_name(), public_pl.get_name())

		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint - 2*pax_halt.get_maintenance() - 2*road_desc.get_maintenance())
		ASSERT_EQUAL(pl.get_current_cash()*100, old_cash*100 - 60 * (2*pax_halt.get_maintenance() + 2*road_desc.get_maintenance()) )
		ASSERT_EQUAL(public_pl.get_current_maintenance(), 2*pax_halt.get_maintenance() + 2*road_desc.get_maintenance())
	}

	// already public - should have no effect
	{
		local old_cash  = pl.get_current_cash()
		local old_maint = pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 3, 0)), "Das Feld gehoert\neinem anderen Spieler\n")
		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)
		ASSERT_EQUAL(halt_x.get_halt(coord3d(4, 3, 0), public_pl).get_owner().get_name(), public_pl.get_name())

		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint)
		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
	}

	// same for public player
	{
		local old_cash  = public_pl.get_current_cash()
		local old_maint = public_pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(public_pl, coord3d(4, 3, 0)), "Das Feld gehoert\neinem anderen Spieler\n")
		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)

		ASSERT_EQUAL(public_pl.get_current_maintenance(), old_maint)
		ASSERT_EQUAL(public_pl.get_current_cash(), old_cash)
	}

	ASSERT_EQUAL(wayremover.work(public_pl, coord3d(4, 2, 0), coord3d(4, 5, 0), "" + wt_road), null)
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 5, 0), road_desc, true), null)
	ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 3, 0), pax_halt), null)
	ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 4, 0), pax_halt), null)

	// If public player uses this tool, he pays for it
	{
		local old_cash  = public_pl.get_current_cash()
		local old_maint = public_pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 3, 0)), null)

		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)
		ASSERT_EQUAL(halt_x.get_halt(coord3d(4, 3, 0), public_pl).get_owner().get_name(), public_pl.get_name())

		ASSERT_EQUAL(public_pl.get_current_cash()*100, 100*old_cash + 60 * 2*pax_halt.get_maintenance())
		ASSERT_EQUAL(public_pl.get_current_maintenance(), old_maint + (2*pax_halt.get_maintenance() + 2*road_desc.get_maintenance()))
	}

	ASSERT_EQUAL(wayremover.work(public_pl, coord3d(4, 2, 0), coord3d(4, 5, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


// make_public on an underground halt transfers exactly the halt
// + the one tunnel tile under it; the surface mouths on either side
// stay pl-owned.
function test_halt_make_public_underground()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local tunnel_desc = tunnel_desc_x.get_available_tunnels(wt_road)[0]
	local pax_halt    = building_desc_x("LongBusStop")
	local makepublic  = command_x(tool_make_stop_public)
	local stationbuilder = command_x(tool_build_station)

	raise_hex_tile(public_pl, 4, 3, 0)

	ASSERT_EQUAL(command_x(tool_build_tunnel).work(pl, coord3d(4, 2, 0), tunnel_desc.get_name()), null)
	ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 3, 0), pax_halt.get_name()), null)

	// valid underground stop
	{
		local old_cash = pl.get_current_cash()
		local old_maint = pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 3, 0)), null)
		ASSERT_TRUE(halt_x.get_halt(coord3d(4, 3, 0), public_pl) != null)
		ASSERT_EQUAL(halt_x.get_halt(coord3d(4, 3, 0), public_pl).get_owner().get_name(), public_pl.get_name())

		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint - 1*pax_halt.get_maintenance() - 1*tunnel_desc.get_maintenance())
		ASSERT_EQUAL(pl.get_current_cash()*100, old_cash*100 - 60 * (1*pax_halt.get_maintenance() + 1*tunnel_desc.get_maintenance()) )
		ASSERT_EQUAL(public_pl.get_current_maintenance(), 1*pax_halt.get_maintenance() + 1*tunnel_desc.get_maintenance())
	}

	ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_road), null)
	lower_hex_tile(public_pl, 4, 3, 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_move_stop_invalid_param()
{
	// out of map limits
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_stop_mover).work(player_x(0), coord3d(-1, -1, 0), coord3d(-1, -1, 0)), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Tool has no effects")
		}
		ASSERT_TRUE(error_caught)
	}

	// no way
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_stop_mover).work(player_x(0), coord3d(1, 1, 0), coord3d(3, 1, 0)), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Tool has no effects")
		}
		ASSERT_TRUE(error_caught)
	}

	// clean up
	RESET_ALL_PLAYER_FUNDS()
}


function test_halt_build_explicit_layout_way_orientation()
{
	local pl = player_x(0)
	local stationbuilder = command_x(tool_build_station)
	local wayremover = command_x(tool_remove_way)
	local remover = command_x(tool_remover)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local rail_desc = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	// a tram track is a track_wt way whose system type is tram
	local tram_desc = way_desc_x.get_available_ways(wt_rail, st_tram)[0]
	local station_desc = building_desc_x("SandStationMHz") // through station, 2 layouts

	// preconditions
	ASSERT_TRUE(road_desc != null)
	ASSERT_TRUE(rail_desc != null)
	ASSERT_TRUE(tram_desc != null)
	ASSERT_TRUE(station_desc != null)

	// a level crossing: road and rail together do not run through the tile, so
	// no through station belongs here -- whatever layout the caller asks for
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 6, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 4, 0), coord3d(6, 4, 0), rail_desc, true), null)
		ASSERT_TRUE(tile_x(4, 4, 0).has_two_ways())

		local old_cash = pl.get_current_cash()
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 4, 0), station_desc.get_name()), "No through station here!")
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 4, 0), station_desc, 0), "No through station here!")
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 4, 0), station_desc, 1), "No through station here!")
		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		ASSERT_EQUAL(tile_x(4, 4, 0).find_object(mo_building), null)

		ASSERT_EQUAL(wayremover.work(pl, coord3d(2, 4, 0), coord3d(6, 4, 0), "" + wt_rail), null)
		ASSERT_EQUAL(wayremover.work(pl, coord3d(4, 2, 0), coord3d(4, 6, 0), "" + wt_road), null)
	}

	// a single way that bends: the same rule, with no road anywhere near it
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), rail_desc, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 4, 0), coord3d(6, 4, 0), rail_desc, true), null)
		ASSERT_FALSE(tile_x(4, 4, 0).has_two_ways())

		local old_cash = pl.get_current_cash()
		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 4, 0), station_desc.get_name()), "No through station here!")
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 4, 0), station_desc, 0), "No through station here!")
		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		ASSERT_EQUAL(tile_x(4, 4, 0).find_object(mo_building), null)

		ASSERT_EQUAL(wayremover.work(pl, coord3d(4, 2, 0), coord3d(6, 4, 0), "" + wt_rail), null)
	}

	// two ways whose orientations agree -- a tram embedded in a road -- are a
	// legitimate station tile, and must stay one for both call shapes
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 4, 0), coord3d(6, 4, 0), road_desc, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 4, 0), coord3d(6, 4, 0), tram_desc, true), null)
		ASSERT_TRUE(tile_x(4, 4, 0).has_two_ways())

		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 4, 0), station_desc.get_name()), null)
		ASSERT_EQUAL(remover.work(pl, coord3d(4, 4, 0)), null)
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 4, 0), station_desc, 0), null)
		ASSERT_EQUAL(remover.work(pl, coord3d(4, 4, 0)), null)

		ASSERT_EQUAL(wayremover.work(pl, coord3d(2, 4, 0), coord3d(6, 4, 0), "" + wt_rail), null)
		ASSERT_EQUAL(wayremover.work(pl, coord3d(2, 4, 0), coord3d(6, 4, 0), "" + wt_road), null)
	}

	// a dead end is straight, and an explicit layout may not change that either
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), rail_desc, true), null)

		ASSERT_EQUAL(stationbuilder.work(pl, coord3d(4, 2, 0), station_desc.get_name()), null)
		ASSERT_EQUAL(remover.work(pl, coord3d(4, 2, 0)), null)
		ASSERT_EQUAL(command_x.build_station(pl, coord3d(4, 2, 0), station_desc, 0), null)
		ASSERT_EQUAL(remover.work(pl, coord3d(4, 2, 0)), null)

		ASSERT_EQUAL(wayremover.work(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_rail), null)
	}

	// clean up
	RESET_ALL_PLAYER_FUNDS()
}
