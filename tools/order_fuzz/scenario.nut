//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//

//
// Order fuzzer for construction rules: executes every action of a catalogue,
// and every pair of actions that each work alone, on one tile C after an
// optional prefix, and prints what each run left behind.  analyse.py compares
// the two orders of each pair; run.sh drives the game.
//

map.file = "empty-16x16.sve"

scenario.short_description = "Order fuzzer"
scenario.author = "order_fuzz"
scenario.version = "0.1"

// written by run.sh: first_prefix (index into the prefix list), crashed (a
// table of run keys that crashed the game in an earlier attempt) and
// resume_after (the last of those; pairs up to it are skipped)
include("config")

local pl = player_x(0)
local pub = player_x(1)

// regions used in turn; a region that cannot be cleaned is abandoned
local centres = [ coord3d(4, 4, 0), coord3d(11, 11, 0), coord3d(4, 11, 0), coord3d(11, 4, 0) ]
local centre_idx = 0
local RADIUS = 3

function C() { return centres[centre_idx] }

function out(s) { print("ORDERFUZZ " + s) }

// ---------------------------------------------------------------------------
// state signature
// ---------------------------------------------------------------------------

local all_wt = [ wt_road, wt_rail, wt_water, wt_monorail, wt_maglev, wt_tram, wt_narrowgauge, wt_air, wt_power ]

local ignored_types = {}
foreach (t in [ mo_pointer, mo_cloud, mo_pedestrian, mo_city_car, mo_car, mo_train,
		mo_monorail, mo_maglev, mo_narrowgauge, mo_ship, mo_airplane, mo_moving_object ]) {
	ignored_types[t] <- 1
}

function owner_str(o)
{
	local ow = o.get_owner()
	if (ow == null) return "-"
	return "" + ow.nr
}

// Returns a table feature -> 1.  Coarse features say which things exist
// (prefixed "c:"); fine features add directions and slopes ("f:").
function signature()
{
	local sig = {}
	local c = C()
	for (local x = c.x - RADIUS; x <= c.x + RADIUS; x++) {
		for (local y = c.y - RADIUS; y <= c.y + RADIUS; y++) {
			local sq = square_x(x, y)
			if (!sq.is_valid()) continue
			local g = sq.get_ground_tile()
			local rx = x - c.x, ry = y - c.y
			sig["f:" + rx + "," + ry + ":ground z=" + g.z + " slope=" + g.get_slope()] <- 1
			for (local z = g.z - 2; z <= g.z + 4; z++) {
				local t = sq.get_tile_at_height(z)
				if (t == null) continue
				local key = rx + "," + ry + "," + (z - g.z)
				local kind = t.is_bridge() ? "bridge" : t.is_tunnel() ? "tunnel" : t.is_ground() ? "ground" : "air"
				sig["c:" + key + ":tile " + kind] <- 1
				if (t.get_halt() != null) sig["c:" + key + ":halt"] <- 1
				local objs = t.get_objects()
				for (local i = 0; i < objs.get_count(); i++) {
					local o = objs[i]
					local ty = o.get_type()
					if (ty in ignored_types) continue
					sig["c:" + key + ":obj " + ty + " wt=" + o.get_waytype() + " own=" + owner_str(o) + " " + o.get_name()] <- 1
				}
				foreach (wt in all_wt) {
					if (wt != wt_power && t.has_way(wt)) {
						sig["f:" + key + ":way " + wt + " dirs=" + t.get_way_dirs(wt) + " masked=" + t.get_way_dirs_masked(wt)] <- 1
					}
				}
			}
		}
	}
	return sig
}

function sig_equal(a, b)
{
	if (a.len() != b.len()) return false
	foreach (k, v in a) if (!(k in b)) return false
	return true
}

function sig_minus(a, b)
{
	local r = []
	foreach (k, v in a) if (!(k in b)) r.append(k)
	r.sort()
	return r
}

// ---------------------------------------------------------------------------
// calling tools
// ---------------------------------------------------------------------------

