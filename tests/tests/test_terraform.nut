//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//


//
// Tests for terraforming terrain
//


function test_terraform_raise_lower_land()
{

	// TODO check terrain height

	local err = command_x.grid_raise(player_x(0), coord(3, 2))
	ASSERT_EQUAL(err, "Zu nah am Kartenrand") // TODO Fix error message?

	// Raise + lower at one vertex never round-trips: raise's "≥ H − 1"
	// propagation pushes the 3 hex-vertex-neighbours up, but lower's
	// "≤ H + 1" propagation never pulls them back (same as upstream
	// square).  Pull the cone back to ground explicitly.  V = NW of
	// (3, 2) is canonical (2, 2) E; vertex_neighbours puts its 3
	// neighbours at the SE corners of (2, 2), (2, 1), (3, 1).
	ASSERT_EQUAL(command_x.grid_raise(player_x(0), coord3d(3, 2, 100)), null)
	ASSERT_EQUAL(command_x.grid_raise(player_x(0), coord3d(3, 2, 0)), null)
	ASSERT_EQUAL(command_x.grid_lower(player_x(0), coord3d(3, 2, 0)), null)
	ASSERT_EQUAL(command_x.grid_lower(player_x(0), coord3d(3, 2, 0)), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(player_x(0), coord3d(2, 2, 0), hex_corner.SE), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(player_x(0), coord3d(2, 1, 0), hex_corner.SE), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(player_x(0), coord3d(3, 1, 0), hex_corner.SE), null)

	// whole tile tile up/down
	{
		local pl = player_x(0)
		local setslope = command_x.set_slope
		ASSERT_TRUE(square_x(4,2).get_tile_at_height(1)==null)
		ASSERT_FALSE(square_x(4,2).get_tile_at_height(0)==null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0),   slope.all_up_slope), null)
		ASSERT_TRUE(square_x(4,2).get_tile_at_height(0)==null)
		ASSERT_FALSE(square_x(4,2).get_tile_at_height(1)==null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 1),   slope.all_up_slope), null)
		ASSERT_TRUE(square_x(4,2).get_tile_at_height(1)==null)
		ASSERT_FALSE(square_x(4,2).get_tile_at_height(2)==null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 2),   slope.all_down_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 1),   slope.all_down_slope), null)
		ASSERT_TRUE(square_x(4,2).get_tile_at_height(1)==null)
		ASSERT_FALSE(square_x(4,2).get_tile_at_height(0)==null)
	}

	RESET_ALL_PLAYER_FUNDS()
}


function test_terraform_raise_lower_land_at_map_border()
{

	// TODO Check terrain height

	ASSERT_EQUAL(command_x.grid_raise(player_x(0), coord(0, 0)), "Zu nah am Kartenrand")
	ASSERT_EQUAL(command_x.grid_raise(player_x(0), coord3d(0, 0, 100)), null)
	ASSERT_EQUAL(command_x.grid_raise(player_x(0), coord3d(0, 0, 0)), null)
	ASSERT_EQUAL(command_x.grid_raise(player_x(0), coord3d(0, 0, 0)), null)

	ASSERT_EQUAL(command_x.grid_lower(player_x(0), coord3d(0, 0, 0)), null)
	ASSERT_EQUAL(command_x.grid_lower(player_x(0), coord3d(0, 0, 1)), null)
	ASSERT_EQUAL(command_x.grid_lower(player_x(0), coord3d(0, 0, 1)), null)
	ASSERT_EQUAL(command_x.grid_lower(player_x(0), coord3d(0, 0, 1)), null)
	ASSERT_EQUAL(command_x.grid_lower(player_x(0), coord3d(0, 0, 1)), null)

	// clean up.  The deep raise/lower above lifts (0, 0) onto a base
	// with 4 of 6 corners at relative h=1; trailing W- and NE-corner
	// raises bring the remaining 2 up too, leaving the tile flat.
	ASSERT_EQUAL(command_x.grid_raise(player_x(0), coord3d(0, 0, 0)), null)
	ASSERT_EQUAL(command_x.grid_raise(player_x(0), coord3d(0, 0, 0)), null)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(player_x(0), coord3d(0, 0, 0), hex_corner.W),  null)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(player_x(0), coord3d(0, 0, 0), hex_corner.NE), null)
	ASSERT_EQUAL(tile_x(0, 0, 0).get_slope(), slope.flat)

	RESET_ALL_PLAYER_FUNDS()
}


