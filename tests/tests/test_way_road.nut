//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//


//
// Tests for way building / removal
//


function test_way_road_build_single_tile()
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local default_cash = pl.get_current_cash()

	ASSERT_TRUE(road_desc != null)

	foreach (overwrite in [true, false]) {
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 2, 0), road_desc, overwrite), "")
		ASSERT_EQUAL(pl.get_current_cash(), default_cash)
		ASSERT_EQUAL(tile_x(4, 2, 0).get_way_dirs(wt_road), 0)
	}

	RESET_ALL_PLAYER_FUNDS()
}


// First build is along the S axis (constant q, r increasing); second
// along the SE axis (q increasing, constant r), crossing at (2, 2).
function test_way_road_build_straight()
{
	local default_cash = 200000 * 100
	local current_cash = default_cash

	local pl   = player_x(0)
	local desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	ASSERT_TRUE(desc != null)

	//prerequisites
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	local empty_8x8 = [
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
	]

	// Column at x=2, y=1..6 along the S axis (S=2, N=16, N|S=18).
	local col_only = [
		[0, 0,  0, 0, 0, 0, 0, 0],
		[0, 0,  2, 0, 0, 0, 0, 0],
		[0, 0, 18, 0, 0, 0, 0, 0],
		[0, 0, 18, 0, 0, 0, 0, 0],
		[0, 0, 18, 0, 0, 0, 0, 0],
		[0, 0, 18, 0, 0, 0, 0, 0],
		[0, 0, 16, 0, 0, 0, 0, 0],
		[0, 0,  0, 0, 0, 0, 0, 0],
	]

	local tool_result = command_x.build_way(pl, coord3d(2, 1, 0), coord3d(2, 6, 0), desc, true)
	ASSERT_EQUAL(tool_result, null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), col_only)

	ASSERT_TRUE(pl.get_current_net_wealth() < current_cash)
	ASSERT_TRUE(pl.get_current_maintenance() > 0)
	ASSERT_TRUE(pl.get_current_cash() < default_cash / 100)
	current_cash = pl.get_current_net_wealth()
	local maintenance_per_tile = pl.get_current_maintenance() / 6

	tool_result = command_x.build_way(pl, coord3d(2, 2, 0), coord3d(6, 2, 0), desc, true)
	ASSERT_EQUAL(tool_result, null)
	ASSERT_TRUE(pl.get_current_net_wealth() < current_cash)
	ASSERT_EQUAL(pl.get_current_maintenance(), maintenance_per_tile * (6 + 4))
	ASSERT_TRUE(pl.get_current_cash() < default_cash / 100)

	// Row at y=2, x=2..6 along the SE axis (SE=1, NW=8, SE|NW=9), and
	// the (2,2) crossing now carries N|S|SE = 19.
	local cross = [
		[0, 0,  0, 0, 0, 0, 0, 0],
		[0, 0,  2, 0, 0, 0, 0, 0],
		[0, 0, 19, 9, 9, 9, 8, 0],
		[0, 0, 18, 0, 0, 0, 0, 0],
		[0, 0, 18, 0, 0, 0, 0, 0],
		[0, 0, 18, 0, 0, 0, 0, 0],
		[0, 0, 16, 0, 0, 0, 0, 0],
		[0, 0,  0, 0, 0, 0, 0, 0],
	]
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), cross)

	tool_result = command_x.build_way(pl, coord3d(16, 5, 0), coord3d(5, 5, 0), desc, true)
	ASSERT_EQUAL(tool_result, "")
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), cross)

	tool_result = command_x.build_way(pl, coord3d(1, 1, 1), coord3d(1, 5, 1), desc, true)
	ASSERT_EQUAL(tool_result, "")
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), cross)

	tool_result = command_x.build_way(pl, coord3d(1, 1, -1), coord3d(1, 5, -1), desc, true)
	ASSERT_EQUAL(tool_result, "")
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), cross)

	// clean up

	local remover = command_x(tool_remove_way)
	tool_result = remover.work(pl, tile_x(2, 2, 0), tile_x(6, 2, 0), "" + wt_road)
	ASSERT_EQUAL(tool_result, null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), col_only)

	// Severing the (2,3)↔(2,4) edge leaves stub ribi at both ends.
	tool_result = remover.work(pl, tile_x(2, 3, 0), tile_x(2, 4, 0), "" + wt_road)
	ASSERT_EQUAL(tool_result, null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
		[
			[0, 0,  0, 0, 0, 0, 0, 0],
			[0, 0,  2, 0, 0, 0, 0, 0],
			[0, 0, 18, 0, 0, 0, 0, 0],
			[0, 0, 16, 0, 0, 0, 0, 0],
			[0, 0,  2, 0, 0, 0, 0, 0],
			[0, 0, 18, 0, 0, 0, 0, 0],
			[0, 0, 16, 0, 0, 0, 0, 0],
			[0, 0,  0, 0, 0, 0, 0, 0],
		])

	tool_result = remover.work(pl, tile_x(2, 1, 0), tile_x(2, 2, 0), "" + wt_road)
	ASSERT_EQUAL(tool_result, null)
	local after_top_cut = [
		[0, 0,  0, 0, 0, 0, 0, 0],
		[0, 0,  0, 0, 0, 0, 0, 0],
		[0, 0,  2, 0, 0, 0, 0, 0],
		[0, 0, 16, 0, 0, 0, 0, 0],
		[0, 0,  2, 0, 0, 0, 0, 0],
		[0, 0, 18, 0, 0, 0, 0, 0],
		[0, 0, 16, 0, 0, 0, 0, 0],
		[0, 0,  0, 0, 0, 0, 0, 0],
	]
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), after_top_cut)

	tool_result = remover.work(pl, tile_x(2, 2, 0), tile_x(2, 6, 0), "" + wt_road)
	ASSERT_EQUAL(tool_result, "Ways not connected")
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), after_top_cut)

	tool_result = remover.work(pl, tile_x(2, 2, 0), tile_x(2, 3, 0), "" + wt_road)
	ASSERT_EQUAL(tool_result, null)
	tool_result = remover.work(pl, tile_x(2, 4, 0), tile_x(2, 6, 0), "" + wt_road)
	ASSERT_EQUAL(tool_result, null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), empty_8x8)

	RESET_ALL_PLAYER_FUNDS()
}


