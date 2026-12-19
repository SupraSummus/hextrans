/**
 * Network builder: grows a railway between the towns of a map
 * without regard to profit, for soaks and screenshots
 * (tools/ai_soak.py --script network_builder --freeplay).
 * Outside freeplay it builds until its money runs out.
 */

ai <- {}
ai.short_description <- "Railway network builder (ignores profit)"
ai.author <- "hextrans"
ai.version <- "0.1"

const PLATFORM = 3        // platform tiles per terminal
const MIN_LINK = 8        // nearer towns stay unlinked
const MAX_LINK = 48       // the way builder's search grows with length
const SITE_RADIUS = 9     // how far from the town centre a terminal may stand
const LINKS_PER_MONTH = 2
// A loop joins towns at least this many links apart.  Nearer ones would
// mostly lay track beside a link they share, and trains reserving their
// whole route then wait for each other there.
const MIN_LOOP_HOPS = 3

pl <- null
rail <- null
station <- null
depot <- null
loco <- null
catenary <- null // overhead line, when loco needs one
wagons <- []
// distance each train had travelled at the end of last month, by convoy id
distance <- {}

// Each link is [town key a, town key b], a town key its centre as "x,y".
persistent.links <- []
// town key pairs tried, built or not, as "a|b"
persistent.tried <- {}
persistent.next_tick <- 0
// grows when no pair of towns is left within reach
persistent.reach <- MAX_LINK

function start(pl_nr)
{
	pl = player_x(pl_nr)
	pl.set_name("Hex Rail Builders")
	choose_descriptors()
}

function resume_game(pl_nr)
{
	pl = player_x(pl_nr)
	choose_descriptors()
}

function log(msg)
{
	print("network_builder: " + msg)
}

// ---------------------------------------------------------------- hex helpers

// The flat-top hex centre of an axial offset, on a unit-edge plane.
function cart(x, y)
{
	return [1.5 * x, 0.8660254 * (2.0 * y + x)]
}

// cosine of the angle between the axial offsets a and b
function cos_between(a, b)
{
	local u = cart(a.x, a.y)
	local v = cart(b.x, b.y)
	local nu = sqrt(u[0] * u[0] + u[1] * u[1])
	local nv = sqrt(v[0] * v[0] + v[1] * v[1])
	if (nu == 0  ||  nv == 0) {
		return 0.0
	}
	return (u[0] * v[0] + u[1] * v[1]) / (nu * nv)
}

function ground(x, y)
{
	return world.is_coord_valid(coord(x, y)) ? square_x(x, y).get_ground_tile() : null
}

function tile_key(t)
{
	return t.x + "," + t.y + "," + t.z
}

function town_key(c)
{
	return c.x + "," + c.y
}

function pair_key(a, b)
{
	return a < b ? a + "|" + b : b + "|" + a
}

// ---------------------------------------------------------------- descriptors

function is_passenger(veh)
{
	return veh.get_capacity() > 0  &&  veh.get_freight().is_interchangeable(good_desc_x.passenger)
}

function choose_descriptors()
{
	rail = null
	foreach (w in way_desc_x.get_available_ways(wt_rail, st_flat)) {
		if (rail == null  ||  w.get_topspeed() > rail.get_topspeed()) {
			rail = w
		}
	}
	station = null
	foreach (s in building_desc_x.get_available_stations(building_desc_x.station, wt_rail, good_desc_x.passenger)) {
		if (s.enables_pax()  &&  (station == null  ||  s.get_capacity() > station.get_capacity())) {
			station = s
		}
	}
	depot = null
	foreach (d in building_desc_x.get_available_stations(building_desc_x.depot, wt_rail, {})) {
		depot = d
		break
	}
	catenary = null
	foreach (w in wayobj_desc_x.get_available_wayobjs(wt_rail)) {
		if (w.is_overhead_line()  &&  (catenary == null  ||  w.get_topspeed() > catenary.get_topspeed())) {
			catenary = w
		}
	}
	// the fastest locomotive, electric ones only if there is a catenary
	loco = null
	wagons = []
	foreach (v in vehicle_desc_x.get_available_vehicles(wt_rail)) {
		if (v.needs_electrification()  &&  catenary == null) {
			continue
		}
		if (v.get_power() > 0  &&  v.can_be_first()) {
			if (loco == null  ||  v.get_topspeed() > loco.get_topspeed()) {
				loco = v
			}
		}
		else if (v.get_power() == 0  &&  is_passenger(v)) {
			wagons.append(v)
		}
	}
	if (loco  &&  !loco.needs_electrification()) {
		catenary = null
	}
	log("rail " + (rail ? rail.get_name() : "-") + ", station " + (station ? station.get_name() : "-")
		+ ", depot " + (depot ? depot.get_name() : "-") + ", loco " + (loco ? loco.get_name() : "-")
		+ (catenary ? " under " + catenary.get_name() : "")
		+ ", " + wagons.len() + " passenger wagons")
}

