//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//


//
// Tests for vehicle movement along the three hex axes
//

// Headings of the straight roads: a road is built from the depot at the first point
// of `path` to the stop at the last, so that is the direction of travel.  All roads
// are 11 steps long and lie well inside the 16x16 map.
vehicle_roads <- [
	{ name = "S",  path = [coord3d(4, 2, 0),  coord3d(4, 13, 0)] },
	{ name = "N",  path = [coord3d(4, 13, 0), coord3d(4, 2, 0)] },
	{ name = "SE", path = [coord3d(2, 4, 0),  coord3d(13, 4, 0)] },
	{ name = "NW", path = [coord3d(13, 4, 0), coord3d(2, 4, 0)] },
	{ name = "SW", path = [coord3d(13, 2, 0), coord3d(2, 13, 0)] },
	{ name = "NE", path = [coord3d(2, 13, 0), coord3d(13, 2, 0)] },
]

// The 6 hex edges in clockwise order, as axial steps.
vehicle_edges <- [
	{ name = "SE", x =  1, y =  0 },
	{ name = "S",  x =  0, y =  1 },
	{ name = "SW", x = -1, y =  1 },
	{ name = "NW", x = -1, y =  0 },
	{ name = "N",  x =  0, y = -1 },
	{ name = "NE", x =  1, y = -1 },
]

// Bend tile of the bent roads, and the length of their legs.
vehicle_bend <- coord3d(8, 8, 0)
const vehicle_leg = 5


// A road that comes in along edge `i` to the bend tile and leaves along the
// edge `turn` steps clockwise from it.
function vehicle_bent_road(i, turn)
{
	local e1 = vehicle_edges[i]
	local e2 = vehicle_edges[(i + turn) % 6]
	local b = vehicle_bend
	return {
		name = e1.name + "-" + e2.name,
		path = [
			coord3d(b.x - vehicle_leg * e1.x, b.y - vehicle_leg * e1.y, 0),
			b,
			coord3d(b.x + vehicle_leg * e2.x, b.y + vehicle_leg * e2.y, 0)
		]
	}
}


// Drive a bus from the depot at one end of the road to the stop at the other end and
// return how many script steps it needed to cross each tile in between, as an array
// indexed by tile on the road (0 is the depot, which has no entry of its own).
// The last one is the tile of the stop, where the bus halts and turns back.
// The first tile is left out: how long the bus needs to leave the depot varies.
// A second stop next to the depot gives the bus a schedule of two entries; it drives
// through it on the way to the first one.
function vehicle_cross_times(road)
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]
	local path = road.path
	local from = path[0]
	local to = path[path.len() - 1]
	local len = 0
	for (local i = 1; i < path.len(); i++) {
		len += coord_distance(path[i - 1], path[i])
	}
	local first = coord_distance(path[0], path[1])
	local near = coord3d(from.x + (path[1].x - from.x) / first, from.y + (path[1].y - from.y) / first, 0)

	for (local i = 1; i < path.len(); i++) {
		ASSERT_EQUAL(command_x.build_way(pl, path[i - 1], path[i], road_desc, true), null)
	}
	ASSERT_EQUAL(command_x(tool_build_station).work(pl, to, "BusStop"), null)
	ASSERT_EQUAL(command_x(tool_build_station).work(pl, near, "BusStop"), null)
	ASSERT_EQUAL(command_x.build_depot(pl, from, building_desc_x("CarDepot")), null)

	local depot = depot_x(from.x, from.y, from.z)
	depot.append_vehicle(pl, convoy_x(0), vehicle_desc_x("Buessig"))
	local cnv = depot.get_convoy_list()[0]
	cnv.change_schedule(pl, create_simple_schedule(wt_road, [ to, near ]))
	depot.start_all_convoys(pl)

	// script step at which the bus was first seen on each tile
	local seen = [0]
	local last_x = from.x
	local last_y = from.y
	for (local step = 1; step < 3000; step++) {
		sleep()

		local pos = cnv.get_pos()
		if (pos.x != last_x  ||  pos.y != last_y) {
			if (coord_distance(pos, coord(last_x, last_y)) != 1) {
				throw road.name + " road: bus seen on non-adjacent tiles (" + last_x + "," + last_y + ") and (" + pos.x + "," + pos.y + ")"
			}
			seen.append(step)
			last_x = pos.x
			last_y = pos.y
		}
		if (seen.len() == len + 2) {
			break // and is on its way back
		}
	}

	// clean up
	cnv.destroy(pl)
	NEXT_STEP() // make sure the convoy is destroyed
	ASSERT_EQUAL(command_x(tool_remover).work(pl, to), null)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, near), null)
	ASSERT_EQUAL(command_x(tool_remover).work(pl, from), null)
	for (local i = 1; i < path.len(); i++) {
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, path[i - 1], path[i], "" + wt_road), null)
	}
	RESET_ALL_PLAYER_FUNDS()

	if (seen.len() != len + 2) {
		throw road.name + " road: bus reached " + (seen.len() - 1) + " of " + len + " tiles"
	}

	local times = []
	for (local i = 1; i + 1 < seen.len(); i++) {
		times.append(seen[i + 1] - seen[i])
	}
	return times
}


