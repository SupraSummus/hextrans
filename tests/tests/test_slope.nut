//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//

//
// Test set_/can_set_slope
//

function test_slope_to_dir()
{
	// slope.to_dir(sl) returns the ribi that walks UP the slope — see
	// ribi_type(slope_t::type) in ribi.cc.  Each of the 6 hex axis edges
	// carries a ribi mapping shared by its narrow (2-corner) and wide
	// (4-corner) variants.  Flat, the 6 single-corner raises, and any
	// other multi-corner slope, the legacy square diagonals slope.east
	// and slope.west among them, map to dir.none.
	local edges = {}
	edges[slope.north_narrow]   <- { dir = dir.south,     wide = slope.north_wide }
	edges[slope.south_narrow]   <- { dir = dir.north,     wide = slope.south_wide }
	edges[slope.northeast_narrow] <- { dir = dir.southwest, wide = slope.northeast_wide }
	edges[slope.southeast_narrow] <- { dir = dir.northwest, wide = slope.southeast_wide }
	edges[slope.southwest_narrow] <- { dir = dir.northeast, wide = slope.southwest_wide }
	edges[slope.northwest_narrow] <- { dir = dir.southeast, wide = slope.northwest_wide }

	local expected = {}
	foreach (sl, e in edges) {
		expected[sl]      <- e.dir
		expected[e.wide]  <- e.dir
	}

	foreach (sl, d in expected) {
		ASSERT_EQUAL(slope.to_dir(sl), d)
	}
	foreach (sl in interesting_slopes()) {
		if (sl in expected) continue
		ASSERT_EQUAL(slope.to_dir(sl), dir.none)
	}
}


function test_slope_can_set()
{
	local pl = player_x(0)
	local pos = coord3d(2, 3, 0)

	foreach (sl in interesting_slopes()) {
		command_x.set_slope(pl, pos, sl)
		ASSERT_EQUAL(tile_x(2, 3, 0).get_slope(), sl)
		RESET_ALL_PLAYER_FUNDS()

		ASSERT_EQUAL(command_x.can_set_slope(pl, pos, sl), "")

		local sq = square_x(2, 3)
		ASSERT_TRUE(sq != null && sq.is_valid())
		ASSERT_EQUAL(sq.get_climate(), cl_mediterran)

		local tile = sq.get_tile_at_height(0)
		ASSERT_TRUE(tile != null && tile.is_valid())
		ASSERT_EQUAL(tile.get_slope(), sl)

		ASSERT_EQUAL(pl.get_current_cash(),        200000)     // get_current_cash is in credits (returns float)
		ASSERT_EQUAL(pl.get_current_net_wealth(),  200000*100) // get_current_net_wealth is in 1/100 credits
	}

	// reset to normal slope
	command_x.set_slope(pl, pos + coord3d(0, 0, 1), slope.all_down_slope)
	command_x.set_slope(pl, pos,                    slope.all_down_slope)
	RESET_ALL_PLAYER_FUNDS()

	ASSERT_EQUAL(command_x.can_set_slope(pl, pos + coord3d(0, 0, 1), slope.all_up_slope), "")
	ASSERT_EQUAL(command_x.can_set_slope(pl, pos - coord3d(0, 0, 1), slope.all_down_slope), "")

	ASSERT_EQUAL(pl.get_current_cash(),        200000)     // get_current_cash is in credits (returns float)
	ASSERT_EQUAL(pl.get_current_net_wealth(),  200000*100) // get_current_net_wealth is in 1/100 credits

	RESET_ALL_PLAYER_FUNDS()
}


