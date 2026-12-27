//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//

//
// Tests for adding, removing and deleting cities
//


function test_city_add_invalid()
{
	ASSERT_EQUAL(command_x(tool_add_city).work(player_x(1), coord3d(-1, -1, 0)), "")
}


function test_city_add_cannot_afford()
{
	ASSERT_EQUAL(command_x(tool_add_city).work(player_x(0), coord3d(7, 8, 0)), "Insufficient funds!")

	// clean up
	RESET_ALL_PLAYER_FUNDS()
}


function test_city_add_by_public_player()
{
	{
		ASSERT_EQUAL(command_x(tool_add_city).work(player_x(1), coord3d(7, 8, 0)), null)
		assert_townhall_with_road(7, 8)
	}

	// clean up
	clear_townhall_and_roads(player_x(1), 7, 8)
	RESET_ALL_PLAYER_FUNDS()
}


// The parameter is "<citizens>,<townhall>,<rotation>", the last two optional.
// A name that is no townhall leaves the choice to the game.
function test_city_add_with_bad_townhall()
{
	local stop = building_desc_x.get_available_stations(building_desc_x.station, wt_road, good_desc_x.passenger)[0]

	foreach (param in ["5,nonexistent", "5," + stop.get_name() + ",0"]) {
		ASSERT_EQUAL(command_x(tool_add_city).work(player_x(1), coord3d(7, 8, 0), param), null)
		assert_townhall_with_road(7, 8)
		clear_townhall_and_roads(player_x(1), 7, 8)
	}

	// clean up
	RESET_ALL_PLAYER_FUNDS()
}


function test_city_add_on_existing_townhall()
{
	ASSERT_EQUAL(command_x(tool_add_city).work(player_x(1), coord3d(7, 8, 0)), null)

	{
		ASSERT_EQUAL(command_x(tool_add_city).work(player_x(1), coord3d(7, 8, 0)), "Cities can only be built on flat empty ground!")
	}

	// clean up
	clear_townhall_and_roads(player_x(1), 7, 8)
	RESET_ALL_PLAYER_FUNDS()
}


function test_city_add_near_map_border()
{
	{
		ASSERT_EQUAL(command_x(tool_add_city).work(player_x(1), coord3d(0, 15, 0)), null)
		assert_townhall_with_road(0, 15)
	}

	// clean up
	clear_townhall_and_roads(player_x(1), 0, 15)
	RESET_ALL_PLAYER_FUNDS()
}


function test_city_change_size_invalid_params()
{
	local pl = player_x(0)

	// not a city
	{
		ASSERT_EQUAL(command_x(tool_change_city_size).work(pl, coord3d(1, 1, 0), "100"), "")
	}

	ASSERT_EQUAL(command_x(tool_add_city).work(player_x(1), coord3d(1, 1, 0)), null)

	// invalid pos
	{
		ASSERT_EQUAL(command_x(tool_change_city_size).work(pl, coord3d(-1,-1,-1), "100"), "")
	}

	// Null default_param
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_change_city_size).work(pl, coord3d(1, 1, 0), null), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Error during initializing tool")
		}
		ASSERT_TRUE(error_caught)
	}

	// Empty default_param
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_change_city_size).work(pl, coord3d(1, 1, 0), ""), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Error during initializing tool")
		}
		ASSERT_TRUE(error_caught)
	}

	// Wrong default_param
	{
		local error_caught = false
		try {
			ASSERT_EQUAL(command_x(tool_change_city_size).work(pl, coord3d(1, 1, 0), "bla"), "")
		}
		catch (e) {
			error_caught = true
			ASSERT_EQUAL(e, "Error during initializing tool")
		}
		ASSERT_TRUE(error_caught)
	}

	// clean up
	clear_townhall_and_roads(player_x(1), 1, 1)
	RESET_ALL_PLAYER_FUNDS()
}