// End-to-end coverage of `weg_t::pick_image_slot`'s slope-vs-flat
// dispatch via `way_x.get_image_slot_id`.  Four subcases drive the
// four branches: flat tile + ribi -> `image[s]`; axis-slope ramp
// with stub on the low edge -> `imageup[s_low_half]`; same on the
// high edge -> `imageup[n_high_half]` (north_narrow + ribi=S puts
// the stub on the slope's high side); double-height ramp ->
// `imageup[s_double_low_half]`.  Asserting on the slot label keeps
// this independent of pakset numbering -- the tests/test-pak road's
// `image[-]=-` (no real sprites) is enough to drive every case,
// because the slot label is the engine's intent, not the resolved
// image_id.  Pure-predicate guards for slopes that don't have a
// clean way-build path (south_wide) live in test_way_rail as
// test_way_rail_render_stub_on_ramp_uses_slope_image.
function test_way_road_image_slot_dispatch()
{
	TURN_TO_WORLD_FRAME()
	local pl     = player_x(0)
	local stock  = null
	local double = null
	foreach (r in way_desc_x.get_available_ways(wt_road, st_flat)) {
		if (r.has_double_slopes()) double = r
		else if (stock == null)    stock  = r
	}
	ASSERT_TRUE(stock != null)
	ASSERT_TRUE(double != null) // tests/test-pak ships test_road_double; see test_double_slopes.nut

	// Flat reference: 2-tile road on flat ground gives ribi=S on the
	// north end.  Slot must be the flat row keyed on south.
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(5, 2, 0), coord3d(5, 3, 0), stock, true), null)
	ASSERT_EQUAL(tile_x(5, 2, 0).get_way(wt_road).get_image_slot_id(), "image[s]")

	// south_narrow ramp under a single-S-ribi stub: way terminates on
	// the slope's low (south) edge, slot must be the low-half row.
	// This is the original bug repro: pre-fix the engine would have
	// written `image[s]` here (flat sprite at z=0).  The intermediate
	// fix wrote `imageup[s]` (full crossing), still wrong because the
	// stub covers only half the tile; half-slope dispatch writes
	// `imageup[s_low_half]`.
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 3, 0), coord3d(3, 4, 0), stock, true), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(3, 3, 0), slope.south_narrow), null)
	ASSERT_EQUAL(tile_x(3, 3, 0).get_way(wt_road).get_image_slot_id(), "imageup[s_low_half]")

	// north_narrow ramp with the same single-S-ribi stub: now the
	// stub's edge is the slope's HIGH side, so the slot must be the
	// high-half row keyed on the canonical narrow slope.  Pairs with
	// the south_narrow case above to cover both ends of the {low,
	// high} half dispatch.  Pre-raise the two S corners BEFORE laying
	// the way -- set_slope on an already-built ramp fails when raising
	// shared corners that the partner's way wouldn't admit at the new
	// height, so the order matters.  After the raise the partner
	// partner (9, 4, 0) inherits a south_narrow from the shared
	// vertices (the slope axes oppose across the shared edge).
	local T = coord3d(9, 3, 0)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, T, hex_corner.SE), null)
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, T, hex_corner.SW), null)
	ASSERT_EQUAL(tile_x(T.x, T.y, T.z).get_slope(), slope.north_narrow)
	ASSERT_EQUAL(command_x.build_way(pl, T, coord3d(9, 4, 0), stock, true), null)
	ASSERT_EQUAL(tile_x(T.x, T.y, T.z).get_way(wt_road).get_image_slot_id(), "imageup[n_high_half]")

	// south_double: the planar 2-step ridge that sparked PR #143's
	// repro.  Build with the has_double_slopes-opted-in test-pak road
	// and ramp twice -- the way's image_id resolves to IMG_EMPTY
	// because the test-pak ships no sprites, but the slot label is
	// the engine's intent and reads `imageup[s_double_low_half]`
	// regardless.
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(7, 3, 0), coord3d(7, 4, 0), double, true), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(7, 3, 0), slope.all_up_slope), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(7, 3, 0), slope.all_up_slope), null)
	ASSERT_EQUAL(tile_x(7, 3, 0).get_slope(), slope.south_double)
	ASSERT_EQUAL(tile_x(7, 3, 0).get_way(wt_road).get_image_slot_id(), "imageup[s_double_low_half]")

	local remover = command_x(tool_remove_way)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(3, 3, 0), slope.all_down_slope), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(7, 3, 0), slope.all_down_slope), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(7, 3, 0), slope.all_down_slope), null)
	ASSERT_EQUAL(remover.work(pl, tile_x(3, 3, 0), tile_x(3, 4, 0), "" + wt_road), null)
	ASSERT_EQUAL(remover.work(pl, tile_x(5, 2, 0), tile_x(5, 3, 0), "" + wt_road), null)
	ASSERT_EQUAL(remover.work(pl, tile_x(7, 3, 0), tile_x(7, 4, 0), "" + wt_road), null)
	ASSERT_EQUAL(remover.work(pl, tile_x(T.x, T.y, T.z), tile_x(9, 4, 0), "" + wt_road), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, T, hex_corner.SE), null)
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, T, hex_corner.SW), null)

	RESET_ALL_PLAYER_FUNDS()
}


// Five-high, one-low slope: the S edge is a flat chord at height 1.
// The renderer still uses the flat way sprite, but must lift the
// object y-offset so the road sits on the raised chord instead of the
// tile base.
function test_way_road_flat_chord_render_yoff()
{
	TURN_TO_WORLD_FRAME()
	local pl    = player_x(0)
	local road  = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local here  = coord3d(11, 2, 0)
	local south = coord3d(11, 3, 1)

	ASSERT_TRUE(road != null)

	ASSERT_EQUAL(command_x.set_slope(pl, here, HEX_SLOPE(0, 1, 1, 1, 1, 1)), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(11, 3, 0), slope.all_up_slope), null)
	ASSERT_EQUAL(command_x.build_way(pl, here, south, road, true), null)
	ASSERT_EQUAL(tile_x(here.x, here.y, here.z).get_way(wt_road).get_image_slot_id(), "image[s]")
	ASSERT_TRUE(tile_x(here.x, here.y, here.z).get_way(wt_road).get_render_yoff() < 0)

	local remover = command_x(tool_remove_way)
	ASSERT_EQUAL(remover.work(pl, tile_x(here.x, here.y, here.z), tile_x(south.x, south.y, south.z), "" + wt_road), null)
	ASSERT_EQUAL(command_x.set_slope(pl, here, slope.all_down_slope), null)
	ASSERT_EQUAL(command_x.set_slope(pl, south, slope.all_down_slope), null)

	RESET_ALL_PLAYER_FUNDS()
}


// (0,1) and (1,0) are direct NE-SW hex neighbours.  The straight-route
// builder steps along all 3 hex axes, so this builds a single NE edge
// rather than detouring through (1,1).
function test_way_road_build_ne_sw()
{
	local pl      = player_x(0)
	local desc    = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover = command_x(tool_remove_way)

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(0, 1, 0), coord3d(1, 0, 0), desc, true), null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), [
		[ 0,  4, 0],   // (1,0): SW -> (0,1)
		[32,  0, 0],   // (0,1): NE -> (1,0)
		[ 0,  0, 0],
	])

	ASSERT_EQUAL(remover.work(pl, tile_x(0, 1, 0), coord3d(1, 0, 0), "" + wt_road), null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), [
		[0, 0, 0],
		[0, 0, 0],
		[0, 0, 0],
	])

	RESET_ALL_PLAYER_FUNDS()
}


// Way render and bend rejection on a 3-corner-arc ramp slope.  (3,2)
// has SW, SE, E raised: the NW-SE axis is a clean 0→1 ramp (low NW
// edge `{W=0, NW=0}`, high SE edge `{E=1, SE=1}`); the N-S axis also
// passes the 4-axis-corner test but `chord_h_axis = -1` on both axes.
//
// Step 1: stub from (2,2) → (3,2) follows the NW-SE ramp.  The raw
// slope value is outside `get_slope_image_id`'s 18-slot lookup;
// `axis_slope_for_image` rewrites it to `northwest_narrow` so the
// pakset's NW-narrow cell carries the render (without the rewrite the
// rail would draw blank — "rail 60 slopes not drawn on 000111").
//
// Step 2: stub from (3,1) → (3,2) would OR an N bit onto the
// existing NW ribi.  The touched N and NW edges are both level at the
// low height, but this is a 3-corner arc ramp, not a named edge ramp,
// so the bend has no flat plateau placement — engine refuses.
function test_way_road_build_bend_on_3corner_ramp()
{
	TURN_TO_WORLD_FRAME()
	local pl      = player_x(0)
	local desc    = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover = command_x(tool_remove_way)

	// Raise SW, SE, E of (3,2).  Per-vertex propagation gives (3,3) a
	// south_narrow, (4,2) a southeast_narrow, plus single-corner side
	// slopes on (4,1) and (2,3); (2,2) and (3,1) stay flat.
	ASSERT_EQUAL(command_x.grid_raise(pl, coord3d(3, 3, 0)), null)                  // (3,2).SW
	ASSERT_EQUAL(command_x.grid_raise_at_corner(pl, coord3d(3, 2, 0), 1), null)     // (3,2).SE
	ASSERT_EQUAL(command_x.grid_raise(pl, coord3d(4, 2, 0)), null)                  // (3,2).E
	local arc_ramp = HEX_SLOPE(1, 1, 1, 0, 0, 0)                                    // raw E+SE+SW raised; not in the named-slope table
	ASSERT_EQUAL(tile_x(3, 2, 0).get_slope(), arc_ramp)
	ASSERT_FALSE(slope.allows_flat_way_chord(arc_ramp, 24))                         // N + NW is not a canonical edge-ramp plateau

	// Build 1: NW->SE stub along the ramp axis.  Succeeds.  Single-bit
	// ribi on a (rewritten-to-narrow) ramp axis means the way ends on
	// the slope; slot resolves to the low-half stub variant.
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 2, 0), coord3d(3, 2, 0), desc, true), null)
	ASSERT_EQUAL(tile_x(3, 2, 0).get_way_dirs(wt_road), 8)  // NW only
	ASSERT_EQUAL(tile_x(3, 2, 0).get_way(wt_road).get_image_slot_id(), "imageup[nw_low_half]")  // rewritten to canonical narrow, low-edge stub

	// Build 2: N->S stub onto the same tile.  Must be refused.
	ASSERT_TRUE(command_x.build_way(pl, coord3d(3, 1, 0), coord3d(3, 2, 0), desc, true) != null)
	ASSERT_EQUAL(tile_x(3, 2, 0).get_way_dirs(wt_road), 8)  // still NW only

	// Tear down: remove the road, restore terrain.
	ASSERT_EQUAL(remover.work(pl, tile_x(2, 2, 0), coord3d(3, 2, 0), "" + wt_road), null)
	ASSERT_EQUAL(command_x.grid_lower(pl, coord3d(4, 2, 1)), null)                  // (3,2).E
	ASSERT_EQUAL(command_x.grid_lower_at_corner(pl, coord3d(3, 2, 1), 1), null)     // (3,2).SE
	ASSERT_EQUAL(command_x.grid_lower(pl, coord3d(3, 3, 1)), null)                  // (3,2).SW

	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_parallel()
{
	local pl   = player_x(0)
	local desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover = command_x(tool_remove_way)

	// Incremental SE-axis chords (0,i)->(i,i) of length 1..15 with
	// ctrl held: each row is a pure SE chord (SE=1 at x=0, SE|NW=9
	// interior, NW=8 at x=i).
	for (local i = 1; i < 16; ++i) {
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(0, i, 0), coord3d(i, i, 0), desc, true), null)
	}

	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
		[
			[0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8],
		])

	for (local i = 1; i < 16; ++i) {
		ASSERT_EQUAL(remover.work(pl, coord3d(0, i, 0), coord3d(i, i, 0), "" + wt_road), null)
	}

	// Single full-width row on clean terrain without ctrl: the route
	// finder has no existing-way shortcut, so it picks the direct
	// chord -- same straight SE pattern as the ctrl-held case.
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(0, 8, 0), coord3d(15, 8, 0), desc, false), null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 8, 0),
		[[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8]])
	ASSERT_EQUAL(remover.work(pl, coord3d(0, 8, 0), coord3d(15, 8, 0), "" + wt_road), null)

	RESET_ALL_PLAYER_FUNDS()
}


