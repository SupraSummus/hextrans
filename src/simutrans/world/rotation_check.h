/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef WORLD_ROTATION_CHECK_H
#define WORLD_ROTATION_CHECK_H


#include <string>
#include <vector>

#include "../tool/tool_action.h"


class karte_t;

/// Actions a script plays in turn.
struct rotation_scene_t
{
	std::string name;
	std::vector<tool_action_t> actions;
};

/// The scenes of -rotationcheck, from the objects of pak64.
std::vector<rotation_scene_t> rotation_check_scenes(const karte_t *welt);

/**
 * Builds each of @p scenes six times,
 * each in a fresh copy of the map @p welt is, turned by a further 60°,
 * clicking as a script does that sees the map unturned,
 * and compares the worlds, and what the actions answered,
 * as that script sees them.
 * One "rotationcheck: SCENE step N" line per difference (the first few),
 * one "rotationcheck: scene SCENE" line per scene
 * and a summary line, for tools/rotation_check.py.
 * Returns the number of differences;
 * if @p must_work, an action that fails in the unturned world counts as one.
 */
unsigned rotation_check(karte_t *welt, const std::vector<rotation_scene_t> &scenes, bool must_work);


#endif