// Exercises the stadt_t::~stadt_t() multi-tile-building path: build a
// city, grow it until check_bau_townhall picks a multi-tile townhall
// (pak64 lands on 04_CITY 2x2 around bev=20000), tear down every
// non-townhall building first to keep the destructor's iteration
// focused on the multi-tile townhall, then remove the townhall.
// Without the destructor fix in this commit, the cascade through
// gebaeude_t::cleanup -> stadt_t::remove_gebaeude_from_stadt asserts
// when it walks back to the already-popped head tile.
function test_city_remove_with_multitile_townhall()
{
	local pl = player_x(1)
	local townhall_pos = coord3d(8, 8, 0)

	ASSERT_EQUAL(command_x(tool_add_city).work(pl, townhall_pos, "0"), null)
	ASSERT_EQUAL(command_x(tool_change_city_size).work(player_x(0), townhall_pos, "20000"), null)

	// Tear down every non-townhall building.  Capture the townhall's
	// position on the way through.
	local size = world.get_size()
	local th_corner = null
	for (local x = 0; x < size.x; x++) {
		for (local y = 0; y < size.y; y++) {
			local b = tile_x(x, y, 0).find_object(mo_building)
			if (b == null) continue
			if (b.is_townhall()) {
				if (th_corner == null) th_corner = coord3d(x, y, 0)
				continue
			}
			command_x(tool_remover).work(pl, coord3d(x, y, 0))
		}
	}

	// Fail loudly if the pakset never upgraded the townhall to multi-
	// tile; otherwise the test would silently pass without exercising
	// the destructor path we care about.
	local th_size = tile_x(th_corner.x, th_corner.y, 0).find_object(mo_building).get_desc().get_size(0)
	ASSERT_TRUE(th_size.x > 1 || th_size.y > 1)

	ASSERT_EQUAL(command_x(tool_remover).work(pl, th_corner), null)

	// ~stadt_t() tears down everything in stadt::buildings (the
	// townhall, plus monuments/attractions added via
	// add_gebaeude_to_stadt) but not the auto-generated road network;
	// sweep what's left so RESET_ALL_PLAYER_FUNDS sees zero
	// maintenance.
	for (local x = 0; x < size.x; x++) {
		for (local y = 0; y < size.y; y++) {
			local tile = tile_x(x, y, 0)
			if (tile.get_way(wt_road) != null) {
				local p = coord3d(x, y, 0)
				command_x(tool_remove_way).work(pl, p, p, "" + wt_road)
			}
		}
	}

	RESET_ALL_PLAYER_FUNDS()
}


function test_city_change_size_to_minimum()
{
	// a town of the townhall alone counts 126 and its citizens
	ASSERT_EQUAL(command_x(tool_add_city).work(player_x(1), coord3d(1, 1, 0), "5"), null)
	NEXT_STEP()
	ASSERT_EQUAL(city_x(1, 1).get_citizens()[0], 126 + 5)

	// one is the fewest it can have
	ASSERT_EQUAL(command_x(tool_change_city_size).work(player_x(0), coord3d(1, 1, 0), "-100"), null)
	NEXT_STEP()
	ASSERT_EQUAL(city_x(1, 1).get_citizens()[0], 126 + 1)

	// clean up
	clear_townhall_and_roads(player_x(1), 1, 1)
	RESET_ALL_PLAYER_FUNDS()
}