// Builds the chords from(i)->to(i), i = 1..15, one at a time without ctrl,
// checks that each became a row of its own, and removes them.
function build_parallel_chords(from, to, pattern)
{
	local pl   = player_x(0)
	local desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover = command_x(tool_remove_way)

	for (local i = 1; i < 16; ++i) {
		ASSERT_EQUAL(command_x.build_way(pl, from(i), to(i), desc, false), null)
	}
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), pattern)
	for (local i = 1; i < 16; ++i) {
		ASSERT_EQUAL(remover.work(pl, from(i), to(i), "" + wt_road), null)
	}

	RESET_ALL_PLAYER_FUNDS()
}


// NW chords offset S, 120 degrees apart: the tips of the rows lie one step apart.
function test_way_road_build_parallel_routefinder()
{
	build_parallel_chords(@(i) coord3d(15, i, 0), @(i) coord3d(15-i, i, 0),
		[
			[0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 8],
			[0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 9, 8],
			[0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 9, 9, 8],
			[0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 9, 9, 9, 8],
			[0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 9, 9, 9, 9, 8],
			[0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 9, 9, 9, 9, 9, 8],
			[0, 0, 0, 0, 0, 0, 0, 0, 1, 9, 9, 9, 9, 9, 9, 8],
			[0, 0, 0, 0, 0, 0, 0, 1, 9, 9, 9, 9, 9, 9, 9, 8],
			[0, 0, 0, 0, 0, 0, 1, 9, 9, 9, 9, 9, 9, 9, 9, 8],
			[0, 0, 0, 0, 0, 1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8],
			[0, 0, 0, 0, 1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8],
			[0, 0, 0, 1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8],
			[0, 0, 1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8],
			[0, 1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8],
		])
}


// SE chords offset S, 60 degrees apart: the tips of the rows lie two steps apart.
function test_way_road_build_parallel_routefinder_60()
{
	build_parallel_chords(@(i) coord3d(0, i, 0), @(i) coord3d(i, i, 0),
		[
			[0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8, 0],
			[1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 8],
		])
}


// A way may share a tile with a powerline only as a perpendicular
// crossing: way_builder_t::check_powerline admits the tile iff the
// powerline is a straight, non-single line and the way's step is
// straight and shares no direction with it.  Lay one straight S-axis
// powerline and cross it on the SE axis (perpendicular under flat-top
// hex).
function test_way_road_build_below_powerline()
{
	local pl = player_x(0)
	local remover = command_x(tool_remove_way)
	local powerline = way_desc_x.get_available_ways(wt_power, st_flat)[0]
	local road = way_desc_x.get_available_ways(wt_road, st_flat)[0]

	local empty_8x8 = [
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
	]

	// Straight powerline along the S axis, column x=3, y=1..5:
	// S=2 at the south end, N|S=18 in the middle, N=16 at the north end.
	// Every assertion below re-checks this exact column so that a road
	// op which silently clobbered or rerouted the powerline would fail.
	local power_col = [
		[0, 0, 0,  0, 0, 0, 0, 0],
		[0, 0, 0,  2, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 16, 0, 0, 0, 0],
		[0, 0, 0,  0, 0, 0, 0, 0],
		[0, 0, 0,  0, 0, 0, 0, 0],
	]

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 1, 0), coord3d(3, 5, 0), powerline, true), null)
	ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0), power_col)
	local power_maintenance = pl.get_current_maintenance()
	ASSERT_TRUE(power_maintenance > 0)

	// Road running ALONG the powerline (same S axis) shares a direction
	// with it at every tile, so check_powerline rejects -> nothing built,
	// no cost, powerline untouched.
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 1, 0), coord3d(3, 5, 0), road, true), "A powerline blocks the construction")
		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), empty_8x8)
		ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0), power_col)
		ASSERT_EQUAL(pl.get_current_maintenance(), power_maintenance)
	}

	// Road crossing the powerline perpendicular (SE axis through the
	// N|S interior tile (3,3)) is a legal crossing -> builds and the
	// road coexists with the powerline on (3,3).  Row at y=3 along SE:
	// SE=1, SE|NW=9, NW=8.
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(1, 3, 0), coord3d(5, 3, 0), road, true), null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
		[
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 1, 9, 9, 9, 8, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
		])
	ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0), power_col)
	ASSERT_TRUE(pl.get_current_maintenance() > power_maintenance)
	ASSERT_EQUAL(remover.work(pl, coord3d(1, 3, 0), coord3d(5, 3, 0), "" + wt_road), null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), empty_8x8)
	ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0), power_col)
	ASSERT_EQUAL(pl.get_current_maintenance(), power_maintenance)

	// Road ending UNDER the powerline at the same crossing tile (3,3)
	// is also a legal crossing endpoint -> builds, powerline intact.
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(1, 3, 0), coord3d(3, 3, 0), road, true), null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
		[
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 1, 9, 8, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
			[0, 0, 0, 0, 0, 0, 0, 0],
		])
	ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0), power_col)
	ASSERT_EQUAL(remover.work(pl, coord3d(1, 3, 0), coord3d(3, 3, 0), "" + wt_road), null)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), empty_8x8)

	// Road crossing at the powerline's dead-end (3,1), where the line is
	// single (ribi S only), is rejected -> nothing built, powerline intact.
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 1, 0), coord3d(4, 1, 0), road, true), "A powerline blocks the construction")
		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), empty_8x8)
		ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0), power_col)
		ASSERT_EQUAL(pl.get_current_maintenance(), power_maintenance)
	}

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 1, 0), coord3d(3, 5, 0), "" + wt_power), null)
	ASSERT_WAY_PATTERN(wt_power, coord3d(0, 0, 0), empty_8x8)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_crossing()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local remover = command_x(tool_remove_way)
	local rail = way_desc_x("sand_track")
	local slow_road = way_desc_x("dirt_road")
	local fast_road = way_desc_x("asphalt_road")

	// Rail at column x=3, y=1..3 along the S axis: S=2, N|S=18, N=16.
	local rail_col = [
		[0, 0, 0,  0, 0, 0, 0, 0],
		[0, 0, 0,  2, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 16, 0, 0, 0, 0],
		[0, 0, 0,  0, 0, 0, 0, 0],
		[0, 0, 0,  0, 0, 0, 0, 0],
		[0, 0, 0,  0, 0, 0, 0, 0],
		[0, 0, 0,  0, 0, 0, 0, 0],
	]
	local empty_8x8 = [
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
	]

	// road too fast, cannot build crossing
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 1, 0), coord3d(3, 3, 0), rail, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 2, 0), coord3d(4, 2, 0), fast_road, true), translate("No suitable crossing"))

		ASSERT_WAY_PATTERN(wt_rail, coord3d(0, 0, 0), rail_col)
		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), empty_8x8)

		ASSERT_FALSE(way_x(3, 2, 0).is_crossing())
		ASSERT_FALSE(tile_x(3, 2, 0).has_two_ways())
	}

	// road slow enough for crossing -> works.  S × SE is a 60° hex
	// crossing pair (replacing the square N-S × E-W setup).
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 2, 0), coord3d(4, 2, 0), slow_road, true), null)

		ASSERT_WAY_PATTERN(wt_rail, coord3d(0, 0, 0), rail_col)

		// Road row at y=2, x=2..4 along the SE axis: SE=1, SE|NW=9, NW=8.
		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
			[
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 1, 9, 8, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
			])

		ASSERT_TRUE(way_x(3, 2, 0).is_crossing())
		ASSERT_EQUAL(way_x(3, 2, 0).get_max_speed(), slow_road.get_topspeed())
		ASSERT_TRUE(tile_x(3, 2, 0).has_two_ways())
		ASSERT_EQUAL(tile_x(3, 2, 0).get_way(wt_road).get_max_speed(), slow_road.get_topspeed())
		ASSERT_EQUAL(tile_x(3, 2, 0).get_way(wt_rail).get_max_speed(), rail.get_topspeed())
	}

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 1, 0), coord3d(3, 3, 0), "" + wt_rail), null)
	ASSERT_EQUAL(remover.work(pl, coord3d(2, 2, 0), coord3d(4, 2, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


// Ways and powerlines cross each other without a bend on the shared tile.
function test_way_road_crossing_no_bend()
{
	local pl = player_x(0)
	local remover = command_x(tool_remove_way)
	local rail = way_desc_x("sand_track")
	local road = way_desc_x("dirt_road")
	local power = way_desc_x.get_available_ways(wt_power, st_flat)[0]
	local from = coord3d(2, 4, 0)
	local shared = coord3d(3, 4, 0)
	local to = coord3d(4, 3, 0)

	foreach (c in [
		[rail, road, translate("No suitable crossing")],
		[power, road, "A powerline blocks the construction"],
		[road, power, "No suitable ground!"],
	]) {
		local first = c[0]
		local second = c[1]
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 1, 0), coord3d(3, 6, 0), first, true), null)

		// no bend in one go, nor in two (a powerline cannot end over a road)
		ASSERT_EQUAL(command_x.build_way(pl, from, to, second, true), c[2])
		if (second == road) {
			ASSERT_EQUAL(command_x.build_way(pl, from, shared, second, true), null)
			ASSERT_EQUAL(command_x.build_way(pl, shared, to, second, true), c[2])
		}

		// the search crosses straight and bends on a tile beside the crossing
		ASSERT_EQUAL(command_x.build_way(pl, from, to, second, false), null)
		local beside = [tile_x(2, 3, 0), tile_x(2, 5, 0), tile_x(4, 2, 0), tile_x(4, 4, 0)]
		local type = second == power ? mo_powerline : mo_way
		ASSERT_EQUAL(beside.filter(@(i, t) t.find_object(type) != null).len(), 1)

		ASSERT_EQUAL(remover.work(pl, from, to, "" + second.get_waytype()), null)
		ASSERT_EQUAL(remover.work(pl, coord3d(3, 1, 0), coord3d(3, 6, 0), "" + first.get_waytype()), null)
	}

	RESET_ALL_PLAYER_FUNDS()
}


