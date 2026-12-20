/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "rotation_check.h"

#include <algorithm>
#include <iterator>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "simworld.h"
#include "simplan.h"
#include "../simhalt.h"
#include "../simdebug.h"
#include "../builder/brueckenbauer.h"
#include "../builder/hausbauer.h"
#include "../builder/tunnelbauer.h"
#include "../builder/wegbauer.h"
#include "../dataobj/environment.h"
#include "../dataobj/koord.h"
#include "../dataobj/map_shape.h"
#include "../dataobj/ribi.h"
#include "../dataobj/settings.h"
#include "../descriptor/bridge_desc.h"
#include "../descriptor/building_desc.h"
#include "../descriptor/tunnel_desc.h"
#include "../descriptor/way_desc.h"
#include "../ground/grund.h"
#include "../obj/gebaeude.h"
#include "../obj/way/weg.h"
#include "../player/finance.h"
#include "../player/simplay.h"
#include "../script/api_param.h"
#include "../simconst.h"
#include "../tool/simmenu.h"
#include "../tool/tool_action.h"
#include "../utils/simrandom.h"


std::vector<rotation_scene_t> rotation_check_scenes(const karte_t *welt)
{
	const uint16 year_month = welt->get_timeline_year_month();
	const way_desc_t *road = way_builder_t::weg_search( road_wt, 50, year_month, type_flat );
	const building_desc_t *stop = hausbauer_t::get_desc( "BusStop" );
	const building_desc_t *depot = hausbauer_t::get_desc( "CarDepot" );
	const bridge_desc_t *bridge = bridge_builder_t::find_bridge( road_wt, 50, year_month );
	const tunnel_desc_t *tunnel = tunnel_builder_t::get_tunnel_desc( road_wt, 50, year_month );
	const building_desc_t *harbour = hausbauer_t::get_desc( "ShipStop" );
	// a harbour with images for its platform ends
	const building_desc_t *freight_harbour = hausbauer_t::get_desc( "FreightShipStop" );
	// a 2x1 station building with two layouts
	const building_desc_t *station = hausbauer_t::get_desc( "VictorianStation" );
	if(  !road  ||  !stop  ||  !depot  ||  !bridge  ||  !tunnel  ||  !harbour  ||  !freight_harbour  ||  !station  ) {
		dbg->fatal( "rotation_check_scenes()", "needs a road, bridge, tunnel, BusStop, CarDepot, ShipStop, FreightShipStop and VictorianStation (pak64)" );
	}
	const std::string road_param = std::string( road->get_name() ) + ",";
	auto way = [&]( koord from, koord to ) {
		return tool_action_t{ GENERAL_TOOL | TOOL_BUILD_WAY, road_param, { from, to } };
	};
	auto straight = []( tool_action_t action ) {
		action.modifiers = tool_t::WFL_CTRL;
		return action;
	};
	auto slope = [&]( koord at, int s ) {
		return tool_action_t{ GENERAL_TOOL | TOOL_SETSLOPE, std::to_string( s ), { at } };
	};
	auto water = [&]( koord from, koord to ) {
		return tool_action_t{ GENERAL_TOOL | TOOL_SET_CLIMATE, std::to_string( water_climate ), { from, to } };
	};
	auto corner_up = [&]( koord at, hex_corner_t::type corner ) {
		return tool_action_t{ GENERAL_TOOL | TOOL_RAISE_LAND, "", { at }, corner };
	};
	auto corner_down = [&]( koord at, hex_corner_t::type corner ) {
		return tool_action_t{ GENERAL_TOOL | TOOL_LOWER_LAND, "", { at }, corner };
	};
	const koord centre( 0, 0 );
	const koord se( 1, 0 );
	const koord s( 0, 1 );
	const koord ne( 1, -1 );
	// a raised centre and a ramp up to it from the north-west
	const tool_action_t raise = slope( centre, ALL_UP_SLOPE );
	const tool_action_t ramp = slope( -se, slope_type( se ) );

	// The six rotations take a scene in every direction,
	// so one scene per shape.
	return {
		{ "way off the axes",      { way( koord(-2, 0), koord(1, 2) ) } },
		{ "straight way off the axes", { straight( way( koord(-2, 0), koord(1, 2) ) ) } },
		{ "way with a 60 bend",    { way( koord(-2, 0), centre ), way( centre, koord(0, 2) ) } },
		{ "way with a 120 bend",   { way( koord(-2, 0), centre ), way( centre, koord(-2, 2) ) } },
		{ "stop at a way end",     { way( koord(-2, 0), centre ), { GENERAL_TOOL | TOOL_BUILD_STATION, stop->get_name(), { centre } } } },
		{ "through stop",          { way( koord(-2, 0), koord(2, 0) ), { GENERAL_TOOL | TOOL_BUILD_STATION, stop->get_name(), { centre } } } },
		{ "depot at a way end",    { way( koord(-2, 0), centre ), { GENERAL_TOOL | TOOL_BUILD_DEPOT, depot->get_name(), { centre } } } },
		{ "way up a set slope",    { raise, ramp, way( koord(-2, 0), centre ) } },
		{ "slope under a way end", { way( koord(-2, 0), centre ), raise } },
		{ "bridge over a way",     { way( koord(0, -1), koord(0, 1) ), { GENERAL_TOOL | TOOL_BUILD_BRIDGE, bridge->get_name(), { koord(-2, 0), koord(2, 0) } } } },
		{ "tunnel through a hill", { raise, ramp, slope( se, slope_type( -se ) ), { GENERAL_TOOL | TOOL_BUILD_TUNNEL, tunnel->get_name(), { -se } } } },
		{ "corners up and down",   { corner_up( centre, hex_corner_t::E ), corner_up( centre, hex_corner_t::E ),
		                             corner_up( se, hex_corner_t::SW ), corner_down( centre, hex_corner_t::E ) } },
		{ "harbour on a shore",    { water( se, se + se ), slope( centre, slope_type( -se ) ), { GENERAL_TOOL | TOOL_BUILD_STATION, harbour->get_name(), { centre } } } },
		// a narrow and a wide slope are two shore tiles that meet beside S water
		{ "harbours along a shore", { water( s, s ), water( se, se ),
		                             slope( centre, slope_t::south_narrow ), slope( ne, slope_t::south_wide ),
		                             { GENERAL_TOOL | TOOL_BUILD_STATION, freight_harbour->get_name(), { centre } },
		                             { GENERAL_TOOL | TOOL_BUILD_STATION, freight_harbour->get_name(), { ne } } } },
		{ "headquarters",          { { GENERAL_TOOL | TOOL_HEADQUARTER, "", { centre } } } },
		{ "station building beside a stop", { way( koord(-2, 0), koord(2, 0) ), { GENERAL_TOOL | TOOL_BUILD_STATION, stop->get_name(), { centre } },
		                             { GENERAL_TOOL | TOOL_BUILD_STATION, station->get_name(), { koord(0, 1) } } } },
	};
}


