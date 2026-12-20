/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef FUZZ_FUZZ_ACTIONS_H
#define FUZZ_FUZZ_ACTIONS_H


#include <stddef.h>
#include <stdint.h>
#include <vector>

#include "../simutrans/tool/tool_action.h"


class karte_t;


/*
 * Every byte string decodes into a sequence of actions,
 * so a harness needs no grammar library:
 * each action picks a tool a player can pick
 * and clicks near earlier clicks.
 * fuzz_command plays them as a client, fuzz_rotation as a script.
 */

/// Gathers the tools an action can pick, but those @p leave_out names;
/// once, after the engine stands up.
void collect_vocabulary(bool (*leave_out)(uint16_t tool_id) = NULL);

/// The actions @p data spells, each click fewer than @p reach steps from an earlier one.
std::vector<tool_action_t> decode_actions(const uint8_t *data, size_t size, int reach);

/// The bytes decode_actions reads back as @p actions;
/// fatal for actions it cannot spell.
std::vector<uint8_t> encode_actions(const std::vector<tool_action_t> &actions, int reach);

/// With SIMUTRANS_FUZZ_SEEDS set to an absolute directory,
/// writes the scenes of -rotationcheck there as @p reach spells them, and exits:
/// tools/fuzz.sh seeds the harness with them.
/// After collect_vocabulary, on a world of the pakset the scenes name.
void write_scene_seeds(const karte_t *welt, int reach);


#endif