function test_city_population_ledger()
{
	local pl = player_x(1)

	// recompute the city population ledger from the map: every tile of a
	// residential city building houses level*10 citizens, every tile of a
	// commercial/industrial one provides level*20 jobs.
	// stadt_t::build_city_house() maintains the same numbers incrementally.
	local check_ledger = function(city, where) {
		local sum_res = 0
		local sum_jobs = 0
		for (local x = 0; x < 16; x++) {
			for (local y = 0; y < 16; y++) {
				local b = square_x(x, y).get_ground_tile().find_object(mo_building)
				if (b == null) {
					continue
				}
				local d = b.get_desc()
				local t = d.get_type()
				if (t == building_desc_x.city_res) {
					sum_res += d.get_level()
				}
				else if (t == building_desc_x.city_com || t == building_desc_x.city_ind) {
					sum_jobs += d.get_level()
				}
			}
		}
		ASSERT_EQUAL("housing " + where + ": " + city.get_housing(), "housing " + where + ": " + (sum_res * 10))
		ASSERT_EQUAL("jobs " + where + ": " + city.get_jobs(), "jobs " + where + ": " + (sum_jobs * 20))
	}

	ASSERT_EQUAL(command_x(tool_add_city).work(pl, coord3d(8, 8, 0), "0"), null)
	local city = city_x(8, 8)
	check_ledger(city, "after founding")

	// plant the test-only 2x2 residential building; this also goes through
	// stadt_t::build_city_house and must keep the ledger consistent
	ASSERT_EQUAL(command_x(tool_build_house).work(pl, coord3d(4, 8, 0), "1ATEST_RES_2x2"), null)
	check_ledger(city, "after planting 2x2")

	// grow the city until renovation replaces a TEST_RES_2x2 by a smaller
	// building.  TEST_RES_2x2 is the only multi-tile city building
	// available, so a renovation of it necessarily goes through the
	// leftover-tile conversion in build_city_house.
	local count_2x2_tiles = function() {
		local n = 0
		for (local x = 0; x < 16; x++) {
			for (local y = 0; y < 16; y++) {
				local b = square_x(x, y).get_ground_tile().find_object(mo_building)
				if (b != null && b.get_desc().get_name() == "TEST_RES_2x2") {
					n++
				}
			}
		}
		return n
	}

	local shrunk = false
	local seen_max = count_2x2_tiles()
	for (local i = 0; i < 300 && !shrunk; i++) {
		city.change_size(100)
		local n = count_2x2_tiles()
		if (n < seen_max) {
			// one of the 2x2 buildings was replaced by something smaller
			shrunk = true
		}
		else if (n > seen_max) {
			seen_max = n
		}
	}
	ASSERT_TRUE(shrunk) // if this fails, growth never renovated a 2x2; test setup issue, not a ledger bug

	check_ledger(city, "after renovation")

	// clean up: removing the townhall removes the city and all its buildings
	local cp = city.get_pos()
	local th_tile = square_x(cp.x, cp.y).get_ground_tile()
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(cp.x, cp.y, th_tile.z)), null)
	for (local x = 0; x < 16; x++) {
		for (local y = 0; y < 16; y++) {
			local tile = square_x(x, y).get_ground_tile()
			if (tile.get_way(wt_road) != null) {
				local p = coord3d(x, y, tile.z)
				command_x(tool_remove_way).work(pl, p, p, "" + wt_road)
			}
		}
	}
	RESET_ALL_PLAYER_FUNDS()
}


// A 1x1 townhall seeds its road on one neighbour tile.  With every
// neighbour but `seed` flooded the seed lands on `seed`, and on the
// townhall's NE or SW face that goes through stadt_t::build_road, which
// decides what the new city road joins.  `seed` touches a stop or depot on
// a dead end, built from a road that leaves along `road_to`.
//   kind      "depot", or the name of a stop
//   road_to   direction of the building's road
//   seed_dir  direction from the building to the seed tile
//   town_dir  direction from the seed tile to the townhall (NE or SW)
//   joins     whether the seed road is to connect to the building
function check_city_seed_next_to_building(kind, road_to, seed_dir, town_dir, joins)
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road = get_slow_and_fast_road()[0]
	local site = coord3d(8, 8, 0)
	local out = site + dir.to_coord(road_to)
	local seed = site + dir.to_coord(seed_dir)
	local townhall = seed + dir.to_coord(town_dir)

	ASSERT_EQUAL(command_x.build_way(pl, site, out, road, true), null)
	if (kind == "depot") {
		ASSERT_EQUAL(command_x.build_depot(pl, site, get_depot_by_wt(wt_road)), null)
	}
	else {
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, site, kind), null)
	}
	ASSERT_EQUAL(way_dirs_at(site, wt_road), road_to)

	local flooded = []
	foreach (d in dir.nsew) {
		local c = townhall + dir.to_coord(d)
		if (c.x == seed.x && c.y == seed.y) continue
		ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), c, c, "" + cl_water), null)
		flooded.append(c)
	}

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, townhall, "0"), null)

	ASSERT_TRUE(tile_x(seed.x, seed.y, seed.z).get_way(wt_road) != null)
	if (joins) {
		ASSERT_EQUAL(way_dirs_at(site, wt_road), road_to | seed_dir)
		ASSERT_EQUAL(way_dirs_at(seed, wt_road), dir.backward(seed_dir))
	}
	else {
		ASSERT_EQUAL(way_dirs_at(site, wt_road), road_to)
		ASSERT_EQUAL(way_dirs_at(seed, wt_road), 0)
	}

	// clean up
	clear_townhall_and_roads(public_pl, townhall.x, townhall.y)
	foreach (c in flooded) {
		ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), c, c, "" + cl_mediterran), null)
	}
	ASSERT_EQUAL(command_x(tool_remover).work(pl, site), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, site, out, "" + wt_road), null)
}