function test_terraform_raise_lower_land_at_water_center()
{
	local clim  = command_x(tool_set_climate)

	// Lowering the NW vertex of (3,3) — inside the water block — keeps
	// the four tiles water across repeated lower calls.  (Upstream
	// labelled the first block "raise" but called grid_lower in both;
	// under hex grid_raise here would lift (3,3) out of water, so the
	// idempotent-lower invariant is the one that actually survives.)
	for (local pass = 0; pass < 2; ++pass) {
		clim.work(player_x(1), coord3d(2, 3, 0), coord3d(3, 2, 0), "" + cl_water)

		ASSERT_EQUAL(command_x.grid_lower(player_x(0), coord3d(3, 3, 0)), "")

		ASSERT_TRUE(tile_x(2, 2, 0).is_water())
		ASSERT_TRUE(tile_x(3, 2, 0).is_water())
		ASSERT_TRUE(tile_x(2, 3, 0).is_water())
		ASSERT_TRUE(tile_x(3, 3, 0).is_water())
	}

	// Drain the water block back to flat land for the next test.  The
	// grid_lower above returned "" (interior-vertex lower into water is
	// gated), so terrain is unchanged — but `clim.work` to cl_mediterran
	// converts the wasser_t tiles to boden_t, and set_slope ensures the
	// final shape regardless.
	clim.work(player_x(1), coord3d(2, 3, 0), coord3d(3, 2, 0), "" + cl_mediterran)
	for (local q = 2; q <= 3; ++q) {
		for (local r = 2; r <= 3; ++r) {
			command_x.set_slope(player_x(0), coord3d(q, r, 0), slope.flat)
		}
	}

	RESET_ALL_PLAYER_FUNDS()
}


// Test scaffold shared by `_at_water_corner` (1-of-3 owner vertices)
// and `_at_water_edge` (2-of-3).  The 2x2 axial water block is at
// (2,2)..(3,3); each vertex touching it has 3 owner tiles, of which
// 1, 2, or 3 lie inside the block.  The 3-of-3 case is covered by
// `_at_water_center`.
//
// Each case names a vertex via (`tile`, `corner`) and the per-block-tile
// effect of raising it: `hit` lists [block_tile, raised_corner] pairs,
// one per block-internal owner.  We re-flatten the 4x4 enclosing region
// (prior cascades may have lifted neighbour corners), re-water the 2x2,
// raise, and check that each `hit` tile shows exactly the named single
// corner up while the unlisted block tiles stay flat water.
function check_water_block_raise(cases)
{
	local clim = command_x(tool_set_climate)
	local pl   = player_x(0)

	// Hex corner index → slope value for "single-corner up by 1".
	// Indexed by `hex_corner_t` (E=0, SE=1, SW=2, W=3, NW=4, NE=5).
	local single_corner_up = [
		slope.raised_E, slope.raised_SE, slope.raised_SW,
		slope.raised_W, slope.raised_NW, slope.raised_NE,
	]

	foreach (c in cases) {
		flatten_water_block_region(pl)
		clim.work(player_x(1), coord3d(2, 3, 0), coord3d(3, 2, 0), "" + cl_water)

		command_x.grid_raise_at_corner(pl, c.tile, c.corner)

		for (local q = 2; q <= 3; ++q) {
			for (local r = 2; r <= 3; ++r) {
				local hit_corner = -1
				foreach (h in c.hit) {
					if (h[0].x == q && h[0].y == r) hit_corner = h[1]
				}
				local tile = tile_x(q, r, 0)
				if (hit_corner < 0) {
					ASSERT_TRUE(tile.is_water())
				}
				else {
					ASSERT_FALSE(tile.is_water())
					ASSERT_EQUAL(tile.get_slope(), single_corner_up[hit_corner])
				}
			}
		}

		// set_slope(flat) below leaves the grid as it is; undo the raise
		// itself so the ground a later building removal restores is flat
		ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, c.tile, c.corner), null)
	}

	// Restore flat mediterran for the next test: drop any leftover
	// raised corners and convert the still-wasser_t tiles to boden.
	flatten_water_block_region(pl)
	ASSERT_EQUAL(clim.work(player_x(1), coord3d(2, 3, 0), coord3d(3, 2, 0), "" + cl_mediterran), null)

	RESET_ALL_PLAYER_FUNDS()
}


function flatten_water_block_region(pl)
{
	for (local q = 1; q <= 4; ++q) {
		for (local r = 1; r <= 4; ++r) {
			command_x.set_slope(pl, coord3d(q, r, 0), slope.flat)
		}
	}
}


function test_terraform_raise_lower_land_at_water_corner()
{
	// 1-of-3 vertices: each touches exactly one block tile.  NW of (q, r)
	// is the vertex (q, r)NW = (q-1, r)E = (q, r-1)SW; pick (q, r) so
	// neither neighbour lies inside the block.
	check_water_block_raise([
		{ tile = coord3d(2, 2, 0), corner = hex_corner.NW, hit = [[coord(2, 2), hex_corner.NW]] },
		{ tile = coord3d(4, 2, 0), corner = hex_corner.NW, hit = [[coord(3, 2), hex_corner.E ]] },
		{ tile = coord3d(2, 4, 0), corner = hex_corner.NW, hit = [[coord(2, 3), hex_corner.SW]] },
		{ tile = coord3d(4, 3, 0), corner = hex_corner.NW, hit = [[coord(3, 3), hex_corner.E ]] },
	])
}


