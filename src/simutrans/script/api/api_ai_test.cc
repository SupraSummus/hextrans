/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

/** @file api_ai_test.cc
 *
 * TEST SUPPORT ONLY - not part of the public Script API.
 *
 * Deliberately absent from documentation/DoxyfileSQAPI.in, following the same
 * pattern as api_schedule_route_test.cc.
 *
 * A scripted AI player can otherwise only be given its script by the GUI: the sole
 * caller of ai_scripted_t::init() is ai_selector_t::item_action(). That leaves the
 * Script AI lifecycle without automated coverage. This module supplies the missing
 * caller and nothing else. It drives the same public init() the dialog drives, so
 * the tests exercise the production path rather than a copy of it.
 *
 * The network policy is the dialog's own: gui/player_frame.cc offers the AI selector
 * only when (!env_t::networkmode || env_t::server), and attach_impl() applies exactly
 * that condition to those globals rather than to a copy of their values.
 *
 * Everything is exported to scenarios only, with one exception: aitest_note() is also
 * reachable from an ai vm, because the object under test *is* an ai vm and has to be
 * able to report that its callback ran. It only records a string.
 */

#include "api.h"

#include <algorithm>
#include <memory>

#include "../api_class.h"
#include "../api_function.h"
#include "../script.h"

#include "../../builder/goods_manager.h"
#include "../../builder/hausbauer.h"
#include "../../dataobj/environment.h"
#include "../../dataobj/scenario.h"
#include "../../descriptor/building_desc.h"
#include "../../ground/grund.h"
#include "../../obj/simobj.h"
#include "../../player/ai.h"
#include "../../player/ai_passenger.h"
#include "../../player/ai_scripted.h"
#include "../../player/simplay.h"
#include "../../simconst.h"
#include "../../simhalt.h"
#include "../../tool/simmenu.h"
#include "../../tpl/vector_tpl.h"
#include "../../utils/cbuffer.h"
#include "../../utils/plainstring.h"
#include "../../world/simcity.h"
#include "../../world/simplan.h"
#include "../../world/simworld.h"

/// env_t::server is a read-only reference onto this
extern uint16 network_server_port;

using namespace script_api;


/// the port a test claims when it asks to be seen as a server
#define AITEST_SERVER_PORT (13353)


/**
 * Saves the two globals the attach policy reads and puts them back on every path out
 * of the call - success, refusal, early return. Squirrel code never has to restore
 * c++ state, and no world step can run while they are changed, because the whole
 * exchange happens inside one native call.
 */
class aitest_net_state_t
{
	bool   saved_networkmode;
	uint16 saved_server_port;

public:
	aitest_net_state_t() :
		saved_networkmode(env_t::networkmode),
		saved_server_port(network_server_port)
	{ }

	void set(bool networkmode, bool server)
	{
		env_t::networkmode  = networkmode;
		network_server_port = server ? AITEST_SERVER_PORT : 0;
	}

	~aitest_net_state_t()
	{
		env_t::networkmode  = saved_networkmode;
		network_server_port = saved_server_port;
	}
};


/// last string a fixture ai reported, and how many were reported
static plainstring aitest_note_text;
static uint32      aitest_note_calls = 0;


/**
 * Resolves a player slot to a scripted AI player.
 * @returns the player, or NULL if the slot is empty or holds another player type
 */
static ai_scripted_t* aitest_get_ai(uint8 nr)
{
	if (nr >= MAX_PLAYER_COUNT) {
		return NULL;
	}
	return dynamic_cast<ai_scripted_t*>(welt->get_player(nr));
}


/**
 * Attaches a script to an existing scripted AI player, as ai_selector_t::item_action
 * does. The caller creates the player first, which the scenario api can already do.
 * @param base directory holding the ai folder, with a trailing separator
 * @returns NULL on success, else a message saying why not
 */