namespace {

/// Differences printed per scene, step and direction.
const unsigned PRINTED = 8;

/// How a build tells an action that fails, before its number.
const char FAILS[] = "fails: action ";


using script_api::coordinate_transform_t;

/// The world tile of a tile @p k of the map as a script sees it.
koord world(koord k) { coordinate_transform_t::koord_sq2w( k ); return k; }

/// Tiles, directions and slopes of the world as a script sees them.
koord seen(koord k) { coordinate_transform_t::koord_w2sq( k ); return k; }
ribi_t::ribi seen(ribi_t::ribi r) { coordinate_transform_t::ribi_w2sq( r ); return r; }
slope_t::type seen(slope_t::type s) { coordinate_transform_t::slope_w2sq( s ); return s; }


koord3d ground(const karte_t *welt, koord k)
{
	const grund_t *gr = welt->lookup_kartenboden( k );
	if(  !gr  ) {
		dbg->fatal( "rotation_check()", "a scene leaves the map at %s", k.get_str() );
	}
	return gr->get_pos();
}


/// Clicks @p action, at steps from @p centre, as a script does
/// (api_command.cc); returns the tool's error, or "" if it worked.
std::string run(karte_t *welt, const tool_action_t &action, koord centre)
{
	player_t *player = welt->get_player( action.player );
	tool_t *tool = action.pick();
	tool->flags |= tool_t::WFL_SCRIPT;
	const uint8 flags = tool->flags;
	const char *err = tool->init( player ) ? NULL : "init failed";
	// init() may reset them
	tool->flags = flags;
	for(  size_t i = 0;  err == NULL  &&  i < action.clicks.size();  i++  ) {
		bool suspended = false;
		err = welt->call_work_api( tool, player, ground( welt, world( centre + action.clicks[i] ) ), suspended );
	}
	const std::string result = err ? err : "";
	delete tool;
	return result;
}


/// What the world holds as a script sees it, one line per fact.
std::vector<std::string> describe(const karte_t *welt)
{
	std::vector<std::string> lines;
	char buf[256];
	for(  uint8 i = 0;  i < MAX_PLAYER_COUNT;  i++  ) {
		if(  const player_t *player = welt->get_player( i )  ) {
			lines.push_back( "player " + std::to_string( i ) + " balance " + std::to_string( player->get_finance()->get_account_balance() ) );
		}
	}
	welt->for_each_tile( [&]( koord k ) {
		const planquadrat_t *plan = welt->access_nocheck( k );
		for(  unsigned i = 0;  i < plan->get_boden_count();  i++  ) {
			const grund_t *gr = plan->get_boden_bei( i );
			const koord at = seen( k );
			const std::string where = std::to_string( at.x ) + "," + std::to_string( at.y ) + "," + std::to_string( gr->get_pos().z ) + " ";

			const halthandle_t halt = gr->get_halt();
			const koord halt_at = halt.is_bound() ? seen( halt->get_basis_pos() ) : koord::invalid;
			snprintf( buf, sizeof(buf), "ground %d slope %d way slope %d halt %s",
				(int)gr->get_typ(), (int)seen( gr->get_grund_hang() ),
				(int)seen( gr->get_weg_hang() ), halt_at.get_str() );
			lines.push_back( where + buf );

			for(  uint8 n = 0;  n < gr->obj_count();  n++  ) {
				const obj_t *obj = gr->obj_bei( n );
				snprintf( buf, sizeof(buf), "obj %d owner %d", (int)obj->get_typ(), (int)obj->get_owner_nr() );
				std::string line = where + buf;
				if(  const weg_t *w = dynamic_cast<const weg_t *>( obj )  ) {
					snprintf( buf, sizeof(buf), " way %s ribi %d", w->get_desc()->get_name(), (int)seen( w->get_ribi_unmasked() ) );
					line += buf;
				}
				else if(  const gebaeude_t *gb = dynamic_cast<const gebaeude_t *>( obj )  ) {
					// not the tile, whose layout folds NE and SW in a pak with fewer than six
					const building_desc_t *desc = gb->get_tile()->get_desc();
					snprintf( buf, sizeof(buf), " building %s facing %d", desc->get_name(), (int)seen( gb->get_facing() ) );
					line += buf;
					if(  desc->has_platform_ends()  ) {
						// as the edges they lie across: a through stop's bits 2 and 4 do not turn with the map
						const uint8 ends = desc->get_platform_ends( gb->get_tile()->get_layout() );
						ribi_t::ribi open = ribi_t::none;
						for(  uint8 e = 0;  e < 6;  e++  ) {
							if(  ends & desc->get_platform_end( gb->get_facing(), ribi_t::nesw[e] )  ) {
								open |= ribi_t::nesw[e];
							}
						}
						snprintf( buf, sizeof(buf), " open ends %d", (int)seen( open ) );
						line += buf;
					}
				}
				lines.push_back( line );
			}
		}
	} );
	return lines;
}


/// Builds @p scene in a fresh world turned by @p steps × 60°,
/// as a script sees the world at its rotation 0;
/// returns what the actions answered and the world as the script sees it, sorted.
std::vector<std::string> build(karte_t *welt, settings_t &sets, const rotation_scene_t &scene, int steps)
{
	// the same random numbers in every build
	setsimrand( sets.get_map_number(), sets.get_map_number() );
	welt->init( &sets, NULL );
	welt->rotate( (uint8)steps );
	// as a script started now does
	coordinate_transform_t::initialize();
	const koord centre = coordinate_transform_t::map_shape().get_centre();

	std::vector<std::string> lines;
	for(  size_t i = 0;  i < scene.actions.size();  i++  ) {
		const std::string err = run( welt, scene.actions[i], centre );
		if(  !err.empty()  ) {
			lines.push_back( FAILS + std::to_string( i ) + ": " + err );
		}
	}

	const std::vector<std::string> world = describe( welt );
	lines.insert( lines.end(), world.begin(), world.end() );
	std::sort( lines.begin(), lines.end() );
	return lines;
}


/// Prints the first lines of @p a that @p b lacks; returns how many there are.
unsigned report(const char *scene, int steps, const char *verb, const std::vector<std::string> &a, const std::vector<std::string> &b)
{
	std::vector<std::string> only_a;
	std::set_difference( a.begin(), a.end(), b.begin(), b.end(), std::back_inserter( only_a ) );
	for(  size_t i = 0;  i < only_a.size()  &&  i < PRINTED;  i++  ) {
		fprintf( stderr, "rotationcheck: %s step %d %s %s\n", scene, steps, verb, only_a[i].c_str() );
	}
	return (unsigned)only_a.size();
}

} // namespace


