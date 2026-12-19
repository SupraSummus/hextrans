/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

/*
 * libFuzzer harness for network command *handling* — the surface past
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
 * Every byte string decodes into such a sequence (decode_actions), so the
 * fuzzer needs no grammar library: each action picks a tool a player can
 * pick and clicks near earlier clicks, and a client plays it (play).
 *
 * Like fuzz_pak.cc it links the full simutrans source set (tools self-
 * register; world standup needs the engine) and routes dbg->fatal
 * through a longjmp so input-driven fatals read as rejection.  A
 * command-reachable dbg->fatal is itself a candidate server-crash bug;
 * FUZZ_COMMAND_FATAL_ABORTS=1 turns those into hard findings instead.
 *
 * Needs a real pakset + base files on disk (it renders nothing, but the
 * tools read descriptors); see fuzz_engine.h.  Run with ASAN_OPTIONS=detect_leaks=0 — per-world teardown is
 * incomplete and the longjmp path drops the in-flight command, so leak
 * counts are noise here; ASAN/UBSAN are the real signal.  Why a real
 * campaign wants a fork-after-init engine rather than in-process
 * per-input world reset: see TODO.md.
 */

#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

#include "fuzz_engine.h"

#include "../simutrans/dataobj/environment.h"
#include "../simutrans/dataobj/settings.h"
#include "../simutrans/dataobj/koord.h"
#include "../simutrans/dataobj/koord3d.h"
#include "../simutrans/dataobj/ribi.h"

#include "../simutrans/world/simworld.h"
#include "../simutrans/ground/grund.h"
#include "../simutrans/tool/simmenu.h"
#include "../simutrans/player/simplay.h"

#include "../simutrans/network/network_cmd_ingame.h"

#include "../simutrans/tpl/vector_tpl.h"

#include "../simutrans/simdebug.h"
#include "../simutrans/utils/log.h"


// Set to 1 to treat any command-driven dbg->fatal as a hard finding
// (re-raise so libFuzzer/ASAN records a crash) instead of recovering and
// continuing.  Off by default so hex-port tripwires and not-yet-ported
// paths don't drown the run; flip it for a focused fatal-reachability
// sweep.
#ifndef FUZZ_COMMAND_FATAL_ABORTS
#define FUZZ_COMMAND_FATAL_ABORTS 0
#endif

// Cap actions per input so one pathological sequence can't stall the
// fuzzer; the sequence shape is what reaches deep state, not raw length.
static const size_t MAX_ACTIONS_PER_INPUT = 32;

// Small map keeps the per-input world reset cheap.
static const sint32 FUZZ_MAP_SIZE = 32;


static jmp_buf       fuzz_recovery;
static volatile bool fuzz_in_iteration = false;


static void fuzz_fatal_hook(const char * /*buffer*/)
{
#if FUZZ_COMMAND_FATAL_ABORTS
	// Re-raise: let the default fatal path abort so the input is
	// recorded as a crashing case.
	log_t::set_fatal_hook(NULL);
	dbg->fatal("fuzz_command", "command-reachable fatal (see prior message)");
#else
	if (fuzz_in_iteration) {
		longjmp(fuzz_recovery, 1);
	}
	// Fatal during one-time standup (misconfigured pak/base dirs):
	// nothing to recover to — fall through to the default abort.
#endif
}


namespace {

// Minimal FuzzedDataProvider-style reader.  Consumes from the front;
// returns zeros once exhausted so decoding never reads OOB.
struct byte_reader_t {
	const uint8_t *p;
	size_t         n;

	byte_reader_t(const uint8_t *d, size_t s) : p(d), n(s) {}

	uint8_t u8()
	{
		if (n == 0) return 0;
		n--;
		return *p++;
	}

	uint16_t u16() { uint16_t lo = u8(); return lo | (uint16_t(u8()) << 8); }

	// length-prefixed string for default_param
	std::string str()
	{
		uint8_t len = u8();
		std::string s;
		s.reserve(len);
		for (uint8_t i = 0; i < len; i++) {
			s.push_back((char)u8());
		}
		return s;
	}