function test_terraform_raise_lower_land_at_water_edge()
{
	// 2-of-3 vertices: each touches two block tiles.  The 2x2 axial block
	// has 4 such vertices — two NW-of-block-tile (between SE-adjacent
	// pairs) and two SE-of-block-tile (between S-adjacent pairs).
	check_water_block_raise([
		{ tile = coord3d(3, 2, 0), corner = hex_corner.NW, hit = [
			[coord(3, 2), hex_corner.NW],
			[coord(2, 2), hex_corner.E ],
		] },
		{ tile = coord3d(2, 3, 0), corner = hex_corner.NW, hit = [
			[coord(2, 3), hex_corner.NW],
			[coord(2, 2), hex_corner.SW],
		] },
		{ tile = coord3d(3, 2, 0), corner = hex_corner.SE, hit = [
			[coord(3, 2), hex_corner.SE],
			[coord(3, 3), hex_corner.NE],
		] },
		{ tile = coord3d(2, 3, 0), corner = hex_corner.SE, hit = [
			[coord(2, 3), hex_corner.SE],
			[coord(3, 3), hex_corner.W ],
		] },
	])
}


// Flattening a tile three levels down, as the AIs, towns and the way builder
// do, drags down vertices whose three tiles are all water.  The ten tiles
// around the block of `check_water_block_raise` come at it from every side:
// a rule that singles out one corner fails on some sides only.
function test_terraform_flatten_beside_water()
{
	local clim = command_x(tool_set_climate)
	local pl   = player_x(1)
	local terrain0 = terrain_at(0, 0, 6, 6)

	foreach (t in [[1, 2], [1, 3], [2, 1], [3, 1], [4, 1], [4, 2], [4, 3], [3, 4], [2, 4], [1, 4]]) {
		clim.work(pl, coord3d(2, 3, 0), coord3d(3, 2, 0), "" + cl_water)
		ASSERT_TRUE(aitest_flatten_tile(coord(t[0], t[1]), -3))
		ASSERT_EQUAL(aitest_terrain_faults(coord(0, 0), coord(6, 6)), "")

		clim.work(pl, coord3d(2, 3, 0), coord3d(3, 2, 0), "" + cl_mediterran)
		for (local r = 0; r <= 6; r++) {
			for (local q = 0; q <= 6; q++) {
				ASSERT_TRUE(aitest_flatten_tile(coord(q, r), 0))
			}
		}
		ASSERT_EQUAL(terrain_at(0, 0, 6, 6), terrain0)
	}

	RESET_ALL_PLAYER_FUNDS()
}


function test_terraform_raise_lower_land_below_way()
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local setslope = command_x.set_slope

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), road_desc, true), null)

	// the corners of the edges the road crosses stay
	foreach (c in [hex_corner.SE, hex_corner.SW, hex_corner.NW, hex_corner.NE]) {
		ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(4, 3, 0), c), "Tile not empty.")
		ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(4, 3, 0), c), "Tile not empty.")
	}

	// the other corners move, and back
	assert_free_corners_move(pl, coord(4, 2), [hex_corner.E, hex_corner.W, hex_corner.NW, hex_corner.NE])
	assert_free_corners_move(pl, coord(4, 3), [hex_corner.E, hex_corner.W])
	assert_free_corners_move(pl, coord(4, 4), [hex_corner.E, hex_corner.SE, hex_corner.SW, hex_corner.W])

	// but not where that leaves a slope no road can be built on
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(4, 3, 0), hex_corner.E), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(4, 3, 0), hex_corner.W), "Tile not empty.")
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(4, 3, 0), hex_corner.E), null)

	// a sign moves with its tile
	{
		local sign = sign_desc_x.get_available_signs(wt_road)[0]
		ASSERT_EQUAL(command_x.build_sign_at(pl, coord3d(4, 3, 0), sign), null)
		ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(4, 3, 0), hex_corner.E), null)
		ASSERT_EQUAL(tile_x(4, 3, -1).find_object(mo_roadsign).get_pos().z, -1)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 3, -1)), null)
		ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(4, 3, -1), hex_corner.E), null)
	}

	// set slope up
	{
		// Direct setslope to a `*_double` planar ramp under a way is
		// gated on `has_double_slopes=1`; pak64 roads don't opt in.
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0),   slope.south_narrow), null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0),   slope.south_narrow), "")
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0),   slope.south_double), "Tile not empty.")
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0), slope.all_down_slope), null)

		ASSERT_EQUAL(setslope(pl, coord3d(4, 4, 0),   slope.north_narrow), null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 4, 0),   slope.north_narrow), "")
		ASSERT_EQUAL(setslope(pl, coord3d(4, 4, 0),   slope.north_double), "Tile not empty.")
		ASSERT_EQUAL(setslope(pl, coord3d(4, 4, 0), slope.all_down_slope), null)

		// First all_up_slope on a flat way tile makes the way the slope
		// hinge — single-height edge slope.  A second all_up_slope would
		// progress to 2× that edge, but 2× edges are no longer
		// way-buildable (has_double_slopes() == false), so the
		// terraformer rejects.  One all_down_slope undoes the lift.
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0), slope.all_up_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0), slope.all_up_slope), "Tile not empty.")
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, 0), slope.all_down_slope), null)

		ASSERT_EQUAL(setslope(pl, coord3d(4, 4, 0), slope.all_up_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 4, 0), slope.all_up_slope), "Tile not empty.")
		ASSERT_EQUAL(setslope(pl, coord3d(4, 4, 0), slope.all_down_slope), null)
	}

	// set slope down
	{
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2,  0), slope.all_down_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2,  0), slope.all_down_slope), "")
		ASSERT_EQUAL(setslope(pl, coord3d(4, 2, -1), slope.all_up_slope), null)

		ASSERT_EQUAL(setslope(pl, coord3d(4, 4,  0), slope.all_down_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(4, 4,  0), slope.all_down_slope), "")
		ASSERT_EQUAL(setslope(pl, coord3d(4, 4, -1), slope.all_up_slope), null)
	}

	// non-dead-end, should fail for all slopes
	{
		for (local sl = slope.flat+1; sl <= slope.all_down_slope; ++sl) {
			// slope.all_up_slope - 1 sits between the concrete slope
			// range and the terraform sentinels; the engine rejects it
			// out-of-range before tile validation runs.
			if (sl != slope.raised && sl != slope.all_up_slope - 1) {
				ASSERT_EQUAL(setslope(pl, coord3d(4, 3, 0), sl), "Tile not empty.")
			}
		}
	}

	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