// building_desc_t::adjust_layout folds a NE terminal stop onto layout 2
// (N), a SW one onto layout 0 (S), and a through stop on a NE-SW road onto
// layout 0, the N-S image, so the stored layout names another side than
// the way does.  The city road has to go by the way: it must not bend a
// terminal from a side it does not face, and a through stop on a NE-SW
// dead end takes the city road at its open end, and not across the
// platform (the N side, which is the one the stored layout would pass).
// The stored side of a terminal cannot be a seed here, the townhall's
// flooded neighbours would take the stop's road:
// test_city_road_beside_terminal_stored_side builds there directly.
function test_city_road_seed_next_to_stop()
{
	check_city_seed_next_to_building("CarStop", dir.northeast, dir.south,     dir.southwest, false)
	check_city_seed_next_to_building("CarStop", dir.southwest, dir.southeast, dir.northeast, false)
	check_city_seed_next_to_building("BusStop", dir.southwest, dir.northeast, dir.northeast, true)
	check_city_seed_next_to_building("BusStop", dir.southwest, dir.north,     dir.northeast, false)

	RESET_ALL_PLAYER_FUNDS()
}


function test_city_road_seed_next_to_depot()
{
	check_city_seed_next_to_building("depot", dir.northeast, dir.south,     dir.southwest, false)
	check_city_seed_next_to_building("depot", dir.southwest, dir.southeast, dir.northeast, false)

	RESET_ALL_PLAYER_FUNDS()
}


// A city road on the tile beside a terminal stop or depot, on the side its
// stored layout names, must not join it: `kind` is "depot" or the name of
// a stop, built on a dead end whose road leaves along `road_to`, and the
// road is laid on the tile in direction `side` from it.
function check_city_road_beside_terminal(kind, road_to, side)
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road = get_slow_and_fast_road()[0]
	local site = coord3d(8, 8, 0)
	local out = site + dir.to_coord(road_to)
	local seed = site + dir.to_coord(side)
	local where = kind + " with a road to " + road_to + ", city road to " + side

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(3, 3, 0), "0"), null)
	local city = city_x(3, 3)

	ASSERT_EQUAL(command_x.build_way(pl, site, out, road, true), null)
	if (kind == "depot") {
		ASSERT_EQUAL(command_x.build_depot(pl, site, get_depot_by_wt(wt_road)), null)
	}
	else {
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, site, kind), null)
	}
	ASSERT_EQUAL(way_dirs_at(site, wt_road), road_to)

	ASSERT_EQUAL(where + ": " + citytest_cityroad(city, seed, seed), where + ": true")
	ASSERT_TRUE(tile_x(seed.x, seed.y, seed.z).get_way(wt_road) != null)
	ASSERT_EQUAL(where + ": " + way_dirs_at(site, wt_road), where + ": " + road_to)
	ASSERT_EQUAL(where + ": " + (way_dirs_at(seed, wt_road) & dir.backward(side)), where + ": 0")

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, seed, seed, "" + wt_road), null)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, site), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, site, out, "" + wt_road), null)
	clear_townhall_and_roads(public_pl, 3, 3)
}


// The layout of a NE terminal stop or depot is stored as 2 (N) and that of
// a SW one as 0 (S).  stadt_t::build_road has to read the way to know
// which side they face, so a city road on the stored side stays apart.
function test_city_road_beside_terminal_stored_side()
{
	check_city_road_beside_terminal("CarStop", dir.northeast, dir.north)
	check_city_road_beside_terminal("CarStop", dir.southwest, dir.south)
	check_city_road_beside_terminal("depot", dir.northeast, dir.north)
	check_city_road_beside_terminal("depot", dir.southwest, dir.south)

	RESET_ALL_PLAYER_FUNDS()
}