	bool empty() const { return n == 0; }
};


// World-lifecycle tools re-enter karte_t::init / load / stop / switch_server
// synchronously from init().  On a server that is the deferred-dispatch hazard
// in documentation/world-mutation-deferral.md; in this single-process harness it
// also tears down the very world the loop is driving, so the next command (and
// the harness's own teardown) run against freed state — a teardown-ordering
// artifact, not a command-handler bug.  Out of scope for the in-process handler
// fuzzer; the fork-after-init campaign in TODO.md covers them, one world per child.
bool is_world_lifecycle_tool(uint16_t tool_id)
{
	switch (tool_id) {
		case SIMPLE_TOOL | TOOL_QUIT:
		case SIMPLE_TOOL | TOOL_WORK_WORLD:
		case SIMPLE_TOOL | TOOL_LOAD_SCENARIO:
			return true;
		default:
			return false;
	}
}


// The tools a player can pick, each with the parameter its menu entry or its
// pakset object gave it: tool_t::read_menu and the builders' register_desc
// append them to the id-indexed lists.  This is the dictionary of pakset
// names: an action builds a real way, stop or bridge.  Tools a client never
// sends to a server are left out (tool_t::is_init_keeps_game_state and
// neighbours), and so are the world-lifecycle ones above.
vector_tpl<tool_t *> vocabulary;

void collect_vocabulary()
{
	for (vector_tpl<tool_t *> const *list : { &tool_t::general_tool, &tool_t::simple_tool, &tool_t::dialog_tool }) {
		for (tool_t *t : *list) {
			if (t != NULL
			    && !(t->is_init_keeps_game_state() && t->is_work_keeps_game_state())
			    && !t->is_enforce_local_work()
			    && !is_world_lifecycle_tool(t->get_id())) {
				vocabulary.append(t);
			}
		}
	}
}


// One tool a player picks and clicks with.  Its custom_data, which the
// commands carry, is the state these give the tool: the corner of a
// raise or lower tool, the start of a two-click tool, Shift and Ctrl.
struct action_t {
	uint16             tool_id;
	std::string        param;      // empty for none
	uint8              player;     // public(1)/human(0)
	uint8              modifiers;  // tool_t::WFL_SHIFT | WFL_CTRL
	hex_corner_t::type corner;
	std::vector<koord> clicks;
};


// A click: an earlier one, or the centre of the map before any, moved by a
// tile of a hex disc.  Radius 0 clicks the same tile again, so a stop can go
// at the end of a way built before; from near the edge a disc reaches past
// the map, as a hostile client's position may.
koord decode_click(byte_reader_t &r, const std::vector<koord> &earlier)
{
	const koord from = earlier[earlier.size() - 1 - r.u8() % earlier.size()];
	const hex_disc step(r.u8() % (FUZZ_MAP_SIZE / 2));
	return from + step.at(r.u16() % step.size());
}


std::vector<action_t> decode_actions(const uint8_t *data, size_t size)
{
	byte_reader_t r(data, size);
	std::vector<action_t> actions;
	std::vector<koord> earlier = { koord((FUZZ_MAP_SIZE - 1) / 2, (FUZZ_MAP_SIZE - 1) / 2) };
	while (actions.size() < MAX_ACTIONS_PER_INPUT && !r.empty()) {
		const tool_t *pick = vocabulary[r.u16() % vocabulary.get_count()];
		action_t a;
		a.tool_id   = pick->get_id();
		a.player    = r.u8() & 1;
		a.modifiers = r.u8() & (tool_t::WFL_SHIFT | tool_t::WFL_CTRL);
		a.corner    = (hex_corner_t::type)(r.u8() % hex_corner_t::count);
		// the parameter the player picks, or one a hostile client sends
		if (r.u8() & 1) {
			a.param = r.str();
		}
		else if (pick->get_default_param()) {
			a.param = pick->get_default_param();
		}
		const int clicks = 1 + r.u8() % 3;
		for (int i = 0; i < clicks; i++) {
			a.clicks.push_back(decode_click(r, earlier));
			earlier.push_back(a.clicks.back());
		}
		actions.push_back(a);
	}
	return actions;
}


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
void play(karte_t *welt, const action_t &a)
{
	player_t *player = welt->get_player(a.player);
	tool_t *t = create_tool(a.tool_id);
	t->set_default_param(a.param.empty() ? NULL : a.param.c_str());
	t->set_cursor_corner(a.corner);
	t->flags = a.modifiers;

	if (!t->is_init_keeps_game_state()) {
		// a tool that acts when picked takes no clicks
		send(welt, player, t, ground(welt, a.clicks.front()), true);
	}
	else if (t->init(player)) {
		for (koord k : a.clicks) {
			const koord3d pos = ground(welt, k);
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


void play_actions(karte_t *welt, const uint8_t *data, size_t size)
{
	for (const action_t &a : decode_actions(data, size)) {
		fuzz_in_iteration = true;
		if (setjmp(fuzz_recovery) == 0) {
			play(welt, a);
		}
		else {
			// Recovered from a command-reachable fatal; the tool and the
			// in-flight command leak (detect_leaks=0).  Keep going.
		}
		fuzz_in_iteration = false;
	}
}

} // namespace


extern "C" int LLVMFuzzerInitialize(int * /*argc*/, char *** /*argv*/)
{
	fuzz_standup_engine();
	collect_vocabulary();

	// Install the recovery hook only after standup, so standup errors
	// abort normally rather than longjmp to an unset target.
	log_t::set_fatal_hook(fuzz_fatal_hook);
	return 0;
}


extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	// Fresh world per input.  Generation passes that don't affect the
	// handler surface (cities, factories, tourist attractions) are off
	// to keep the reset cheap.
	settings_t sets = env_t::default_settings;
	sets.set_size(FUZZ_MAP_SIZE, FUZZ_MAP_SIZE);
	sets.set_size_d(1);
	sets.set_city_count(0);
	sets.set_factory_count(0);
	sets.set_tourist_attractions(0);

	karte_t *welt = new karte_t();   // sets the global karte_t::world
	welt->init(&sets, NULL);

	// do_command is the *server* applying a network command, so model a
	// server: networkmode gates the tool init/work paths (ownership checks
	// enable, and the GUI-window branches a real server never runs — e.g.
	// dialog_enlarge_map_t::init's `if(!networkmode)` map re-gen — are
	// skipped, which is where the headless harness would otherwise dangle a
	// settings window across worlds).  Set after init(): karte_t::init() calls
	// network_core_shutdown() when networkmode is already set, clearing it.
	env_t::networkmode = true;

	play_actions(welt, data, size);

	// ~karte_t() runs destroy() and clears the global karte_t::world.
	delete welt;

	return 0;
}