// Raises, lowers and restores each of `corners` of the flat road tile at `k`, at height 0.
function assert_free_corners_move(pl, k, corners)
{
	local flat = coord3d(k.x, k.y, 0)
	local dirs = tile_x(k.x, k.y, 0).get_way_dirs(wt_road)
	local assert_road_on = function(z, sl) {
		ASSERT_EQUAL(tile_x(k.x, k.y, z).get_slope(), sl)
		ASSERT_EQUAL(tile_x(k.x, k.y, z).get_way_dirs(wt_road), dirs)
		ASSERT_EQUAL(aitest_terrain_faults(coord(k.x - 2, k.y - 2), coord(k.x + 2, k.y + 2)), "")
	}

	foreach (c in corners) {
		local raised = 1 << (2 * c)
		ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, flat, c), null)
		assert_road_on(0, raised)
		ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, flat, c), null)
		assert_road_on(0, slope.flat)
		ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, flat, c), null)
		assert_road_on(-1, HEX_SLOPE(1, 1, 1, 1, 1, 1) - raised)
		ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(k.x, k.y, -1), c), null)
		assert_road_on(0, slope.flat)
	}
}


// The ground beside a road moves up and down while a bus runs on it, but not down
// under the bus, nor at a waypoint: that would move the tile away from them.
function test_terraform_beside_road_in_use()
{
	local pl = player_x(0)
	local road = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local waypoint = coord3d(6, 7, 0)
	local schedule = create_simple_schedule(wt_road, [ coord3d(6, 3, 0), waypoint, coord3d(6, 9, 0) ])
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(6, 2, 0), coord3d(6, 10, 0), road, true), null)
	ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(6, 3, 0), "BusStop"), null)
	ASSERT_EQUAL(command_x(tool_build_station).work(pl, coord3d(6, 9, 0), "BusStop"), null)
	ASSERT_EQUAL(command_x.build_depot(pl, coord3d(6, 10, 0), building_desc_x("CarDepot")), null)

	// a waypoint of a line without convoys
	pl.create_line(wt_road)
	local line = pl.get_line_list()[0]
	line.change_schedule(pl, schedule)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, waypoint, hex_corner.E), "Tile not empty.")
	line.destroy(pl)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, waypoint, hex_corner.E), null)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(6, 7, -1), hex_corner.E), null)

	// a waypoint of a convoy without a line
	local depot = depot_x(6, 10, 0)
	depot.append_vehicle(pl, convoy_x(0), vehicle_desc_x("Buessig"))
	local cnv = depot.get_convoy_list()[0]
	cnv.change_schedule(pl, schedule)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, waypoint, hex_corner.E), "Tile not empty.")

	depot.start_all_convoys(pl)
	local public_pl = player_x(1) // has the money for all the digging
	local moved = 0, refused = 0
	for (local i = 0; i < 20000  &&  cnv.get_distance_traveled_total() < 60; i++) {
		local z = square_x(6, 5).get_ground_tile().z
		local bus = cnv.get_pos()
		local under_bus = bus.x == 6  &&  bus.y == 5
		local err = z == 0
			? command_x.grid_lower_at_corner(public_pl, coord3d(6, 5, 0), hex_corner.E)
			: command_x.grid_raise_at_corner(public_pl, coord3d(6, 5, z), hex_corner.E)
		ASSERT_EQUAL(err, under_bus ? "Tile not empty." : null)
		under_bus ? refused++ : moved++
		sleep()
	}
	ASSERT_TRUE(cnv.get_distance_traveled_total() >= 60)
	ASSERT_TRUE(moved > 0)
	ASSERT_TRUE(refused > 0)

	cnv.destroy(pl)
	sleep()
	sleep() // make sure the convoy is destroyed
	if (square_x(6, 5).get_ground_tile().z != 0) {
		ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(6, 5, -1), hex_corner.E), null)
	}
	foreach (y in [3, 9, 10]) {
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(6, y, 0)), null)
	}
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(6, 2, 0), coord3d(6, 10, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


// Track a train has reserved keeps its tile, long before the train gets there:
// the reservation is released along the route of the train, by position.
function test_terraform_beside_reserved_track()
{
	local pl = player_x(0)
	local rail = way_desc_x.get_available_ways(wt_rail, st_flat)[0]
	local station = building_desc_x.get_available_stations(building_desc_x.station, wt_rail, good_desc_x.passenger)[0]
	local engine = vehicle_desc_x.get_available_vehicles(wt_rail).filter(@(idx, v)
		v.get_power() > 0  &&  !v.needs_electrification()  &&  v.can_be_first()  &&  v.can_be_last())[0]
	local ahead = coord3d(6, 5, 0)
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(6, 2, 0), coord3d(6, 10, 0), rail, true), null)
	ASSERT_EQUAL(command_x.build_station(pl, coord3d(6, 3, 0), station), null)
	ASSERT_EQUAL(command_x.build_station(pl, coord3d(6, 9, 0), station), null)
	ASSERT_EQUAL(command_x.build_depot(pl, coord3d(6, 10, 0), get_depot_by_wt(wt_rail)), null)
	local depot = depot_x(6, 10, 0)
	depot.append_vehicle(pl, convoy_x(0), engine)
	local cnv = depot.get_convoy_list()[0]
	cnv.change_schedule(pl, create_simple_schedule(wt_rail, [ coord3d(6, 3, 0), coord3d(6, 9, 0) ]))

	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, ahead, hex_corner.E), null)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(6, 5, -1), hex_corner.E), null)
	depot.start_all_convoys(pl)
	for (local i = 0; i < 1000  &&  cnv.get_pos().y > 8; i++) {
		sleep()
	}
	ASSERT_EQUAL(cnv.get_pos().y, 8)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, ahead, hex_corner.E), "Tile not empty.")
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, ahead, hex_corner.E), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, ahead, hex_corner.E), null)

	cnv.destroy(pl)
	sleep()
	sleep() // make sure the convoy is destroyed
	foreach (y in [3, 9, 10]) {
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(6, y, 0)), null)
	}
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(6, 2, 0), coord3d(6, 10, 0), "" + wt_rail), null)
	RESET_ALL_PLAYER_FUNDS()
}