static const char* aitest_attach_impl(uint8 nr, const char* name, const char* base)
{
	// same policy as the AI selector in gui/player_frame.cc, on the same globals
	if (env_t::networkmode  &&  !env_t::server) {
		return "Scripted AI can only be attached on the server";
	}
	if (name == NULL  ||  *name == 0) {
		return "No AI name given";
	}
	ai_scripted_t* ai = aitest_get_ai(nr);
	if (ai == NULL) {
		return "Not a scripted AI player";
	}
	if (ai->has_script()) {
		return "AI already has a script";
	}
	return ai->init(base, name);
}


/// the shipped ai folder, the one ai_selector_t offers
static plainstring aitest_shipped_base()
{
	cbuffer_t buf;
	buf.printf("%s/ai/", env_t::base_dir);
	return plainstring((const char*)buf);
}


/// the ai folder inside the automated-tests scenario, holding test fixtures only
///
/// The path comes from the running scenario, not from env_t::pak_dir. A scenario
/// is looked for in the addon directory first and only then in the pakset, and
/// the automated tests run from the addon directory: the workflow links tests/
/// to addons/<pak>/scenario/automated-tests. Rebuilding the path from the pakset
/// instead sent every fixture lookup to a directory that does not exist.
static plainstring aitest_fixture_base()
{
	scenario_t* scen = welt->get_scenario();
	if (scen == NULL) {
		return plainstring("");
	}

	cbuffer_t buf;
	buf.printf("%sai/", scen->get_scenario_path());
	return plainstring((const char*)buf);
}


static SQInteger aitest_attach(HSQUIRRELVM vm)
{
	const uint8 nr = param<uint8>::get(vm, 2);
	const char* name = param<const char*>::get(vm, 3);

	return param<const char*>::push(vm, aitest_attach_impl(nr, name, aitest_shipped_base()));
}


/// attaches a fixture ai shipped with the automated tests, not with the game
static SQInteger aitest_attach_fixture(HSQUIRRELVM vm)
{
	const uint8 nr = param<uint8>::get(vm, 2);
	const char* name = param<const char*>::get(vm, 3);

	return param<const char*>::push(vm, aitest_attach_impl(nr, name, aitest_fixture_base()));
}


/**
 * Attaches under a stated network state. The real globals are set, so the guard reads
 * exactly what it reads in a network game, and aitest_net_state_t puts them back.
 */
static SQInteger aitest_attach_as(HSQUIRRELVM vm)
{
	const bool networkmode = param<bool>::get(vm, 2);
	const bool server      = param<bool>::get(vm, 3);
	const uint8 nr         = param<uint8>::get(vm, 4);
	const char* name       = param<const char*>::get(vm, 5);

	aitest_net_state_t net;
	net.set(networkmode, server);

	return param<const char*>::push(vm, aitest_attach_impl(nr, name, aitest_shipped_base()));
}


/// the same for a fixture ai, so a successful attach can be tested under server state
static SQInteger aitest_attach_fixture_as(HSQUIRRELVM vm)
{
	const bool networkmode = param<bool>::get(vm, 2);
	const bool server      = param<bool>::get(vm, 3);
	const uint8 nr         = param<uint8>::get(vm, 4);
	const char* name       = param<const char*>::get(vm, 5);

	aitest_net_state_t net;
	net.set(networkmode, server);

	return param<const char*>::push(vm, aitest_attach_impl(nr, name, aitest_fixture_base()));
}


/// @returns whether the slot holds a scripted AI player that has a script attached
static SQInteger aitest_has_script(HSQUIRRELVM vm)
{
	ai_scripted_t* ai = aitest_get_ai(param<uint8>::get(vm, 2));
	bool res = ai != NULL  &&  ai->has_script();

	return param<bool>::push(vm, res);
}


/// called by a fixture ai to report that its callback ran; reachable from an ai vm
static SQInteger aitest_note(HSQUIRRELVM vm)
{
	const char* text = param<const char*>::get(vm, 2);
	aitest_note_text = text ? text : "";
	aitest_note_calls++;

	return 0;
}