// ---------------------------------------------------------------- stepping

function step()
{
	if (rail == null  ||  station == null  ||  depot == null  ||  loco == null) {
		return
	}
	local t = world.get_time()
	if (t.ticks < persistent.next_tick) {
		return
	}
	persistent.next_tick = t.ticks + t.ticks_per_month / LINKS_PER_MONTH
	local pair = next_pair()
	if (pair == null  &&  persistent.reach < 4 * MAX_LINK) {
		persistent.reach += MAX_LINK / 2
		log("reach " + persistent.reach)
		pair = next_pair()
	}
	if (pair) {
		persistent.tried[pair_key(town_key(pair[0]), town_key(pair[1]))] <- true
		build_link(pair[0], pair[1])
	}
}

// One line a month on how our trains fare, for a soak log to show stalls.
// A stuck train is mostly a long link starved on track it shares:
// with no signals each train reserves its whole route, as upstream does.
// A frozen one stood all month without waiting for anything: an engine bug.
function new_month()
{
	local moving = 0, waiting = 0, in_depot = 0, no_route = 0, stuck = 0, frozen = 0
	foreach (l in pl.get_line_list()) {
		foreach (c in l.get_convoy_list()) {
			local d = c.get_distance_traveled_total()
			local still = c.id in distance  &&  distance[c.id] == d
			distance[c.id] <- d
			if (c.is_in_depot()) in_depot++
			else if (c.has_no_route()) { no_route++; log("no route: " + l.get_name()) }
			else if (c.is_stuck()) { stuck++; log("stuck: " + l.get_name()) }
			else if (c.get_speed() > 0) moving++
			else if (still  &&  !c.is_waiting()  &&  !c.is_loading()) {
				frozen++
				log("frozen: " + l.get_name() + " at " + c.get_pos())
			}
			else waiting++
		}
	}
	log("trains moving=" + moving + " waiting=" + waiting + " depot=" + in_depot
		+ " no_route=" + no_route + " stuck=" + stuck + " frozen=" + frozen)
}

function new_year()
{
	// the timeline may have brought better trains, ways or stations
	choose_descriptors()
}

// ---------------------------------------------------------------- planning

// Towns on the network, as key -> list of linked keys.
function network()
{
	local net = {}
	foreach (l in persistent.links) {
		if (!(l[0] in net)) net[l[0]] <- []
		if (!(l[1] in net)) net[l[1]] <- []
		net[l[0]].append(l[1])
		net[l[1]].append(l[0])
	}
	return net
}

// links between a and b on the network, which is connected
function hops(net, a, b)
{
	local seen = {}
	seen[a] <- 0
	local queue = [a]
	for (local i = 0; i < queue.len()  &&  !(b in seen); i++) {
		foreach (n in net[queue[i]]) {
			if (!(n in seen)) {
				seen[n] <- seen[queue[i]] + 1
				queue.append(n)
			}
		}
	}
	return seen[b]
}

// The next pair of towns to link, or null.
// While a town in reach is off the network, the shortest link that joins one,
// so the network grows like Prim's tree from the shortest link of all.
// Then the loop with the fewest tiles of track per link it saves.
function next_pair()
{
	local towns = []
	foreach (c in city_list_x()) {
		towns.append(c)
	}
	local net = network()
	local best = null
	local best_phase = 0
	local best_cost = 0
	foreach (a in towns) {
		local ka = town_key(a)
		foreach (b in towns) {
			local kb = town_key(b)
			if (ka >= kb  ||  (pair_key(ka, kb) in persistent.tried)) {
				continue
			}
			local d = coord_distance(a, b)
			if (d < MIN_LINK  ||  d > persistent.reach) {
				continue
			}
			local phase, cost
			if (net.len() == 0  ||  (ka in net) != (kb in net)) {
				phase = 0
				cost = d
			}
			else if (ka in net) {
				local h = hops(net, ka, kb)
				if (h < MIN_LOOP_HOPS) {
					continue
				}
				phase = 1
				cost = d.tofloat() / (h - 1)
			}
			else {
				continue
			}
			if (best == null  ||  phase < best_phase  ||  (phase == best_phase  &&  cost < best_cost)) {
				best = [a, b]
				best_phase = phase
				best_cost = cost
			}
		}
	}
	return best
}

