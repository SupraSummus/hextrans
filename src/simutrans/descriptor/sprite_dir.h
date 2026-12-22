/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_SPRITE_DIR_H
#define DESCRIPTOR_SPRITE_DIR_H


#include "../dataobj/ribi.h"


/// Images of an object that moves: one per heading (ribi_t::dir).
/// documentation/moving-object-art.md says how each is drawn.
static const uint8 SPRITE_DIRS = 12;


/// The heading an object is shown in where it has none,
/// as in the depot and other windows.
static const ribi_t::dir SPRITE_DIR_ICON = ribi_t::dir_sw;


/// Heading of an object whose vehicle_base_t::direction is @p direction:
/// an edge, or the two edges of a 60 degree bend for its chord.
inline ribi_t::dir sprite_dir_of(ribi_t::ribi direction)
{
	for(  uint8 i = 0;  i < 6;  i++  ) {
		const ribi_t::ribi edge = (ribi_t::ribi)(1 << i);
		if(  direction == edge  ) {
			return 2*i;
		}
		if(  direction == (edge | (ribi_t::ribi)(1 << (i + 1) % 6))  ) {
			return 2*i + 1;
		}
	}
	return SPRITE_DIR_ICON;
}


/// True if a list of @p count images has one per heading,
/// false if it is art drawn for the square grid.  That can count more than
/// twelve: old makeobj padded animated pedestrians with empty lists.
inline bool is_hex_art(uint16 count) { return count == SPRITE_DIRS; }


/**
 * Index of the image for @p dir in a list of @p count.
 *
 * Art drawn for the square grid has 8 images, or 4 for an object that looks
 * the same from both ends, in the order S, W, SW, SE, N, E, NE, NW.  Each
 * name is a heading on screen in the 2:1 dimetric view: N runs up the
 * right-hand diagonal (2,-1), E (2,1), S (-2,1), W (-2,-1), NE straight
 * right, SE straight down, SW left, NW up.  A heading takes the image whose
 * screen heading is nearest to its own under display/hex_proj.h, up to 18
 * degrees off, not the image of the same name.
 * tools/hex_dir_test derives the table from hex_proj.h.
 */
inline uint8 sprite_index(ribi_t::dir dir, uint16 count)
{
	enum { S, W, SW, SE, N, E, NE, NW };
	static const uint8 square[SPRITE_DIRS] = { E, E, SE, S, S, SW, W, W, NW, N, N, NE };

	if(  is_hex_art(count)  ) {
		return dir;
	}
	return count > 4 ? square[dir] : square[dir] % 4;
}

#endif