static SQInteger aitest_get_note(HSQUIRRELVM vm)
{
	const char* text = aitest_note_text ? (const char*)aitest_note_text : "";

	return param<const char*>::push(vm, text);
}


static SQInteger aitest_note_count(HSQUIRRELVM vm)
{
	return param<uint32>::push(vm, aitest_note_calls);
}


static SQInteger aitest_reset_notes(HSQUIRRELVM vm)
{
	aitest_note_text = "";
	aitest_note_calls = 0;
	bool res = true;

	return param<bool>::push(vm, res);
}


/**
 * Runs @p code in the vm of the scripted AI in slot @p nr.
 * The call is queued behind the AI's own work and may be suspended like it,
 * so the code reports through aitest_note() and the test sleeps until it has.
 * @returns NULL once the code ran or got suspended, else the error
 */
static SQInteger aitest_eval(HSQUIRRELVM vm)
{
	ai_scripted_t* ai = aitest_get_ai(param<uint8>::get(vm, 2));
	const char* code = param<const char*>::get(vm, 3);

	const char* err = ai ? ai->eval_string(code) : "Not a scripted AI player";
	if (script_vm_t::is_call_suspended(err)) {
		err = NULL;
	}
	return param<const char*>::push(vm, err);
}


/// "<networkmode>,<server>" as the policy sees them, so a test can prove restoration
static SQInteger aitest_net_state(HSQUIRRELVM vm)
{
	cbuffer_t buf;
	buf.printf("%d,%d", env_t::networkmode ? 1 : 0, env_t::server ? 1 : 0);

	return param<const char*>::push(vm, (const char*)buf);
}


/**
 * Resolves a player slot to a computer player of the C++ kind (goods or
 * passenger AI), whose site search the next functions drive.
 * @returns the player, or NULL if the slot is empty or holds another player type
 */
static ai_t* aitest_get_cpp_ai(uint8 nr)
{
	if (nr >= MAX_PLAYER_COUNT) {
		return NULL;
	}
	return dynamic_cast<ai_t*>(welt->get_player(nr));
}


/// the result of a site search as "found,x,y,run.x,run.y"; "" for no such AI
static SQInteger aitest_push_site(HSQUIRRELVM vm, const ai_t* ai, bool found, koord start, koord run)
{
	if (ai == NULL) {
		return param<const char*>::push(vm, "");
	}
	coordinate_transform_t::koord_w2sq(start);
	coordinate_transform_t::vector_w2sq(run);
	cbuffer_t buf;
	buf.printf("%d,%d,%d,%d,%d", found ? 1 : 0, start.x, start.y, run.x, run.y);
	return param<const char*>::push(vm, (const char*)buf);
}


/**
 * ai_t::suche_platz(): where a station of @p length + 1 tiles goes near the
 * factory whose footprint starts at @p fab and spans @p off, on the way to
 * @p target.  Arguments: slot, fab, off, target, length.
 */
static SQInteger aitest_suche_platz(HSQUIRRELVM vm)
{
	ai_t* ai = aitest_get_cpp_ai(param<uint8>::get(vm, 2));
	koord start = param<koord>::get(vm, 3);
	// a size, not a tile: no transform
	koord off(1, 1);
	get_slot(vm, "x", off.x, 4);
	get_slot(vm, "y", off.y, 4);
	const koord target = param<koord>::get(vm, 5);
	koord run(param<sint16>::get(vm, 6), 0);
	// the script's axial rectangle at start, its axes turned with the world;
	// unlike a layout's, they may point north, which the search does not mind
	koord u(1, 0), v(0, 1);
	coordinate_transform_t::vector_sq2w(u);
	coordinate_transform_t::vector_sq2w(v);
	const footprint_t fp(off, u, v);

	const bool found = ai != NULL  &&  ai->suche_platz(start, run, target, fp);
	return aitest_push_site(vm, ai, found, start, run);
}