// The ground beside a river or canal moves as beside a road.
function test_terraform_banks_of_water_way()
{
	local pl = player_x(0)
	local canal = way_desc_x.get_available_ways(wt_water, st_flat)[0]

	// a step up between (6, 3) and (6, 4) makes (6, 3) a narrow ramp
	raise_hex_tile_pair_S(pl, 6, 4, 0)
	ASSERT_EQUAL(tile_x(6, 3, 0).get_slope(), slope.north_narrow)
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(6, 1, 0), coord3d(6, 5, 1), canal, true), null)

	// on the flat a bank rises and falls, also below the canal,
	// and a corner on an edge the canal crosses stays
	local flat = coord3d(6, 2, 0)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, flat, hex_corner.E), null)
	ASSERT_EQUAL(tile_x(6, 2, 0).get_slope(), slope.raised_E)
	ASSERT_EQUAL(tile_x(6, 2, 0).get_way_dirs(wt_water), dir.north | dir.south)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, flat, hex_corner.E), null)
	ASSERT_EQUAL(tile_x(6, 2, 0).get_slope(), slope.flat)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, flat, hex_corner.E), null)
	ASSERT_EQUAL(tile_x(6, 2, -1).get_way_dirs(wt_water), dir.north | dir.south)
	ASSERT_EQUAL(aitest_terrain_faults(coord(4, 0), coord(8, 7)), "")
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(6, 2, -1), hex_corner.E), null)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, flat, hex_corner.NE), "Tile not empty.")

	// on the ramp the banks rise to its top and fall back
	local ramp = coord3d(6, 3, 0)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, ramp, hex_corner.E), null)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, ramp, hex_corner.W), null)
	ASSERT_EQUAL(tile_x(6, 3, 0).get_slope(), slope.north_wide)
	ASSERT_EQUAL(tile_x(6, 3, 0).get_way_dirs(wt_water), dir.north | dir.south)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, ramp, hex_corner.E), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, ramp, hex_corner.W), null)
	ASSERT_EQUAL(tile_x(6, 3, 0).get_slope(), slope.north_narrow)
	ASSERT_EQUAL(tile_x(6, 3, 0).get_way_dirs(wt_water), dir.north | dir.south)
	ASSERT_EQUAL(aitest_terrain_faults(coord(4, 0), coord(8, 7)), "")

	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(6, 1, 0), coord3d(6, 5, 1), "" + wt_water), null)
	lower_hex_tile_pair_S(pl, 6, 4, 0)
	foreach (y in [1, 2, 3, 4, 5]) {
		ASSERT_EQUAL(tile_x(6, y, 0).get_slope(), slope.flat)
	}
	RESET_ALL_PLAYER_FUNDS()
}


// Assert that, within tiles [qa..qb]x[ra..rb], exactly the coords in
// `water` (array of [q, r]) are flat water and every other tile is dry
// mediterran (the map's base climate).  Catches under-flooding, the
// flood escaping its basin, and a drained tile left stale-classified.
function assert_water_exactly(qa, ra, qb, rb, water)
{
	for (local r = ra; r <= rb; r++) {
		for (local q = qa; q <= qb; q++) {
			local want_water = false
			foreach (w in water) {
				if (w[0] == q && w[1] == r) want_water = true
			}
			local sq = square_x(q, r)
			if (want_water) {
				ASSERT_TRUE(sq.get_ground_tile().is_water())
				ASSERT_EQUAL(sq.get_ground_tile().get_slope(), slope.flat)
				ASSERT_EQUAL(sq.get_climate(), cl_water)
			}
			else {
				ASSERT_FALSE(sq.get_ground_tile().is_water())
				ASSERT_EQUAL(sq.get_climate(), cl_mediterran)
			}
		}
	}
}