// Runs f, returns null on success or the error as a string.
function call(f)
{
	try {
		local r = f()
		if (r == null) return null
		if (r == true) return null  // init-only tools
		return "" + r
	}
	catch (e) {
		return "exception: " + e
	}
}

function rel(dx, dy)
{
	local c = C()
	return coord3d(c.x + dx, c.y + dy, c.z)
}

// ---------------------------------------------------------------------------
// cleanup
// ---------------------------------------------------------------------------

local baseline = null

function cleanup()
{
	local c = C()
	for (local pass = 0; pass < 12; pass++) {
		local any = false
		for (local x = c.x - RADIUS; x <= c.x + RADIUS; x++) {
			for (local y = c.y - RADIUS; y <= c.y + RADIUS; y++) {
				local sq = square_x(x, y)
				local g = sq.get_ground_tile()
				for (local z = g.z + 4; z >= g.z - 2; z--) {
					local t = sq.get_tile_at_height(z)
					if (t == null) continue
					if (t.get_objects().get_count() == 0 && t.is_ground()) continue
					foreach (who in [ pl, pub ]) {
						local r = call(@() command_x(tool_remover).work(who, coord3d(x, y, z)))
						if (r == null) any = true
					}
				}
				if (g.get_slope() != 0) {
					call(@() command_x.set_slope(pl, coord3d(x, y, g.z), slope.flat))
					any = true
				}
			}
		}
		if (sig_equal(signature(), baseline)) return true
		if (!any) break
	}
	return sig_equal(signature(), baseline)
}

function reset_region()
{
	SET_FUNDS()
	if (cleanup()) return true
	out("CLEANUP-FAIL residue: " + sig_minus(signature(), baseline).reduce(@(a, b) a + " | " + b))
	centre_idx++
	if (centre_idx >= centres.len()) {
		out("ABORT out of clean regions")
		throw "out of regions"
	}
	baseline = signature()
	return cleanup()
}

function SET_FUNDS()
{
	foreach (p in [ pl, pub ]) p.book_cash(1000000000 - p.get_current_net_wealth())
}

// ---------------------------------------------------------------------------
// catalogue
// ---------------------------------------------------------------------------

local actions = []   // { name, run }
local prefixes = []  // indices into actions, plus -1 for "no prefix"

function add(name, f) { actions.append({ name = name, run = f }); return actions.len() - 1 }

function first_of(list) { return list.len() > 0 ? list[0] : null }

