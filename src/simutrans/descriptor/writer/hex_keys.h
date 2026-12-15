/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_WRITER_HEX_KEYS_H
#define DESCRIPTOR_WRITER_HEX_KEYS_H

/*
 * Key names of the bridge and tunnel writers (`image[n_s]`, `start[n]`).
 * Other writers take theirs from `way_image_keys.h`, which spells an
 * axis from its edges (`s_n`); TODO.md "Bridge axis keys" retires these.
 */
namespace hex_keys {
	/// 3 hex way-axes for segment / pillar-style entries.
	extern const char* const axis_names[3];

	/// 6 hex edges for start / ramp / portal-style entries, in the
	/// order N, S, NE, SE, SW, NW.  Matches `bridge_desc_t::img_t`'s
	/// `*_Start` / `*_Ramp` enum order.
	extern const char* const edge_names[6];
}

#endif