function vehicle_times_str(times)
{
	local s = ""
	foreach (t in times) {
		s += (s == "" ? "" : " ") + t
	}
	return s
}


// All 6 neighbours of a tile are the same distance away, so a bus needs as long to
// cross a tile whichever of the 6 edges it leaves by: a road along the NE-SW axis
// takes as long as one along N-S or NW-SE.  It also halts at the same place of the
// last tile and turns back there alike.  The times are compared tile by tile; at
// the same speed they come out identical, the margin only covers a different
// phase of the sync steps.
function test_vehicle_tile_length_all_hex_directions()
{
	local ref = vehicle_cross_times(vehicle_roads[0])

	for (local r = 1; r < vehicle_roads.len(); r++) {
		local road = vehicle_roads[r]
		local times = vehicle_cross_times(road)

		for (local i = 0; i < ref.len(); i++) {
			if (abs(times[i] - ref[i]) > 3) {
				throw road.name + " road: script steps per tile are [" + vehicle_times_str(times) + "] but [" + vehicle_times_str(ref) + "] on the " + vehicle_roads[0].name + " road"
			}
		}
	}
}


// A bus crosses a tile on the chord from the middle of the edge it enters by to the
// middle of the edge it leaves by.  Turning by 60 degrees the two edges are 120
// degrees apart and the chord is cos 30 = 0.87 of a straight crossing; turning by
// 120 degrees they are 60 degrees apart and it is half of one.  Each bent road is
// compared with the straight S road tile by tile: up to the bend tile the bus
// drives exactly as there.
function test_vehicle_tile_length_bends()
{
	local ref = vehicle_cross_times(vehicle_roads[0])
	// the bend is tile `vehicle_leg` from the depot, times[] starts at tile 1
	local k = vehicle_leg - 1

	foreach (turn in [1, 2]) {
		for (local i = 0; i < 6; i++) {
			local road = vehicle_bent_road(i, turn)
			local times = vehicle_cross_times(road)
			local expect = turn == 1 ? (ref[k] * 222 + 128) / 256 : (ref[k] + 1) / 2

			if (abs(times[k] - expect) > 3  ||  abs(times[k - 1] - ref[k - 1]) > 3) {
				throw road.name + " road: script steps per tile are [" + vehicle_times_str(times) + "], expected " + expect + " on the bend tile " + (k + 1) + " and [" + vehicle_times_str(ref) + "] on the " + vehicle_roads[0].name + " road"
			}
		}
	}
}