// A crossing with hex art (test_crossing_hex in the test pak) draws the
// image of the ordered pair of axes its ways lie on. The pak has art for
// one pair: the track on SW-NE, the road on S-N.
function test_way_road_crossing_hex_images()
{
	TURN_TO_WORLD_FRAME()
	local pl = player_x(0)
	local track = way_desc_x("test_narrowgauge")
	local road = way_desc_x("dirt_road")
	local s_n = coord(0, 1)
	local sw_ne = coord(1, -1)
	local axes = [s_n, sw_ne, coord(1, 0)]

	foreach (a0 in axes) {
		foreach (a1 in axes) {
			if (a0 == a1) {
				continue
			}
			local ways = [[track, wt_narrowgauge, a0], [road, wt_road, a1]]
			foreach (w in ways) {
				local d = w[2]
				w.extend([coord3d(3 - 2*d.x, 3 - 2*d.y, 0), coord3d(3 + 2*d.x, 3 + 2*d.y, 0)])
				ASSERT_EQUAL(command_x.build_way(pl, w[3], w[4], w[0], true), null)
			}
			local cr = tile_x(3, 3, 0).find_object(mo_crossing)
			ASSERT_EQUAL(cr.get_image() != -1, a0 == sw_ne  &&  a1 == s_n)
			ASSERT_EQUAL(cr.get_front_image(), -1)
			foreach (w in ways) {
				ASSERT_EQUAL(command_x(tool_remove_way).work(pl, w[3], w[4], "" + w[1]), null)
			}
		}
	}

	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_upgrade_crossing()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local remover = command_x(tool_remove_way)
	local rail = way_desc_x("sand_track")
	local slow_road = way_desc_x("dirt_road")
	local fast_road = way_desc_x("asphalt_road")

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 1, 0), coord3d(3, 3, 0), rail, true), null)
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 2, 0), coord3d(4, 2, 0), slow_road, true), null)

	// hard-coded because there is no crossing_desc_x/crossing_x
	local crossing_road_speed = 80
	local crossing_rail_speed = 160

	// upgrade road past max crossing speed; works, but road crossing speed is limited.
	// S × SE is a 60° hex crossing pair (replacing the square N-S × E-W setup).
	{
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 2, 0), coord3d(4, 2, 0), fast_road, true), null)

		// Rail column at x=3, y=1..3 along the S axis: S=2, N|S=18, N=16.
		ASSERT_WAY_PATTERN(wt_rail, coord3d(0, 0, 0),
			[
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  2, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 16, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
			])

		// Road row at y=2, x=2..4 along the SE axis: SE=1, SE|NW=9, NW=8.
		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
			[
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 1, 9, 8, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
				[0, 0, 0, 0, 0, 0, 0, 0],
			])

		ASSERT_TRUE(way_x(3, 2, 0).is_crossing())
		ASSERT_EQUAL(way_x(3, 2, 0).get_max_speed(), min(crossing_road_speed, fast_road.get_topspeed()))
		ASSERT_TRUE(tile_x(3, 2, 0).has_two_ways())
		ASSERT_EQUAL(tile_x(3, 2, 0).get_way(wt_road).get_max_speed(), min(crossing_road_speed, fast_road.get_topspeed()))
		ASSERT_EQUAL(tile_x(3, 2, 0).get_way(wt_rail).get_max_speed(), min(crossing_rail_speed, rail.get_topspeed()))
	}

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 1, 0), coord3d(3, 3, 0), "" + wt_rail), null)
	ASSERT_EQUAL(remover.work(pl, coord3d(2, 2, 0), coord3d(4, 2, 0), "" + wt_road), null)

	// upgrade rail with crossing; the crossing is upgraded
	{
		local fast_rail = way_desc_x("wooden_sleeper_track")
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(2, 2, 0), coord3d(4, 2, 0), slow_road, true), null)
		// The crossing whose speed limit for rail is 80kph is built here.
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 1, 0), coord3d(3, 3, 0), rail, true), null)
		// upgrade rail. The crossing should be upgraded to the one whose speed limit for rail is 160kph.
		ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 1, 0), coord3d(3, 3, 0), fast_rail, true), null)

		ASSERT_EQUAL(tile_x(3, 2, 0).get_way(wt_road).get_max_speed(), min(crossing_road_speed, slow_road.get_topspeed()))
		ASSERT_EQUAL(tile_x(3, 2, 0).get_way(wt_rail).get_max_speed(), min(crossing_rail_speed, fast_rail.get_topspeed()))
	}

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 1, 0), coord3d(3, 3, 0), "" + wt_rail), null)
	ASSERT_EQUAL(remover.work(pl, coord3d(2, 2, 0), coord3d(4, 2, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_upgrade_downgrade()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local remover = command_x(tool_remove_way)
	local start_pos = coord3d(4, 3, 0)
	local end_pos = coord3d(4, 5, 0)

	local all_ways = way_desc_x.get_available_ways(wt_road, st_flat)
	all_ways.sort(@(a, b) a.get_topspeed() <=> b.get_topspeed())

	ASSERT_TRUE(all_ways.len() >= 2)
	local slow_road = all_ways[0]
	local fast_road = all_ways[1]
	ASSERT_TRUE(slow_road.get_name() != fast_road.get_name())
	ASSERT_TRUE(slow_road.get_topspeed() < fast_road.get_topspeed())

	// Column at x=4, y=3..5 along the S axis: S=2, N|S=18, N=16.
	local ns_col = [
		[0, 0, 0, 0,  0, 0, 0, 0],
		[0, 0, 0, 0,  0, 0, 0, 0],
		[0, 0, 0, 0,  0, 0, 0, 0],
		[0, 0, 0, 0,  2, 0, 0, 0],
		[0, 0, 0, 0, 18, 0, 0, 0],
		[0, 0, 0, 0, 16, 0, 0, 0],
		[0, 0, 0, 0,  0, 0, 0, 0],
		[0, 0, 0, 0,  0, 0, 0, 0],
	]

	// build road
	ASSERT_EQUAL(command_x.build_way(pl, start_pos, end_pos, slow_road, true), null)

	// upgrade road
	{
		ASSERT_EQUAL(command_x.build_way(pl, start_pos, end_pos, fast_road, true), null)
		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), ns_col)
	}

	// Replace road with same road, should incur no cost
	{
		local old_cash = pl.get_current_cash()
		ASSERT_EQUAL(command_x.build_way(pl, start_pos, end_pos, fast_road, true), null)
		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), ns_col)
	}

	// downgrade road without ctrl; should fail
	// note that we cannot use command_x.buid_way for this, because there is no way to enable
	// ctrl-pressed behaviour (the way is replaced in any case)
	{
		local old_maintenance = pl.get_current_maintenance()
		local old_cash = pl.get_current_cash()

		local tool = command_x(tool_build_way)
		ASSERT_EQUAL(tool.work(pl, start_pos, end_pos, slow_road.get_name()), null)

		ASSERT_EQUAL(tile_x(4, 4, 0).find_object(mo_way).get_desc().get_name(), fast_road.get_name())
		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maintenance)
		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), ns_col)
	}

	// downgrade road with ctrl
	{
		local tool = command_x(tool_build_way)
		tool.set_flags(2) // ctrl
		ASSERT_EQUAL(tool.work(pl, start_pos, end_pos, slow_road.get_name()), null)

		ASSERT_EQUAL(tile_x(4, 4, 0).find_object(mo_way).get_desc().get_name(), slow_road.get_name())
		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), ns_col)
	}

	ASSERT_EQUAL(remover.work(pl, start_pos, end_pos, "" + wt_road), null)

	// clean up
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// Upgrade / downgrade a road across a flat elevated bridge.
// build_bridge decks (3,2)..(3,5) at z=1 with auto-extended ground
// ramps at (3,1)/(3,6).  build_way rewrites only the two ground
// ramps; the bridgeheads and deck keep the builder's way, so the test
// pins all six tiles at each step.  Crossing the span exercises the
// ribi_t::doubles straight-pair fix — without it build_way across a
// bridge returns "".
function test_way_road_upgrade_downgrade_across_bridge()
{
	local pl = player_x(0)
	local remover = command_x(tool_remove_way)
	local start_pos = coord3d(3, 1, 0)
	local end_pos = coord3d(3, 6, 0)
	local bridge = bridge_desc_x.get_available_bridges(wt_road)[0]
	local all_ways = way_desc_x.get_available_ways(wt_road, st_flat)
	all_ways.sort(@(a, b) a.get_topspeed() <=> b.get_topspeed())

	ASSERT_TRUE(all_ways.len() >= 2)
	local slow_road = all_ways[0]
	local fast_road = all_ways[1]
	ASSERT_TRUE(slow_road.get_name() != fast_road.get_name())
	ASSERT_TRUE(slow_road.get_topspeed() < fast_road.get_topspeed())

	// connectivity at the bridge height: ground ramp (3,1)=S, deck
	// span (3,2)..(3,5)=N|S, ground ramp (3,6)=N.  Unchanged by any
	// upgrade/downgrade below.
	local bridge_col = [
		[0, 0, 0,  0, 0, 0, 0, 0],
		[0, 0, 0,  2, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 16, 0, 0, 0, 0],
		[0, 0, 0,  0, 0, 0, 0, 0],
	]

	// build a flat elevated bridge; the auto-extended ground ramps at
	// (3,1) / (3,6) carry the slow road by default
	ASSERT_EQUAL(command_x.build_bridge(pl, coord3d(3, 5, 0), coord3d(3, 2, 0), bridge), null)

	// capture what the builder laid on a bridgehead and a deck tile;
	// assert_span then checks both of each stay pinned to it
	local head_desc = way_x(3, 2, 0).get_desc().get_name()
	local deck_desc = tile_x(3, 3, 1).find_object(mo_way).get_desc().get_name()

	// the whole span, asserted after every operation: the two ground
	// ramps carry `ramp_desc`, the bridge structure is untouched, and
	// connectivity is preserved.
	local function assert_span(ramp_desc) {
		ASSERT_EQUAL(way_x(3, 1, 0).get_desc().get_name(), ramp_desc)
		ASSERT_EQUAL(way_x(3, 6, 0).get_desc().get_name(), ramp_desc)
		ASSERT_EQUAL(way_x(3, 2, 0).get_desc().get_name(), head_desc)
		ASSERT_EQUAL(way_x(3, 5, 0).get_desc().get_name(), head_desc)
		ASSERT_EQUAL(tile_x(3, 3, 1).find_object(mo_way).get_desc().get_name(), deck_desc)
		ASSERT_EQUAL(tile_x(3, 4, 1).find_object(mo_way).get_desc().get_name(), deck_desc)
		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 1), bridge_col)
	}

	assert_span(slow_road.get_name())

	// upgrade road across the bridge span
	{
		ASSERT_EQUAL(command_x.build_way(pl, start_pos, end_pos, fast_road, true), null)
		assert_span(fast_road.get_name())
	}

	// Replace road with same road, should incur no cost
	{
		local old_cash = pl.get_current_cash()
		ASSERT_EQUAL(command_x.build_way(pl, start_pos, end_pos, fast_road, true), null)
		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		assert_span(fast_road.get_name())
	}

	// downgrade road without ctrl; should not downgrade
	// note that we cannot use command_x.build_way for this, because there is no way to enable
	// ctrl-pressed behaviour (the way is replaced in any case)
	{
		local old_maintenance = pl.get_current_maintenance()
		local old_cash = pl.get_current_cash()

		local tool = command_x(tool_build_way)
		ASSERT_EQUAL(tool.work(pl, start_pos, end_pos, slow_road.get_name()), null)

		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maintenance)
		assert_span(fast_road.get_name())
	}

	// downgrade road with ctrl
	{
		local tool = command_x(tool_build_way)
		tool.set_flags(2) // ctrl
		ASSERT_EQUAL(tool.work(pl, start_pos, end_pos, slow_road.get_name()), null)
		assert_span(slow_road.get_name())
	}

	// remove bridge and the auto-extended ground ramps
	ASSERT_EQUAL(remover.work(pl, start_pos, end_pos, "" + wt_road), null)

	// clean up
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


