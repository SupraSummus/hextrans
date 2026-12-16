/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include <string>
#include "../../dataobj/tabfile.h"
#include "obj_node.h"
#include "obj_pak_exception.h"
#include "../bridge_desc.h"
#include "text_writer.h"
#include "imagelist_writer.h"
#include "skin_writer.h"
#include "get_waytype.h"
#include "../way_image_keys.h"
#include "bridge_writer.h"


// Key of @p img without the back / front prefix and season, e.g.
// `image[s_n]` or `ramp2[ne]`: its kind, then what it stands for.
static std::string image_key(bridge_desc_t::img_t img)
{
	std::string key;
	switch(  bridge_desc_t::single_height_of( bridge_desc_t::first_of_kind(img) )  ) {
		case bridge_desc_t::NS_Segment: key = "image";  break;
		case bridge_desc_t::N_Start:    key = "start";  break;
		case bridge_desc_t::N_Ramp:     key = "ramp";   break;
		default:                        key = "pillar"; break;
	}
	if(  img >= bridge_desc_t::NS_Segment2  ) {
		key += "2";
	}
	return key + "[" + way_image_keys::ribi_key( bridge_desc_t::get_ribi(img) ) + "]";
}


static void write_bridge_images(FILE* outfp, obj_node_t& node, tabfileobj_t& obj, int season)
{
	slist_tpl<std::string> backkeys;
	slist_tpl<std::string> frontkeys;

	// the imagelist is read by enum index, not by name
	for(  int img = 0;  img < bridge_desc_t::img_t_count;  img++  ) {
		std::string key = image_key( (bridge_desc_t::img_t)img );
		if(  season >= 0  ) {
			key += "[" + std::to_string(season) + "]";
		}
		backkeys.append( std::string( obj.get( ("back" + key).c_str() ) ) );

		// must append to front keys even if empty to keep order correct (but warn anyway)
		const std::string value = obj.get( ("front" + key).c_str() );
		frontkeys.append( value );
		if(  value.size() <= 2  ) {
			dbg->warning( obj_writer_t::last_name, "No front%s specified (might still work)", key.c_str() );
		}
	}

	imagelist_writer_t::instance()->write_obj( outfp, node, backkeys );
	imagelist_writer_t::instance()->write_obj( outfp, node, frontkeys );
	if(  season <= 0  ) {
		slist_tpl<std::string> cursorkeys;
		cursorkeys.append( std::string( obj.get("cursor") ) );
		cursorkeys.append( std::string( obj.get("icon") ) );

		cursorskin_writer_t::instance()->write_obj( outfp, node, obj, cursorkeys );

		cursorkeys.clear();
	}

	backkeys.clear();
	frontkeys.clear();
}


/// True if @p season has a straight image on any axis, back or front:
/// a pak may have no art for some.
static bool has_season(tabfileobj_t& obj, int season)
{
	for(  int img = bridge_desc_t::NS_Segment;  img < bridge_desc_t::N_Start;  img++  ) {
		const std::string key = image_key( (bridge_desc_t::img_t)img ) + "[" + std::to_string(season) + "]";
		if(  *obj.get( ("back" + key).c_str() )  ||  *obj.get( ("front" + key).c_str() )  ) {
			return true;
		}
	}
	return false;
}


void bridge_writer_t::write_obj(FILE *outfp, obj_node_t &parent, tabfileobj_t &obj)
{
	const waytype_t waytype        = get_waytype(obj.get("waytype"));
	const uint16 topspeed          = obj.get_int("topspeed", 999);
	const sint64 price             = obj.get_int64("cost", 0);
	const sint64 maintenance       = obj.get_int64("maintenance", 1000);
	const uint8  pillars_every     = obj.get_int_clamped("pillar_distance",     0, 0, UINT8_MAX); // distance==0 is off
	const uint8  pillar_asymmetric = obj.get_int_clamped("pillar_asymmetric",   0, 0, 1);         // middle of tile
	      uint8  max_length        = obj.get_int_clamped("max_lenght",          0, 0, UINT8_MAX); // max_lenght==0: unlimited
	             max_length        = obj.get_int_clamped("max_length", max_length, 0, UINT8_MAX); // with correct spelling
	const uint8  max_height        = obj.get_int_clamped("max_height",          0, 0, UINT8_MAX); // max_height==0: unlimited
	const uint16 axle_load         = obj.get_int_clamped("axle_load",        9999, 0, UINT16_MAX);
	const uint8  clip_below        = obj.get_int_clamped("clip_below", waytype!=powerline_wt, 0, 1); // clip ground below by default if not power bridge

	// timeline
	const uint16 intro_date  = 12*obj.get_int_clamped("intro_year",  DEFAULT_INTRO_YEAR,  0, INT32_MAX) + obj.get_int_clamped("intro_month",  1, 1, 12) - 1;
	const uint16 retire_date = 12*obj.get_int_clamped("retire_year", DEFAULT_RETIRE_YEAR, 0, INT32_MAX) + obj.get_int_clamped("retire_month", 1, 1, 12) - 1;

	obj_node_t node(this, 33, &parent);

	node.write_version(outfp, 11);
	node.write_uint16(outfp, topspeed);
	node.write_sint64(outfp, price);
	node.write_sint64(outfp, maintenance);
	node.write_uint8 (outfp, waytype);
	node.write_uint8 (outfp, pillars_every);
	node.write_uint8 (outfp, max_length);
	node.write_uint16(outfp, intro_date);
	node.write_uint16(outfp, retire_date);
	node.write_uint8 (outfp, pillar_asymmetric);
	node.write_uint16(outfp, axle_load);
	node.write_uint8 (outfp, max_height);
	node.write_uint8 (outfp, clip_below);

	sint8 number_of_seasons = 0;

	if (!has_season(obj, 0)) {
		node.write_uint8(outfp, number_of_seasons);
		write_name_and_copyright(outfp, node, obj);
		write_bridge_images( outfp, node, obj, -1 );
	}
	else {
		while(number_of_seasons < 2  &&  has_season(obj, number_of_seasons+1)) {
			number_of_seasons++;
		}

		node.write_uint8(outfp, number_of_seasons);
		write_name_and_copyright(outfp, node, obj);

		for(uint8 season = 0 ; season <= number_of_seasons ; season++) {
			write_bridge_images( outfp, node, obj, season );
		}
	}

	node.check_and_write_header(outfp);
}
