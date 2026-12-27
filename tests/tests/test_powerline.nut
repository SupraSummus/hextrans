//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//


//
// Tests for powerline stuff and transformers
//


function test_powerline_connect()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local powerline = way_desc_x.get_available_ways(wt_power, st_flat)[0]
	local wayremover = command_x(tool_remove_way)

	ASSERT_TRUE(powerline != null)

	// Old square N/E/S/W became hex N / SE / S / NW (4 of the 6 hex
	// edges; the NE-SW axis is left out, it has no powerline support
	// yet).  Ribi bits: SE=1, S=2, NW=8, N=16.
	local center = coord3d(3, 4, 0)
	local north = center + dir.to_coord(dir.north)
	local east  = center + dir.to_coord(dir.southeast)
	local south = center + dir.to_coord(dir.south)
	local west  = center + dir.to_coord(dir.northwest)

	// preconditions
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	{
		ASSERT_EQUAL(command_x.build_way(pl, center, south, powerline, true), null)
		ASSERT_EQUAL(wayremover.work(pl, south, south, "" + wt_power), null)

		ASSERT_TRUE(powerline_x(center.x, center.y, center.z).is_connected(powerline_x(center.x, center.y, center.z)))

		// lone tile at (3,4): no powerline neighbours.
		ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0),
			[
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
			])
	}

	local maint_per_tile = pl.get_current_maintenance()
	ASSERT_TRUE(maint_per_tile > 0)

	{
		ASSERT_EQUAL(command_x.build_way(pl, center, north, powerline, true), null)

		ASSERT_TRUE(powerline_x(center.x, center.y, center.z).is_connected(powerline_x(north.x, north.y, north.z)))

		// (3,3) connects S=2; (3,4) connects N=16.
		ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0),
			[
				[0, 0, 0, 0,  0, 0, 0, 0],
				[0, 0, 0, 0,  0, 0, 0, 0],
				[0, 0, 0, 0,  0, 0, 0, 0],
				[0, 0, 0, 2,  0, 0, 0, 0],
				[0, 0, 0, 16, 0, 0, 0, 0],
				[0, 0, 0, 0,  0, 0, 0, 0],
				[0, 0, 0, 0,  0, 0, 0, 0],
				[0, 0, 0, 0,  0, 0, 0, 0],
			])
		ASSERT_EQUAL(pl.get_current_maintenance(), 2*maint_per_tile)
	}


	{
		ASSERT_EQUAL(command_x.build_way(pl, center, east, powerline, true), null)

		ASSERT_TRUE(powerline_x(center.x, center.y, center.z).is_connected(powerline_x(east.x, east.y, east.z)))

		// (3,4) now also connects SE=1 -> N|SE = 17; (4,4) connects NW=8.
		ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0),
			[
				[0, 0, 0, 0,  0, 0, 0, 0],
				[0, 0, 0, 0,  0, 0, 0, 0],
				[0, 0, 0, 0,  0, 0, 0, 0],
				[0, 0, 0, 2,  0, 0, 0, 0],
				[0, 0, 0, 17, 8, 0, 0, 0],
				[0, 0, 0, 0,  0, 0, 0, 0],
				[0, 0, 0, 0,  0, 0, 0, 0],
				[0, 0, 0, 0,  0, 0, 0, 0],
			])
		ASSERT_EQUAL(pl.get_current_maintenance(), 3*maint_per_tile)
	}

	{
		ASSERT_EQUAL(command_x.build_way(pl, center, south, powerline, true), null)

		ASSERT_TRUE(powerline_x(center.x, center.y, center.z).is_connected(powerline_x(south.x, south.y, south.z)))

		// (3,4) now also connects S=2 -> N|SE|S = 19.  In axial coords
		// (4,4) and (3,5) are themselves hex-adjacent (SW step), so the
		// SE and S arms auto-connect: (4,4) gets NW|SW = 12, (3,5) gets
		// N|NE = 48.
		ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0),
			[
				[0, 0, 0, 0,  0,  0, 0, 0],
				[0, 0, 0, 0,  0,  0, 0, 0],
				[0, 0, 0, 0,  0,  0, 0, 0],
				[0, 0, 0, 2,  0,  0, 0, 0],
				[0, 0, 0, 19, 12, 0, 0, 0],
				[0, 0, 0, 48, 0,  0, 0, 0],
				[0, 0, 0, 0,  0,  0, 0, 0],
				[0, 0, 0, 0,  0,  0, 0, 0],
			])
		ASSERT_EQUAL(pl.get_current_maintenance(), 4*maint_per_tile)
	}

	{
		ASSERT_EQUAL(command_x.build_way(pl, center, west, powerline, true), null)

		ASSERT_TRUE(powerline_x(center.x, center.y, center.z).is_connected(powerline_x(west.x, west.y, west.z)))

		// (3,4) now also connects NW=8 -> N|SE|S|NW = 27.  The NW arm
		// (2,4) is hex-adjacent to the N arm (3,3) (NE step), so they
		// auto-connect too: (2,4) gets SE|NE = 33, (3,3) gets S|SW = 6.
		ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0),
			[
				[0, 0, 0,  0,  0,  0, 0, 0],
				[0, 0, 0,  0,  0,  0, 0, 0],
				[0, 0, 0,  0,  0,  0, 0, 0],
				[0, 0, 0,  6,  0,  0, 0, 0],
				[0, 0, 33, 27, 12, 0, 0, 0],
				[0, 0, 0,  48, 0,  0, 0, 0],
				[0, 0, 0,  0,  0,  0, 0, 0],
				[0, 0, 0,  0,  0,  0, 0, 0],
			])
		ASSERT_EQUAL(pl.get_current_maintenance(), 5*maint_per_tile)
	}

	// Clean up tile by tile.  A line-drag remove only deletes powerline
	// tiles whose connections lie entirely along the drag (others are
	// kept as crossings, see tool_wayremover_t::do_work).  Under hex the
	// star arms auto-connect to each other diagonally, so every tile
	// reads as a crossing and a 2-line drag would remove nothing; a
	// single-tile remove forces a full delete (rem == 0).
	foreach (t in [center, north, east, south, west]) {
		ASSERT_EQUAL(wayremover.work(pl, t, t, "" + wt_power), null)
	}
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	RESET_ALL_PLAYER_FUNDS()
}