function test_slope_set_and_restore()
{
	local pl = player_x(0)
	local setslope = command_x.set_slope
	local restoreslope = command_x(tool_restoreslope)

	{
		ASSERT_EQUAL(setslope(pl, coord3d(2, 3, 0), slope.north_narrow), null)
		ASSERT_EQUAL(tile_x(2, 3, 0).get_slope(), slope.north_narrow)

		ASSERT_EQUAL(setslope(pl, coord3d(2, 3, 0), slope.south_narrow), null)
		ASSERT_EQUAL(tile_x(2, 3, 0).get_slope(), slope.south_narrow)

		ASSERT_EQUAL(restoreslope.work(pl, coord3d(2, 3, 0)), null)
		ASSERT_EQUAL(tile_x(2, 3, 0).get_slope(), slope.flat)
	}

	{
		ASSERT_EQUAL(setslope(pl, coord3d(2, 3, 0), slope.all_up_slope), null)
		ASSERT_TRUE(tile_x(2, 3, 0).is_valid())
		ASSERT_TRUE(tile_x(2, 3, 1).is_valid())
		ASSERT_EQUAL(tile_x(2, 3, 1).get_slope(), slope.flat)

		// fails as expected because ground is 1 unit higher
		ASSERT_EQUAL(setslope(pl, coord3d(2, 3, 0), slope.all_up_slope), "")

		// TODO check tile height
		ASSERT_EQUAL(restoreslope.work(pl, coord3d(2, 3, 0)), "")
		ASSERT_TRUE(tile_x(2, 3, 0).is_valid())
		ASSERT_EQUAL(tile_x(2, 3, 0).get_slope(), slope.flat)

		ASSERT_EQUAL(setslope(pl, coord3d(2, 3, 1), slope.all_down_slope), null)
		ASSERT_EQUAL(tile_x(2, 3, 1).get_slope(), slope.flat)
	}

	RESET_ALL_PLAYER_FUNDS()
}


function test_slope_set_near_map_border()
{
	local pl = player_x(0)
	local setslope = command_x.set_slope

	// map edge
	{
		for (local sl = 0; sl < slope.raised; ++sl) {
			ASSERT_EQUAL(setslope(pl, coord3d(0, 3, 0), sl), "Zu nah am Kartenrand")
		}
	}

	// map corner
	{
		for (local sl = 0; sl < slope.raised; ++sl) {
			ASSERT_EQUAL(setslope(pl, coord3d(0, 0, 0), sl), "Zu nah am Kartenrand")
		}
	}

	RESET_ALL_PLAYER_FUNDS()
}


function test_slope_max_height_diff()
{
	local pl = player_x(0)
	local setslope = command_x.set_slope

	// build upwards, height difference = 4
	{
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 0), slope.all_up_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 1), slope.all_up_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 2), slope.all_up_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 3), slope.all_up_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 4), slope.all_up_slope), "Maximum tile height difference reached.")
	}

	// far-apart tiles have no max-diff constraint between them
	{
		ASSERT_EQUAL(setslope(pl, coord3d(6, 6,  0), slope.all_down_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(6, 6, -1), slope.all_down_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(6, 6, -2), slope.all_down_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(6, 6, -3), slope.all_down_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(6, 6, -4), slope.all_down_slope), "Maximum tile height difference reached.")
	}

	// and clean up
	ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 4), slope.all_down_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 3), slope.all_down_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 2), slope.all_down_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 1), slope.all_down_slope), null)

	ASSERT_EQUAL(setslope(pl, coord3d(6, 6, -4), slope.all_up_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(6, 6, -3), slope.all_up_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(6, 6, -2), slope.all_up_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(6, 6, -1), slope.all_up_slope), null)

	RESET_ALL_PLAYER_FUNDS()
}


