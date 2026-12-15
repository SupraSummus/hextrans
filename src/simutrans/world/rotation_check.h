/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef WORLD_ROTATION_CHECK_H
#define WORLD_ROTATION_CHECK_H


class karte_t;

/**
 * -rotationcheck: builds every scene of rotation_check.cc six times,
 * each in a fresh copy of the flat regular hexagon @p welt is,
 * turned by a further 60° about its centre,
 * and compares the worlds turned back;
 * every action has to work in every turn.
 * One "rotationcheck: SCENE step N" line per problem (the first few),
 * one "rotationcheck: scene SCENE" line per scene
 * and a summary line, for tools/rotation_check.py.
 */
void rotation_check(karte_t *welt);


#endif