function build_catalogue()
{
	local way_sets = []
	foreach (wt in [ wt_road, wt_rail, wt_monorail, wt_maglev, wt_narrowgauge, wt_water, wt_power ]) {
		local w = first_of(way_desc_x.get_available_ways(wt, st_flat))
		if (w) way_sets.append(w)
	}
	local tram = first_of(way_desc_x.get_available_ways(wt_rail, st_tram))
	if (tram) way_sets.append(tram)
	local runway = first_of(way_desc_x.get_available_ways(wt_air, st_runway))
	if (runway) way_sets.append(runway)
	local taxi = first_of(way_desc_x.get_available_ways(wt_air, st_flat))
	if (taxi) way_sets.append(taxi)

	foreach (w in way_sets) {
		local d = w
		local nm = w.get_name()
		local ns = add("way " + nm + " N-S through C",
			@() command_x.build_way(pl, rel(0, -2), rel(0, 2), d, true))
		add("way " + nm + " W-E through C",
			@() command_x.build_way(pl, rel(-2, 0), rel(2, 0), d, true))
		add("way " + nm + " ending at C from N",
			@() command_x.build_way(pl, rel(0, -2), rel(0, 0), d, true))
		add("way " + nm + " N-S through C by public player",
			@() command_x.build_way(pub, rel(0, -2), rel(0, 2), d, true))
		add("way " + nm + " bend at C (N to E)",
			function() {
				local r = command_x.build_way(pl, rel(0, -2), rel(0, 0), d, true)
				if (r != null) return r
				return command_x.build_way(pl, rel(0, 0), rel(2, 0), d, true)
			})
		prefixes.append(ns)
	}

	foreach (wt in [ wt_road, wt_rail, wt_monorail ]) {
		local w = first_of(way_desc_x.get_available_ways(wt, st_elevated))
		if (w) {
			local d = w
			add("elevated " + w.get_name() + " N-S over C",
				@() command_x.build_way(pl, rel(0, -2), rel(0, 2), d, true))
		}
	}

	// stations and depots, one per waytype and kind
	foreach (wt in [ wt_road, wt_rail, wt_monorail, wt_maglev, wt_narrowgauge, wt_water, wt_air, wt_tram ]) {
		local seen = {}
		foreach (b in building_desc_x.get_building_list(building_desc_x.station)) {
			if (b.get_waytype() != wt || b.get_type() != building_desc_x.station) continue
			local kind = (b.enables_pax() ? "p" : "") + (b.enables_mail() ? "m" : "") + (b.enables_freight() ? "f" : "")
			if (kind in seen) continue
			seen[kind] <- 1
			local d = b
			add("station " + b.get_name() + " at C", @() command_x.build_station(pl, rel(0, 0), d))
		}
		local dep = get_depot_by_wt(wt)
		if (dep) {
			local d = dep
			add("depot " + dep.get_name() + " at C", @() command_x.build_depot(pl, rel(0, 0), d))
		}
	}
	// extension buildings (no waytype) -- one
	foreach (b in building_desc_x.get_building_list(building_desc_x.station_extension)) {
		if (b.get_type() != building_desc_x.station_extension) continue
		local d = b
		add("station extension " + b.get_name() + " at C", @() command_x.build_station(pl, rel(0, 0), d))
		break
	}

	// signs and signals, one per kind per waytype
	foreach (wt in [ wt_road, wt_rail, wt_monorail, wt_maglev, wt_narrowgauge, wt_water, wt_air, wt_tram ]) {
		local seen = {}
		foreach (s in sign_desc_x.get_available_signs(wt)) {
			local kind = "" + s.is_one_way() + s.is_private_way() + s.is_traffic_light() + s.is_choose_sign() +
				s.is_signal() + s.is_pre_signal() + s.is_priority_signal() + s.is_longblock_signal() + s.is_end_choose_signal()
			if (kind in seen) continue
			seen[kind] <- 1
			local d = s
			add("sign " + s.get_name() + " at C", @() command_x.build_sign_at(pl, rel(0, 0), d))
		}
	}

	// way objects (overhead lines etc.) along N-S
	foreach (wt in [ wt_road, wt_rail, wt_monorail, wt_maglev, wt_narrowgauge, wt_water, wt_tram ]) {
		local seen = {}
		foreach (o in wayobj_desc_x.get_available_wayobjs(wt)) {
			local kind = "" + o.is_overhead_line()
			if (kind in seen) continue
			seen[kind] <- 1
			local d = o
			add("wayobj " + o.get_name() + " N-S through C",
				@() command_x.build_wayobj(pl, rel(0, -2), rel(0, 2), d))
		}
	}

	// bridges N-S over C, flat ends
	foreach (wt in [ wt_road, wt_rail, wt_monorail, wt_maglev, wt_narrowgauge, wt_water, wt_power ]) {
		local b = first_of(bridge_desc_x.get_available_bridges(wt))
		if (b) {
			local d = b
			add("bridge " + b.get_name() + " N-S over C",
				@() command_x.build_bridge(pl, rel(0, -2), rel(0, 2), d))
		}
	}

	// scenery and miscellany
	add("tree at C", @() command_x(tool_plant_tree).work(pl, rel(0, 0), ""))
	add("marker at C", @() command_x(tool_set_marker).work(pl, rel(0, 0), "fuzz"))
	add("city house at C", @() command_x(tool_build_house).work(pl, rel(0, 0), ""))
	add("slope north at C", @() command_x.set_slope(pl, rel(0, 0), slope.north))
	add("slope east at C", @() command_x.set_slope(pl, rel(0, 0), slope.east))
	foreach (b in building_desc_x.get_building_list(building_desc_x.headquarter)) {
		local d = b
		add("headquarters " + b.get_name() + " at C", @() command_x(tool_headquarter).work(pl, rel(0, 0), ""))
		break
	}
}

