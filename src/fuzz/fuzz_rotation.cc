/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

/*
 * libFuzzer harness for rotation equivariance:
 * the check of tools/rotation_check.py (world/rotation_check.h)
 * on scenes the fuzzer writes.
 *
 * The input decodes into a sequence of actions (fuzz_actions.h),
 * which a script plays on a flat hexagon in each of its six rotations;
 * the harness aborts when the worlds, or what the actions answered,
 * are not rotations of each other.
 *
 * A dbg->fatal reads as a rejected input, as in fuzz_command.cc,
 * which is where a fatal a client reaches is a finding.
 * A click off the map is one:
 * the hexagon turns onto itself, so the click is off it in every rotation.
 *
 * Needs a pakset and base files on disk (fuzz_engine.h).
 * Run with ASAN_OPTIONS=detect_leaks=0, for the reasons fuzz_command.cc gives.
 *
 * With SIMUTRANS_FUZZ_SEEDS set to an absolute directory,
 * the harness writes the scenes of -rotationcheck there as seeds and stops:
 * the scenes name the objects of the pakset it loaded.
 */

#include <algorithm>
#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "fuzz_actions.h"
#include "fuzz_engine.h"

#include "../simutrans/dataobj/environment.h"
#include "../simutrans/dataobj/koord.h"
#include "../simutrans/dataobj/settings.h"
#include "../simutrans/simdebug.h"
#include "../simutrans/tool/simmenu.h"
#include "../simutrans/utils/log.h"
#include "../simutrans/world/rotation_check.h"
#include "../simutrans/world/simworld.h"


// The sides of a regular hexagon, whose tiles are all within
// MAP_SIDE - 1 steps of its centre, the first click.
static const int MAP_SIDE = 7;


// Tools that draw tiles at random in the frame of the world,
// which a turned world draws for other tiles:
// a town grows on them, a new industry stands on one.
static bool is_random_tool(uint16_t tool_id)
{
	switch (tool_id) {
		case GENERAL_TOOL | TOOL_ADD_CITY:
		case GENERAL_TOOL | TOOL_CHANGE_CITY_SIZE:
		case SIMPLE_TOOL | TOOL_INCREASE_INDUSTRY:
			return true;
		default:
			return false;
	}
}


static karte_t      *welt = NULL;
static jmp_buf       fuzz_recovery;
static volatile bool fuzz_in_iteration = false;


static void write_seeds(const char *dir)
{
	for (const rotation_scene_t &scene : rotation_check_scenes(welt)) {
		std::string name = scene.name;
		std::replace(name.begin(), name.end(), ' ', '_');
		const std::string path = std::string(dir) + "/smoke_" + name;
		const std::vector<uint8_t> bytes = encode_actions(scene.actions, MAP_SIDE);
		FILE *f = fopen(path.c_str(), "wb");
		if (f == NULL || fwrite(bytes.data(), 1, bytes.size(), f) != bytes.size() || fclose(f) != 0) {
			dbg->fatal("write_seeds()", "cannot write %s", path.c_str());
		}
	}
}


static void fuzz_fatal_hook(const char * /*buffer*/)
{
	if (fuzz_in_iteration) {
		longjmp(fuzz_recovery, 1);
	}
	// a fatal while standing up has nothing to recover to
}


extern "C" int LLVMFuzzerInitialize(int * /*argc*/, char *** /*argv*/)
{
	fuzz_standup_engine();
	collect_vocabulary(is_random_tool);

	// rotation_check builds each scene on a copy of this world, as -flatmap makes it
	settings_t sets = env_t::default_settings;
	sets.set_size(MAP_SIDE, MAP_SIDE);
	sets.set_size_d(MAP_SIDE);
	sets.set_city_count(0);
	sets.set_factory_count(0);
	sets.set_tourist_attractions(0);
	sets.set_max_mountain_height(0.0);
	sets.set_river_number(0);
	welt = new karte_t();
	welt->init(&sets, NULL);

	if (const char *dir = getenv("SIMUTRANS_FUZZ_SEEDS")) {
		write_seeds(dir);
		exit(0);
	}

	log_t::set_fatal_hook(fuzz_fatal_hook);
	return 0;
}


extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	const rotation_scene_t scene = { "fuzzed", decode_actions(data, size, MAP_SIDE) };
	if (scene.actions.empty()) {
		return 0;
	}
	fuzz_in_iteration = true;
	if (setjmp(fuzz_recovery) == 0) {
		if (rotation_check(welt, { scene }, false) > 0) {
			for (const tool_action_t &a : scene.actions) {
				fprintf(stderr, "fuzz_rotation: tool 0x%04x param '%s' corner %d modifiers %d player %d clicks",
					a.tool_id, a.param.c_str(), (int)a.corner, (int)a.modifiers, (int)a.player);
				for (koord k : a.clicks) {
					fprintf(stderr, " %s", k.get_str());
				}
				fprintf(stderr, "\n");
			}
			abort();
		}
	}
	fuzz_in_iteration = false;
	return 0;
}
