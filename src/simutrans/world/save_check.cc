/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "save_check.h"

#include <algorithm>
#include <stdio.h>

#include "simworld.h"
#include "simcity.h"
#include "simplan.h"
#include "../builder/hausbauer.h"
#include "../descriptor/building_desc.h"
#include "../dataobj/ribi.h"
#include "../ground/grund.h"
#include "../obj/gebaeude.h"
#include "../player/simplay.h"
#include "../tpl/vector_tpl.h"


namespace {

/**
 * The first tile of the building on @p gr, or NULL.
 * Factories are left out, which their factory builds,
 * and stops and depots, which their ways place.
 */
gebaeude_t *checked_building(grund_t *gr)
{
	gebaeude_t *gb = gr ? gr->find<gebaeude_t>() : NULL;
	if(  !gb  ||  gb->get_fabrik()  ||  gb->get_tile()->get_desc()->is_transport_building()  ) {
		return NULL;
	}
	return gb->get_first_tile() == gb ? gb : NULL;
}


/// Whether @p gb faces a side the pakset offers it:
/// one of the layouts a builder picks from, turned with the map.
bool is_offered(const karte_t *welt, const gebaeude_t *gb)
{
	const building_desc_t *desc = gb->get_tile()->get_desc();
	for(  uint8 j = 0;  j < desc->get_facing_layouts();  j++  ) {
		if(  desc->get_turned_layout(desc->get_facing_layout(j), welt->get_settings().get_rotation()) == gb->get_layout()  ) {
			return true;
		}
	}
	return false;
}


/// Whether each tile of the footprint of @p head, the tile at its origin,
/// holds the tile of the pakset there.
bool has_its_tiles(const karte_t *welt, const gebaeude_t *head)
{
	const building_desc_t *desc = head->get_tile()->get_desc();
	const uint8 layout = head->get_layout();
	const footprint_t fp = head->get_footprint();
	for(  koord d : fp  ) {
		const koord t = fp.tile_at(d);
		const building_tile_desc_t *tile = desc->get_tile(layout, t.x, t.y);
		const grund_t *gr = welt->lookup(head->get_pos() + d);
		const gebaeude_t *gb = gr ? gr->find<gebaeude_t>() : NULL;
		if(  gb  ?  gb->get_tile() != tile  ||  gb->get_facing() != head->get_facing()
		         :  tile->has_image()  ) {
			// hausbauer_t::build leaves out a tile without images
			return false;
		}
	}
	return true;
}


/// What keeps the building whose first tile is @p gb from being one the
/// pakset builds, or NULL.
const char *building_fault(const karte_t *welt, const gebaeude_t *gb)
{
	if(  gb->get_offset() != koord(0, 0)  ) {
		// the tile at the origin comes first in the footprint
		return "no tile at its origin";
	}
	if(  !is_offered(welt, gb)  ) {
		return "faces a side the pakset has no images for";
	}
	if(  !has_its_tiles(welt, gb)  ) {
		return "its tiles are not the pakset's";
	}
	return NULL;
}


/// 60° steps between the sides @p a and @p b, at most three.
sint32 turns_between(ribi_t::ribi a, ribi_t::ribi b)
{
	sint32 steps = 0;
	while(  steps < 6  &&  a != b  ) {
		a = ribi_t::rotate60(a);
		steps++;
	}
	return min(steps, 6 - steps);
}


/**
 * How many tiles of town houses a building with footprint @p fp at @p o
 * would take, or -1 where it cannot stand.
 * It stands on land footprint_is_free would build on,
 * and on the houses of a town, which grows them again.
 */
sint32 houses_in_the_way(const karte_t *welt, koord o, const footprint_t &fp)
{
	const grund_t *first = welt->lookup_kartenboden(o + fp.at(fp.first()));
	if(  !first  ) {
		return -1;
	}
	const sint16 base_h = first->get_hoehe();
	const sint16 max_h = base_h + slope_t::max_diff(first->get_grund_hang());
	sint32 houses = 0;
	for(  koord d : fp  ) {
		if(  welt->tile_is_free(o + d, base_h, max_h, ALL_CLIMATES)  ) {
			continue;
		}
		const grund_t *gr = welt->lookup_kartenboden(o + d);
		const gebaeude_t *gb = gr ? gr->find<gebaeude_t>() : NULL;
		if(  !gb  ||  !gb->is_city_building()  ||  (gr->get_hoehe() != base_h  &&  gr->get_hoehe() != max_h)  ) {
			return -1;
		}
		houses++;
	}
	return houses;
}


/**
 * The layout a building of @p desc that stood on @p old facing @p facing
 * is built again in, facing a side the pakset offers, and its @p origin;
 * -1 where it fits nowhere.
 * Of the places it could stand, it takes the one that, in this order,
 * takes the fewest tiles of town houses, covers the most of @p old,
 * turns it the least, keeps the most of the tiles along the side it faced
 * and then along the next side clockwise;
 * all of these turn with the map, so a turned map picks the same place.
 * A townhall keeps the tile @p city is named on.
 */
int best_place(const karte_t *welt, const building_desc_t *desc, const vector_tpl<koord> &old, ribi_t::ribi facing, const stadt_t *city, koord &origin)
{
	const koord front(facing), side(ribi_t::rotate60(facing));
	int best_layout = -1;
	sint32 best[5] = {};
	for(  uint8 j = 0;  j < desc->get_facing_layouts();  j++  ) {
		const uint8 layout = desc->get_turned_layout(desc->get_facing_layout(j), welt->get_settings().get_rotation());
		const footprint_t fp = desc->get_footprint(layout);
		const sint32 turns = turns_between(desc->get_facing(layout), facing);
		for(  koord c : old  ) {
			for(  koord d : fp  ) {
				const koord o = c - d;
				if(  desc->is_townhall()  &&  city  &&  !fp.contains(city->get_pos() - o)  ) {
					continue;
				}
				const sint32 houses = houses_in_the_way(welt, o, fp);
				if(  houses < 0  ) {
					continue;
				}
				sint32 overlap = 0, front_kept = 0, side_kept = 0;
				for(  koord e : fp  ) {
					if(  old.is_contained(o + e)  ) {
						overlap++;
						front_kept += !old.is_contained(o + e + front);
						side_kept += !old.is_contained(o + e + side);
					}
				}
				// the larger the better, the first that differs decides
				const sint32 score[5] = { -houses, overlap, -turns, front_kept, side_kept };
				if(  best_layout < 0  ||  std::lexicographical_compare(best, best + 5, score, score + 5)  ) {
					best_layout = layout;
					origin = o;
					std::copy(score, score + 5, best);
				}
			}
		}
	}
	return best_layout;
}


/**
 * Removes the building whose first tile is @p gb
 * and builds it again in the best_place for it.
 * Returns whether it was built again.
 */
bool rebuild(karte_t *welt, gebaeude_t *gb)
{
	const building_desc_t *desc = gb->get_tile()->get_desc();
	player_t *owner = gb->get_owner();
	stadt_t *city = gb->get_stadt();
	const ribi_t::ribi facing = gb->get_facing();
	// hausbauer_t::remove takes a player's headquarters with it
	const short hq_level = desc->is_headquarters() ? owner->get_headquarter_level() : 0;
	// without the tile at its origin, it is what is left of a building
	// whose tiles the pakset changed; the part with the origin is built again
	const bool whole = gb->get_offset() == koord(0, 0);

	vector_tpl<grund_t *> tiles;
	gb->get_tile_list(tiles);
	vector_tpl<koord> old;
	for(  grund_t *gr : tiles  ) {
		old.append(gr->get_pos().get_2d());
	}
	hausbauer_t::remove(NULL, gb);
	if(  !whole  ||  (desc->is_city_building()  &&  !city)  ) {
		// a town builds its houses (hausbauer_t::build)
		return false;
	}

	koord origin;
	const int layout = best_place(welt, desc, old, facing, city, origin);
	if(  layout < 0  ) {
		return false;
	}
	for(  koord d : desc->get_footprint(layout)  ) {
		if(  gebaeude_t *house = welt->lookup_kartenboden(origin + d)->find<gebaeude_t>()  ) {
			hausbauer_t::remove(NULL, house);
		}
	}
	gebaeude_t *built = hausbauer_t::build(owner, origin, layout, desc, city);
	if(  !built  ) {
		return false;
	}
	built->get_tile_list(tiles);
	for(  grund_t *gr : tiles  ) {
		// it stood there before; no construction site
		gr->find<gebaeude_t>()->add_alter(welt->get_ticks());
	}
	if(  desc->is_headquarters()  ) {
		owner->add_headquarter(hq_level, origin);
	}
	if(  city  &&  !desc->is_city_building()  ) {
		// a town builds its own houses into its list
		city->add_gebaeude_to_stadt(built);
	}
	return true;
}


/// A building the pakset does not build so.
struct fault_t
{
	koord3d pos;  ///< of its first tile
	const char *name;
	const char *fault;
};


/**
 * Finds the faults of all buildings before it repairs any,
 * so a repair that takes a faulty building with it
 * leaves the faults the same as without @p repair.
 */
unsigned check_buildings(karte_t *welt, bool repair)
{
	vector_tpl<fault_t> faults;
	for(  sint16 y = 0;  y < welt->get_size().y;  y++  ) {
		for(  sint16 x = 0;  x < welt->get_size().x;  x++  ) {
			const planquadrat_t *plan = welt->access(koord(x, y));
			for(  uint8 b = 0;  plan  &&  b < plan->get_boden_count();  b++  ) {
				const gebaeude_t *gb = checked_building(plan->get_boden_bei(b));
				if(  const char *fault = gb ? building_fault(welt, gb) : NULL  ) {
					faults.append(fault_t{ gb->get_pos(), gb->get_tile()->get_desc()->get_name(), fault });
				}
			}
		}
	}

	for(  const fault_t &f : faults  ) {
		const char *outcome = "";
		if(  repair  ) {
			gebaeude_t *gb = checked_building(welt->lookup(f.pos));
			outcome = !gb  ||  !building_fault(welt, gb) ? "; taken by an earlier repair"
			        : rebuild(welt, gb) ? "; rebuilt" : "; removed";
		}
		fprintf(stderr, "savecheck: building %s at %d,%d,%d: %s%s\n", f.name, f.pos.x, f.pos.y, f.pos.z, f.fault, outcome);
	}
	fprintf(stderr, "savecheck: %u building faults\n", faults.get_count());
	return faults.get_count();
}

}


unsigned save_check(karte_t *welt, bool repair)
{
	// one kind of object after another (TODO.md, "Save check of factories, stops and depots")
	return check_buildings(welt, repair);
}