/**
 * ai_t::find_harbour(): the shore tile for a dock, and the run of rail
 * station tiles of @p length + 1 behind it, for the factory at @p water in the
 * sea and the destination @p target.  Arguments: slot, water, target, length.
 */
static SQInteger aitest_find_harbour(HSQUIRRELVM vm)
{
	ai_t* ai = aitest_get_cpp_ai(param<uint8>::get(vm, 2));
	koord start = param<koord>::get(vm, 3);
	const koord target = param<koord>::get(vm, 4);
	koord run(param<sint16>::get(vm, 5), 0);

	const bool found = ai != NULL  &&  ai->find_harbour(start, run, target);
	return aitest_push_site(vm, ai, found, start, run);
}


/**
 * The water height of the tile at @p pos, and setting it.  A shore tile for
 * ai_t::find_harbour has the height of its own water, which on the suite's
 * map of dry land at z = 0 is the ground water level far below; setting it
 * lets a test shape a coast without digging down to that.  The caller puts it
 * back.
 */
static SQInteger aitest_get_water_hgt(HSQUIRRELVM vm)
{
	const koord k = param<koord>::get(vm, 2);
	if (!welt->is_within_limits(k)) {
		return param<sint16>::push(vm, (sint16)0);
	}
	return param<sint16>::push(vm, (sint16)welt->get_water_hgt(k));
}


static SQInteger aitest_set_water_hgt(HSQUIRRELVM vm)
{
	const koord k = param<koord>::get(vm, 2);
	const sint8 hgt = param<sint8>::get(vm, 3);
	if (welt->is_within_limits(k)) {
		welt->set_water_hgt_nocheck(k, hgt);
	}
	return 0;
}


/**
 * surface_t::flatten_tile(), as the AIs, towns and the way builder call it:
 * the tile at @p pos flat at height @p hgt, lowered or raised by as many
 * levels as it takes.  @return whether it succeeded.
 */
static SQInteger aitest_flatten_tile(HSQUIRRELVM vm)
{
	const koord k = param<koord>::get(vm, 2);
	const sint8 hgt = param<sint8>::get(vm, 3);
	return param<bool>::push(vm, welt->flatten_tile(NULL, k, hgt));
}


/**
 * The faults of the ground on the tiles between @p a and @p b, "" if there are
 * none: two corners of a tile more than one level apart, which the terraformer
 * never leaves, a water tile with its floor above the water, a tile that
 * does not show its ground, lifted to the water where it lies under it,
 * and water that would run onto a neighbour: across an edge below it,
 * onto a neighbour whose lowest corner and water are both below it.
 * A slope set by hand is listed too, as a tile that does not show its ground.
 */
static SQInteger aitest_terrain_faults(HSQUIRRELVM vm)
{
	const koord a = param<koord>::get(vm, 2);
	const koord b = param<koord>::get(vm, 3);
	cbuffer_t out;
	for (sint16 y = min(a.y, b.y); y <= max(a.y, b.y); y++) {
		for (sint16 x = min(a.x, b.x); x <= max(a.x, b.x); x++) {
			const koord k(x, y);
			const grund_t *gr = welt->lookup_kartenboden(k);
			if (!gr) {
				continue;
			}
			koord sq = k;
			coordinate_transform_t::koord_w2sq(sq);
			for (uint8 c = 0; c < hex_corner_t::count; c++) {
				const sint8 h = welt->lookup_hgt_nocheck(k, (hex_corner_t::type)c);
				const sint8 h_next = welt->lookup_hgt_nocheck(k, (hex_corner_t::type)((c + 1) % hex_corner_t::count));
				if (abs(h - h_next) > 1) {
					out.printf(" (%d,%d): corners %d and %d;", sq.x, sq.y, h, h_next);
				}
				if (gr->is_water() && h > welt->get_water_hgt(k)) {
					out.printf(" (%d,%d): floor %d above water %d;", sq.x, sq.y, h, welt->get_water_hgt(k));
				}
				const sint8 shown = gr->get_hoehe((hex_corner_t::type)c);
				if (shown != max(h, welt->get_water_hgt(k))) {
					out.printf(" (%d,%d): corner %d shows %d over ground %d;", sq.x, sq.y, c, shown, h);
				}
			}
			// Edge i of k runs between its corners i and i+1.
			const sint8 water = welt->get_water_hgt(k);
			for (uint8 i = 0; i < hex_corner_t::count; i++) {
				const koord n = k + koord::neighbours[i];
				const sint8 edge = min(welt->lookup_hgt_nocheck(k, (hex_corner_t::type)i),
					welt->lookup_hgt_nocheck(k, (hex_corner_t::type)((i + 1) % hex_corner_t::count)));
				if (!welt->is_within_limits(n) || edge >= water) {
					continue;
				}
				if (max(welt->min_hgt(n), welt->get_water_hgt(n)) < water) {
					koord nsq = n;
					coordinate_transform_t::koord_w2sq(nsq);
					out.printf(" (%d,%d): water %d runs onto (%d,%d);", sq.x, sq.y, water, nsq.x, nsq.y);
				}
			}
		}
	}
	return param<plainstring>::push(vm, plainstring(out.get_str()));
}


