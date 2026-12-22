/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_WRITER_SPRITE_DIR_KEYS_H
#define DESCRIPTOR_WRITER_SPRITE_DIR_KEYS_H


#include <string>

#include "../../dataobj/tabfile.h"
#include "../sprite_dir.h"


/// The names of the directions in the image keys of an object that moves.
struct sprite_dir_keys_t
{
	const char *const *names;
	uint8 count;

	bool is_hex() const { return is_hex_art(count); }

	/// The names an object uses, by the key @p format with a name for its %s.
	/// Hex and square art share names such as "n" with different meanings;
	/// only hex art has an image for the chord of a bend.
	static sprite_dir_keys_t of(tabfileobj_t &obj, const char *format)
	{
		// in the order of ribi_t::dir
		static const char *const hex[SPRITE_DIRS] = {
			"se", "se_s", "s", "s_sw", "sw", "sw_nw", "nw", "nw_n", "n", "n_ne", "ne", "se_ne"
		};
		// in the order of sprite_index()
		static const char *const square[8] = {
			"s", "w", "sw", "se", "n", "e", "ne", "nw"
		};
		char buf[40];
		sprintf(buf, format, hex[ribi_t::dir_se_s]);
		if(  *obj.get(buf)  ) {
			return { hex, SPRITE_DIRS };
		}
		return { square, 8 };
	}
};

#endif
