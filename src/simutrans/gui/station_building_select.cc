/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

/*
 * Building facing selector, when CTRL+Clicking over a building icon in menu
 */
#include "../world/simworld.h"
#include "../tool/simtool.h"
#include "simwin.h"
#include "../utils/cbuffer.h"
#include "station_building_select.h"
#include "components/gui_label.h"
#include "components/gui_building.h"

#include "../descriptor/building_desc.h"


// the facings of building layouts 0..5, see ribi_t::layout_to_ribi
static const char label_text[6][64] = {
	"sued",
	"suedost",
	"nord",
	"nordwest",
	"nordost",
	"suedwest"
};


tool_build_station_t station_building_select_t::tool=tool_build_station_t();


station_building_select_t::station_building_select_t(const building_desc_t *desc) :
	gui_frame_t( translator::translate("Choose direction") )
{
	this->desc = desc;

	set_table_layout(1,0);
	set_alignment(ALIGN_CENTER_H);

	gui_label_buf_t *lb = new_component<gui_label_buf_t>();
	lb->buf().printf( translator::translate("Width = %d, Height = %d"), desc->get_x(0), desc->get_y(0));
	lb->update();

	// the image array
	add_table(2,0);
	{
		for( sint16 i=0;  i<desc->get_facing_layouts();  i++ ) {
			const uint8 layout = desc->get_facing_layout(i);
			add_table(1,0)->set_alignment(ALIGN_CENTER_H);
			{
				const uint8 drawn = desc->faces_side() ? desc->get_side_layout(ribi_t::layout_to_ribi[layout]) : layout;
				image[i] = new_component<gui_building_t>(desc, drawn);
				image[i]->add_listener(this);

				actionbutton[i].init( button_t::roundbox | button_t::flexible, translator::translate(label_text[layout]) );
				actionbutton[i].add_listener(this);
				add_component(&actionbutton[i]);
			}
			end_table();
		}

	}
	end_table();

	reset_min_windowsize();
}


/**
 * This method is called if an action is triggered
 */
bool station_building_select_t::action_triggered( gui_action_creator_t *comp, value_t)
{
	for(int i=0; i<desc->get_facing_layouts(); i++) {
		const uint8 layout = desc->get_facing_layout(i);
		// not by the layout an image sends: two sides may show the same
		if(comp == &actionbutton[i]  ||  comp == image[i]) {
			static cbuffer_t default_str;
			default_str.clear();
			default_str.printf("%s,%i", desc->get_name(), layout );
			tool.set_default_param(default_str);
			welt->set_tool( &tool, welt->get_active_player() );
			destroy_win(this);
		}
	}
	return true;
}