// Two buses drive towards each other over a 60 degree bend, each from its depot at
// one end to a stop next to the other depot.  They meet on the bend tile and must
// pass each other there, on their own lanes, like on a straight road.
function test_vehicle_buses_meet_on_bend()
{
	local pl = player_x(0)
	local road_desc = way_desc_x.get_available_ways(wt_road, st_flat)[0]

	for (local i = 0; i < 6; i++) {
		local road = vehicle_bent_road(i, 1)
		local a = road.path[0]
		local b = road.path[1]
		local c = road.path[2]
		local e1 = vehicle_edges[i]
		local e2 = vehicle_edges[(i + 1) % 6]
		local stop_a = coord3d(a.x + e1.x, a.y + e1.y, 0)
		local stop_c = coord3d(c.x - e2.x, c.y - e2.y, 0)

		ASSERT_EQUAL(command_x.build_way(pl, a, b, road_desc, true), null)
		ASSERT_EQUAL(command_x.build_way(pl, b, c, road_desc, true), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, stop_a, "BusStop"), null)
		ASSERT_EQUAL(command_x(tool_build_station).work(pl, stop_c, "BusStop"), null)
		ASSERT_EQUAL(command_x.build_depot(pl, a, building_desc_x("CarDepot")), null)
		ASSERT_EQUAL(command_x.build_depot(pl, c, building_desc_x("CarDepot")), null)

		local depot_a = depot_x(a.x, a.y, a.z)
		local depot_c = depot_x(c.x, c.y, c.z)
		depot_a.append_vehicle(pl, convoy_x(0), vehicle_desc_x("Buessig"))
		depot_c.append_vehicle(pl, convoy_x(0), vehicle_desc_x("Buessig"))
		local cnv_a = depot_a.get_convoy_list()[0]
		local cnv_c = depot_c.get_convoy_list()[0]
		cnv_a.change_schedule(pl, create_simple_schedule(wt_road, [ stop_c, stop_a ]))
		cnv_c.change_schedule(pl, create_simple_schedule(wt_road, [ stop_a, stop_c ]))
		depot_a.start_all_convoys(pl)
		depot_c.start_all_convoys(pl)

		local arrived_a = false
		local arrived_c = false
		for (local step = 1; step < 3000  &&  !(arrived_a  &&  arrived_c); step++) {
			sleep()
			local pa = cnv_a.get_pos()
			local pc = cnv_c.get_pos()
			arrived_a = arrived_a  ||  (pa.x == stop_c.x  &&  pa.y == stop_c.y)
			arrived_c = arrived_c  ||  (pc.x == stop_a.x  &&  pc.y == stop_a.y)
		}
		local pa = cnv_a.get_pos()
		local pc = cnv_c.get_pos()

		// clean up
		cnv_a.destroy(pl)
		cnv_c.destroy(pl)
		NEXT_STEP() // make sure the convoys are destroyed
		ASSERT_EQUAL(command_x(tool_remover).work(pl, stop_a), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, stop_c), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, a), null)
		ASSERT_EQUAL(command_x(tool_remover).work(pl, c), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, a, b, "" + wt_road), null)
		ASSERT_EQUAL(command_x(tool_remove_way).work(pl, b, c, "" + wt_road), null)
		RESET_ALL_PLAYER_FUNDS()

		if (!arrived_a  ||  !arrived_c) {
			throw road.name + " road: the buses got stuck at (" + pa.x + "," + pa.y + ") and (" + pc.x + "," + pc.y + ")"
		}
	}
}


// Sends a convoy of the vehicles `names` out of the depot at `pos`.
function vehicle_send(pos, names, wt, entries)
{
	local pl = player_x(0)
	local depot = depot_x(pos.x, pos.y, pos.z)
	depot.append_vehicle(pl, convoy_x(0), vehicle_desc_x(names[0]))
	local cnv = depot.get_convoy_list()[0]
	foreach (name in names.slice(1)) {
		depot.append_vehicle(pl, cnv, vehicle_desc_x(name))
	}
	cnv.change_schedule(pl, schedule_x(wt, entries))
	depot.start_all_convoys(pl)
	return cnv
}


function vehicle_destroy(cnv)
{
	cnv.destroy(player_x(0))
	while (cnv.is_valid()) {
		sleep()
	}
}


function vehicle_train(cars)
{
	return ["BR85"].extend(array(cars, "PrPersonenwagen"))
}


