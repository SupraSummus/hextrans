/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include <string>
#include "../../dataobj/tabfile.h"
#include "../../dataobj/ribi.h"
#include "../tunnel_desc.h"
#include "obj_node.h"
#include "text_writer.h"
#include "xref_writer.h"
#include "imagelist_writer.h"
#include "skin_writer.h"
#include "get_waytype.h"
#include "hex_keys.h"
#include "tunnel_writer.h"

using std::string;

void tunnel_writer_t::write_obj(FILE* fp, obj_node_t& parent, tabfileobj_t& obj)
{
	const sint32 topspeed    = obj.get_int("topspeed",       999);
	const sint64 price       = obj.get_int64("cost",           0);
	const sint64 maintenance = obj.get_int64("maintenance", 1000);
	const uint8  wtyp        = get_waytype(obj.get("waytype"));
	const uint16 axle_load   = obj.get_int("axle_load",   9999);

	// timeline
	uint16 intro_date  = obj.get_int("intro_year", DEFAULT_INTRO_YEAR) * 12;
	intro_date += obj.get_int("intro_month", 1) - 1;

	uint16 retire_date  = obj.get_int("retire_year", DEFAULT_RETIRE_YEAR) * 12;
	retire_date += obj.get_int("retire_month", 1) - 1;

	// 6 hex edges from `hex_keys::edge_names` for portal direction,
	// named by the low edge as bridge ramps are; upstream named the
	// high edge, so a square-era pak draws its portals turned.  The
	// broad-portal `add[]` (left / right / middle neighbour) is
	// orthogonal.  Order must stay in sync with
	// `tunnel_desc_t::slope_index`.
	static const char* const add[] = { "", "l", "r", "m" };
	// Image of one portal, `<pos>image[<edge><add>][<season>]`,
	// or without the season index for season 0.
	auto portal = [&](uint8 pos, uint8 edge, uint8 j, uint8 season) -> string {
		char buf[40];
		sprintf(buf, "%simage[%s%s][%d]", pos ? "back" : "front", hex_keys::edge_names[edge], add[j], season);
		string str = obj.get(buf);
		if (str.empty() && season == 0) {
			sprintf(buf, "%simage[%s%s]", pos ? "back" : "front", hex_keys::edge_names[edge], add[j]);
			str = obj.get(buf);
		}
		return str;
	};
	// Snow images and broad portals are there if any portal has them:
	// a pak may have no art for some edges.
	auto any_portal = [&](uint8 j, uint8 season) {
		for(  uint8 pos = 0;  pos < 2;  pos++  ) {
			for(  uint8 i = 0;  i < 6;  i++  ) {
				if(  !portal(pos, i, j, season).empty()  ) {
					return true;
				}
			}
		}
		return false;
	};
	const sint8 number_of_seasons = any_portal(0, 1) ? 1 : 0;
	const uint8 number_portals = any_portal(1, 0) ? 4 : 1;

	obj_node_t node(this, 32, &parent);

	node.write_version(fp, 6);
	node.write_sint32(fp, topspeed);
	node.write_sint64(fp, price);
	node.write_sint64(fp, maintenance);
	node.write_uint8 (fp, wtyp);
	node.write_uint16(fp, intro_date);
	node.write_uint16(fp, retire_date);
	node.write_uint16(fp, axle_load);
	node.write_sint8 (fp, number_of_seasons);

	write_name_and_copyright(fp, node, obj);

	// and now the images
	slist_tpl<string> backkeys;
	slist_tpl<string> frontkeys;

	slist_tpl<string> cursorkeys;
	cursorkeys.append(string(obj.get("cursor")));
	cursorkeys.append(string(obj.get("icon")));

	for(  uint8 season = 0;  season <= number_of_seasons;  season++  ) {
		for(  uint8 pos = 0;  pos < 2;  pos++  ) {
			for(  uint8 j = 0;  j < number_portals;  j++  ) {
				for(  uint8 i = 0;  i < 6;  i++  ) {
					(pos ? &backkeys : &frontkeys)->append(portal(pos, i, j, season));
				}
			}
		}

		imagelist_writer_t::instance()->write_obj(fp, node, backkeys);
		imagelist_writer_t::instance()->write_obj(fp, node, frontkeys);

		backkeys.clear();
		frontkeys.clear();

		if(season == 0) {
			cursorskin_writer_t::instance()->write_obj(fp, node, obj, cursorkeys);
		}
	}

	const string str = obj.get("way");
	if (!str.empty()) {
		xref_writer_t::instance()->write_obj(fp, node, obj_way, str.c_str(), false);
		node.write_sint8(fp, 1);
	}
	else {
		node.write_sint8(fp, 0);
	}

	node.write_sint8(fp, (number_portals==4));

	cursorkeys.clear();

	node.check_and_write_header(fp);
}
