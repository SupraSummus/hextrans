/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "fuzz_actions.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "../simutrans/dataobj/koord.h"
#include "../simutrans/dataobj/ribi.h"
#include "../simutrans/simdebug.h"
#include "../simutrans/tool/simmenu.h"
#include "../simutrans/tpl/vector_tpl.h"
#include "../simutrans/world/rotation_check.h"


// Cap actions per input so one pathological sequence can't stall the
// fuzzer; the sequence shape is what reaches deep state, not raw length.
static const size_t MAX_ACTIONS_PER_INPUT = 32;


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
// in documentation/world-mutation-deferral.md; in a harness it
// also tears down the very world the loop is driving, so the next command
// runs against freed state — a teardown-ordering
// artifact, not a command-handler bug, so no harness plays them.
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
// Sorted by before(): the engine lists the objects of a pakset in the order
// the file system gave their files, which another machine does not repeat.
vector_tpl<tool_t *> vocabulary;


bool before(const tool_t *a, const tool_t *b)
{
	if (a->get_id() != b->get_id()) {
		return a->get_id() < b->get_id();
	}
	const char *pa = a->get_default_param(), *pb = b->get_default_param();
	return strcmp(pa ? pa : "", pb ? pb : "") < 0;
}


// A tool id names its tool, so the bytes of an action keep their meaning
// when the engine or the pakset adds a tool; any other number counts
// through the vocabulary, so every number picks one.
const tool_t *decode_tool(uint16_t n)
{
	for (const tool_t *t : vocabulary) {
		if (t->get_id() == n) {
			return t;
		}
	}
	return vocabulary[n % vocabulary.get_count()];
}


// A click: an earlier one, or the centre of the map before any, moved by a
// tile of a hex disc.  Radius 0 clicks the same tile again, so a stop can go
// at the end of a way built before; from near the edge a disc reaches past
// the map, as a hostile client's position may.
koord decode_click(byte_reader_t &r, const std::vector<koord> &earlier, int reach)
{
	const koord from = earlier[earlier.size() - 1 - r.u8() % earlier.size()];
	const hex_disc step(r.u8() % reach);
	return from + step.at(r.u16() % step.size());
}


bool same(const tool_action_t &a, const tool_action_t &b)
{
	return a.tool_id == b.tool_id && a.param == b.param && a.clicks == b.clicks
	    && a.corner == b.corner && a.modifiers == b.modifiers && a.player == b.player;
}

} // namespace


void collect_vocabulary(bool (*leave_out)(uint16_t tool_id))
{
	for (vector_tpl<tool_t *> const *list : { &tool_t::general_tool, &tool_t::simple_tool, &tool_t::dialog_tool }) {
		for (tool_t *t : *list) {
			if (t != NULL
			    && !(t->is_init_keeps_game_state() && t->is_work_keeps_game_state())
			    && !t->is_enforce_local_work()
			    && !is_world_lifecycle_tool(t->get_id())
			    && !(leave_out && leave_out(t->get_id()))) {
				vocabulary.append(t);
			}
		}
	}
	std::sort(vocabulary.begin(), vocabulary.end(), before);
}


std::vector<tool_action_t> decode_actions(const uint8_t *data, size_t size, int reach)
{
	byte_reader_t r(data, size);
	std::vector<tool_action_t> actions;
	std::vector<koord> earlier = { koord(0, 0) };
	while (actions.size() < MAX_ACTIONS_PER_INPUT && !r.empty()) {
		const tool_t *tool = decode_tool(r.u16());
		tool_action_t a;
		a.tool_id   = tool->get_id();
		a.player    = r.u8() & 1;  // human or public
		a.modifiers = r.u8() & (tool_t::WFL_SHIFT | tool_t::WFL_CTRL);
		a.corner    = (hex_corner_t::type)(r.u8() % hex_corner_t::count);
		// the parameter the player picks, or one a hostile client sends
		if (r.u8() & 1) {
			a.param = r.str();
		}
		else if (tool->get_default_param()) {
			a.param = tool->get_default_param();
		}
		const int clicks = 1 + r.u8() % 3;
		for (int i = 0; i < clicks; i++) {
			a.clicks.push_back(decode_click(r, earlier, reach));
			earlier.push_back(a.clicks.back());
		}
		actions.push_back(a);
	}
	return actions;
}


std::vector<uint8_t> encode_actions(const std::vector<tool_action_t> &actions, int reach)
{
	std::vector<uint8_t> bytes;
	auto u8  = [&](uint32 v) { bytes.push_back((uint8_t)v); };
	auto u16 = [&](uint32 v) { u8(v & 0xFF); u8(v >> 8); };
	koord last(0, 0);
	for (const tool_action_t &a : actions) {
		u16(a.tool_id);
		u8(a.player);
		u8(a.modifiers);
		u8(a.corner);
		// the parameter the action gives, not the tool's default
		u8(1);
		u8(a.param.size());
		bytes.insert(bytes.end(), a.param.begin(), a.param.end());
		u8(a.clicks.size() - 1);
		for (koord k : a.clicks) {
			// a step from the click before, which is the centre at first
			const uint32 radius = koord_distance(k, last);
			const hex_disc disc(radius);
			uint32 i = 0;
			while (last + disc.at(i) != k) {
				i++;
			}
			u8(0);
			u8(radius);
			u16(i);
			last = k;
		}
	}

	// what the bytes cannot spell (a tool out of the vocabulary,
	// a long parameter, a step out of reach) decodes to another action
	const std::vector<tool_action_t> decoded = decode_actions(bytes.data(), bytes.size(), reach);
	if (!std::equal(actions.begin(), actions.end(), decoded.begin(), decoded.end(), same)) {
		dbg->fatal("encode_actions()", "the bytes decode to other actions");
	}
	return bytes;
}


void write_scene_seeds(const std::vector<rotation_scene_t> &scenes, int reach)
{
	const char *dir = getenv("SIMUTRANS_FUZZ_SEEDS");
	if (dir == NULL) {
		return;
	}
	for (const rotation_scene_t &scene : scenes) {
		std::string name = scene.name;
		std::replace(name.begin(), name.end(), ' ', '_');
		const std::string path = std::string(dir) + "/" + name;
		const std::vector<uint8_t> bytes = encode_actions(scene.actions, reach);
		FILE *f = fopen(path.c_str(), "wb");
		if (f == NULL || fwrite(bytes.data(), 1, bytes.size(), f) != bytes.size() || fclose(f) != 0) {
			dbg->fatal("write_scene_seeds()", "cannot write %s", path.c_str());
		}
	}
	exit(0);
}
