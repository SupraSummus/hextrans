/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

/*
 * Fuzz harness for network command *handling* — the surface past
 * the wire parser fuzz_nettool.cc covers.
 *
 * A multiplayer client can send a well-formed packet whose handling
 * crashes the server.  The target is nwc_tool_t::do_command
 * (network_cmd_ingame.cc), which ends in tool->init/work against the
 * live world.  Tool behaviour depends on the world state at `pos`, so
 * the input is a *sequence* of actions played on one world: each
 * reaches deeper but still-reachable state through the same interface a
 * real client uses, so every crash is reproducible by an actual client.
 *
 * The input decodes into such a sequence (fuzz_actions.h),
 * and a client plays it (play).
 * The scenes of -rotationcheck are its seeds, as they are fuzz_rotation's,
 * and one more buys vehicles in a depot (seed_scenes).
 *
 * Like fuzz_pak.cc it links the full simutrans source set (tools self-
 * register; world standup needs the engine).  Needs a real pakset and
 * base files on disk (it renders nothing, but the tools read
 * descriptors); see fuzz_engine.h.
 *
 * Building a world takes tens of times as long as playing an input on it,
 * and a world torn down keeps its pools, so the world is built once,
 * before the input, and an input is played on it alone:
 * one input per process, as tools/fuzz.sh runs every harness.
 * A dbg->fatal aborts and so is a finding:
 * a client that reaches one has stopped the server.
 */

#include <algorithm>
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

#include "fuzz_actions.h"
#include "fuzz_engine.h"

#include "../simutrans/dataobj/environment.h"
#include "../simutrans/dataobj/settings.h"
#include "../simutrans/dataobj/koord.h"
#include "../simutrans/dataobj/koord3d.h"

#include "../simutrans/builder/vehikelbauer.h"
#include "../simutrans/descriptor/vehicle_desc.h"
#include "../simutrans/obj/depot.h"
#include "../simutrans/simconvoi.h"
#include "../simutrans/tpl/vector_tpl.h"
#include "../simutrans/world/rotation_check.h"
#include "../simutrans/world/simworld.h"
#include "../simutrans/ground/grund.h"
#include "../simutrans/tool/simmenu.h"
#include "../simutrans/tool/tool_action.h"
#include "../simutrans/player/simplay.h"

#include "../simutrans/network/network_cmd_ingame.h"

#include "../simutrans/simdebug.h"


static const sint32 FUZZ_MAP_SIZE = 32;


static karte_t *welt;


