/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include <string.h>
#include "../simtypes.h"
#include "../simdebug.h"
#include "../ground/grund.h"
#include "marker.h"

marker_t marker_t::the_instance;
marker_t marker_t::second_instance;


void marker_t::init(int world_size_x, int world_size_y)
{
	// do not reallocate it, if same size ...
	cached_size_x = world_size_x;
	int new_bits_length = (world_size_x*world_size_y + bit_mask) / (bit_unit);

	if( bits_length != new_bits_length  ) {
		bits_length = new_bits_length;
		delete [] bits;
		if(bits_length) {
			bits = new unsigned char[bits_length];
		}
		else {
			bits = NULL;
		}
	}
	unmark_all();
}

marker_t& marker_t::instance(int world_size_x, int world_size_y)
{
	the_instance.init(world_size_x, world_size_y);
	return the_instance;
}

marker_t& marker_t::instance_second(int world_size_x, int world_size_y)
{
	second_instance.init(world_size_x, world_size_y);
	return second_instance;
}

marker_t::~marker_t()
{
	delete [] bits;
}

void marker_t::unmark_all()
{
	if(bits) {
		MEMZERON(bits, bits_length);
	}
	more.clear();
}

void marker_t::mark(const grund_t *gr)
{
	if(gr != NULL) {
		if(gr->ist_karten_boden()) {
			// ground level
			const int bit = gr->get_pos().y*cached_size_x+gr->get_pos().x;
			bits[bit/bit_unit] |= 1 << (bit & bit_mask);
		}
		else {
			more.set(gr, true);
		}
	}
}

void marker_t::unmark(const grund_t *gr)
{
	if(gr != NULL) {
		if(gr->ist_karten_boden()) {
			// ground level
			const int bit = gr->get_pos().y*cached_size_x+gr->get_pos().x;
			bits[bit/bit_unit] &= ~(1 << (bit & bit_mask));
		}
		else {
			more.remove(gr);
		}
	}
}

bool marker_t::is_marked(const grund_t *gr) const
{
	if(gr==NULL) {
		return false;
	}
	if(gr->ist_karten_boden()) {
		// ground level
		const int bit = gr->get_pos().y*cached_size_x+gr->get_pos().x;
		return (bits[bit/bit_unit] & (1 << (bit & bit_mask))) != 0;
	}
	else {
		return more.get(gr);
	}
}

bool marker_t::test_and_mark(const grund_t *gr)
{
	if(gr != NULL) {
		if(gr->ist_karten_boden()) {
			// ground level
			const int bit = gr->get_pos().y*cached_size_x+gr->get_pos().x;
			if ((bits[bit/bit_unit] & (1 << (bit & bit_mask))) != 0) {
				return true;
			}
			bits[bit/bit_unit] |= 1 << (bit & bit_mask);
		}
		else {
			return more.set(gr, true);
		}
	}
	return false;
}


dir_marker_t dir_marker_t::the_instance;
dir_marker_t dir_marker_t::second_instance;


void dir_marker_t::init(int world_size_x, int world_size_y)
{
	cached_size_x = world_size_x;
	const int new_length = world_size_x * world_size_y;
	if(  dirs_length != new_length  ) {
		dirs_length = new_length;
		delete [] dirs;
		dirs = dirs_length ? new ribi_t::ribi[dirs_length] : NULL;
	}
	if(  dirs  ) {
		MEMZERON(dirs, dirs_length);
	}
	more.clear();
}

dir_marker_t& dir_marker_t::instance(int world_size_x, int world_size_y)
{
	the_instance.init(world_size_x, world_size_y);
	return the_instance;
}

dir_marker_t& dir_marker_t::instance_second(int world_size_x, int world_size_y)
{
	second_instance.init(world_size_x, world_size_y);
	return second_instance;
}

dir_marker_t::~dir_marker_t()
{
	delete [] dirs;
}

bool dir_marker_t::is_marked(const grund_t *gr, ribi_t::ribi d) const
{
	if(  gr == NULL  ) {
		return false;
	}
	if(  gr->ist_karten_boden()  ) {
		return (dirs[gr->get_pos().y * cached_size_x + gr->get_pos().x] & d) != 0;
	}
	return (more.get(gr) & d) != 0;
}

bool dir_marker_t::test_and_mark(const grund_t *gr, ribi_t::ribi d)
{
	if(  gr == NULL  ) {
		return false;
	}
	ribi_t::ribi old;
	if(  gr->ist_karten_boden()  ) {
		ribi_t::ribi &cell = dirs[gr->get_pos().y * cached_size_x + gr->get_pos().x];
		old = cell;
		cell |= d;
	}
	else {
		old = more.get(gr);
		more.set(gr, (ribi_t::ribi)(old | d));
	}
	return (old & d) != 0;
}