function test_powerline_build_below_powerbridge()
{
	local pl = player_x(0)
	local power_bridge = bridge_desc_x.get_available_bridges(wt_power)[0]
	local powerline = way_desc_x.get_available_ways(wt_power, st_flat)[0]

	ASSERT_EQUAL(command_x.build_bridge(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), power_bridge), null)

	// build normal powerline below power bridge, should fail
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 3, 0), coord3d(4, 3, 0), powerline, true), null)
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), "" + wt_power), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(2, 3, 0), coord3d(4, 3, 0), "" + wt_power), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_powerline_build_powerbridge_above_powerline()
{
	local pl = player_x(0)
	local power_bridge = bridge_desc_x.get_available_bridges(wt_power)[0]
	local powerline = way_desc_x.get_available_ways(wt_power, st_flat)[0]

	// Note: Build way first, then bridge (see above for why)
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 3, 0), coord3d(4, 3, 0), powerline, true), null)

	// build flat powerline bridge
	{
		ASSERT_EQUAL(command_x.build_bridge(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), power_bridge), null)

		local bridge_part = powerline_x(3, 3, 1)
		local ground_part = powerline_x(3, 3, 0)
		ASSERT_TRUE(bridge_part != null)
		ASSERT_TRUE(ground_part != null)

		ASSERT_FALSE(bridge_part.is_connected(ground_part))
		ASSERT_FALSE(ground_part.is_connected(bridge_part))
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(2, 3, 0), coord3d(4, 3, 0), "" + wt_power), null)
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), "" + wt_power), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_powerline_build_bridge_on_powerline()
{
	local pl = player_x(0)
	local rail_bridge = bridge_desc_x.get_available_bridges(wt_rail)[0]
	local power_bridge = bridge_desc_x.get_available_bridges(wt_power)[0]
	local powerline = way_desc_x.get_available_ways(wt_power, st_flat)[0]

	// a ramp would cut the line running on under the bridge
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), powerline, true), null)
	ASSERT_EQUAL(command_x.build_bridge(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), rail_bridge), "Something is in the way of the bridge.")
	ASSERT_EQUAL(command_x.build_bridge(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), power_bridge), "A bridge must start on a way!")
	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), "" + wt_power), null)

	// a power bridge continues a line leading away from it
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 1, 0), coord3d(3, 2, 0), powerline, true), null)
	ASSERT_EQUAL(command_x.build_bridge(pl, coord3d(3, 2, 0), coord3d(3, 4, 0), power_bridge), null)
	ASSERT_TRUE(powerline_x(3, 1, 0).is_connected(powerline_x(3, 4, 0)))

	ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(3, 1, 0), coord3d(3, 4, 0), "" + wt_power), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_powerline_build_transformer()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local build_trafo = command_x(tool_build_transformer)
	local setclimate = command_x(tool_set_climate)
	local setslope = command_x.set_slope
	local power_tunnel = tunnel_desc_x.get_available_tunnels(wt_power)[0]

	// preconditions
	ASSERT_TRUE(power_tunnel != null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	// build coal mine + coal power plant, then link them
	ASSERT_EQUAL(build_factory(public_pl, coord3d(0, 0, 0), 1, 0, 1024, "Kohlegrube"), null)
	ASSERT_EQUAL(build_factory(public_pl, coord3d(6, 6, 0), 1, 0, 1024, "Kohlekraftwerk"), null)
	command_x(tool_link_factory).work(public_pl, coord3d(0, 0, 0), coord3d(7, 7, 0), "")

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)


	{
		// build transformer not adjacent to a factory
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(0, 7, 0)), "Transformer only next to factory!")
		ASSERT_EQUAL(pl.get_current_maintenance(), 0)

		// diagonally adjacent to factory, not allowed
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 3, 0)), "Transformer only next to factory!")
		ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	}

	{
		// cannot build transformer on water even if adjacent to factory
		ASSERT_EQUAL(setclimate.work(player_x(1), coord3d(3, 2, 0), coord3d(3, 2, 0), "" + cl_water), null)

		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 2, 0)), "Transformer only on flat bare land!")
		ASSERT_EQUAL(pl.get_current_maintenance(), 0)

		ASSERT_EQUAL(setclimate.work(player_x(1), coord3d(3, 2, 0), coord3d(3, 2, 0), "" + cl_mediterran), null)
	}

	{
		// build transformer in the air, same as building on map ground
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 2, 1)), null)
		ASSERT_TRUE(pl.get_current_maintenance() > 0)

		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(3, 2, 0)), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	}

	{
		// cannot build transformer on sloped tile
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 0), slope.north_narrow), null)

		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 2, 0)), "Transformer only on flat bare land!")
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 2, 1)), "Transformer only on flat bare land!")
		ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	}

	{
		// Cannot build transformer underground adjacent to factory
		// Depends also on allow_underground_transformers setting
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 0), slope.all_up_slope), null)
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 2, 0)), "Transformer only next to factory!")
		// 2 height levels
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 1), slope.all_up_slope), null)
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 2, 0)), "Transformer only next to factory!")

		// However, building on flat ground on a different height level works
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 2, 2)), null)
		ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(3, 2, 2)), null)

		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 2), slope.all_down_slope), null)
		ASSERT_EQUAL(setslope(pl, coord3d(3, 2, 1), slope.all_down_slope), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	}

	{
		// Build transformer underground below mine (senke_t)
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(2, 2, -1)), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(2, 2, -1)), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), 0)

		// And below power plant (pumpe_t)
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(6, 6, -1)), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(6, 6, -1)), null)
		ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	}

	// Underground-transformer-on-underground-powerline subcase split
	// out as test_powerline_build_underground_transformer_on_powerline
	// — see "Hill-with-sloped-neighbours test setup" in TODO.md.

	// clean up
	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(0, 0, 0)), null)
	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(7, 7, 0)), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	RESET_ALL_PLAYER_FUNDS()
}