//
// A factory field sits on a foundation (grund_t::fundament), not on plain
// ground, and the check above only looked at plain ground. Reported by poppo
// in forum topic 24086: the height of a field tile could be changed past the
// limit, over and over, while ordinary ground next to it could not.
//
function test_slope_max_height_diff_on_field()
{
	local pl        = player_x(0)
	local public_pl = player_x(1)
	local setslope  = command_x.set_slope

	// the pak64 factory that owns fields; with only the minimum number of
	// fields left, the tool stops earlier - at the check that the tile could
	// be cleared - and never reaches this one.  The number of fields a new
	// factory spawns is random, so build again until there is one to spare.
	local fab = null
	for (local i = 0; i < 8; i++) {
		ASSERT_EQUAL(command_x(tool_build_factory).work(pl, coord3d(3, 4, 0), "001024,PVkraftwerk"), null)
		fab = factory_x(3, 4)
		ASSERT_TRUE(fab != null)
		if (fab.get_field_count() > fab.get_min_field_count()) {
			break
		}
		ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(3, 4, 0)), null)
	}
	ASSERT_TRUE(fab.get_field_count() > fab.get_min_field_count())

	// a field away from the map border whose four neighbours are flat
	local fx = -1
	local fy = -1
	foreach (t in fab.get_fields_list()) {
		if (t.x < 2  ||  t.x > 13  ||  t.y < 2  ||  t.y > 13) {
			continue
		}
		if (   square_x(t.x,     t.y    ).get_ground_tile().z == 0
		    && square_x(t.x,     t.y - 1).get_ground_tile().z == 0
		    && square_x(t.x + 1, t.y    ).get_ground_tile().z == 0
		    && square_x(t.x,     t.y + 1).get_ground_tile().z == 0
		    && square_x(t.x - 1, t.y    ).get_ground_tile().z == 0) {
			fx = t.x
			fy = t.y
			break
		}
	}
	ASSERT_TRUE(fx >= 0)

	local field_count = fab.get_field_count()

	// upwards, height difference = 4, exactly as on plain ground
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, 0), slope.all_up_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, 1), slope.all_up_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, 2), slope.all_up_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, 3), slope.all_up_slope), null)
	ASSERT_EQUAL(square_x(fx, fy).get_ground_tile().z, 4)

	// the fifth step is refused, and repeating it changes nothing at all
	local cash = pl.get_current_cash()
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, 4), slope.all_up_slope), "Maximum tile height difference reached.")
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, 4), slope.all_up_slope), "Maximum tile height difference reached.")
	ASSERT_EQUAL(square_x(fx, fy).get_ground_tile().z, 4)
	ASSERT_EQUAL(pl.get_current_cash(), cash)
	ASSERT_EQUAL(fab.get_field_count(), field_count)

	// and the field still belongs to its factory
	local field = tile_x(fx, fy, 4).find_object(mo_field)
	ASSERT_TRUE(field != null)
	ASSERT_TRUE(field.get_factory() != null)

	// downwards, the same limit
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy,  4), slope.all_down_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy,  3), slope.all_down_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy,  2), slope.all_down_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy,  1), slope.all_down_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy,  0), slope.all_down_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, -1), slope.all_down_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, -2), slope.all_down_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, -3), slope.all_down_slope), null)
	ASSERT_EQUAL(square_x(fx, fy).get_ground_tile().z, -4)

	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, -4), slope.all_down_slope), "Maximum tile height difference reached.")
	ASSERT_EQUAL(square_x(fx, fy).get_ground_tile().z, -4)
	ASSERT_EQUAL(fab.get_field_count(), field_count)

	// a building stands on a foundation too, and is still refused before this
	ASSERT_EQUAL(setslope(pl, coord3d(3, 4, 0), slope.all_up_slope), "Tile not empty.")

	// and clean up
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, -4), slope.all_up_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, -3), slope.all_up_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, -2), slope.all_up_slope), null)
	ASSERT_EQUAL(setslope(pl, coord3d(fx, fy, -1), slope.all_up_slope), null)
	ASSERT_EQUAL(square_x(fx, fy).get_ground_tile().z, 0)

	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(3, 4, 0)), null)
	RESET_ALL_PLAYER_FUNDS()
}


// A slope that raises every corner is one level of height and the slope left over.
function test_slope_set_with_every_corner_raised()
{
	local pl = player_x(0)
	ASSERT_EQUAL(command_x(tool_plant_tree).work(player_x(1), coord3d(4, 2, 0), "11,Ahorn-1"), null)

	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 2, 0), HEX_SLOPE(1, 2, 2, 1, 1, 1)), null)
	{
		local tile = square_x(4, 2).get_ground_tile()
		ASSERT_EQUAL(tile.z, 1)
		ASSERT_EQUAL(tile.get_slope(), HEX_SLOPE(0, 1, 1, 0, 0, 0))
		local tree = tile.find_object(mo_tree)
		ASSERT_TRUE(tree != null)
		ASSERT_EQUAL(tree.get_pos().z, 1)
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 2, 1)), null)
	ASSERT_EQUAL(command_x(tool_restoreslope).work(pl, coord3d(4, 2, 1)), null)
	ASSERT_EQUAL(tile_x(4, 2, 0).get_slope(), slope.flat)
	RESET_ALL_PLAYER_FUNDS()
}