// Builds a 5-tile city road (3,2)→(3,6) along the S axis (constant q,
// r increasing): (3,2) gets S=2, interior tiles N|S=18, (3,6) gets N=16.
function test_way_road_cityroad_build()
{
	local public_pl = player_x(1)
	local start_pos = coord3d(3, 2, 0)
	local end_pos = coord3d(3, 6, 0)

	local empty_pattern = [
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
		[0, 0, 0, 0, 0, 0, 0, 0],
	]
	local s_axis_pattern = [
		[0, 0, 0,  0, 0, 0, 0, 0],
		[0, 0, 0,  0, 0, 0, 0, 0],
		[0, 0, 0,  2, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 18, 0, 0, 0, 0],
		[0, 0, 0, 16, 0, 0, 0, 0],
		[0, 0, 0,  0, 0, 0, 0, 0],
	]

	// build single tile -> should fail
	{
		ASSERT_EQUAL(command_x(tool_build_cityroad).work(public_pl, start_pos, start_pos, "city_road"), "")

		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), empty_pattern)
	}

	// build city road
	{
		ASSERT_EQUAL(command_x(tool_build_cityroad).work(public_pl, start_pos, end_pos, "city_road"), null)

		for (local y = start_pos.y; y < end_pos.y; ++y) {
			local r = way_x(start_pos.x, y, start_pos.z)
			ASSERT_TRUE(r != null)
			ASSERT_TRUE(r.is_valid())
			ASSERT_TRUE(r.has_sidewalk())
			ASSERT_EQUAL(r.desc.name, "city_road")
		}

		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), s_axis_pattern)
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, start_pos, end_pos, "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_cityroad_upgrade_with_cityroad()
{
	local public_pl = player_x(1)
	local start_pos = coord3d(3, 2, 0)
	local end_pos = coord3d(3, 6, 0)

	ASSERT_EQUAL(command_x(tool_build_cityroad).work(public_pl, start_pos, end_pos, "city_road"), null)

	// upgrade cityroad
	{
		ASSERT_EQUAL(command_x(tool_build_cityroad).work(public_pl, start_pos, end_pos, "cobblestone_road"), null)

		for (local y = start_pos.y; y < end_pos.y; ++y) {
			local r = way_x(start_pos.x, y, start_pos.z)
			ASSERT_TRUE(r != null)
			ASSERT_TRUE(r.is_valid())
			ASSERT_TRUE(r.has_sidewalk())
			ASSERT_EQUAL(r.desc.name, "city_road") // FIXME Should this not be cobblestone_road?
		}

		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
			[
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  2, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 16, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
			])
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, start_pos, end_pos, "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_cityroad_downgrade_with_cityroad()
{
	local public_pl = player_x(1)
	local start_pos = coord3d(3, 2, 0)
	local end_pos = coord3d(3, 6, 0)

	ASSERT_EQUAL(command_x(tool_build_cityroad).work(public_pl, start_pos, end_pos, "cobblestone_road"), null)

	// downgrade cityroad
	{
		local builder = command_x(tool_build_cityroad)
		builder.set_flags(2)
		ASSERT_EQUAL(builder.work(public_pl, start_pos, end_pos, "city_road"), null)

		for (local y = start_pos.y; y < end_pos.y; ++y) {
			local r = way_x(start_pos.x, y, start_pos.y)
			ASSERT_TRUE(r != null)
			ASSERT_TRUE(r.is_valid())
			ASSERT_TRUE(r.has_sidewalk())
			ASSERT_EQUAL(r.desc.name, "city_road")
		}

		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
			[
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  2, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 16, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
			])
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, start_pos, end_pos, "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_cityroad_replace_by_normal_road()
{
	local public_pl = player_x(1)
	local start_pos = coord3d(3, 2, 0)
	local end_pos = coord3d(3, 6, 0)

	ASSERT_EQUAL(command_x(tool_build_cityroad).work(public_pl, start_pos, end_pos, "city_road"), null)

	// replace cityroad by normal road
	{
		ASSERT_EQUAL(command_x.build_way(public_pl, start_pos, end_pos, way_desc_x("cobblestone_road"), true), null)

		for (local y = start_pos.y; y < end_pos.y; ++y) {
			local r = way_x(start_pos.x, y, start_pos.z)
			ASSERT_TRUE(r != null)
			ASSERT_TRUE(r.is_valid())
			ASSERT_FALSE(r.has_sidewalk())
			ASSERT_EQUAL(r.desc.name, "cobblestone_road")
		}

		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
			[
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  2, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 16, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
			])
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, start_pos, end_pos, "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_cityroad_replace_keep_existing()
{
	local public_pl = player_x(1)
	local start_pos = coord3d(3, 2, 0)
	local end_pos = coord3d(3, 6, 0)

	ASSERT_EQUAL(command_x(tool_build_cityroad).work(public_pl, start_pos, end_pos, "city_road"), null)

	// replace cityroad by normal road
	{
		local builder = command_x(tool_build_way)
		builder.set_flags(1) // enable shift -> keep city roads

		ASSERT_EQUAL(builder.work(public_pl, start_pos, end_pos, "cobblestone_road"), null)

		for (local y = start_pos.y; y < end_pos.y; ++y) {
			local r = way_x(start_pos.x, y, start_pos.z)
			ASSERT_TRUE(r != null)
			ASSERT_TRUE(r.is_valid())
			ASSERT_TRUE(r.has_sidewalk())
			ASSERT_EQUAL(r.desc.name, "city_road")
		}

		ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
			[
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
				[0, 0, 0,  2, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 18, 0, 0, 0, 0],
				[0, 0, 0, 16, 0, 0, 0, 0],
				[0, 0, 0,  0, 0, 0, 0, 0],
			])
	}

	// clean up
	ASSERT_EQUAL(command_x(tool_remove_way).work(public_pl, start_pos, end_pos, "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_make_public()
{
	local pl = player_x(0)
	local public_pl = player_x(1)
	local wayremover = command_x(tool_remove_way)
	local road_desc  = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local makepublic = command_x(tool_make_stop_public)

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 0), road_desc, true), null)

	// invalid coord
	{
		local old_cash = pl.get_current_cash()
		local old_maint = pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(-1, -1, -1)), "No suitable ground!")

		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint)
	}

	// nothing to make public
	{
		local old_cash = pl.get_current_cash()
		local old_maint = pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(3, 4, 0)), null)

		ASSERT_EQUAL(pl.get_current_cash(), old_cash)
		ASSERT_EQUAL(pl.get_current_maintenance(), old_maint)
	}

	// make road public
	{
		local old_pl_cash = pl.get_current_cash()
		local old_pl_maint = pl.get_current_maintenance()
		local old_public_cash = public_pl.get_current_cash()
		local old_public_maint = public_pl.get_current_maintenance()

		ASSERT_EQUAL(makepublic.work(pl, coord3d(4, 2, 0)), null)

		ASSERT_TRUE(way_x(4, 2, 0).get_owner() != null)
		ASSERT_EQUAL(way_x(4, 2, 0).get_owner().get_name(), public_pl.get_name())

		ASSERT_EQUAL(pl.get_current_cash()*100, old_pl_cash*100 - 60 * road_desc.get_maintenance()) // 60 == cst_make_public_months
		ASSERT_EQUAL(pl.get_current_maintenance(), old_pl_maint - road_desc.get_maintenance())

		ASSERT_EQUAL(public_pl.get_current_maintenance(), old_public_maint + road_desc.get_maintenance())
		ASSERT_EQUAL(public_pl.get_current_cash(), old_public_cash)
	}

	ASSERT_EQUAL(wayremover.work(public_pl, coord3d(4, 2, 0), coord3d(4, 4, 0), "" + wt_road), null)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_terraform_defaults_to_off()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover   = command_x(tool_remove_way)
	local pattern   = [
		[ 0,  0,  0,  0,  0,  0,  0,  0],
		[ 0,  0,  0,  0,  0,  0,  0,  0],
		[ 0,  0,  0,  2,  0,  0,  0,  0],
		[ 0,  0,  0, 18,  0,  0,  0,  0],
		[ 0,  0,  0, 18,  0,  0,  0,  0],
		[ 0,  0,  0, 18,  0,  0,  0,  0],
		[ 0,  0,  0, 16,  0,  0,  0,  0],
		[ 0,  0,  0,  0,  0,  0,  0,  0]
	]

	// the omitted parameter has to build exactly what an explicit false builds
	local cash = pl.get_current_cash()
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 2, 0), coord3d(3, 6, 0), road_desc, true), null)
	local price = cash - pl.get_current_cash()
	ASSERT_TRUE(price > 0)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), pattern)
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 2, 0), coord3d(3, 6, 0), "" + wt_road), null)

	cash = pl.get_current_cash()
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 2, 0), coord3d(3, 6, 0), road_desc, true, false), null)
	ASSERT_EQUAL(cash - pl.get_current_cash(), price)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), pattern)
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 2, 0), coord3d(3, 6, 0), "" + wt_road), null)

	// the same for build_road, which keeps city roads
	cash = pl.get_current_cash()
	ASSERT_EQUAL(command_x.build_road(pl, coord3d(3, 2, 0), coord3d(3, 6, 0), road_desc, true, true), null)
	ASSERT_EQUAL(cash - pl.get_current_cash(), price)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), pattern)
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 2, 0), coord3d(3, 6, 0), "" + wt_road), null)

	cash = pl.get_current_cash()
	ASSERT_EQUAL(command_x.build_road(pl, coord3d(3, 2, 0), coord3d(3, 6, 0), road_desc, true, true, false), null)
	ASSERT_EQUAL(cash - pl.get_current_cash(), price)
	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0), pattern)
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 2, 0), coord3d(3, 6, 0), "" + wt_road), null)

	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_terraform_across_slope()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover   = command_x(tool_remove_way)

	// a slope across the way: no road can follow it.  The double slope rises to the north,
	// and a drag along the SE axis crosses the ramp
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.south_double), null)

	local cash = pl.get_current_cash()
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 4, 0), coord3d(5, 4, 0), road_desc, true), "Slope is too steep")
	ASSERT_EQUAL(pl.get_current_cash(), cash)
	ASSERT_EQUAL(tile_x(4, 4, 0).get_slope(), slope.south_double)

	// the same command may change the slope now: the SE and NW edges come down to the
	// road, and the NE corner, which is on neither, keeps its two steps
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 4, 0), coord3d(5, 4, 0), road_desc, true, true), null)
	ASSERT_TRUE(pl.get_current_cash() < cash)
	ASSERT_EQUAL(tile_x(4, 4, 0).get_slope(), 2 * slope.raised_NE)

	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
		[
			[ 0,  0,  0,  0,  0,  0,  0,  0],
			[ 0,  0,  0,  0,  0,  0,  0,  0],
			[ 0,  0,  0,  0,  0,  0,  0,  0],
			[ 0,  0,  0,  0,  0,  0,  0,  0],
			[ 0,  0,  0,  1,  9,  8,  0,  0],
			[ 0,  0,  0,  0,  0,  0,  0,  0],
			[ 0,  0,  0,  0,  0,  0,  0,  0],
			[ 0,  0,  0,  0,  0,  0,  0,  0]
		])

	// nothing was bridged and nothing was tunneled
	ASSERT_FALSE(tile_x(4, 4, 0).is_bridge())
	ASSERT_FALSE(tile_x(4, 4, 0).is_tunnel())
	ASSERT_TRUE(square_x(4, 4).get_tile_at_height(1) == null)

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 4, 0), coord3d(5, 4, 0), "" + wt_road), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.flat), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_around_slope()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover   = command_x(tool_remove_way)

	// the shortest route crosses a slope across the direction of travel,
	// which no road can follow (test_way_fail_reason_slope); the route goes around it
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.east), null)
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 3, 0), coord3d(4, 5, 0), road_desc, false), null)
	ASSERT_FALSE(tile_x(4, 4, 0).has_way(wt_road))
	ASSERT_EQUAL(tile_x(4, 4, 0).get_slope(), slope.east)

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(4, 3, 0), coord3d(4, 5, 0), "" + wt_road), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.flat), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_road_terraform_across_slope()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover   = command_x(tool_remove_way)

	// a slope that rises to the north-east, crossed by the S axis, and through build_road
	// this time.  The N and S edges come down, and the E corner, on neither, keeps its steps
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.southwest_double), null)

	ASSERT_EQUAL(command_x.build_road(pl, coord3d(4, 3, 0), coord3d(4, 5, 0), road_desc, true, false), "Slope is too steep")
	ASSERT_EQUAL(tile_x(4, 4, 0).get_slope(), slope.southwest_double)

	ASSERT_EQUAL(command_x.build_road(pl, coord3d(4, 3, 0), coord3d(4, 5, 0), road_desc, true, false, true), null)
	ASSERT_EQUAL(tile_x(4, 4, 0).get_slope(), 2 * slope.raised_E)

	ASSERT_WAY_PATTERN(wt_road, coord3d(0, 0, 0),
		[
			[ 0,  0,  0,  0,  0,  0,  0,  0],
			[ 0,  0,  0,  0,  0,  0,  0,  0],
			[ 0,  0,  0,  0,  0,  0,  0,  0],
			[ 0,  0,  0,  0,  2,  0,  0,  0],
			[ 0,  0,  0,  0, 18,  0,  0,  0],
			[ 0,  0,  0,  0, 16,  0,  0,  0],
			[ 0,  0,  0,  0,  0,  0,  0,  0],
			[ 0,  0,  0,  0,  0,  0,  0,  0]
		])

	ASSERT_FALSE(tile_x(4, 4, 0).is_bridge())
	ASSERT_TRUE(square_x(4, 4).get_tile_at_height(1) == null)

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(4, 3, 0), coord3d(4, 5, 0), "" + wt_road), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.flat), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_terraform_single_step()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover   = command_x(tool_remove_way)
	local planner   = way_planner_x(pl)
	planner.set_build_types(road_desc)

	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(9, 9, 0), slope.south_double), null)

	// building one step of a planned route at a time, the way the bundled ai scripts do,
	// cannot stop on the slope: only the near edge would be levelled and the tile would
	// be left with its far edge half raised, so the tool refuses and changes nothing
	ASSERT_FALSE(planner.is_allowed_step(tile_x(8, 9, 0), tile_x(9, 9, 0)))
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(8, 9, 0), coord3d(9, 9, 0), road_desc, true, true), "Slope is too steep")
	ASSERT_EQUAL(tile_x(9, 9, 0).get_slope(), slope.south_double)
	ASSERT_FALSE(tile_x(8, 9, 0).has_way(wt_road))
	ASSERT_FALSE(tile_x(9, 9, 0).has_way(wt_road))
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	// the step has to be taken together with the one that levels the far edge
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(8, 9, 0), coord3d(10, 9, 0), road_desc, true, true), null)

	// with both edges taken down only the NE corner, on neither, is left raised
	ASSERT_EQUAL(tile_x(9, 9, 0).get_slope(), 2 * slope.raised_NE)

	// exactly the three tiles of the run, no detour
	ASSERT_WAY_PATTERN(wt_road, coord3d(7, 8, 0),
		[
			[ 0,  0,  0,  0],
			[ 0,  1,  9,  8],
			[ 0,  0,  0,  0],
			[ 0,  0,  0,  0]
		])

	ASSERT_FALSE(tile_x(9, 9, 0).is_bridge())
	ASSERT_TRUE(square_x(9, 9).get_tile_at_height(1) == null)

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(8, 9, 0), coord3d(10, 9, 0), "" + wt_road), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(9, 9, 0), slope.flat), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_terraform_is_no_bypass()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]

	// a whole tile one level up: both tiles are flat, so the engine refuses to terraform
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.all_up_slope), null)

	local cash = pl.get_current_cash()
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 1), road_desc, true), "Slope is too steep")
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 2, 0), coord3d(4, 4, 1), road_desc, true, true), "Slope is too steep")
	ASSERT_EQUAL(pl.get_current_cash(), cash)
	ASSERT_TRUE(square_x(4, 4).get_tile_at_height(0) == null)
	ASSERT_EQUAL(tile_x(4, 4, 1).get_slope(), slope.flat)

	// clean up
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 1), slope.all_down_slope), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_terraform_forbidden_by_scenario()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover   = command_x(tool_remove_way)

	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.south_double), null)

	// the way is still built by the tool, so the scenario still sees the way name.
	// only the tile that has to be levelled is closed: the ends of the drag are open,
	// so the refusal has to come from the terraformed step itself
	rules.forbid_way_tool_rect(0, tool_build_way, wt_road, road_desc.get_name(), coord(4, 4), coord(4, 4), "Foo Bar")
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 4, 0), coord3d(5, 4, 0), road_desc, true, true), "Foo Bar")
	ASSERT_EQUAL(tile_x(4, 4, 0).get_slope(), slope.south_double)
	ASSERT_FALSE(tile_x(3, 4, 0).has_way(wt_road))
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)

	// the planner reads the same rule
	local planner = way_planner_x(pl)
	planner.set_build_types(road_desc, true)
	ASSERT_FALSE(planner.is_allowed_step(tile_x(3, 4, 0), tile_x(4, 4, 0)))
	ASSERT_EQUAL(planner.get_step_cost(tile_x(3, 4, 0), tile_x(4, 4, 0)), null)
	rules.clear()
	ASSERT_TRUE(planner.is_allowed_step(tile_x(3, 4, 0), tile_x(4, 4, 0)))

	ASSERT_EQUAL(command_x.build_way(pl, coord3d(3, 4, 0), coord3d(5, 4, 0), road_desc, true, true), null)
	ASSERT_EQUAL(tile_x(4, 4, 0).get_slope(), 2 * slope.raised_NE)

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 4, 0), coord3d(5, 4, 0), "" + wt_road), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.flat), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_terraform_raises_a_tile()
{
	local pl      = player_x(0)
	local remover = command_x(tool_remove_way)
	local single  = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local double  = null
	foreach (r in way_desc_x.get_available_ways(wt_road, st_flat)) {
		if (r.has_double_slopes()) double = r
	}
	ASSERT_TRUE(double != null) // tests/test-pak ships test_road_double

	// A drag from the raised tile (4,5) onto (4,4) raises the S edge of (4,4) to meet it.
	// Whatever height the corners then share moves into the tile's height:
	// south_wide ends flat, south_double ends as south_narrow, and from two up the
	// double slope ends one up with E and W a step below its other corners.
	foreach (c in [
		[slope.south_wide,   1, single, slope.flat,                1],
		[slope.south_double, 1, single, slope.south_narrow,        1],
		[slope.south_double, 2, double, HEX_SLOPE(0, 1, 1, 0, 1, 1), 1]
	]) {
		ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), c[0]), null)
		for (local z = 0; z < c[1]; ++z) {
			ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 5, z), slope.all_up_slope), null)
		}

		ASSERT_EQUAL(command_x.build_way(pl, coord3d(4, 5, c[1]), coord3d(4, 4, 0), c[2], true, true), null)
		ASSERT_TRUE(square_x(4, 4).get_tile_at_height(0) == null)
		ASSERT_EQUAL(tile_x(4, 4, c[4]).get_slope(), c[3])
		ASSERT_TRUE(tile_x(4, 4, c[4]).has_way(wt_road))

		// clean up
		ASSERT_EQUAL(remover.work(pl, coord3d(4, 5, c[1]), coord3d(4, 4, c[4]), "" + wt_road), null)
		for (local z = c[1]; z > 0; --z) {
			ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 5, z), slope.all_down_slope), null)
		}
		for (local n = 0; n < 6  &&  (square_x(4, 4).get_tile_at_height(0) == null  ||  tile_x(4, 4, 0).get_slope() != slope.flat); ++n) {
			local z = c[4]
			while (square_x(4, 4).get_tile_at_height(z) == null) --z
			ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, z), slope.all_down_slope), null)
		}
		ASSERT_EQUAL(tile_x(4, 4, 0).get_slope(), slope.flat)
		ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	}
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_terraform_costs_the_search()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover   = command_x(tool_remove_way)

	// a run of three double slopes across the straight way: levelling them is allowed
	// but not free, so the route search goes round them on the flat when that is cheaper
	foreach (x in [4, 5, 6]) {
		ASSERT_EQUAL(command_x.set_slope(pl, coord3d(x, 4, 0), slope.south_double), null)
	}

	// the search runs, with terraforming on, between the ends of the row
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(1, 4, 0), coord3d(9, 4, 0), road_desc, false, true), null)
	ASSERT_TRUE(tile_x(1, 4, 0).has_way(wt_road))
	ASSERT_TRUE(tile_x(9, 4, 0).has_way(wt_road))

	foreach (x in [4, 5, 6]) {
		ASSERT_FALSE(tile_x(x, 4, 0).has_way(wt_road))
		ASSERT_EQUAL(tile_x(x, 4, 0).get_slope(), slope.south_double)
	}

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(1, 4, 0), coord3d(9, 4, 0), "" + wt_road), null)
	foreach (x in [4, 5, 6]) {
		ASSERT_EQUAL(command_x.set_slope(pl, coord3d(x, 4, 0), slope.flat), null)
	}
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_terraform_builds_no_bridge()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local taxiway   = way_desc_x.get_available_ways(wt_air, st_flat)[0]
	local remover   = command_x(tool_remove_way)

	// is_allowed_step refuses every tile carrying an air way, so this column can only be
	// passed on a bridge, and it spans the whole map: there is nothing to go around
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(8, 0, 0), coord3d(8, 15, 0), taxiway, true), null)

	// the automatic mode picks a bridge for exactly this drag
	ASSERT_EQUAL(command_x(tool_build_way).work(pl, coord3d(6, 8, 0), coord3d(10, 8, 0), road_desc.get_name() + ",a"), null)
	ASSERT_TRUE(tile_x(7, 8, 0).find_object(mo_bridge) != null)
	ASSERT_EQUAL(remover.work(pl, coord3d(6, 8, 0), coord3d(10, 8, 0), "" + wt_road), null)

	// terraforming gets no bridge and no tunnel to fall back on, so the same drag fails
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(6, 8, 0), coord3d(10, 8, 0), road_desc, false, true), "")
	ASSERT_TRUE(tile_x(7, 8, 0).find_object(mo_bridge) == null)
	ASSERT_FALSE(tile_x(7, 8, 0).has_way(wt_road))
	ASSERT_FALSE(tile_x(8, 8, 0).is_tunnel())

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(8, 0, 0), coord3d(8, 15, 0), "" + wt_air), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}


