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
 * The scenes of -rotationcheck are its seeds (write_scene_seeds),
 * as they are fuzz_rotation's.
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
 * A dbg->fatal ends the process as a rejected input;
 * a fatal a command reaches is itself a candidate server crash,
 * and FUZZ_COMMAND_FATAL_ABORTS=1 makes those findings instead.
 */

#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

#include "fuzz_actions.h"
#include "fuzz_engine.h"

#include "../simutrans/dataobj/environment.h"
#include "../simutrans/dataobj/settings.h"
#include "../simutrans/dataobj/koord.h"
#include "../simutrans/dataobj/koord3d.h"

#include "../simutrans/world/simworld.h"
#include "../simutrans/ground/grund.h"
#include "../simutrans/tool/simmenu.h"
#include "../simutrans/tool/tool_action.h"
#include "../simutrans/player/simplay.h"

#include "../simutrans/network/network_cmd_ingame.h"

#include "../simutrans/simdebug.h"
#include "../simutrans/utils/log.h"


// Set to 1 to treat any command-driven dbg->fatal as a hard finding
// (the default fatal path aborts, so the input is recorded as a crash)
// instead of a rejected input.  Off by default so hex-port tripwires and
// not-yet-ported paths don't drown the run; flip it for a focused
// fatal-reachability sweep.
#ifndef FUZZ_COMMAND_FATAL_ABORTS
#define FUZZ_COMMAND_FATAL_ABORTS 0
#endif

static const sint32 FUZZ_MAP_SIZE = 32;


static karte_t *welt;


static void fuzz_fatal_hook(const char * /*buffer*/)
{
	_exit(0);
}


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
	// Half the default mountains leave four tiles in five dry,
	// a few of them sloped, so land tools find land
	// and the rest of the map is water for the harbour tools.
	sets.set_max_mountain_height(80.0);
	welt = new karte_t();   // sets the global karte_t::world
	welt->init(&sets, NULL);
	write_scene_seeds(welt, FUZZ_MAP_SIZE / 2);

	// do_command is the *server* applying a network command, so model a
	// server: networkmode gates the tool init/work paths (ownership checks
	// enable, and the GUI-window branches a real server never runs — e.g.
	// dialog_enlarge_map_t::init's `if(!networkmode)` map re-gen — are
	// skipped).  Set after init(): karte_t::init() calls
	// network_core_shutdown() when networkmode is already set, clearing it.
	env_t::networkmode = true;

#if !FUZZ_COMMAND_FATAL_ABORTS
	// only after standup, so a misconfigured pak or base dir still aborts
	log_t::set_fatal_hook(fuzz_fatal_hook);
#endif
	return 0;
}


extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	for (const tool_action_t &a : decode_actions(data, size, FUZZ_MAP_SIZE / 2)) {
		play(welt, a);
	}
	return 0;
}