function test_slope_get_price()
{
	local pl = player_x(0)
	foreach (sl in interesting_slopes()) {
		ASSERT_EQUAL(command_x.slope_get_price(sl), 2000 * 100)
	}

	local restore_slope = 4099 // RESTORE_SLOPE from simconst.h
	ASSERT_EQUAL(command_x.slope_get_price(restore_slope), 1500 * 100)

	ASSERT_EQUAL(pl.get_current_cash(),        200000)     // get_current_cash is in credits (returns float)
	ASSERT_EQUAL(pl.get_current_net_wealth(),  200000*100) // get_current_net_wealth is in 1/100 credits
	RESET_ALL_PLAYER_FUNDS()
}


function test_slope_restore_on_foundation()
{
	local pl = player_x(0)

	ASSERT_EQUAL(command_x(tool_add_city).work(player_x(1), coord3d(8, 8, 0), "0"), null)
	ASSERT_EQUAL(command_x(tool_build_house).work(pl, coord3d(4, 2, 0), "11RES_01_23"), null)

	{
		ASSERT_EQUAL(command_x(tool_restoreslope).work(pl, coord3d(4, 2, 0)), "No suitable ground!")
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remover).work(player_x(1), coord3d(4, 2, 0)), null)
	ASSERT_EQUAL(command_x(tool_remover).work(player_x(1), coord3d(8, 8, 0)), null); // remove city
	clear_seed_roads(player_x(1), 8, 8); // founding road seeds on a random hex face
	RESET_ALL_PLAYER_FUNDS();
}


function test_slope_restore_on_bridge()
{
	local pl = player_x(0)
	local rail_bridge = bridge_desc_x.get_available_bridges(wt_rail)[0]

	ASSERT_TRUE(rail_bridge != null)

	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 2, 0), slope.south_narrow), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.north_narrow), null)
	ASSERT_EQUAL(command_x.build_bridge_at(pl, coord3d(4, 2, 0), rail_bridge), null)

	{
		ASSERT_EQUAL(command_x(tool_restoreslope).work(pl, coord3d(4, 2, 0)), "No suitable ground!")
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 2, 0)), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 2, 0), slope.flat), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.flat), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_slope_restore_on_label()
{
	local pl = player_x(0)

	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 2, 0), slope.south_narrow), null)
	ASSERT_EQUAL(label_x.create(coord(4, 2), pl, "foo"), null)

	{
		ASSERT_EQUAL(command_x(tool_restoreslope).work(pl, coord3d(4, 2, 0)), "Tile not empty.")
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 2, 0)), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 2, 0), slope.flat), null)
	RESET_ALL_PLAYER_FUNDS()
}


// Raising / lowering a corner propagates "≥ H − 1" / "≤ H + 1"
// to the vertex-neighbours of the picked corner; the terraformer
// adds a node for every tile owning one of those vertices and
// runs `can_*_plan_to` on each.  On flat ground the propagation
// target equals the tile's existing corner heights, so no height
// actually changes — the plan-changeable gate must not fire on
// those drive-by tiles, otherwise a way two vertex-steps from
// the cursor vetoes the operation with "Tile not empty.".
//
// Geometry: corner SW of (6, 7) has canonical vertex (5, 8, E);
// its 3 vertex-neighbours are SE of (5, 8), (5, 7) and (6, 7).
// Tile (5, 7) is reached only via the propagation step, not as
// an owner of SW((6, 7)) itself.  Place a rail there and check
// the operation still goes through.
function test_slope_raise_lower_corner_near_way()
{
	local pl   = player_x(0)
	local rail = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	ASSERT_TRUE(rail != null)

	local R       = coord3d(5, 7, 0)
	local R_NE    = coord3d(6, 6, 0) // R + neighbours[5]
	local pivot   = coord3d(6, 7, 0)

	ASSERT_EQUAL(command_x.build_way(pl, R, R_NE, rail, true), null)

	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, pivot, hex_corner.SW), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, pivot, hex_corner.SW), null)

	// cleanup
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, R, R_NE, "" + wt_rail), null)
	RESET_ALL_PLAYER_FUNDS()
}