namespace {

koord3d ground(karte_t *welt, koord k)
{
	const grund_t *gr = welt->lookup_kartenboden(k);
	return gr ? gr->get_pos() : koord3d(k, 0);
}


// The server applies one command of the client.
void send(karte_t *welt, player_t *player, tool_t *t, koord3d pos, bool init)
{
	// The constructor copies tool_id / default_param / flags / custom_data
	// off `t`; do_command re-creates the tool from them and runs init/work.
	nwc_tool_t cmd(player, t, pos, 0, welt->get_map_counter(), init);
	cmd.do_command(welt);
}


// The parameter of TOOL_CHANGE_DEPOT that @p choices spell, a byte each:
// the letter of the order, a depot, a convoy in it or none,
// and a vehicle on sale or a position in the convoy or behind it.
// Mutation does not guess the text, with its positions and vehicle names;
// the price is that no input sends a malformed one.
std::string depot_order(const karte_t *welt, const std::string &choices)
{
	auto choice = [&](size_t i) { return i < choices.size() ? (uint8_t)choices[i] : 0; };

	const slist_tpl<depot_t *> &depots = depot_t::get_depot_list();
	if (depots.empty()) {
		return "";
	}
	const char order = choice(0);
	depot_t *depot = depots.at(choice(1) % depots.get_count());

	const slist_tpl<convoihandle_t> &convoys = depot->get_convoy_list();
	const uint32 nr = choice(2) % (convoys.get_count() + 1);
	const convoihandle_t cnv = nr < convoys.get_count() ? convoys.at(nr) : convoihandle_t();

	std::string item;
	if (order == 'a' || order == 'i' || order == 's') {
		vector_tpl<const vehicle_desc_t *> on_sale;
		for (const vehicle_desc_t *v : vehicle_builder_t::get_info(depot->get_waytype())) {
			if (v->is_available(welt->get_timeline_year_month())) {
				on_sale.append(v);
			}
		}
		if (!on_sale.empty()) {
			item = on_sale[choice(3) % on_sale.get_count()]->get_name();
		}
	}
	else {
		item = std::to_string(choice(3) % ((cnv.is_bound() ? cnv->get_vehicle_count() : 0) + 1));
	}
	// as depot_t::call_depot_tool writes it
	return std::string(1, order) + "," + depot->get_pos().get_str() + "," + std::to_string(cnv.get_id()) + "," + item;
}


// The scenes of -rotationcheck, and the one with a depot again
// with vehicles bought, taken off, copied and sold in it.
std::vector<rotation_scene_t> seed_scenes(const karte_t *welt)
{
	std::vector<rotation_scene_t> scenes = rotation_check_scenes(welt);
	const auto depot = std::find_if(scenes.begin(), scenes.end(),
		[](const rotation_scene_t &scene) { return scene.name == "depot at a way end"; });
	if (depot == scenes.end()) {
		dbg->fatal("seed_scenes()", "no scene builds a depot");
	}
	rotation_scene_t orders = *depot;
	orders.name = "vehicles in a depot";
	for (char order : { 'a', 'a', 'a', 'r', 'c', 'b', 'v' }) {
		orders.actions.push_back({ SIMPLE_TOOL | TOOL_CHANGE_DEPOT, { order, 0, 0, 0 }, { koord(0, 0) } });
	}
	scenes.push_back(orders);
	return scenes;
}


// Plays one action as a client does in network mode
// (karte_t::set_tool_api, call_work_api), with the server in the same world:
// what the client keeps to itself runs on its tool here,
// the rest goes to the server as a command.
void play(karte_t *welt, const tool_action_t &a)
{
	const koord centre = welt->get_map_shape().get_centre();
	player_t *player = welt->get_player(a.player);
	tool_t *t = a.pick();

	if (!t->is_init_keeps_game_state()) {
		// a tool that acts when picked takes no clicks
		send(welt, player, t, ground(welt, centre + a.clicks.front()), true);
	}
	else if (t->init(player)) {
		for (koord k : a.clicks) {
			const koord3d pos = ground(welt, centre + k);
			// init() and work() may reset them
			t->flags = a.modifiers | tool_t::WFL_LOCAL;
			if (t->is_work_here_keeps_game_state(player, pos)) {
				// e.g. the first click of a two-click tool, which the second sends
				t->work(player, pos);
			}
			else {
				send(welt, player, t, pos, false);
				t->init(player);
			}
		}
		t->exit(player);
	}
	delete t;
}

} // namespace


extern "C" int LLVMFuzzerInitialize(int * /*argc*/, char *** /*argv*/)
{
	fuzz_standup_engine();
	collect_vocabulary();

	// Generation passes that don't affect the handler surface
	// (cities, factories, tourist attractions) are off.
	settings_t sets = env_t::default_settings;
	sets.set_size(FUZZ_MAP_SIZE, FUZZ_MAP_SIZE);
	sets.set_size_d(1);
	sets.set_city_count(0);
	sets.set_factory_count(0);
	sets.set_tourist_attractions(0);
	// High enough that about a tenth of the tiles clicked are water
	// and a fifth slopes; half as high leaves next to no water.
	sets.set_max_mountain_height(300.0);
	welt = new karte_t();   // sets the global karte_t::world
	welt->init(&sets, NULL);
	write_scene_seeds(seed_scenes(welt), FUZZ_MAP_SIZE / 2);

	// do_command is the *server* applying a network command, so model a
	// server: networkmode gates the tool init/work paths (ownership checks
	// enable, and the GUI-window branches a real server never runs — e.g.
	// dialog_enlarge_map_t::init's `if(!networkmode)` map re-gen — are
	// skipped).  Set after init(): karte_t::init() calls
	// network_core_shutdown() when networkmode is already set, clearing it.
	env_t::networkmode = true;
	return 0;
}


extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	for (tool_action_t &a : decode_actions(data, size, FUZZ_MAP_SIZE / 2)) {
		if (a.tool_id == (SIMPLE_TOOL | TOOL_CHANGE_DEPOT)) {
			// only now, as it names what the actions before built
			a.param = depot_order(welt, a.param);
		}
		play(welt, a);
	}
	return 0;
}