// Underground transformer placement requires the factory directly
// above (tool_transformer_t::work), so the buried powerline must
// land inside the mine footprint at (2,2,-1).  Mine tiles can't be
// terraformed; the slope is built on (3,2) instead and the tunnel
// runs NW under (2,2) to the assertion point.
function test_powerline_build_underground_transformer_on_powerline()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local build_trafo = command_x(tool_build_transformer)
	local power_tunnel = tunnel_desc_x.get_available_tunnels(wt_power)[0]

	ASSERT_TRUE(power_tunnel != null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	ASSERT_EQUAL(build_factory(public_pl, coord3d(0, 0, 0), 1, 0, 1024, "Kohlegrube"), null)
	ASSERT_EQUAL(build_factory(public_pl, coord3d(6, 6, 0), 1, 0, 1024, "Kohlekraftwerk"), null)

	ASSERT_EQUAL(command_x.grid_lower(pl, coord3d(4, 2, 0)), null)              // (3,2).E
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(3, 2, 0), 1), null) // (3,2).SE
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	local digger = command_x(tool_build_tunnel)
	digger.set_flags(2) // ctrl: single-tile mouth, then 1-tile extension

	ASSERT_EQUAL(digger.work(pl, coord3d(3, 2, -1), power_tunnel.get_name()), null)
	ASSERT_EQUAL(digger.work(pl, coord3d(3, 2, -1), coord3d(2, 2, -1), power_tunnel.get_name()), null)

	local old_maint = pl.get_current_maintenance()
	ASSERT_EQUAL(build_trafo.work(pl, coord3d(2, 2, -1)), "Tile not empty.")
	ASSERT_EQUAL(pl.get_current_maintenance(), old_maint)

	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(2, 2, -1)), null) // underground way
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(3, 2, -1)), null) // tunnel mouth
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(3, 2, -1), 1), null) // (3,2).SE
	ASSERT_EQUAL(command_x.grid_raise(pl, coord3d(4, 2, -1)), null)              // (3,2).E

	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(0, 0, 0)), null)
	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(6, 6, 0)), null)

	RESET_ALL_PLAYER_FUNDS()
}