/**
 * The markers of player @p nr that the two-click tool @p id with @p default_param
 * lays while it is dragged from @p start to @p end, as " x,y,level;" for each,
 * row by row as the script sees the map; level is the height the marker is drawn at.
 * The markers are gone again when it returns.
 */
static SQInteger aitest_tool_preview(HSQUIRRELVM vm)
{
	const uint8 nr = param<uint8>::get(vm, 2);
	player_t* player = nr < MAX_PLAYER_COUNT ? welt->get_player(nr) : NULL;
	std::unique_ptr<tool_t> tool(create_tool(param<uint16>::get(vm, 3)));
	if (player == NULL  ||  dynamic_cast<two_click_tool_t*>(tool.get()) == NULL) {
		return sq_raise_error(vm, "aitest_tool_preview: no such player or two-click tool");
	}
	const plainstring default_param = param<plainstring>::get(vm, 4);
	tool->set_default_param(default_param);
	tool->init(player);
	tool->move(player, 1, param<koord3d>::get(vm, 5));
	tool->move(player, 1, param<koord3d>::get(vm, 6));

	vector_tpl<koord3d> markers;
	for (sint16 y = 0; y < welt->get_size().y; y++) {
		for (sint16 x = 0; x < welt->get_size().x; x++) {
			const planquadrat_t* plan = welt->access(koord(x, y));
			if (plan == NULL) {
				continue;
			}
			for (uint8 b = 0; b < plan->get_boden_count(); b++) {
				const grund_t* gr = plan->get_boden_bei(b);
				for (uint8 i = 0; i < gr->obj_count(); i++) {
					const obj_t* obj = gr->obj_bei(i);
					if (obj->get_typ() == obj_t::zeiger  &&  obj->get_owner_nr() == nr) {
						koord sq(x, y);
						coordinate_transform_t::koord_w2sq(sq);
						markers.append(koord3d(sq, gr->get_pos().z - obj->get_yoff() / TILE_HEIGHT_STEP));
					}
				}
			}
		}
	}
	tool->exit(player);

	std::sort(markers.begin(), markers.end(), [](const koord3d& a, const koord3d& b) {
		return a.y != b.y ? a.y < b.y : a.x != b.x ? a.x < b.x : a.z < b.z;
	});
	cbuffer_t out;
	for (const koord3d& m : markers) {
		out.printf(" %d,%d,%d;", m.x, m.y, m.z);
	}
	return param<plainstring>::push(vm, plainstring(out.get_str()));
}


/**
 * Test access to ai_passenger_t, whose airport builder is private.  It builds
 * its road to town for the bus the AI picks when it starts its first route.
 */