// ---------------------------------------------------------------------------
// the search
// ---------------------------------------------------------------------------
//
// The scenario only executes runs and prints one RES line per run; analyse.py
// pairs them up.  That keeps the work in the script small and lets run.sh
// restart after a crash without losing what was done.

local runs = 0
local resuming = resume_after != null

function oneline(s)
{
	if (s == null) return ""
	local parts = split(s, "\n\t")
	return parts.len() ? parts.reduce(@(a, b) a + " " + b) : ""
}

function join(list, sep)
{
	return list.len() ? list.reduce(@(a, b) a + sep + b) : ""
}

// Runs the prefix and then the given actions and prints
//   RES <key> \t <1/0 per action> \t <errors> \t <features after>
// Returns { ok = [bool per action] } or null if the run was skipped or the
// prefix failed.
function run_seq(prefix, seq)
{
	local key = prefix + ":" + join(seq.map(@(a) "" + a), ",")
	if (key in crashed) {
		if (key == resume_after) resuming = false
		return null
	}
	if (resuming && seq.len() > 1) {
		if (key == resume_after) resuming = false
		return null
	}
	print("ORDERFUZZ RUN " + key)
	runs++
	if (runs % 500 == 0) out("PROGRESS runs=" + runs)
	local res = null
	local e = prefix >= 0 ? call(actions[prefix].run) : null
	if (e == null) {
		local ok = [], err = []
		local before = signature()
		foreach (a in seq) {
			local e = call(actions[a].run)
			local after = signature()
			if (e == null && sig_equal(before, after)) e = "(no error, but nothing changed)"
			ok.append(e == null)
			err.append(oneline(e))
			before = after
		}
		// what differs from the empty region; "-" marks what went missing
		local feats = sig_minus(before, baseline)
		feats.extend(sig_minus(baseline, before).map(@(f) "-" + f))
		out("RES " + key + "\t" + join(ok.map(@(b) b ? "1" : "0"), "") + "\t" + join(err, " || ") + "\t" + join(feats, " | "))
		res = { ok = ok }
	}
	else {
		out("RES " + key + "\tP\t" + oneline(e) + "\t")
	}
	// clean up after the run, so a crash while removing is blamed on it
	reset_region()
	return res
}

function search()
{
	local n = actions.len()
	local plist = [ -1 ]
	plist.extend(prefixes)
	foreach (pi, p in plist) {
		if (pi < first_prefix) continue
		out("PREFIX-START " + pi + " " + (p < 0 ? "-" : actions[p].name))
		if (run_seq(p, []) == null) continue
		// single actions after the prefix; pairs are tried only for those
		// that work alone
		local single = array(n, false)
		for (local a = 0; a < n; a++) {
			if (a == p) continue
			local r = run_seq(p, [ a ])
			single[a] = r != null && r.ok[0]
		}
		for (local x = 0; x < n; x++) {
			if (!single[x]) continue
			for (local y = 0; y < n; y++) {
				if (y == x || !single[y]) continue
				run_seq(p, [ x, y ])
			}
		}
		out("PREFIX-DONE " + pi + " runs=" + runs)
	}
}

function get_depot_by_wt(waytype)
{
	foreach (building in building_desc_x.get_building_list(building_desc_x.depot)) {
		if (building.get_waytype() == waytype) return building
	}
	return null
}

function run_fuzzer()
{
	baseline = signature()
	build_catalogue()
	reset_region()
	out("CATALOGUE " + actions.len() + " actions, " + prefixes.len() + " prefixes")
	foreach (i, a in actions) out("ACTION " + i + " " + a.name)
	try {
		search()
	}
	catch (e) {
		out("ERROR " + e)
	}
	out("DONE runs=" + runs)
}

function get_rule_text(pl)   { return "" }
function get_goal_text(pl)   { return "" }
function get_info_text(pl)   { return "" }
function get_result_text(pl) { return "" }
function is_tool_allowed(pl, tool_id, wt, name) { return true }
function start()       { run_fuzzer() }
function resume_game() { run_fuzzer() }
function is_scenario_completed(pl) { return 0 }