function test_powerline_build_over_transformer()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local build_trafo = command_x(tool_build_transformer)
	local production = 1024 // 1/s
	local powerline = way_desc_x.get_available_ways(wt_power, st_flat)[0]

	ASSERT_EQUAL(build_factory(public_pl, coord3d(0, 0, 0), 1, 0, production, "Kohlegrube"), null)

	{
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 1, 0)), null)
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 0, 0), coord3d(3, 2, 0), powerline, true), null)

		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, coord3d(3, 0, 0), coord3d(3, 2, 0), "" + wt_power), null)

		ASSERT_EQUAL(tile_x(3, 1, 0).find_object(mo_transformer_s), null)
		ASSERT_EQUAL(tile_x(3, 1, 0).find_object(mo_transformer_c), null)
	}

	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(0, 0, 0)), null)

	RESET_ALL_PLAYER_FUNDS()
}


function test_powerline_build_transformer_multiple()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local build_trafo = command_x(tool_build_transformer)
	local production = 1024 // 1/s
	local powerline = way_desc_x.get_available_ways(wt_power, st_flat)[0]

	// build coal mine + coal power plant
	ASSERT_EQUAL(build_factory(public_pl, coord3d(0, 0, 0), 1, 0, production, "Kohlegrube"), null)
	ASSERT_EQUAL(build_factory(public_pl, coord3d(3, 0, 0), 1, 0, production, "Kohlekraftwerk"), null)

	// single transformer adjacent to multiple factories
	{
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 2, 0)), null)
		ASSERT_TRUE(tile_x(3, 2, 0).find_object(mo_transformer_s) != null)
		ASSERT_TRUE(tile_x(3, 2, 0).find_object(mo_transformer_c) == null)

		local trafo = transformer_x(3, 2, 0)
		local pp = factory_x(3, 0)
		local mine = factory_x(0, 0)
		ASSERT_EQUAL(trafo.get_factory().get_name(), pp.get_name())
		ASSERT_TRUE(pp.is_transformer_connected())
		ASSERT_FALSE(mine.is_transformer_connected())

		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(3, 2, 0)), null)
	}

	// multiple transformers next to single factory
	{
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(0, 3, 0)), null)
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(1, 3, 0)), "Only one transformer per factory!")

		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(0, 3, 0)), null)
	}

	// same as before, but for electricity producers
	{
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(5, 1, 0)), null)
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(5, 0, 0)), "Only one transformer per factory!")
	}

	// remove factory, should remove transformer and disconnect power nets
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(5, 0, 0), coord3d(6, 0, 0), powerline, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(5, 2, 0), coord3d(6, 2, 0), powerline, true), null)

		ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(3, 0, 0)), null)

		ASSERT_EQUAL(tile_x(5, 1, 0).find_object(mo_transformer_s), null)
		ASSERT_EQUAL(tile_x(5, 1, 0).find_object(mo_transformer_c), null)

		ASSERT_FALSE(powerline_x(5, 0, 0).is_connected(powerline_x(5, 2, 0)))

		ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, coord3d(5, 0, 0), coord3d(6, 0, 0), "" + wt_power), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, coord3d(5, 2, 0), coord3d(6, 2, 0), "" + wt_power), null)
	}

	ASSERT_EQUAL(command_x(tool_remover).work(public_pl, coord3d(0, 0, 0)), null)

	RESET_ALL_PLAYER_FUNDS()
}