function test_way_road_build_straight_auto_bridge_ne_sw()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local taxiway   = way_desc_x.get_available_ways(wt_air, st_flat)[0]
	local remover   = command_x(tool_remove_way)

	// an air way column the road cannot cross at grade
	ASSERT_EQUAL(command_x.build_way(pl, coord3d(8, 0, 0), coord3d(8, 15, 0), taxiway, true), null)

	// a straight drag along the NE-SW axis gives up at the column ...
	ASSERT_EQUAL(command_x(tool_build_way).work(pl, coord3d(5, 11, 0), coord3d(11, 5, 0), road_desc.get_name() + ",s"), "No suitable crossing! (max speed too fast?)")
	ASSERT_FALSE(tile_x(7, 9, 0).has_way(wt_road))

	// ... and bridges it in the automatic mode: the run is straight to the end
	ASSERT_EQUAL(command_x(tool_build_way).work(pl, coord3d(5, 11, 0), coord3d(11, 5, 0), road_desc.get_name() + ",as"), null)
	ASSERT_TRUE(tile_x(7, 9, 0).find_object(mo_bridge) != null)
	ASSERT_TRUE(tile_x(9, 7, 0).find_object(mo_bridge) != null)
	ASSERT_TRUE(tile_x(11, 5, 0).has_way(wt_road))

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(5, 11, 0), coord3d(11, 5, 0), "" + wt_road), null)
	ASSERT_EQUAL(remover.work(pl, coord3d(8, 0, 0), coord3d(8, 15, 0), "" + wt_air), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}

