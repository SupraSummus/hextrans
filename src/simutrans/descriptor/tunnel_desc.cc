/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include <stdio.h>

#include "../dataobj/ribi.h"
#include "tunnel_desc.h"


// Narrow, wide and double slopes of the same edge share the portal;
// the tunnel builder cuts its mouths into the double one at the default
// `way_height_clearance` 2.
int tunnel_desc_t::slope_index(slope_t::type slope)
{
	if(  !slope_t::is_axis_ramp(slope)  ) {
		return -1;
	}
	const ribi_t::ribi low_edge = ribi_t::backward( ribi_type(slope) );
	for(  uint8 i = 0;  i < 6;  i++  ) {
		if(  get_edge(i) == low_edge  ) {
			return i;
		}
	}
	return -1;
}


waytype_t tunnel_desc_t::get_finance_waytype() const
{
	return ((get_way_desc() && (get_way_desc()->get_styp() == type_tram)) ? tram_wt : get_waytype()) ;
}