// The electric boost is the share of the consumer's demand the net delivers,
// however little of the plant's output that takes.
function test_powerline_electric_boost()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local build_trafo = command_x(tool_build_transformer)
	local remover = command_x(tool_remover)

	ASSERT_EQUAL(build_factory(public_pl, coord3d(2, 4, 0), 1, 0, 100, "TEST_POWER_CONSUMER"), null)
	ASSERT_EQUAL(build_trafo.work(pl, coord3d(2, 3, 0)), null)
	local consumer = factory_x(2, 4)

	// 1000 steps are about twice what the boost takes to climb to 100 %
	local boost_from = function(production) {
		ASSERT_EQUAL(build_factory(public_pl, coord3d(3, 0, 0), 1, 0, production, "Aufwindkraftwerk"), null)
		ASSERT_EQUAL(build_trafo.work(pl, coord3d(3, 3, 0)), null)
		ASSERT_TRUE(transformer_x(2, 3, 0).is_connected(transformer_x(3, 3, 0)))
		for (local i = 0; i < 1000; ++i) {
			sleep()
		}
		local boost = consumer.get_boost_electric()[0]
		ASSERT_EQUAL(remover.work(public_pl, coord3d(3, 0, 0)), null)
		return boost
	}

	ASSERT_EQUAL(boost_from(100 * 1024), 100)
	local short = boost_from(1024)
	ASSERT_TRUE(0 < short  &&  short < 100)

	ASSERT_EQUAL(remover.work(public_pl, coord3d(2, 4, 0)), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_powerline_ways()
{
	local pl = player_x(0)
	local wayremover = command_x(tool_remove_way)
	local powerline = way_desc_x.get_available_ways(wt_power, st_flat)[0]
	local road = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local axes = [dir.southeast, dir.south, dir.southwest]
	local c = coord3d(3, 3, 0)

	// a powerline crosses a straight road on either other axis,
	// but does not run along it or end on it
	foreach (road_dir in axes) {
		local r = dir.to_coord(road_dir)
		ASSERT_EQUAL(command_x.build_way(pl, c - r, c + r, road, true), null)
		foreach (line_dir in axes) {
			local l = dir.to_coord(line_dir)
			if (line_dir == road_dir) {
				ASSERT_EQUAL(command_x.build_way(pl, c - l - l, c + l + l, powerline, true), "No suitable ground!")
				continue
			}
			ASSERT_EQUAL(command_x.build_way(pl, c - l, c, powerline, true), "No suitable ground!")
			ASSERT_EQUAL(command_x.build_way(pl, c - l, c + l, powerline, true), null)
			ASSERT_TRUE(tile_x(c.x, c.y, c.z).find_object(mo_powerline) != null)
			ASSERT_EQUAL(wayremover.work(pl, c - l, c + l, "" + wt_power), null)
		}
		ASSERT_EQUAL(wayremover.work(pl, c - r, c + r, "" + wt_road), null)
	}

	// nor crosses a bend, here on the one axis the bend leaves free
	{
		local n = dir.to_coord(dir.north)
		local se = dir.to_coord(dir.southeast)
		local sw = dir.to_coord(dir.southwest)
		ASSERT_EQUAL(command_x.build_way(pl, c + n, c, road, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, c, c + se, road, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, c - sw, c + sw, powerline, true), "No suitable ground!")
		ASSERT_EQUAL(wayremover.work(pl, c + n, c, "" + wt_road), null)
		ASSERT_EQUAL(wayremover.work(pl, c, c + se, "" + wt_road), null)
	}

	// a power bridge does not end under a road bridge's deck
	{
		local road_bridge = bridge_desc_x.get_available_bridges(wt_road)[0]
		local power_bridge = bridge_desc_x.get_available_bridges(wt_power)[0]
		ASSERT_EQUAL(command_x.build_bridge(pl, coord3d(3, 4, 0), coord3d(3, 2, 0), road_bridge), null)
		ASSERT_EQUAL(command_x.build_bridge(pl, coord3d(2, 3, 0), coord3d(3, 3, 0), power_bridge), "Something is in the way of the bridge.")
		ASSERT_EQUAL(wayremover.work(pl, coord3d(3, 5, 0), coord3d(3, 1, 0), "" + wt_road), null)
	}

	local empty = array(8, array(8, 0))
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), empty)
	ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0), empty)
	RESET_ALL_PLAYER_FUNDS()
}