struct aitest_passenger_t
{
	static halthandle_t build_airport(ai_passenger_t* ai, const stadt_t* city, koord center)
	{
		if (ai->road_vehicle == NULL) {
			ai->road_vehicle = ai->vehicle_search(road_wt, 1, 50, goods_manager_t::passengers, false);
		}
		return ai->build_airport(city, center);
	}
};


/**
 * ai_passenger_t::build_airport(): the airport the passenger AI in slot
 * @p nr builds around @p center for the city nearest @p town.  Arguments:
 * slot, town, center.
 * @returns the position of its bus stop to town, or (-1,-1) if it built none
 */
static SQInteger aitest_build_airport(HSQUIRRELVM vm)
{
	const uint8 nr = param<uint8>::get(vm, 2);
	ai_passenger_t* ai = nr < MAX_PLAYER_COUNT ? dynamic_cast<ai_passenger_t*>(welt->get_player(nr)) : NULL;
	const stadt_t* city = welt->find_nearest_city(param<koord>::get(vm, 3));
	const koord center = param<koord>::get(vm, 4);

	koord bus_stop = koord::invalid;
	if (ai != NULL  &&  city != NULL) {
		const halthandle_t halt = aitest_passenger_t::build_airport(ai, city, center);
		if (halt.is_bound()) {
			for (haltestelle_t::tile_t const& tile : halt->get_tiles()) {
				if (tile.grund->hat_weg(road_wt)) {
					bus_stop = tile.grund->get_pos().get_2d();
				}
			}
		}
	}
	return param<koord>::push(vm, bus_stop);
}


/// the name of the dock the goods AI draws, "" if there is none; see hausbauer_t::get_random_station
static SQInteger aitest_random_dock(HSQUIRRELVM vm)
{
	const sint16 max_length = param<sint16>::get(vm, 2);
	const building_desc_t* desc = hausbauer_t::get_random_station(building_desc_t::dock, water_wt, welt->get_timeline_year_month(), haltestelle_t::WARE, max_length);

	return param<const char*>::push(vm, desc ? desc->get_name() : "");
}


void export_ai_test(HSQUIRRELVM vm, bool scenario)
{
	// a fixture ai has to be able to report from inside its own vm
	register_function(vm, aitest_note, "aitest_note", 2, ".s");

	if (!scenario) {
		return;
	}
	register_function(vm, aitest_attach,            "aitest_attach",            3, ".is");
	register_function(vm, aitest_attach_fixture,    "aitest_attach_fixture",    3, ".is");
	register_function(vm, aitest_attach_as,         "aitest_attach_as",         5, ".bbis");
	register_function(vm, aitest_attach_fixture_as, "aitest_attach_fixture_as", 5, ".bbis");
	register_function(vm, aitest_has_script,        "aitest_has_script",        2, ".i");
	register_function(vm, aitest_eval,              "aitest_eval",              3, ".is");
	register_function(vm, aitest_get_note,          "aitest_get_note",          1, ".");
	register_function(vm, aitest_note_count,        "aitest_note_count",        1, ".");
	register_function(vm, aitest_reset_notes,       "aitest_reset_notes",       1, ".");
	register_function(vm, aitest_net_state,         "aitest_net_state",         1, ".");
	register_function(vm, aitest_suche_platz,       "aitest_suche_platz",       6, ".i...i");
	register_function(vm, aitest_find_harbour,      "aitest_find_harbour",      5, ".i..i");
	register_function(vm, aitest_random_dock,       "aitest_random_dock",       2, ".i");
	register_function(vm, aitest_build_airport,     "aitest_build_airport",     4, ".i..");
	register_function(vm, aitest_get_water_hgt,     "aitest_get_water_hgt",     2, "..");
	register_function(vm, aitest_set_water_hgt,     "aitest_set_water_hgt",     3, "..i");
	register_function(vm, aitest_flatten_tile,      "aitest_flatten_tile",      3, "..i");
	register_function(vm, aitest_terrain_faults,    "aitest_terrain_faults",    3, "...");
	register_function(vm, aitest_tool_preview,      "aitest_tool_preview",      6, ".iis..");
}