// stadt_t::orient_city_building turns a one-tile city building to face a
// road on any of its six sides.  `faces` lists [side, layout] pairs: a
// road on `side` of the building must give it `layout`.
function check_city_building_faces_road(name, faces)
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road = get_slow_and_fast_road()[0]
	local site = coord3d(10, 10, 0)

	// the building is only placed if there is a city to own it
	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(3, 3, 0), "0"), null)

	foreach (face in faces) {
		local near = site + dir.to_coord(face[0])
		local far = near + dir.to_coord(face[0])
		local where = name + " with a road to " + face[0]
		ASSERT_EQUAL(command_x.build_way(pl, near, far, road, true), null)

		// the "A" in the parameter asks for the automatic orientation
		ASSERT_EQUAL(command_x(tool_build_house).work(public_pl, site, "1A" + name), null)
		local house = tile_x(site.x, site.y, site.z).find_object(mo_building)
		ASSERT_TRUE(house != null)
		ASSERT_EQUAL(where + ": layout " + house.get_layout(), where + ": layout " + face[1])

		ASSERT_EQUAL(command_x(tool_remover).work(public_pl, site), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, near, far, "" + wt_road), null)
	}

	// clean up
	clear_townhall_and_roads(public_pl, 3, 3)
}


// Layouts 0..5 face S, SE, N, NW, NE and SW.  A building with four layouts
// has none for NE and SW, which building_desc_t::adjust_layout folds onto
// the faces 60 degrees away, N and S; one with two layouts only knows the
// N-S and the SE-NW axis.  The fold has to commute with the half turn of
// the map (NE and SW swap, as do S and N), or a house turned by the
// rotated suite faces another side than the one built there.
function test_city_building_faces_road()
{
	check_city_building_faces_road("TEST_RES_1x1_8L", [
		[dir.south, 0], [dir.southeast, 1], [dir.north, 2],
		[dir.northwest, 3], [dir.northeast, 4], [dir.southwest, 5]])
	check_city_building_faces_road("TEST_RES_1x1_4L", [
		[dir.south, 0], [dir.southeast, 1], [dir.north, 2],
		[dir.northwest, 3], [dir.northeast, 4], [dir.southwest, 5]])
	check_city_building_faces_road("TEST_RES_1x1_2L", [
		[dir.south, 0], [dir.southeast, 1], [dir.north, 2],
		[dir.northwest, 3], [dir.northeast, 4], [dir.southwest, 5]])

	RESET_ALL_PLAYER_FUNDS()
}


// stadt_t::orient_city_building turns a multi-tile building to face the
// roads round its footprint.  The building is placed at `site` with the
// automatic orientation, beside the road tiles in `roads`, each
// [x, y, spur_x, spur_y] relative to `site`: the tile that is to vote,
// and a tile further out that keeps the way a way.
function check_city_building_3x2_picks(roads, layout)
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road = get_slow_and_fast_road()[0]
	local site = coord3d(10, 10, 0)

	// the building is only placed if there is a city to own it
	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(3, 3, 0), "0"), null)
	foreach (r in roads) {
		local from = site + coord3d(r[0], r[1], 0)
		local to = site + coord3d(r[2], r[3], 0)
		ASSERT_EQUAL(command_x.build_way(pl, from, to, road, true), null)
	}

	ASSERT_EQUAL(command_x(tool_build_house).work(public_pl, site, "1ATEST_RES_3x2"), null)
	local house = tile_x(site.x, site.y, site.z).find_object(mo_building)
	ASSERT_TRUE(house != null)
	local picked = house.get_layout()
	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, site), null)

	// clean up
	foreach (r in roads) {
		local from = site + coord3d(r[0], r[1], 0)
		local to = site + coord3d(r[2], r[3], 0)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, from, to, "" + wt_road), null)
	}
	clear_townhall_and_roads(public_pl, 3, 3)

	ASSERT_EQUAL(picked, layout)
}