// Convoys go between two stops on a chord: they stop there, go on and turn
// back.  A train draws up to the far end of a platform, whichever way it comes.
function test_vehicle_bend_stop_both_ways()
{
	local pl = player_x(0)
	local cases = [
		// first and second stop, and where the front halts at the first
		{ wt = wt_road, stop = "TEST_STOP_9L",  names = ["Buessig"],      a = [6],          b = [10],        fronts = [6] },
		{ wt = wt_rail, stop = "TEST_STOP_72L", names = vehicle_train(7), a = [4, 5, 6, 7], b = [9, 10, 11], fronts = [4, 7] },
	]

	foreach (c in cases) {
		for (local i = 0; i < 6; i++) {
			local tiles = chord_tiles(coord3d(8, 8, 0), i, 6)
			local stops = c.a.map(@(k) tiles[k]).extend(c.b.map(@(k) tiles[k]))
			build_way_along(tiles, way_desc_x.get_available_ways(c.wt, st_flat)[0])
			ASSERT_EQUAL(command_x.build_depot(pl, tiles[0], get_depot_by_wt(c.wt)), null)
			build_stops(stops, c.stop)

			// waiting for a full load keeps it at each stop long enough to be seen
			local cnv = vehicle_send(tiles[0], c.names, c.wt, [
				schedule_entry_x(tiles[c.a[0]], 100, 200), schedule_entry_x(tiles[c.b[0]], 100, 200) ])
			local fronts = []
			for (local step = 0; step < 10000  &&  fronts.len() < c.fronts.len(); step++) {
				sleep()
				local pos = cnv.get_pos()
				foreach (k in c.a) {
					if (cnv.is_loading()  &&  tiles[k].x == pos.x  &&  tiles[k].y == pos.y  &&  fronts.find(k) == null) {
						fronts.append(k)
					}
				}
			}
			fronts.sort()
			vehicle_destroy(cnv)

			remove_from(stops)
			remove_from([tiles[0]])
			remove_way_along(tiles, c.wt)
			ASSERT_EQUAL(fronts.len(), c.fronts.len())
			foreach (n, k in c.fronts) {
				ASSERT_EQUAL(fronts[n], k)
			}
		}
	}
	RESET_ALL_PLAYER_FUNDS()
}


// The first convoy halts where it is sent, a choose signal leads the second to
// the far end of the platform beside it.  A tile of a chord is shorter than one
// of an axis: a train that fits on three of those needs four of these, and waits.
function test_vehicle_bend_stop_choose()
{
	local pl = player_x(0)
	local cases = [
		{ wt = wt_road, stop = "TEST_STOP_9L",  names = ["Buessig"],      platform = [6],       fits = true },
		{ wt = wt_rail, stop = "TEST_STOP_72L", names = vehicle_train(3), platform = [6, 7, 8], fits = true },
		{ wt = wt_rail, stop = "TEST_STOP_72L", names = vehicle_train(10), platform = [6, 7, 8], fits = false },
	]

	foreach (c in cases) {
		local way = way_desc_x.get_available_ways(c.wt, st_flat)[0]
		local sign = sign_desc_x.get_available_signs(c.wt).filter(@(idx, s) s.is_choose_sign())[0]

		for (local i = 0; i < 6; i++) {
			local main = chord_tiles(coord3d(8, 8, 0), i, 6)
			// the track beside it, which branches off behind the signal
			local side = main.map(@(k) k + dir.to_coord(hex_edges[(i + 2) % 6]))
			local branch = [main[4]].extend(side.slice(5, 10))
			local stops = c.platform.map(@(k) main[k]).extend(c.platform.map(@(k) side[k]))

			build_way_along(main, way)
			build_way_along(branch, way)
			ASSERT_EQUAL(command_x.build_depot(pl, main[0], get_depot_by_wt(c.wt)), null)
			build_stops(stops, c.stop)

			// turn the signal until it is for the way from the depot only: a road sign
			// names the edge a car leaves by, a rail signal the one a train comes in by
			local wanted = hex_edges[c.wt == wt_road ? i : (i + 4) % 6]
			local type = c.wt == wt_road ? mo_roadsign : mo_signal
			do {
				ASSERT_EQUAL(command_x.build_sign_at(pl, main[2], sign), null)
			} while (tile_x(main[2].x, main[2].y, 0).find_object(type).get_dirs() != wanted)

			local convoys = []
			foreach (track, halts in [true, c.fits]) {
				local cnv = vehicle_send(main[0], c.names, c.wt, [
					schedule_entry_x(main[c.platform[0]], 100, 0), schedule_entry_x(main[0], 0, 0) ])
				convoys.append(cnv)
				for (local step = 0; step < 2000  &&  !cnv.is_loading(); step++) {
					sleep()
				}
				ASSERT_EQUAL(cnv.is_loading(), halts)
				if (halts) {
					local front = [main, side][track][c.platform.top()]
					ASSERT_EQUAL(cnv.get_pos().x, front.x)
					ASSERT_EQUAL(cnv.get_pos().y, front.y)
				}
			}

			foreach (cnv in convoys) {
				vehicle_destroy(cnv)
			}
			remove_from(stops)
			remove_from([main[2], main[0]])
			remove_way_along(branch, c.wt)
			remove_way_along(main, c.wt)
		}
	}
	RESET_ALL_PLAYER_FUNDS()
}