unsigned rotation_check(karte_t *welt, const std::vector<rotation_scene_t> &scenes, bool must_work)
{
	settings_t sets = welt->get_settings();
	// bare ground, which holds only what a scene builds
	sets.set_tree_distribution( settings_t::TREE_DIST_NONE );
	env_t::ground_object_probability = 0;
	env_t::moving_object_probability = 0;

	unsigned total = 0;
	for(  const rotation_scene_t &scene : scenes  ) {
		const char *name = scene.name.c_str();
		unsigned problems = 0;
		const std::vector<std::string> reference = build( welt, sets, scene, 0 );
		for(  const std::string &line : reference  ) {
			if(  must_work  &&  line.compare( 0, strlen( FAILS ), FAILS ) == 0  ) {
				fprintf( stderr, "rotationcheck: %s step 0 %s\n", name, line.c_str() );
				problems++;
			}
		}
		for(  int steps = 1;  steps < 6;  steps++  ) {
			const std::vector<std::string> turned = build( welt, sets, scene, steps );
			problems += report( name, steps, "lacks", reference, turned );
			problems += report( name, steps, "adds", turned, reference );
		}
		fprintf( stderr, "rotationcheck: scene %s: %u problems\n", name, problems );
		total += problems;
	}
	fprintf( stderr, "rotationcheck: %u scenes, %u problems\n", (unsigned)scenes.size(), total );
	return total;
}
