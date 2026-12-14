// Benchmark world for tools/bench_upstream/run.py: a road grid over a flat map,
// one stop at every crossing, bus routes along every road, cities over the grid.

map.file = "bench-empty.sve"  // written by run.py world

scenario.short_description = "bench"
scenario.author = "bench"
scenario.version = "0.1"

const S = 8      // grid spacing
const O = 4      // first road
const L = 6      // crossings per bus route
const BUSES = 2  // buses per route
const CITY_EVERY = 3

local errors = 0
local first_errors = []

function note(what, r)
{
	if (r != null  &&  r != true) {
		errors++
		if (first_errors.len() < 20) {
			first_errors.append(what + ": " + r)
		}
	}
}

function T(x, y) { return square_x(x, y).get_ground_tile() }

function build()
{
	local pl = player_x(0)
	local pub = player_x(1)
	for (local i = 0; i < 60; i++) {
		pl.book_cash(2000000000)
		pub.book_cash(2000000000)
	}
	local N = world.get_size().x
	local G = (N - O + S - 1) / S
	print("BENCH: map " + N + " grid " + G)

	local road = way_desc_x("cobblestone_road")
	for (local k = 0; k < G; k++) {
		local c = O + S*k
		note("road v", command_x.build_way(pl, T(c, 0), T(c, N-1), road, true))
		note("road h", command_x.build_way(pl, T(0, c), T(N-1, c), road, true))
	}
	print("BENCH: roads done")

	for (local i = 0; i < G; i++) {
		for (local j = 0; j < G; j++) {
			local x = O + S*i, y = O + S*j
			note("stop v", command_x(tool_build_station).work(pl, T(x, y+1), "BusStop"))
			note("stop h", command_x(tool_build_station).work(pl, T(x+1, y), "BusStop"))
		}
	}
	print("BENCH: stops done")

	// routes: list of [depot tile, [stop tiles]]
	local routes = []
	for (local i = 0; i < G; i++) {
		for (local j0 = 0; j0 < G-1; j0 += L) {
			local j1 = j0 + L < G-1 ? j0 + L : G-1
			local c = O + S*i
			// vertical route on road x = c
			local vs = []
			local hs = []
			for (local j = j0; j <= j1; j++) {
				vs.append(T(c, O + S*j + 1))
				hs.append(T(O + S*j + 1, c))
			}
			local vd = T(c+1, O + S*j0 + 4)
			note("spur v", command_x.build_way(pl, T(c, O + S*j0 + 4), vd, road, true))
			note("depot v", command_x.build_depot(pl, vd, building_desc_x("CarDepot")))
			routes.append([vd, vs])
			local hd = T(O + S*j0 + 4, c+1)
			note("spur h", command_x.build_way(pl, T(O + S*j0 + 4, c), hd, road, true))
			note("depot h", command_x.build_depot(pl, hd, building_desc_x("CarDepot")))
			routes.append([hd, hs])
		}
	}
	print("BENCH: depots done, routes " + routes.len())

	local cities = 0
	for (local i = 0; i < G-1; i += CITY_EVERY) {
		for (local j = 0; j < G-1; j += CITY_EVERY) {
			local r = command_x(tool_add_city).work(pub, T(O + S*i + 4, O + S*j + 4))
			if (r == null) {
				cities++
			}
			else {
				note("city", r)
			}
		}
	}
	print("BENCH: cities " + cities + " errors so far " + errors)
	foreach (e in first_errors) {
		print("BENCH: error " + e)
	}

	local convoys = 0
	foreach (r in routes) {
		local depot = depot_x(r[0].x, r[0].y, r[0].z)
		local entries = r[1].map(@(p) schedule_entry_x(p, 0, 0))
		for (local b = 0; b < BUSES; b++) {
			depot.append_vehicle(pl, convoy_x(0), vehicle_desc_x("Buessig"))
		}
		foreach (cnv in depot.get_convoy_list()) {
			try {
				cnv.change_schedule(pl, schedule_x(wt_road, entries))
				convoys++
			}
			catch (e) {
				note("schedule", e)
			}
		}
		depot.start_all_convoys(pl)
	}
	print("BENCH: built convoys=" + convoys + " cities=" + cities + " errors=" + errors)
	foreach (e in first_errors) {
		print("BENCH: error " + e)
	}
}

function get_rule_text(pl)   { return "" }
function get_goal_text(pl)   { return "" }
function get_info_text(pl)   { return "" }
function get_result_text(pl) { return "" }
function is_tool_allowed(pl, tool_id, wt, name) { return true }
function start()             { build() }
function resume_game()       { }
function is_scenario_completed(pl) { return 0 }
