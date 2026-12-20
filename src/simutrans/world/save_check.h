/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef WORLD_SAVE_CHECK_H
#define WORLD_SAVE_CHECK_H


class karte_t;

/**
 * Checks what a world loaded from a save holds against what the loaded
 * pakset would build, one kind of object after another,
 * and prints one "savecheck: KIND NAME at POS: FAULT" line per fault
 * and a count of faults per kind.
 * With @p repair the world is made to agree with the pakset:
 * a faulty object is rebuilt as the pakset has it,
 * or removed where it cannot be.
 * Returns the number of faults found, the same with @p repair as without.
 */
unsigned save_check(karte_t *welt, bool repair);

#endif