// A road counts for a layout only on a tile one step from its footprint
// in the direction it faces.  Layout 0 (S) covers (0..2, 0..1), and each
// other side the tiles that a turn about (0, 0) takes these to.  Each case
// has a road in front of one layout only; the road at (3, 2) in the last
// case is two steps from the nearest footprint and has no say.
function test_city_building_3x2_faces_road()
{
	check_city_building_3x2_picks([[1, 2, 1, 3]], 0)
	check_city_building_3x2_picks([[3, -1, 4, -1]], 1)
	check_city_building_3x2_picks([[-1, -2, -1, -3]], 2)
	check_city_building_3x2_picks([[-3, 1, -4, 1]], 3)
	check_city_building_3x2_picks([[2, -3, 3, -3]], 4)
	check_city_building_3x2_picks([[-2, 3, -3, 3]], 5)
	check_city_building_3x2_picks([[-3, 1, -4, 1], [3, 2, 4, 2]], 3)

	RESET_ALL_PLAYER_FUNDS()
}


// TEST_RES_3x2 has no NE and SW layouts but faces those sides all the
// same, 3 wide along S and 2 deep along the NE-SW axis, both from `site`.
function test_city_building_3x2_faces_ne_sw()
{
	local public_pl = player_x(1)
	local site = coord3d(10, 6, 0)

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(3, 3, 0), "0"), null)
	foreach (layout in [4, 5]) {
		local sw = layout == 5 ? 1 : -1
		ASSERT_EQUAL(command_x(tool_build_house).work(public_pl, site, "1" + layout + "TEST_RES_3x2"), null)
		foreach (d in [[0, 0], [0, 1], [0, 2], [-1, 1], [-1, 2], [-1, 3]]) {
			local house = tile_x(site.x + sw * d[0], site.y + sw * d[1], site.z).find_object(mo_building)
			ASSERT_TRUE(house != null)
			ASSERT_EQUAL(house.get_layout(), layout)
		}
		ASSERT_EQUAL(command_x(tool_remover).work(public_pl, site), null)
		ASSERT_EQUAL(tile_x(site.x - sw, site.y + 3 * sw, site.z).find_object(mo_building), null)
	}
	clear_townhall_and_roads(public_pl, 3, 3)

	RESET_ALL_PLAYER_FUNDS()
}


// City growth puts a multi-tile building on any of the three pairs of axes,
// over the tile it picked, wherever in the building that tile is.
// Attractions round a TEST_RES_2x2 footprint leave no other footprint
// over its tiles free, and no room for TEST_RES_3x2.
// No side has a road in front,
// so the building faces the first of its footprint's two layouts.
function test_city_place_2x2_on_all_axes()
{
	local public_pl = player_x(1)
	local site = coord(10, 10)

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(3, 3, 0), "0"), null)
	local city = city_x(3, 3)

	// the two axes of the footprint, and the layout it gets
	foreach (c in [[dir.southeast, dir.south, 0], [dir.southeast, dir.southwest, 1], [dir.south, dir.southwest, 4]]) {
		local u = dir.to_coord(c[0])
		local v = dir.to_coord(c[1])
		local tiles = [site, site + u, site + v, site + u + v]
		local ring = []
		foreach (d in hex_disc(3)) {
			local steps = tiles.map(@(f) coord_distance(site + d, f))
			if (steps.find(0) == null  &&  steps.find(1) != null) {
				ring.append(coord3d(site.x + d.x, site.y + d.y, 0))
			}
		}
		foreach (t in ring) {
			ASSERT_EQUAL(command_x(tool_build_house).work(public_pl, t, "1#A5_STONEHENGE"), null)
		}

		foreach (t in tiles) {
			local where = "axes " + c[0] + " " + c[1] + " over " + t.x + "," + t.y
			local pos = coord3d(t.x, t.y, 0)
			ASSERT_EQUAL(where + ": " + citytest_place(city, pos, "TEST_RES_3x2"), where + ": false")
			ASSERT_EQUAL(where + ": " + citytest_place(city, pos, "TEST_RES_2x2"), where + ": true")
			foreach (f in tiles) {
				local house = tile_x(f.x, f.y, 0).find_object(mo_building)
				ASSERT_EQUAL(where + ": " + house.get_desc().get_name() + " " + house.get_layout(), where + ": TEST_RES_2x2 " + c[2])
			}
			ASSERT_EQUAL(command_x(tool_remover).work(public_pl, pos), null)
		}

		foreach (t in ring) {
			ASSERT_EQUAL(command_x(tool_remover).work(public_pl, t), null)
		}
	}
	clear_townhall_and_roads(public_pl, 3, 3)

	RESET_ALL_PLAYER_FUNDS()
}


