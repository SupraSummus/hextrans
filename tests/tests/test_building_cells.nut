//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//


//
// Tests for buildings that leave out tiles of their dims
// (tests/test-pak/test_building_cells.dat)
//


// The tiles of the map with a building called `name`, as coord3d.
function tiles_of_building(name)
{
	local tiles = []
	local size = world.get_size()
	for (local x = 0; x < size.x; x++) {
		for (local y = 0; y < size.y; y++) {
			local b = square_x(x, y).get_ground_tile().find_object(mo_building)
			if (b != null  &&  b.get_desc().get_name() == name) {
				tiles.append(coord3d(x, y, 0))
			}
		}
	}
	return tiles
}


// Three tiles that all touch each other.
function assert_triangle(tiles)
{
	ASSERT_EQUAL(tiles.len(), 3)
	foreach (a in tiles) {
		foreach (b in tiles) {
			ASSERT_TRUE(coord_distance(a, b) <= 1)
		}
	}
}


// Whether tile `k` is one of `tiles`.
function is_one_of(k, tiles)
{
	return tiles.filter(@(i, t) t.x == k.x  &&  t.y == k.y).len() == 1
}


// Every building is as the pakset builds it, and six steps of the map,
// which take the triangles to all their layouts, leave the world as it is.
function assert_turns_with_map()
{
	ASSERT_EQUAL(debug.save_check(false), 0)
	local before = rotate_snapshot()
	for (local i = 0; i < 6; i++) {
		ASSERT_TRUE(debug.rotate_map(1))
		ASSERT_SNAPSHOT_EQUAL(rotate_snapshot(), before)
	}
}


// Removes all buildings but those named in `kept`.
function remove_buildings_except(kept)
{
	local size = world.get_size()
	for (local x = 0; x < size.x; x++) {
		for (local y = 0; y < size.y; y++) {
			local tile = square_x(x, y).get_ground_tile()
			local b = tile.find_object(mo_building)
			if (b != null  &&  kept.find(b.get_desc().get_name()) == null) {
				ASSERT_EQUAL(command_x(tool_remover).work(player_x(1), tile), null)
			}
		}
	}
}


// Removes all buildings, the townhall last, and all roads.
function clear_city_on_cells(townhall)
{
	remove_buildings_except([townhall])
	remove_buildings_except([])
	local size = world.get_size()
	for (local x = 0; x < size.x; x++) {
		for (local y = 0; y < size.y; y++) {
			local tile = square_x(x, y).get_ground_tile()
			if (tile.get_way(wt_road) != null) {
				command_x(tool_remove_way).work(player_x(1), tile, tile, "" + wt_road)
			}
		}
	}
}


// Gives the whole map one climate, as test maps have, and returns the old one.
function set_climate_of_map(cl)
{
	local size = world.get_size()
	local old = square_x(0, 0).get_climate()
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(0, 0, 0), coord3d(size.x - 1, size.y - 1, 0), "" + cl), null)
	return old
}


// A town founded with a triangular townhall is named on one of its tiles
// and has a road on every tile in front of the side the townhall faces,
// whichever of its layouts it drew.
function test_building_cells_townhall()
{
	local pl = player_x(1)
	local name = "TEST_TRIANGLE_TOWNHALL"
	// the side each layout faces
	local sides = [dir.south, dir.southeast, dir.north, dir.northwest, dir.northeast, dir.southwest]
	local seen = {}
	local climate = set_climate_of_map(cl_arctic)

	for (local i = 0; i < 16; i++) {
		ASSERT_EQUAL(command_x(tool_add_city).work(pl, coord3d(8, 8, 0), "0," + name + ",0"), null)
		local tiles = tiles_of_building(name)
		assert_triangle(tiles)
		ASSERT_TRUE(is_one_of(city_list_x()[0].get_pos(), tiles))

		local layout = tile_x(tiles[0].x, tiles[0].y, 0).find_object(mo_building).get_layout()
		local step = dir.to_coord(sides[layout])
		foreach (t in tiles) {
			local front = coord(t.x + step.x, t.y + step.y)
			ASSERT_TRUE(is_one_of(front, tiles)  ||  tile_x(front.x, front.y, 0).get_way(wt_road) != null)
		}
		if (!(layout in seen)) {
			seen[layout] <- true
			assert_turns_with_map()
		}
		clear_city_on_cells(name)
	}
	ASSERT_TRUE(seen.len() > 1)
	set_climate_of_map(climate)
	RESET_ALL_PLAYER_FUNDS()
}