function test_way_road_build_terraform_not_kept_by_the_tool()
{
	local pl        = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local remover   = command_x(tool_remove_way)
	local builder   = command_x(tool_build_way)

	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.south_double), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(9, 9, 0), slope.south_double), null)

	// terraforming once must not leave the tool terraforming for good: the option
	// belongs to the single command, and the same instance is used for both.
	// The ctrl flag makes the drag go straight, and the tool clears it per call.
	builder.set_flags(2)
	ASSERT_EQUAL(builder.work(pl, coord3d(3, 4, 0), coord3d(5, 4, 0), road_desc.get_name() + ",t"), null)
	ASSERT_EQUAL(tile_x(4, 4, 0).get_slope(), 2 * slope.raised_NE)

	builder.set_flags(2)
	ASSERT_EQUAL(builder.work(pl, coord3d(8, 9, 0), coord3d(10, 9, 0), road_desc.get_name()), "Slope is too steep")
	ASSERT_EQUAL(tile_x(9, 9, 0).get_slope(), slope.south_double)

	// clean up
	ASSERT_EQUAL(remover.work(pl, coord3d(3, 4, 0), coord3d(5, 4, 0), "" + wt_road), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(4, 4, 0), slope.flat), null)
	ASSERT_EQUAL(command_x.set_slope(pl, coord3d(9, 9, 0), slope.flat), null)
	ASSERT_EQUAL(pl.get_current_maintenance(), 0)
	RESET_ALL_PLAYER_FUNDS()
}