function test_powerline_crossing_axis()
{
	local pl = player_x(0)
	local wayremover = command_x(tool_remove_way)
	local powerline = way_desc_x.get_available_ways(wt_power, st_flat)[0]
	local road = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local c = coord3d(3, 3, 0)
	local r = dir.to_coord(dir.southeast)
	local s = dir.to_coord(dir.south)
	local sw = dir.to_coord(dir.southwest)
	local lt = @(p) powerline_x(p.x, p.y, p.z)

	// a line crossing a road on the S axis,
	// and one beside the crossing on the third axis,
	// which touches the first line only north of the road
	ASSERT_EQUAL(command_x.build_way(pl, c - r, c + r, road, true), null)
	ASSERT_EQUAL(command_x.build_way(pl, c - s - s, c + s + s, powerline, true), null)
	ASSERT_EQUAL(command_x.build_way(pl, c - sw, c - sw - sw, powerline, true), null)

	// the line does not leave the crossing on the third axis
	ASSERT_EQUAL(command_x.build_way(pl, c, c + sw, powerline, true), "No suitable ground!")

	// with one side gone, the crossing still carries the other,
	// and does not branch to the line beside it
	ASSERT_EQUAL(wayremover.work(pl, c - s, c - s, "" + wt_power), null)
	ASSERT_TRUE(lt(c).is_connected(lt(c + s)))
	ASSERT_FALSE(lt(c).is_connected(lt(c - sw)))

	ASSERT_EQUAL(wayremover.work(pl, c - s - s, c - s - s, "" + wt_power), null)
	ASSERT_EQUAL(wayremover.work(pl, c, c + s + s, "" + wt_power), null)
	ASSERT_EQUAL(wayremover.work(pl, c - sw, c - sw - sw, "" + wt_power), null)
	ASSERT_EQUAL(wayremover.work(pl, c - r, c + r, "" + wt_road), null)

	local empty = array(8, array(8, 0))
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), empty)
	ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0), empty)
	RESET_ALL_PLAYER_FUNDS()
}