// A growing town builds a triangular attraction beside a road
// at 20 citizens, before it keeps attractions at a distance,
// and at 150 replaces its 2x2 townhall by a triangle on tiles of the old one.
function test_building_cells_town_grows()
{
	local pl = player_x(1)
	local climate = set_climate_of_map(cl_arctic)

	for (local i = 0; i < 4; i++) {
		ASSERT_EQUAL(command_x(tool_add_city).work(pl, coord3d(8, 8, 0), "0,TEST_TOWNHALL_2x2,0"), null)
		local old = tiles_of_building("TEST_TOWNHALL_2x2")
		ASSERT_EQUAL(old.len(), 4)
		city_list_x()[0].change_size(200)

		ASSERT_EQUAL(tiles_of_building("TEST_TOWNHALL_2x2").len(), 0)
		local tiles = tiles_of_building("TEST_TRIANGLE_TOWNHALL")
		assert_triangle(tiles)
		foreach (t in tiles) {
			ASSERT_TRUE(is_one_of(t, old))
		}
		ASSERT_TRUE(is_one_of(city_list_x()[0].get_pos(), tiles))

		local attraction = tiles_of_building("TEST_TRIANGLE_ATTRACTION")
		assert_triangle(attraction)
		local roads = 0
		foreach (t in attraction) {
			foreach (d in hex_disc(1)) {
				roads += tile_x(t.x + d.x, t.y + d.y, 0).get_way(wt_road) != null ? 1 : 0
			}
		}
		ASSERT_TRUE(roads > 0)
		// the save check finds fault with some houses (TODO.md, "Town houses
		// on a side without images")
		remove_buildings_except(["TEST_TRIANGLE_TOWNHALL", "TEST_TRIANGLE_ATTRACTION"])
		assert_turns_with_map()
		clear_city_on_cells("TEST_TRIANGLE_TOWNHALL")
	}

	set_climate_of_map(climate)
	RESET_ALL_PLAYER_FUNDS()
}


// City growth puts a triangular house over any tile, and replaces it
// whichever of its tiles it picks, by a house on one of them.  The tiles
// left over become houses of one tile or open land.
function test_building_cells_house()
{
	local pl = player_x(1)
	local name = "TEST_TRIANGLE_RES"

	ASSERT_EQUAL(command_x(tool_add_city).work(pl, coord3d(3, 3, 0), "0"), null)
	local city = city_x(3, 3)
	// what the houses on `tiles` add to the town, 10 citizens per level and tile
	local housing_on = function(tiles) {
		local sum = 0
		foreach (t in tiles) {
			local b = tile_x(t.x, t.y, 0).find_object(mo_building)
			sum += b != null ? 10 * b.get_desc().get_level() : 0
		}
		return sum
	}

	for (local i = 0; i < 3; i++) {
		local before = city.get_housing()
		local site = coord3d(10, 10, 0)
		ASSERT_TRUE(citytest_place(city, site, name))
		local tiles = tiles_of_building(name)
		assert_triangle(tiles)
		ASSERT_TRUE(is_one_of(site, tiles))
		ASSERT_EQUAL(city.get_housing(), before + housing_on(tiles))
		assert_turns_with_map()

		ASSERT_TRUE(citytest_place(city, tiles[i], "TEST_RES_1x1_4L"))
		ASSERT_EQUAL(tiles_of_building(name).len(), 0)
		local house = tiles_of_building("TEST_RES_1x1_4L")
		ASSERT_EQUAL(house.len(), 1)
		ASSERT_TRUE(is_one_of(house[0], tiles))
		ASSERT_EQUAL(city.get_housing(), before + housing_on(tiles))

		foreach (t in tiles) {
			if (tile_x(t.x, t.y, 0).find_object(mo_building) != null) {
				ASSERT_EQUAL(command_x(tool_remover).work(pl, t), null)
			}
		}
	}

	clear_townhall_and_roads(pl, 3, 3)
	RESET_ALL_PLAYER_FUNDS()
}


// A station extension stands on the tile clicked, touches the stop and joins
// it, and costs three tiles.  With layout 0 fixed on the tile SE of the
// stop, it leaves the stop's tile out.
function test_building_cells_station_extension()
{
	local pl = player_x(0)
	local name = "TEST_TRIANGLE_EXTENSION"
	local road = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local stop = coord3d(6, 4, 0)
	// three times that of the 1x1 extension of its level
	local price = 3 * building_desc_x("MHzSmallStation").get_cost() / 100

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(6, 3, 0), stop, road, true), null)
	ASSERT_EQUAL(command_x(tool_build_station).work(pl, stop, "BusStop"), null)

	foreach (d in hex_disc(1)) {
		local k = coord3d(stop.x + d.x, stop.y + d.y, 0)
		if (tile_x(k.x, k.y, 0).get_way(wt_road) != null) {
			continue
		}
		local cash = pl.get_current_cash()
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, k, name), null)
		local tiles = tiles_of_building(name)
		assert_triangle(tiles)
		ASSERT_TRUE(is_one_of(k, tiles))
		ASSERT_EQUAL(halt_x.get_halt(stop, pl).get_tile_list().len(), 4)
		// upkeep may fall due meanwhile, which is far below the price of a tile
		local cost = building_desc_x(name).get_cost() / 100
		ASSERT_EQUAL(cost, price)
		ASSERT_TRUE(fabs(cash - pl.get_current_cash() - cost) < cost / 10)
		assert_turns_with_map()
		ASSERT_EQUAL(command_x(tool_remover).work(pl, k), null)
	}

	ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(7, 4, 0), name + ",0"), null)
	assert_triangle(tiles_of_building(name))
	ASSERT_EQUAL(halt_x.get_halt(stop, pl).get_tile_list().len(), 4)

	ASSERT_EQUAL(command_x(tool_remover).work(pl, tiles_of_building(name)[0]), null)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, stop), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(6, 3, 0), stop, "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}
