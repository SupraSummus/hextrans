/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include <string>
#include <vector>
#include "../../dataobj/tabfile.h"
#include "../roadsign_desc.h"
#include "../way_image_keys.h"
#include "obj_node.h"
#include "text_writer.h"
#include "imagelist_writer.h"
#include "roadsign_writer.h"
#include "get_waytype.h"
#include "skin_writer.h"


// The .dat key of a place, and that of the place whose image it takes if it has none
struct place_key_t {
	std::string key;
	std::string otherwise;
};


// a .dat names the places of a row of the image list, roadsign_desc_t::place:
// the six edges of a sign, each between the bends that turn clockwise and
// counter-clockwise to it, or the three axes of a private way sign's gate
static std::vector<place_key_t> place_keys(bool private_way)
{
	std::vector<place_key_t> keys;
	if(  private_way  ) {
		for(  int axis = 0;  axis < way_image_keys::AXES;  axis++  ) {
			const std::string key = way_image_keys::axis_key(axis);
			keys.push_back( { key, key } );
		}
	}
	else {
		for(  uint8 edge = 0;  edge < 6;  edge++  ) {
			const std::string key = way_image_keys::ribi_key(1 << edge);
			for(  const char *lean : { "_cw", "", "_ccw" }  ) {
				keys.push_back( { key + lean, key } );
			}
		}
	}
	return keys;
}


// parse "<name>[<place>][<state>]" for the states up to the first that has none
// of its keys, or @p states; a state that has one has all
static void parse_rows(slist_tpl<std::string>& list, tabfileobj_t& obj, const std::vector<place_key_t>& places, const char* name, uint8 states)
{
	for(  uint8 state = 0;  state < states;  state++  ) {
		std::vector<std::string> row;
		bool any = false;
		for(  const place_key_t &place : places  ) {
			char buf[64];
			sprintf(buf, "%s[%s][%i]", name, place.key.c_str(), state);
			if(  !*obj.get(buf)  ) {
				sprintf(buf, "%s[%s][%i]", name, place.otherwise.c_str(), state);
			}
			row.push_back(buf);
			any |= *obj.get(buf) != 0;
		}
		if(  !any  ) {
			return;
		}
		for(  const std::string &key : row  ) {
			const char* img = obj.get(key.c_str());
			if(  !*img  ) {
				dbg->fatal("roadsign_writer", "%s is missing!", key.c_str());
			}
			list.append(img);
		}
	}
}


// parse "<name>[<arms>][<state>]" into a light list, laid out as
// roadsign_desc_t::get_light_image_id reads it; a set of arms without a key
// has no image. Leaves the list empty and returns false if no key is there
static bool parse_light_images(slist_tpl<std::string>& keys, tabfileobj_t& obj, const char* name)
{
	bool any = false;
	for(  uint8 state = 0;  state < roadsign_desc_t::LIGHT_STATES;  state++  ) {
		for(  uint8 arms = 0;  arms < roadsign_desc_t::LIGHT_SLOTS;  arms++  ) {
			const bool one_half = (arms & ribi_t::upper_half) == 0  ||  (arms & ribi_t::lower_half) == 0;
			if(  arms == ribi_t::none  ||  !one_half  ) {
				keys.append("");
				continue;
			}
			char buf[64];
			sprintf(buf, "%s[%s][%i]", name, way_image_keys::ribi_key(arms).c_str(), state);
			const char* img = obj.get(buf);
			any |= *img != 0;
			keys.append(img);
		}
	}
	if(  !any  ) {
		keys.clear();
	}
	return any;
}