// stadt_t::test_and_build_cityroad lays a straight piece of city road along
// any of the three hex axes, in either direction.  The founding of a
// townhall only asks it for strips that run S or SE, so the tests call it
// through citytest_cityroad.  A line of four tiles from (10, 10) in each of
// the six directions has to get a road on every tile; a displacement that
// is on no axis, here (3, -1), builds nothing.
function test_city_cityroad_along_all_axes()
{
	local pl = player_x(0)
	local public_pl = player_x(1)

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(3, 3, 0), "0"), null)
	local city = city_x(3, 3)

	local start = coord3d(10, 10, 0)
	foreach (d in [dir.southeast, dir.south, dir.southwest, dir.northwest, dir.north, dir.northeast]) {
		local c = dir.to_coord(d)
		local end = coord3d(start.x + 3 * c.x, start.y + 3 * c.y, 0)
		local mid = coord3d(start.x + c.x, start.y + c.y, 0)
		local where = "line towards " + d
		ASSERT_EQUAL(where + ": " + citytest_cityroad(city, start, end), where + ": true")
		ASSERT_EQUAL(way_dirs_at(start, wt_road), d)
		ASSERT_EQUAL(way_dirs_at(mid, wt_road), d | dir.backward(d))
		ASSERT_EQUAL(way_dirs_at(end, wt_road), dir.backward(d))
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, start, end, "" + wt_road), null)
	}

	// no axis, so no line; clean up what a wrong answer built
	local built = citytest_cityroad(city, start, coord3d(13, 9, 0))
	for (local x = 10; x <= 13; x++) {
		for (local y = 9; y <= 10; y++) {
			if (tile_x(x, y, 0).get_way(wt_road) != null) {
				local p = coord3d(x, y, 0)
				ASSERT_EQUAL(command_x(tool_remove_way).work(pl, p, p, "" + wt_road), null)
			}
		}
	}
	clear_townhall_and_roads(public_pl, 3, 3)
	ASSERT_EQUAL("off-axis line: " + built, "off-axis line: false")

	RESET_ALL_PLAYER_FUNDS()
}


// stadt_t::build_road leaves the ground alone where the tile already
// carries the road at its height.  The tile K = (8, 8) has all its corners
// but E one level up: (7, 9) on its SW side is raised, and so are the two
// tiles to its north, with a road on them.  The N and S edges of K are up,
// so a flat chord N-S runs across K at the road's height.
function test_city_road_chord_on_valley_tile()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road = get_slow_and_fast_road()[0]
	local k = coord3d(8, 8, 0)

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(3, 3, 0), "0"), null)
	local city = city_x(3, 3)

	raise_hex_tile(pl, 7, 9, 0)
	raise_hex_tile_pair_S(pl, 8, 6, 0)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, k, 1), null) // K.SE
	ASSERT_EQUAL(tile_x(8, 8, 0).get_slope(), HEX_SLOPE(0, 1, 1, 1, 1, 1))
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(8, 6, 1), coord3d(8, 7, 1), road, true), null)

	ASSERT_TRUE(citytest_cityroad(city, k, k))
	ASSERT_EQUAL(tile_x(8, 8, 0).get_slope(), HEX_SLOPE(0, 1, 1, 1, 1, 1))
	ASSERT_EQUAL(way_dirs_at(k, wt_road), dir.north)

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, k, k, "" + wt_road), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(8, 6, 1), coord3d(8, 7, 1), "" + wt_road), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, k, 1), null)
	lower_hex_tile_pair_S(pl, 8, 6, 0)
	lower_hex_tile(pl, 7, 9, 0)
	ASSERT_EQUAL(tile_x(8, 8, 0).get_slope(), slope.flat)
	clear_townhall_and_roads(public_pl, 3, 3)

	RESET_ALL_PLAYER_FUNDS()
}