// "z/slope" of each ground tile in the axial rectangle, row by row.
function terrain_at(qa, ra, qb, rb)
{
	local t = ""
	for (local r = ra; r <= rb; r++) {
		for (local q = qa; q <= qb; q++) {
			local gr = square_x(q, r).get_ground_tile()
			t += " " + gr.z + "/" + gr.get_slope()
		}
	}
	return t
}

// The water-height tool rejects a non-integer default_param at init;
// work() then throws "Error during initializing tool".  `no_param` runs
// the zero-argument work() overload (NULL default_param).
function assert_water_init_fails(pl, param, no_param = false)
{
	local caught = false
	try {
		local tool = command_x(tool_change_water_height)
		no_param ? tool.work(player_x(1), coord3d(0, 0, 0)) : tool.work(player_x(1), coord3d(0, 0, 0), param)
	}
	catch (e) {
		caught = true
		ASSERT_EQUAL(e, "Error during initializing tool")
	}
	ASSERT_TRUE(caught)
}

// Raising water on dry ground sets the surface to the tile's highest
// corner.  E and W exist only on a hex tile, so a pit floor whose single
// raised corner is one of them must still set the level: 0, the rim
// height.  The tool then floods the floor and its 6 rim tiles (ctrl
// keeps it off the level ground around them); with the E / W corner
// ignored it picks -1 and floods nothing.  The water keeps the dug floor
// under it, so draining leaves the pit as it was.
function test_terraform_raise_water_at_e_w_corner()
{
	local pl = player_x(0)
	local pit = [[6, 6], [6, 5], [7, 5], [5, 6], [7, 6], [5, 7], [6, 7]]

	foreach (c in [[hex_corner.E, slope.raised_E], [hex_corner.W, slope.raised_W]]) {
		local corner = c[0]
		local raised = c[1]
		lower_hex_tile(pl, 6, 6, -1)
		ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(6, 6, -1), corner), null)
		ASSERT_EQUAL(tile_x(6, 6, -1).get_slope(), raised)
		local dug = terrain_at(4, 4, 8, 8)

		local chg_water = command_x(tool_change_water_height)
		chg_water.set_flags(2) // ctrl
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "1"), null)
		assert_water_exactly(4, 4, 8, 8, pit)
		ASSERT_EQUAL(square_x(6, 6).get_ground_tile().z, 0)

		chg_water.set_flags(0)
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "0"), null)
		assert_water_exactly(4, 4, 8, 8, [])
		ASSERT_EQUAL(terrain_at(4, 4, 8, 8), dug)

		ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(6, 6, 0), corner), null)
		raise_hex_tile(pl, 6, 6, -1)
	}

	RESET_ALL_PLAYER_FUNDS()
}


// Around a 2-deep pit filled one level above its floor,
// each rim tile is a shore tile with its two outer corners dry.
// Lowering one of them to the water and raising it back from the tile beyond
// leaves the water as it was, and the floor, which draining shows.
function test_terraform_shore_keeps_floor()
{
	local pl = player_x(0)
	lower_hex_tile_by_2(pl, 6, 6, -2)
	local dug = terrain_at(4, 4, 8, 8)
	local chg_water = command_x(tool_change_water_height)
	ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, -2), "1"), null)
	ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, -2), "1"), null)
	local filled = terrain_at(4, 4, 8, 8)

	// Rim tile i lies across edge i of the pit, in koord::neighbours order;
	// its outer corner i is corner i+4 of the tile beyond it.
	foreach (i, d in [[1, 0], [0, 1], [-1, 1], [-1, 0], [0, -1], [1, -1]]) {
		ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(6 + d[0], 6 + d[1], 0), i), null)
		ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(6 + 2*d[0], 6 + 2*d[1], 0), (i + 4) % 6), null)
		ASSERT_EQUAL(terrain_at(4, 4, 8, 8), filled)
		ASSERT_EQUAL(aitest_terrain_faults(coord(4, 4), coord(8, 8)), "")
	}

	ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, -1), "0"), null)
	ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, -2), "0"), null)
	assert_water_exactly(4, 4, 8, 8, [])
	ASSERT_EQUAL(terrain_at(4, 4, 8, 8), dug)

	raise_hex_tile_by_2(pl, 6, 6, -2)
	RESET_ALL_PLAYER_FUNDS()
}


// A lake two levels deep, and land beside it lowered below the water.
// Each lake tile the water would leave becomes a dam: its corners rise to the
// water as far as the cut allows, and the lake keeps its level.  One cut ends
// where the same cut made a level at a time ends.
function test_terraform_lower_beside_lake()
{
	ASSERT_EQUAL(cut_beside_lake([-4]), cut_beside_lake([-1, -2, -3, -4]))
	RESET_ALL_PLAYER_FUNDS()
}