void roadsign_writer_t::write_obj(FILE* fp, obj_node_t& parent, tabfileobj_t& obj)
{
	const sint64           price       = obj.get_int64("cost",      500) * 100;
	const sint64           maintenance = obj.get_int64("maintenance", 0);
	const uint16           min_speed   = obj.get_int("min_speed",     0);
	const sint8            offset_left = obj.get_int("offset_left",  14);
	const uint8            wtyp        = get_waytype(obj.get("waytype"));
	roadsign_desc_t::types flags       = roadsign_desc_t::NONE;

	if(  obj.get_int("is_signal",0)   ) {
		flags = roadsign_desc_t::SIGN_SIGNAL;
		if(  obj.get_int("free_route",0)  ) {
			flags |= roadsign_desc_t::CHOOSE_SIGN;
		}
	}
	else if(  obj.get_int("is_presignal",0)   ) {
		flags = roadsign_desc_t::SIGN_PRE_SIGNAL;
	}
	else if(  obj.get_int("is_prioritysignal",0)   ) {
		flags = roadsign_desc_t::SIGN_PRIORITY_SIGNAL;
	}
	else if(  obj.get_int("is_longblocksignal",0)   ) {
		flags = roadsign_desc_t::SIGN_LONGBLOCK_SIGNAL;
	}
	else {
		// road or airsigns ...
		flags =
			(obj.get_int("single_way",         0) > 0 ? roadsign_desc_t::ONE_WAY               : roadsign_desc_t::NONE) |
			(obj.get_int("free_route",         0) > 0 ? roadsign_desc_t::CHOOSE_SIGN           : roadsign_desc_t::NONE) |
			(obj.get_int("is_private",         0) > 0 ? roadsign_desc_t::PRIVATE_ROAD          : roadsign_desc_t::NONE) |
			(obj.get_int("no_foreground",      0) > 0 ? roadsign_desc_t::ONLY_BACKIMAGE        : roadsign_desc_t::NONE) |
			(obj.get_int("end_of_choose",      0) > 0 ? roadsign_desc_t::END_OF_CHOOSE_AREA    : roadsign_desc_t::NONE);
	}
	// this causes unused entries to give a warning that they are ignored

	obj_node_t node(this, 28, &parent);

	node.write_version(fp, 8);
	node.write_uint16(fp, min_speed);
	node.write_sint64(fp, price);
	node.write_sint64(fp, maintenance);
	node.write_uint16(fp, flags);
	node.write_uint8 (fp, offset_left);
	node.write_uint8 (fp, wtyp);

	uint16 intro_date = obj.get_int("intro_year", DEFAULT_INTRO_YEAR) * 12;
	intro_date += obj.get_int("intro_month", 1) - 1;
	node.write_uint16(fp, intro_date);

	uint16 retire_date = obj.get_int("retire_year", DEFAULT_RETIRE_YEAR) * 12;
	retire_date += obj.get_int("retire_month", 1) - 1;
	node.write_uint16(fp, retire_date);

	write_name_and_copyright(fp, node, obj);

	// add the images
	const bool private_way = (flags & roadsign_desc_t::PRIVATE_ROAD) != 0;
	const bool signal = (flags & (roadsign_desc_t::SIGN_SIGNAL|roadsign_desc_t::SIGN_PRE_SIGNAL|roadsign_desc_t::SIGN_PRIORITY_SIGNAL|roadsign_desc_t::SIGN_LONGBLOCK_SIGNAL)) != 0;

	// keys of the square grid and of upstream's layouts, which no hex sign has
	static const struct { const char* keys[4]; const char* why; } retired[] = {
		{ { "image[w][0]", "image[e][0]" }, "a sign names its edges n, ne, se, s, sw and nw, where w and e were nw and se; a traffic light has lightimage[<arms>][<state>]" },
		{ { "image[ns][0]", "image[ew][0]" }, "a private way sign names its axes s_n, se_nw and sw_ne, where ns and ew were s_n and se_nw" },
		{ { "image[0]", "frontimage[0]" }, "images are named by place and state, image[<edge>][<state>]" },
		{ { "diagonal[0]", "diagonal[0][0]", "frontdiagonal[0]", "frontdiagonal[0][0]" }, "the hex grid has no diagonal ways" },
	};
	for(  const auto &r : retired  ) {
		for(  const char* key : r.keys  ) {
			if(  key  &&  *obj.get(key)  ) {
				dbg->fatal("roadsign_writer", "%s: %s", key, r.why);
			}
		}
	}

	// only a signal and a gate have more than one state
	const uint8 states = signal  ||  private_way ? 8 : 1;
	const std::vector<place_key_t> places = place_keys(private_way);
	if(  states == 1  &&  *obj.get("image[n][1]")  ) {
		dbg->fatal("roadsign_writer", "image[n][1]: drive-on-left images are image_left[<edge>][0] and frontimage_left[<edge>][0]");
	}

	static const char* const list_names[] = { "frontimage", "image_left", "frontimage_left" };
	slist_tpl<std::string> keys;
	slist_tpl<std::string> optional[roadsign_desc_t::LISTS];
	parse_rows(keys, obj, places, "image", states);
	for(  int list = roadsign_desc_t::LIST_FRONT;  list <= roadsign_desc_t::LIST_LEFT_FRONT;  list++  ) {
		parse_rows(optional[list], obj, places, list_names[list], states);
	}
	const bool traffic_light = !signal  &&  !private_way  &&  parse_light_images(optional[roadsign_desc_t::LIST_LIGHT], obj, "lightimage");
	if(  traffic_light  ) {
		parse_light_images(optional[roadsign_desc_t::LIST_LIGHT_LEFT], obj, "lightimage_left");
	}
	else if(  keys.empty()  ) {
		dbg->fatal("roadsign_writer", "image[%s][0] is missing!", places[0].otherwise.c_str());
	}

	if(  !optional[roadsign_desc_t::LIST_LEFT_FRONT].empty()  &&  optional[roadsign_desc_t::LIST_LEFT].empty()  ) {
		dbg->fatal("roadsign_writer", "frontimage_left needs image_left, as one set");
	}

	// any other length would silently shift the images instead of failing
	// here; the light lists always have their full length
	for(  int list = roadsign_desc_t::LIST_FRONT;  list <= roadsign_desc_t::LIST_LEFT_FRONT;  list++  ) {
		if(  !optional[list].empty()  &&  optional[list].get_count() != keys.get_count()  ) {
			dbg->fatal("roadsign_writer", "%i %s images given, but the sign needs %i!", optional[list].get_count(), list_names[list], keys.get_count());
		}
	}

	imagelist_writer_t::instance()->write_obj(fp, node, keys);

	// probably add some icons, if defined
	slist_tpl<std::string> cursorkeys;

	const char *c = obj.get("cursor"), *i=obj.get("icon");
	cursorkeys.append(c);
	cursorkeys.append(i);

	int last_list = -1;
	for(  int j=0;  j<roadsign_desc_t::LISTS;  j++  ) {
		if(  !optional[j].empty()  ) {
			last_list = j;
		}
	}
	if (*c || *i || last_list>=0) {
		// when optional lists follow, this node has to be written even if it is
		// empty: the lists are found by their position, and would take this one
		// otherwise
		cursorskin_writer_t::instance()->write_obj(fp, node, obj, cursorkeys);
	}

	// the optional lists, up to the last one this sign uses; the gaps in
	// between are written as empty lists so that a position never changes its
	// meaning. Last children, so that older versions of Simutrans ignore them
	for(  int j=0;  j<=last_list;  j++  ) {
		imagelist_writer_t::instance()->write_obj(fp, node, optional[j]);
	}

	node.check_and_write_header(fp);
}