// A free straight run near TOWN for a terminal whose exit faces TARGET:
// depot, PLATFORM station tiles, exit, in that order along one of the
// six directions.  Returns { depot, exit, stops } or null.
function find_site(town, target)
{
	local toward = coord(target.x - town.x, target.y - town.y)
	local best = null
	local best_score = 0
	foreach (o in hex_disc(SITE_RADIUS)) {
		local r = coord_distance(coord(0, 0), o)
		foreach (d in dir.nsew) {
			local s = dir.to_coord(d)
			local c = cos_between(s, toward)
			if (c < 0.4) {
				continue // the exit must face the target town
			}
			// near the centre; facing the target straight beats 60 degrees off by two tiles
			local score = r - 4.0 * c
			if (best != null  &&  score >= best_score) {
				continue
			}
			local site = free_run(town.x + o.x, town.y + o.y, s)
			if (site) {
				best = site
				best_score = score
			}
		}
	}
	return best
}

// Tiles k = -1 .. PLATFORM from x,y in steps of s: depot, stops, exit;
// empty flat land at one height, with land beyond the exit to leave by.
function free_run(x, y, s)
{
	local run = []
	for (local k = -1; k <= PLATFORM; k++) {
		local t = ground(x + k * s.x, y + k * s.y)
		if (t == null  ||  !t.is_ground()  ||  !t.is_empty()  ||  t.get_slope() != 0
			||  (run.len() > 0  &&  t.z != run[0].z)) {
			return null
		}
		run.append(coord3d(t.x, t.y, t.z))
	}
	local beyond = ground(x + (PLATFORM + 1) * s.x, y + (PLATFORM + 1) * s.y)
	if (beyond == null  ||  beyond.is_water()) {
		return null
	}
	return { depot = run[0], stops = run.slice(1, PLATFORM + 1), exit = run[PLATFORM + 1] }
}

// ---------------------------------------------------------------- building

// A terminal: a depot at the dead end, then the platforms.
// It is built before the route,
// so that the route can neither cross the platforms nor run through the depot.
function build_terminal(site)
{
	local err = command_x.build_way(pl, site.depot, site.exit, rail, true)
	if (err == null) {
		err = command_x.build_depot(pl, site.depot, depot)
	}
	foreach (p in site.stops) {
		if (err == null) {
			err = command_x.build_station(pl, p, station)
		}
	}
	return err
}

function remove_terminal(site)
{
	local remover = command_x(tool_remover)
	foreach (p in [site.depot].extend(site.stops)) {
		remover.work(pl, p)
	}
	command_x(tool_remove_way).work(pl, site.depot, site.exit, "" + wt_rail)
}

function build_link(a, b)
{
	local what = a.get_name() + " - " + b.get_name()
	local sa = find_site(a, b)
	local sb = sa ? find_site(b, a) : null
	if (sa == null  ||  sb == null) {
		log("no site for " + what)
		return
	}
	local err = build_terminal(sa)
	if (err == null) {
		err = build_terminal(sb)
		if (err != null) {
			remove_terminal(sb)
		}
	}
	if (err != null) {
		remove_terminal(sa)
		log("no terminal for " + what + ": " + err)
		return
	}
	// "a": bridges and tunnels where the builder finds them worthwhile
	err = command_x(tool_build_way).work(pl, sa.exit, sb.exit, rail.get_name() + ",a")
	if (err != null) {
		log("no route for " + what + ": " + err)
		remove_terminal(sa)
		remove_terminal(sb)
		return
	}
	// a gap is an engine bug, left in place for the soak log to show
	check_connected(sa.exit, sb.exit, what)
	if (catenary) {
		err = command_x.build_wayobj(pl, sa.depot, sb.depot, catenary)
		if (err != null) {
			log("no catenary for " + what + ": " + err)
		}
	}
	err = start_train(what, sa.depot, sa.stops[1], sb.stops[1])
	if (err != null) {
		log("train for " + what + ": " + err)
	}
	persistent.links.append([town_key(a), town_key(b)])
	log("link " + persistent.links.len() + ": " + what + " " + sa.exit + " -> " + sb.exit)
}