function test_powerline_build_tunnel_on_harbour()
{
	local pl = player_x(0)
	local harbour = building_desc_x.get_available_stations(building_desc_x.harbour, wt_water, good_desc_x.passenger)[0]
	local power_tunnel = tunnel_desc_x.get_available_tunnels(wt_power)[0]
	local setclimate = command_x(tool_set_climate)
	local shore = coord3d(4, 2, 0)
	local water = coord3d(4, 3, 0)

	ASSERT_EQUAL(command_x.set_slope(pl, shore, slope.south_narrow), null)
	ASSERT_EQUAL(setclimate.work(player_x(1), water, water, "" + cl_water), null)
	ASSERT_EQUAL(command_x(tool_build_station).work(pl, shore, harbour.get_name()), null)

	local digger = command_x(tool_build_tunnel)
	digger.set_flags(2) // ctrl: only the tunnel mouth
	ASSERT_EQUAL(digger.work(pl, shore, power_tunnel.get_name()), "Tunnel must start on single way!")

	// clean up
	ASSERT_EQUAL(command_x(tool_remover).work(pl, shore), null)
	ASSERT_EQUAL(setclimate.work(player_x(1), water, water, "" + cl_mediterran), null)
	ASSERT_EQUAL(command_x.set_slope(pl, shore, slope.flat), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_powerline_remove_powerbridge()
{
	local pl = player_x(0)
	local power_bridge = bridge_desc_x.get_available_bridges(wt_power)[0]

	// (2,3)→(4,3) is 2 × SE-neighbour step → hex NW-SE axis;
	// matching ramps face each other.
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(2, 3, 0), slope.southeast_narrow), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 3, 0), slope.northwest_narrow), null)
	ASSERT_EQUAL(command_x.build_bridge(pl, coord3d(2, 3, 0), coord3d(4, 3, 0), power_bridge), null)

	// try removing the bridge from its centre
	{
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(3, 3, 1)), "Cannot delete a bridge from its centre")
		ASSERT_TRUE(tile_x(2, 3, 0).find_object(mo_bridge) != null)
	}

	// try removing the bridge from one of its ends
	{
		ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(2, 3, 0)), null)

		ASSERT_TRUE(tile_x(2, 3, 0).find_object(mo_bridge) == null)
		ASSERT_TRUE(tile_x(3, 3, 1).find_object(mo_bridge) == null)
		ASSERT_TRUE(tile_x(4, 3, 0).find_object(mo_bridge) == null)

		ASSERT_TRUE(tile_x(2, 3, 0).find_object(mo_powerline) != null)
		ASSERT_TRUE(tile_x(4, 3, 0).find_object(mo_powerline) != null)
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(2, 3, 0)), null)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, coord3d(4, 3, 0)), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(2, 3, 0), slope.flat), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 3, 0), slope.flat), null)
	RESET_ALL_PLAYER_FUNDS()
}