function cut_beside_lake(cuts)
{
	local a = coord(5, 5), b = coord(14, 15)
	local terrain0 = terrain_at(a.x, a.y, b.x, b.y)
	// Raising resets the water table, which the climate tool leaves at -1 here.
	flatten_region(a, b, 1)
	flatten_region(a, b, 0)

	foreach (t in hex_disc_tiles(9, 9, 1)) {
		ASSERT_TRUE(aitest_flatten_tile(coord(t[0], t[1]), -3))
	}
	local chg_water = command_x(tool_change_water_height)
	foreach (z in [-3, -3, -2]) {
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(9, 9, z), "1"), null)
	}

	foreach (h in cuts) {
		ASSERT_TRUE(aitest_flatten_tile(coord(9, 12), h))
		ASSERT_EQUAL(aitest_terrain_faults(a, b), "")
		local far_shore = square_x(9, 7).get_ground_tile()
		ASSERT_TRUE(far_shore.is_water())
		ASSERT_EQUAL(far_shore.z, -1)
	}
	local cut = terrain_at(a.x, a.y, b.x, b.y)

	flatten_region(a, b, 0)
	ASSERT_EQUAL(terrain_at(a.x, a.y, b.x, b.y), terrain0)
	assert_water_exactly(a.x, a.y, b.x, b.y, [])
	return cut
}

function flatten_region(a, b, h)
{
	for (local r = a.y; r <= b.y; r++) {
		for (local q = a.x; q <= b.x; q++) {
			ASSERT_TRUE(aitest_flatten_tile(coord(q, r), h))
		}
	}
}

function hex_disc_tiles(q, r, n)
{
	local out = []
	for (local dq = -n; dq <= n; dq++) {
		for (local dr = -n; dr <= n; dr++) {
			if (abs(dq + dr) <= n) {
				out.append([q + dq, r + dr])
			}
		}
	}
	return out
}


function test_terraform_raise_lower_water_level()
{
	local pl = player_x(0)

	// init rejects a missing or non-integer default_param
	assert_water_init_fails(pl, null, true)
	assert_water_init_fails(pl, "")
	assert_water_init_fails(pl, "foo")
	assert_water_init_fails(pl, ".5")

	// invalid pos
	{
		ASSERT_EQUAL(command_x(tool_change_water_height).work(player_x(1), coord3d(-1, -1, -1), "0"), "Cannot alter water")
		ASSERT_EQUAL(command_x(tool_change_water_height).work(player_x(1), coord3d(-1, 0, 0), "1"), "Cannot alter water")
	}

	// lowering water on dry ground always fails, with or without ctrl
	{
		local chg_water = command_x(tool_change_water_height)
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "0"), "Cannot alter water")
		chg_water.set_flags(2)
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "0"), "Cannot alter water")
		chg_water.set_flags(2)
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "0"), "Cannot alter water")
	}

	// single hex pit: raise makes shallow water on the floor (cl_water),
	// for free; the 1-high rim contains the flood; drain restores land.
	{
		lower_hex_tile(pl, 6, 6, -1) // (6,6) flat at z=-1, rim sloping down to it
		local old_cash = pl.get_current_cash()
		local chg_water = command_x(tool_change_water_height)

		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "1"), null)

		// (6,6) is the only water tile; the rim contains the flood
		assert_water_exactly(4, 4, 8, 8, [[6, 6]])
		// the surface sits flush on the dug floor at z=-1 (shallow, nothing
		// raised above it), and the change is free
		ASSERT_TRUE(square_x(6, 6).get_tile_at_height(-1) != null)
		ASSERT_EQUAL(square_x(6, 6).get_tile_at_height(0), null)
		ASSERT_EQUAL(pl.get_current_cash(), old_cash)

		// raising the surface to the rim level would overflow: refused,
		// still free, nothing changed
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "1"), "Cannot alter water")
		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		assert_water_exactly(4, 4, 8, 8, [[6, 6]])

		// drain back to dry land
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "0"), null)
		assert_water_exactly(4, 4, 8, 8, [])

		raise_hex_tile(pl, 6, 6, -1)
	}

	// 2-deep hex pit, filled until the water stands above the floor and
	// the rim's lowest corners: the floor stays in the vertex grid, so
	// draining step by step brings back the pit and its rim.
	{
		lower_hex_tile_by_2(pl, 6, 6, -2)
		local dug = terrain_at(4, 4, 8, 8)
		local chg_water = command_x(tool_change_water_height)

		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, -2), "1"), null) // shallow at -2
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, -2), "1"), null) // deep at -1
		assert_water_exactly(4, 4, 8, 8, [[6, 6]])
		ASSERT_TRUE(square_x(6, 6).get_tile_at_height(-1) != null)

		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, -1), "0"), null) // shallow at -2
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, -2), "0"), null) // dry
		assert_water_exactly(4, 4, 8, 8, [])
		ASSERT_EQUAL(terrain_at(4, 4, 8, 8), dug)

		raise_hex_tile_by_2(pl, 6, 6, -2)
	}

	// S-axis pair pit: water poured into one floor tile spills across the
	// shared hex edge into the other; draining one drains both.
	{
		lower_hex_tile_pair_S(pl, 6, 6, -1)
		local chg_water = command_x(tool_change_water_height)

		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "1"), null)
		assert_water_exactly(4, 4, 8, 9, [[6, 6], [6, 7]])

		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "0"), null)
		assert_water_exactly(4, 4, 8, 9, [])

		raise_hex_tile_pair_S(pl, 6, 6, -1)
	}

	// ctrl modifier: with ctrl held, level ground at the same height is
	// left alone — the flood does not spill onto the equally-flat floor
	// neighbour even though they share an edge.  Only the poured tile
	// becomes water.
	{
		lower_hex_tile_pair_S(pl, 6, 6, -1)
		local chg_water = command_x(tool_change_water_height)
		chg_water.set_flags(2) // ctrl

		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "1"), null)
		assert_water_exactly(4, 4, 8, 9, [[6, 6]])

		// draining the lone water tile (no ctrl) restores it
		chg_water.set_flags(0)
		ASSERT_EQUAL(chg_water.work(player_x(1), coord3d(6, 6, 0), "0"), null)
		assert_water_exactly(4, 4, 8, 9, [])

		raise_hex_tile_pair_S(pl, 6, 6, -1)
	}

	RESET_ALL_PLAYER_FUNDS()
}


