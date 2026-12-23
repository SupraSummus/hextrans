/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include <stdio.h>

#include "../simdebug.h"
#include "../world/simworld.h"
#include "simobj.h"
#include "../obj/way/schiene.h"
#include "../ground/grund.h"
#include "../display/simimg.h"
#include "../dataobj/ribi.h"
#include "../dataobj/loadsave.h"
#include "../dataobj/translator.h"
#include "../dataobj/environment.h"
#include "../gui/signal_info.h"
#include "../gui/simwin.h"
#include "../utils/cbuffer.h"

#include "signal.h"


signal_t::signal_t(loadsave_t *file) :
	roadsign_t(file)
{
	if(desc==NULL) {
		desc = roadsign_t::default_signal;
	}
	state = STATE_RED;
}


void signal_t::info(cbuffer_t & buf) const
{
	translator::get_obj_info(buf, desc->get_name());

	obj_t::info(buf);

	buf.printf("%s%s", translator::translate("\ndirection:")+1, ribi_t::names[get_dir()]);
	// copyright obmitted, signal dialog will show it
}


void signal_t::calc_image()
{
	foreground_image = IMG_EMPTY;
	image_id image = IMG_EMPTY;

	after_xoffset = 0;
	after_yoffset = 0;
	sint8 xoff = 0, yoff = 0;

	grund_t *gr = welt->lookup(get_pos());
	if(gr) {
		set_flag(obj_t::dirty);

		weg_t *sch = gr->get_weg(desc->get_wtyp()!=tram_wt ? desc->get_wtyp() : track_wt);
		if(sch) {
			ribi_t::ribi dir = sch->get_ribi_unmasked() & (~calc_mask());
			// an electrified signal has a second set of states after the plain ones
			uint16 row = state;
			const uint16 plain_states = (desc->is_pre_signal()  ||  desc->is_priority_signal()) ? 3 : 2;
			if(  sch->is_electrified()  &&  desc->get_states() >= 2*plain_states  ) {
				row += plain_states;
			}

			calc_dir_images( dir, row, image, xoff, yoff );
		}
	}
	set_xoff( xoff );
	set_yoff( yoff );
	set_image(image);
}


void signal_t::show_info()
{
	create_win( new signal_info_t( this ), w_info, (ptrdiff_t)this );
}