// The way builder reported success: walk the track from A,
// and if it does not reach B, log where it stops.
// It lists dead ends other than depots,
// and tiles whose rail points at a neighbour that does not point back.
function check_connected(a, b, what)
{
	local seen = {}
	local queue = [tile_x(a.x, a.y, a.z)]
	seen[tile_key(a)] <- true
	local loose = []
	for (local i = 0; i < queue.len(); i++) {
		local t = queue[i]
		if (t.x == b.x  &&  t.y == b.y  &&  t.z == b.z) {
			return
		}
		local dirs_here = t.get_way_dirs(wt_rail)
		if (i > 0  &&  dir.is_single(dirs_here)  &&  t.get_depot() == null) {
			loose.append("dead end " + coord3d(t.x, t.y, t.z))
		}
		foreach (d in dir.nsew) {
			if ((dirs_here & d) == 0) {
				continue
			}
			local n = t.get_neighbour(wt_rail, d)
			if (n == null  ||  (n.get_way_dirs(wt_rail) & dir.backward(d)) == 0) {
				loose.append(coord3d(t.x, t.y, t.z) + " towards " + d)
				continue
			}
			local k = tile_key(n)
			if (!(k in seen)) {
				seen[k] <- true
				queue.append(n)
			}
		}
	}
	local msg = "gap in " + what + " after " + queue.len() + " tiles:"
	foreach (l in loose) {
		msg += " " + l
	}
	log(msg)
}

// a wagon that may follow PREV, preferring passenger wagons
function next_wagon(prev)
{
	local succ = prev.get_successors()
	if (succ.len() > 0) {
		foreach (v in succ) {
			if (is_passenger(v)) {
				return v
			}
		}
		// e.g. a tender, once
		foreach (v in succ) {
			if (!v.is_equal(prev)) {
				return v
			}
		}
		return null
	}
	foreach (v in wagons) {
		if (vehicle_desc_x.is_coupling_allowed(prev, v)) {
			return v
		}
	}
	return null
}

// One train on its own line NAME between our platforms at A and B.
// Each link has platforms of its own, so a train reserving its whole route
// never waits for a tile another train stands on for good.
function start_train(name, depot_pos, a, b)
{
	local dep = depot_x(depot_pos.x, depot_pos.y, depot_pos.z)
	dep.append_vehicle(pl, convoy_x(0), loco)
	local list = dep.get_convoy_list()
	if (list.len() == 0) {
		return "no convoy"
	}
	local cnv = list[list.len() - 1]
	// the depot appends a vehicle's mandatory followers (a tender) itself,
	// so the train is read back after each append
	while (true) {
		local vehicles = cnv.get_vehicles()
		local length = 0
		foreach (v in vehicles) {
			length += v.get_length()
		}
		local v = next_wagon(vehicles.top())
		if (v == null  ||  length + v.get_length() > PLATFORM * CARUNITS_PER_TILE) {
			break
		}
		dep.append_vehicle(pl, cnv, v)
		if (cnv.get_vehicles().len() == vehicles.len()) {
			break
		}
	}
	pl.create_line(wt_rail)
	local line = null
	foreach (l in pl.get_line_list()) {
		if (l.get_waytype() == wt_rail  &&  l.get_schedule().entries.len() == 0) {
			line = l
			break
		}
	}
	if (line == null) {
		return "no line"
	}
	line.set_name(name)
	line.change_schedule(pl, schedule_x(wt_rail, [schedule_entry_x(a, 0, 0), schedule_entry_x(b, 0, 0)]))
	cnv.set_line(pl, line)
	dep.start_convoy(pl, cnv)
	if (cnv.is_in_depot()) {
		local names = ""
		foreach (v in cnv.get_vehicles()) names += v.get_name() + " "
		return "did not start: " + names
	}
	return null
}