// The heights the tile at (q, r) shows, in hex_corner order.
function shown_corners(q, r)
{
	local tile = square_x(q, r).get_ground_tile()
	local h = ""
	for (local c = 0; c < 6; c++) {
		h += " " + (tile.z + slope_corner(tile.get_slope(), c))
	}
	return h
}


// Raises and lowers the corner of (6, 5), the N neighbour of (6, 6), that is
// farthest from it: no other corner around follows, and all of it is undone.
function check_far_corner_moves_alone(raised)
{
	local pl     = player_x(0)
	local before = terrain_at(4, 4, 8, 8)
	local corner = coord3d(6, 5, 0)

	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, corner, hex_corner.NW), null)
	ASSERT_EQUAL(shown_corners(6, 5), raised)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, corner, hex_corner.NW), null)
	ASSERT_EQUAL(terrain_at(4, 4, 8, 8), before)
}


// A slope set by hand is a cliff: the tiles beside it keep their ground,
// also when they are terraformed.
function test_terraform_beside_set_slope()
{
	local pl     = player_x(0)
	local before = terrain_at(4, 4, 8, 8)

	foreach (sl in [slope.south_narrow, slope.all_up_slope, slope.all_down_slope]) {
		ASSERT_EQUAL(command_x.set_slope(pl, coord3d(6, 6, 0), sl), null)
		check_far_corner_moves_alone(" 0 0 0 0 1 0")
		ASSERT_EQUAL(command_x(tool_restoreslope).work(pl, square_x(6, 6).get_ground_tile()), null)
		ASSERT_EQUAL(terrain_at(4, 4, 8, 8), before)
	}

	// a shared corner, raised from beside the cliff: the ground meets the set tile, which stays
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(6, 6, 0), slope.all_up_slope), null)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(6, 5, 0), hex_corner.SE), null)
	ASSERT_EQUAL(shown_corners(6, 6), " 1 1 1 1 1 1")
	ASSERT_EQUAL(shown_corners(6, 5), " 0 1 0 0 0 0")
	// raised from the set tile, it takes the ground along
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(6, 6, 1), hex_corner.NE), null)
	ASSERT_EQUAL(shown_corners(6, 6), " 1 1 1 1 1 2")
	ASSERT_EQUAL(shown_corners(6, 5), " 1 2 1 0 0 0")

	// clean up
	for (local r = 4; r <= 8; r++) {
		for (local q = 4; q <= 8; q++) {
			ASSERT_TRUE(aitest_flatten_tile(coord(q, r), 0))
		}
	}
	ASSERT_EQUAL(aitest_terrain_faults(coord(3, 3), coord(9, 9)), "")
	RESET_ALL_PLAYER_FUNDS()
}


// A shore tile flattened to its water has the ground of its neighbours above the water.
function test_terraform_beside_flattened_shore()
{
	local pl  = player_x(0)
	local dry = aitest_get_water_hgt(coord(6, 6))

	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(6, 6, 0), hex_corner.NW), null)
	aitest_set_water_hgt(coord(6, 6), 0)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(6, 6, 0), slope.flat), null)
	ASSERT_TRUE(square_x(6, 6).get_ground_tile().is_water())
	check_far_corner_moves_alone(" 0 0 1 0 1 0")

	// clean up
	ASSERT_EQUAL(command_x(tool_set_climate).work(player_x(1), coord3d(6, 6, 0), coord3d(6, 6, 0), "" + cl_mediterran), null)
	ASSERT_EQUAL(shown_corners(6, 6), " 0 0 0 0 0 0")
	aitest_set_water_hgt(coord(6, 6), dry)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(6, 5, 0), hex_corner.SW), null)
	ASSERT_EQUAL(aitest_terrain_faults(coord(3, 3), coord(9, 9)), "")
	RESET_ALL_PLAYER_FUNDS()
}