// A side street stays joined where it is when going straight
// would bend the road under a powerline, or on a stop or depot.
function test_city_road_side_street_stays_joined()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local remover = command_x(tool_remove_way)
	local road = get_slow_and_fast_road()[0]
	local power = way_desc_x.get_available_ways(wt_power, st_flat)[0]
	local street = [coord3d(9, 10, 0), coord3d(12, 10, 0)]
	local line = [coord3d(10, 8, 0), coord3d(10, 12, 0)]
	local site = coord3d(10, 10, 0)
	local joined = coord3d(11, 10, 0)
	local stub = coord3d(11, 9, 0)
	local seed = coord3d(12, 8, 0)
	local remove_building = @() command_x(tool_remover).work(pl, site)
	local obstacles = [
		[@() command_x.build_way(pl, line[0], line[1], power, true), @() remover.work(pl, line[0], line[1], "" + wt_power)],
		[@() command_x(tool_build_station).work(pl, site, "BusStop"), remove_building],
		[@() command_x.build_depot(pl, site, building_desc_x("TEST_DEPOT_3L")), remove_building],
	]

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(3, 3, 0), "0"), null)

	foreach (obstacle in obstacles) {
		ASSERT_EQUAL(command_x.build_way(pl, street[0], street[1], road, true), null)
		ASSERT_EQUAL(obstacle[0](), null)
		ASSERT_EQUAL(command_x.build_way(pl, joined, stub, road, true), null)

		ASSERT_TRUE(citytest_cityroad(city_x(3, 3), seed, seed))
		ASSERT_EQUAL(way_dirs_at(site, wt_road), dir.southeast | dir.northwest)
		ASSERT_EQUAL(way_dirs_at(stub, wt_road), dir.south | dir.northeast)

		ASSERT_EQUAL(obstacle[1](), null)
		ASSERT_EQUAL(remover.work(pl, seed, joined, "" + wt_road), null)
		ASSERT_EQUAL(remover.work(pl, street[0], street[1], "" + wt_road), null)
	}

	clear_townhall_and_roads(public_pl, 3, 3)
	RESET_ALL_PLAYER_FUNDS()
}


// stadt_t::build_road joins a sloped tile across its slope
// where the road on it can take the bend.
// Raising (10, 10) lifts the S edge of R = (10, 9),
// and a road from a depot at (10, 8) ends on R's low N edge.
// A city road on (11, 8) meets R's NE edge, also low,
// so the bend N-NE lies flat on that side of the ramp.
// The depot faces S, so the city road stays apart from it.
function test_city_road_joins_slope_across()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local road = get_slow_and_fast_road()[0]
	local depot = coord3d(10, 8, 0)
	local ramp = coord3d(10, 9, 0)
	local seed = coord3d(11, 8, 0)

	ASSERT_EQUAL(command_x(tool_add_city).work(public_pl, coord3d(3, 3, 0), "0"), null)
	local city = city_x(3, 3)

	raise_hex_tile(pl, 10, 10, 0)
	ASSERT_EQUAL(tile_x(ramp.x, ramp.y, 0).get_slope(), HEX_SLOPE(0, 1, 1, 0, 0, 0))
	ASSERT_EQUAL(command_x.build_way(pl, depot, ramp, road, true), null)
	ASSERT_EQUAL(command_x.build_depot(pl, depot, get_depot_by_wt(wt_road)), null)
	ASSERT_EQUAL(way_dirs_at(ramp, wt_road), dir.north)

	ASSERT_TRUE(citytest_cityroad(city, seed, seed))
	ASSERT_EQUAL(way_dirs_at(seed, wt_road), dir.southwest)
	ASSERT_EQUAL(way_dirs_at(ramp, wt_road), dir.north | dir.northeast)

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, seed, seed, "" + wt_road), null)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, depot), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, depot, ramp, "" + wt_road), null)
	lower_hex_tile(pl, 10, 10, 0)
	ASSERT_EQUAL(tile_x(ramp.x, ramp.y, 0).get_slope(), slope.flat)
	clear_townhall_and_roads(public_pl, 3, 3)

	RESET_ALL_PLAYER_FUNDS()
}
