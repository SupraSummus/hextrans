/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "surface.h"

#include "simworld.h"
#include "terraformer.h"

#include "../simdebug.h"
#include "../simconvoi.h"
#include "../dataobj/schedule.h"
#include "../descriptor/ground_desc.h"
#include "../descriptor/way_desc.h"
#include "../ground/grund.h"
#include "../obj/way/schiene.h"
#include "../simline.h"
#include "../gui/minimap.h"
#include "../player/simplay.h"
#include "../tpl/vector_tpl.h"

// Test the active-ASAN macro, not __has_include: libgcc-dev ships
// <sanitizer/common_interface_defs.h> on every Linux toolchain, so a
// header probe lets the call slip into non-ASAN builds and breaks
// linking.
#ifdef __SANITIZE_ADDRESS__
#  include <sanitizer/common_interface_defs.h>
#  define HEX_PORT_PRINT_STACK() __sanitizer_print_stack_trace()
#else
#  define HEX_PORT_PRINT_STACK() ((void)0)
#endif


#define array_koord(px,py) (px + py * get_size().x)


// HEX-PORT: the legacy grid-point `(x, y)` height accessors are fatal
// during the port.  Every caller must migrate to the `(koord tile,
// hex_corner_t::type c)` overloads in surface.h.  The `koord` forms
// forward to their `(x, y)` siblings so one stack frame gives us the
// full site identity.  HEX_PORT_PRINT_STACK runs first because
// dbg->fatal calls abort() which ASAN does not backtrace.
sint8 surface_t::lookup_hgt_nocheck(sint16 x, sint16 y) const
{
	HEX_PORT_PRINT_STACK();
	dbg->fatal("surface_t::lookup_hgt_nocheck(x,y)",
		"legacy grid-point reader at (%d,%d) — port to the (tile, hex_corner_t) overload", x, y);
}

sint8 surface_t::lookup_hgt_nocheck(koord k) const
{
	return lookup_hgt_nocheck(k.x, k.y);
}

sint8 surface_t::lookup_hgt(sint16 x, sint16 y) const
{
	HEX_PORT_PRINT_STACK();
	dbg->fatal("surface_t::lookup_hgt(x,y)",
		"legacy grid-point reader at (%d,%d) — port to the (tile, hex_corner_t) overload", x, y);
}

sint8 surface_t::lookup_hgt(koord k) const
{
	return lookup_hgt(k.x, k.y);
}

void surface_t::set_grid_hgt_nocheck(sint16 x, sint16 y, sint8 hgt)
{
	HEX_PORT_PRINT_STACK();
	dbg->fatal("surface_t::set_grid_hgt_nocheck(x,y)",
		"legacy grid-point writer at (%d,%d) hgt=%d — port to the (tile, hex_corner_t) overload", x, y, hgt);
}

void surface_t::set_grid_hgt_nocheck(koord k, sint8 hgt)
{
	set_grid_hgt_nocheck(k.x, k.y, hgt);
}


surface_t::surface_t() :
	climate_map(0, 0),
	humidity_map(0, 0)
{
}


surface_t::~surface_t()
{
}


void surface_t::set_cached_shape(const map_shape_t &shape)
{
	cached_shape = shape;
	cached_grid_size = koord((sint16)shape.get_size_q(), (sint16)shape.get_size_r());
	cached_size_max = max(cached_grid_size.x, cached_grid_size.y);
	cached_size.x = cached_grid_size.x - 1;
	cached_size.y = cached_grid_size.y - 1;
	cached_cut_lo = shape.get_cut_lo();
	cached_cut_hi = shape.get_cut_hi();
}


koord surface_t::get_closest_coordinate(koord outside_pos) const
{
	outside_pos.clip_min(koord(0,0));
	outside_pos.clip_max(koord(get_size().x-1,get_size().y-1));

	// then onto the cut lines of the hexagon, splitting the step between
	// q and r; inside the bounding rhombus this cannot leave it
	const sint32 below = cached_cut_lo - (outside_pos.x + outside_pos.y);
	if(  below > 0  ) {
		outside_pos.x += (sint16)((below + 1) / 2);
		outside_pos.y += (sint16)(below / 2);
	}
	const sint32 above = (outside_pos.x + outside_pos.y) - cached_cut_hi;
	if(  above > 0  ) {
		outside_pos.x -= (sint16)((above + 1) / 2);
		outside_pos.y -= (sint16)(above / 2);
	}

	return outside_pos;
}


koord surface_t::get_random_tile() const
{
	// at least 36% of the rhombus is on the map, even at 128x128x512
	koord k;
	do {
		k = koord::koord_random(get_size().x, get_size().y);
	} while(  !is_within_limits(k)  );
	return k;
}


surface_t::corner_climates_t surface_t::get_corner_climates(koord k, hex_corner_t::type c) const
{
	corner_climates_t met = { false, water_climate };
	const sint8 h = lookup_kartenboden(k)->get_shown_height(c);
	hex_vertex_t owners[3];
	vertex_owners(k, c, owners);
	for(  int i = 1;  i < 3;  i++  ) {
		const grund_t *gr = lookup_kartenboden(owners[i].tile);
		if(  gr  &&  gr->get_shown_height(owners[i].corner) == h  ) {
			const climate cl = get_climate(owners[i].tile);
			met.water |= cl == water_climate;
			if(  cl > met.highest  ) {
				met.highest = cl;
			}
		}
	}
	return met;
}


bool surface_t::is_water(koord pos, const footprint_t &fp) const
{
	for(  koord d : fp  ) {
		const koord k = pos + d;
		if(  !is_within_limits(k)  ||  max_hgt(k) > get_water_hgt_nocheck(k)  ) {
			return false;
		}
	}
	return true;
}


bool surface_t::tile_is_free(koord k_check, climate_bits cl) const
{
	const grund_t *gr = lookup_kartenboden(k_check);
	if(  !gr  ) {
		// off-map cell of the W x H x D hexagon
		return false;
	}

	climate test_climate = get_climate(k_check);
	if(  cl & (1 << water_climate)  &&  test_climate != water_climate  ) {
		bool neighbour_water = false;
		for(size_t i=0; i<lengthof(koord::neighbours)  &&  !neighbour_water; i++) {
			if(  is_within_limits(k_check + koord::neighbours[i])  &&  get_climate( k_check + koord::neighbours[i] ) == water_climate  ) {
				neighbour_water = true;
			}
		}
		if(  neighbour_water  ) {
			test_climate = water_climate;
		}
	}
	if(  !gr->ist_natur()  ||  gr->kann_alle_obj_entfernen(NULL) != NULL  ||  (cl & (1 << test_climate)) == 0  ) {
		return false;
	}
	// no other ground up to the top of the slope
	for(  uint8 h = 1;  h <= slope_t::max_diff(gr->get_grund_hang());  h++  ) {
		if(  lookup( gr->get_pos() + koord3d(0, 0, h) )  ) {
			return false;
		}
	}
	return true;
}


void floor_range_t::meet(const grund_t *gr)
{
	lowest  = max( lowest,  gr->get_hoehe() );
	highest = min( highest, gr->get_hoehe() + slope_t::max_diff( gr->get_grund_hang() ) );
}


/// Whether every tile of @p tiles, as steps from @p pos, is constructible
/// and one floor meets them all.
template<class tiles_t>
static bool site_is_free(const surface_t *surface, koord pos, const tiles_t &tiles, climate_bits cl)
{
	floor_range_t floor;
	for(  koord d : tiles  ) {
		if(  !surface->tile_is_free(pos + d, cl)  ) {
			return false;
		}
		floor.meet( surface->lookup_kartenboden(pos + d) );
	}
	return !floor.empty();
}


bool surface_t::footprint_is_free(koord pos, const footprint_t &fp, climate_bits cl) const
{
	return site_is_free(this, pos, fp, cl);
}


bool surface_t::find_floor(koord pos, const footprint_t &fp, sint8 &floor) const
{
	floor_range_t range;
	for(  koord d : fp  ) {
		const grund_t *gr = lookup_kartenboden(pos + d);
		if(  !gr  ) {
			return false;
		}
		range.meet(gr);
	}
	// going down a level pays while more corners lie below the floor than not
	for(  floor = max(range.lowest, range.highest);  floor > range.lowest;  floor--  ) {
		sint32 below = 0;
		for(  koord d : fp  ) {
			const grund_t *gr = lookup_kartenboden(pos + d);
			for(  uint8 c = 0;  c < hex_corner_t::count;  c++  ) {
				below += gr->get_hoehe((hex_corner_t::type)c) < floor ? 1 : -1;
			}
		}
		if(  below <= 0  ) {
			break;
		}
	}
	return !range.empty();
}


bool surface_t::disc_is_free(koord centre, sint16 radius, climate_bits cl) const
{
	return site_is_free(this, centre, hex_disc(radius), cl);
}


sint8 surface_t::get_ground_hgt(koord k, hex_corner_t::type c) const
{
	const grund_t *gr = lookup_kartenboden_nocheck(k);
	const sint8 grid = lookup_hgt_nocheck(k, c);
	if(  gr->get_typ() == grund_t::fundament  ) {
		// it shows its floor, not its ground
		return grid;
	}
	const sint8 water = get_water_hgt_nocheck(k);
	const sint8 shown = gr->get_hoehe(c);
	return shown > water ? shown : min(grid, water);
}


void surface_t::set_water_over_ground_nocheck(koord k, sint8 hgt)
{
	sint8 ground[hex_corner_t::count];
	for(  uint8 c = 0;  c < hex_corner_t::count;  c++  ) {
		ground[c] = get_ground_hgt(k, (hex_corner_t::type)c);
	}
	show_ground_nocheck(k, ground, hgt);
}


void surface_t::show_ground_nocheck(koord k, const sint8 ground[hex_corner_t::count], sint8 water)
{
	sint8 hn[hex_corner_t::count];
	for(  uint8 c = 0;  c < hex_corner_t::count;  c++  ) {
		hn[c] = max(ground[c], water);
	}
	sint8 hneu;
	const slope_t::type sneu = slope_t::from_corners(hn, hneu);
	grund_t *gr = lookup_kartenboden_nocheck(k);
	gr->set_grund_hang(sneu);
	gr->move_to_height(hneu);

	set_water_hgt_nocheck(k, water);
	access_nocheck(k)->correct_water();
	minimap_t::get_instance()->calc_map_pixel(k);
}


sint8 surface_t::min_grid_hgt_nocheck(const koord k) const
{
	// Minimum over the 6 hex corners of tile k.  Reads via the
	// per-vertex accessor; canonicalisation + index lookup are
	// cheap enough here that keeping the old pointer-arithmetic
	// fast path isn't worth the square-shaped geometry it carries.
	const int hE  = lookup_hgt_nocheck(k, hex_corner_t::E);
	const int hSE = lookup_hgt_nocheck(k, hex_corner_t::SE);
	const int hSW = lookup_hgt_nocheck(k, hex_corner_t::SW);
	const int hW  = lookup_hgt_nocheck(k, hex_corner_t::W);
	const int hNW = lookup_hgt_nocheck(k, hex_corner_t::NW);
	const int hNE = lookup_hgt_nocheck(k, hex_corner_t::NE);
	return min( min( min(hE, hSE), min(hSW, hW) ), min(hNW, hNE) );
}


sint8 surface_t::max_grid_hgt_nocheck(const koord k) const
{
	// Maximum over the 6 hex corners of tile k — see min_grid_hgt_nocheck.
	const int hE  = lookup_hgt_nocheck(k, hex_corner_t::E);
	const int hSE = lookup_hgt_nocheck(k, hex_corner_t::SE);
	const int hSW = lookup_hgt_nocheck(k, hex_corner_t::SW);
	const int hW  = lookup_hgt_nocheck(k, hex_corner_t::W);
	const int hNW = lookup_hgt_nocheck(k, hex_corner_t::NW);
	const int hNE = lookup_hgt_nocheck(k, hex_corner_t::NE);
	return max( max( max(hE, hSE), max(hSW, hW) ), max(hNW, hNE) );
}


sint8 surface_t::min_hgt(const koord k) const
{
	if( !is_within_limits(k) ) {
		return groundwater;
	}
	sint8 h = get_ground_hgt(k, hex_corner_t::E);
	for(  uint8 c = 1;  c < hex_corner_t::count;  c++  ) {
		h = min(h, get_ground_hgt(k, (hex_corner_t::type)c));
	}
	return h;
}


sint8 surface_t::max_hgt(const koord k) const
{
	if( !is_within_limits(k) ) {
		return groundwater;
	}
	sint8 h = get_ground_hgt(k, hex_corner_t::E);
	for(  uint8 c = 1;  c < hex_corner_t::count;  c++  ) {
		h = max(h, get_ground_hgt(k, (hex_corner_t::type)c));
	}
	return h;
}


void surface_t::get_height_slope_from_grid(koord k, sint8 &hgt, slope_t::type &slope) const
{
	if(  (k.x | k.y | (cached_grid_size.x - k.x-1) | (cached_grid_size.y - k.y-1)) >= 0  ) {
		// Tile is inside map — read its 6 hex corners and derive
		// the slope; structurally the same shape as
		// calc_natural_slope, but this variant also hands back the
		// tile's min-corner height via the @p hgt out-param.
		const int hE  = lookup_hgt_nocheck(k, hex_corner_t::E);
		const int hSE = lookup_hgt_nocheck(k, hex_corner_t::SE);
		const int hSW = lookup_hgt_nocheck(k, hex_corner_t::SW);
		const int hW  = lookup_hgt_nocheck(k, hex_corner_t::W);
		const int hNW = lookup_hgt_nocheck(k, hex_corner_t::NW);
		const int hNE = lookup_hgt_nocheck(k, hex_corner_t::NE);

		hgt = (sint8)min( min( min(hE, hSE), min(hSW, hW) ),
		                  min(hNW, hNE) );

		slope  = slope_t::raised_E  * min(hE  - hgt, 3);
		slope |= slope_t::raised_SE * min(hSE - hgt, 3);
		slope |= slope_t::raised_SW * min(hSW - hgt, 3);
		slope |= slope_t::raised_W  * min(hW  - hgt, 3);
		slope |= slope_t::raised_NW * min(hNW - hgt, 3);
		slope |= slope_t::raised_NE * min(hNE - hgt, 3);
	}
}


bool surface_t::is_plan_height_changeable(sint16 x, sint16 y) const
{
	const planquadrat_t *plan = access(x,y);
	bool ok = true;

	if(plan != NULL) {
		grund_t *gr = plan->get_kartenboden();

		ok = (gr->ist_natur() || gr->is_water())  &&  !gr->hat_wege()  &&  !gr->is_halt();

		for(  int i=0; ok  &&  i<gr->obj_count(); i++  ) {
			const obj_t *obj = gr->obj_bei(i);
			assert(obj != NULL);
			ok =
				obj->get_typ() == obj_t::baum  ||
				obj->get_typ() == obj_t::zeiger  ||
				obj->get_typ() == obj_t::cloud  ||
				obj->get_typ() == obj_t::groundobj;
		}
	}

	return ok;
}


// Whether something would lose the way on @p gr if its position changed:
// a reservation, a schedule, or a convoy that stands over it.
// A convoy still ahead of the tile looks for a new route when it gets there.
static bool is_position_in_use(const grund_t *gr)
{
	const koord3d pos = gr->get_pos();
	for(  uint8 i = 0;  i < 2;  i++  ) {
		const schiene_t *track = obj_cast<schiene_t>(gr->get_weg_nr(i));
		if(  track  &&  track->is_reserved()  ) {
			return true;
		}
	}
	for(  uint8 i = 0;  i < MAX_PLAYER_COUNT;  i++  ) {
		if(  const player_t *player = world()->get_player(i)  ) {
			for(  linehandle_t const line : player->simlinemgmt.get_line_list()  ) {
				if(  line->get_schedule()->has_stop_at(pos)  ) {
					return true;
				}
			}
		}
	}
	for(  convoihandle_t const cnv : world()->convoys()  ) {
		const schedule_t *schedule = cnv->get_schedule();
		if(  (schedule  &&  schedule->has_stop_at(pos))  ||  cnv->stands_over(pos)  ) {
			return true;
		}
	}
	return false;
}


// Whether everything on the tile is a way, belongs to one, or does not rest on the ground.
static bool holds_only_ways(const grund_t *gr)
{
	for(  uint8 i = 0;  i < gr->obj_count();  i++  ) {
		const obj_t *obj = gr->obj_bei(i);
		const obj_t::typ typ = obj->get_typ();
		if(  typ != obj_t::way  &&  typ != obj_t::wayobj  &&  typ != obj_t::roadsign  &&  typ != obj_t::signal  &&
			typ != obj_t::zeiger  &&  typ != obj_t::cloud  &&  !obj->is_moving()  ) {
			return false;
		}
	}
	return gr->get_typ() == grund_t::boden  &&  gr->hat_wege();
}


// Whether the corners of the edges the ways cross stay,
// and the ways could be built as they lie on the slope the tile shows then.
static bool ways_stay(const grund_t *gr, const sint8 shown[hex_corner_t::count])
{
	sint8 base;
	const slope_t::type slope = slope_t::from_corners(shown, base);
	uint8 crossed = 0;
	for(  uint8 i = 0;  i < 2;  i++  ) {
		if(  const weg_t *way = gr->get_weg_nr(i)  ) {
			const ribi_t::ribi ribi = way->get_ribi_unmasked();
			if(  !slope_t::is_way_double(slope, way->get_desc()->has_double_slopes())  ||  !slope_allows_ribi(slope, ribi)  ) {
				return false;
			}
			if(  way->get_waytype() == air_wt  &&  slope != slope_t::flat  ) {
				return false;
			}
			crossed |= ribi_corners(ribi);
		}
	}
	for(  uint8 c = 0;  c < hex_corner_t::count;  c++  ) {
		if(  (crossed & (1 << c))  &&  shown[c] != gr->get_hoehe((hex_corner_t::type)c)  ) {
			return false;
		}
	}
	return base == gr->get_hoehe()  ||  !is_position_in_use(gr);
}


bool surface_t::are_corners_movable(koord k, const sint8 hn[hex_corner_t::count]) const
{
	if(  is_plan_height_changeable(k.x, k.y)  ) {
		return true;
	}
	const grund_t *gr = lookup_kartenboden(k);
	if(  gr == NULL  ) {
		return false;
	}
	// its building stands on the floor, whatever the ground under it does
	// (documentation/hex-vertex-storage.md, "Under a foundation")
	if(  gr->get_typ() == grund_t::fundament  ) {
		return true;
	}
	sint8 shown[hex_corner_t::count];
	for(  uint8 c = 0;  c < hex_corner_t::count;  c++  ) {
		shown[c] = max(hn[c], get_water_hgt_nocheck(k));
	}
	return holds_only_ways(gr)  &&  ways_stay(gr, shown);
}


int surface_t::grid_raise(const player_t *player, koord k, hex_corner_t::type corner, const char*&err)
{
	int n = 0;

	// the vertex is a corner of an on-map tile, not a tile beyond the edge
	if(is_within_limits(k)) {

		const grund_t *gr = lookup_kartenboden(k);

		const sint16 x = gr->get_pos().x;
		const sint16 y = gr->get_pos().y;
		// the ground there, lifted to the water where it lies under it:
		// what the tile shows, unless the floor of a foundation hides it
		const sint8 hgt = max(get_ground_hgt(k, corner), get_water_hgt_nocheck(k));

		// All 6 corners track the same target height: the picked corner
		// rises by `f`, the others may stay anywhere `≥ hgt - o`.  The
		// terraformer's 6-edge propagation handles neighbour flow.  Same
		// shape for water and land — water tiles transition to boden via
		// the corner lift (any_up=true → wasser→boden transition in
		// raise_to fires on the targeted tile and only the targeted tile).
		sint8 h[hex_corner_t::count];
		const sint8 f = ground_desc_t::double_grounds ?  2 : 1;
		const sint8 o = ground_desc_t::double_grounds ?  1 : 0;
		for (uint8 c = 0; c < hex_corner_t::count; c++) {
			h[c] = hgt - o + (c == (uint8)corner ? f : 0);
		}

		terraformer_t digger(terraformer_t::raise, world());
		digger.add_node(x, y,
			h[hex_corner_t::E], h[hex_corner_t::SE], h[hex_corner_t::SW],
			h[hex_corner_t::W], h[hex_corner_t::NW], h[hex_corner_t::NE]);
		digger.generate_affected_tile_list();

		err = digger.can_raise_all(player);
		if (err) {
			return 0;
		}
		n = digger.apply();

		// force world full redraw, or background could be dirty.
		world()->set_dirty();

		if(  max_height < lookup_kartenboden(k)->get_hoehe()  ) {
			max_height = lookup_kartenboden(k)->get_hoehe();
		}
	}

	return (n+3)>>2;
}


int surface_t::grid_lower(const player_t *player, koord k, hex_corner_t::type corner, const char*&err)
{
	int n = 0;

	// the vertex is a corner of an on-map tile, not a tile beyond the edge
	if(is_within_limits(k)) {

		const grund_t *gr = lookup_kartenboden(k);

		const sint16 x = gr->get_pos().x;
		const sint16 y = gr->get_pos().y;
		const sint8 hgt = max(get_ground_hgt(k, corner), get_water_hgt_nocheck(k));

		// Mirror of grid_raise.
		const sint8 f = ground_desc_t::double_grounds ?  2 : 1;
		const sint8 o = ground_desc_t::double_grounds ?  1 : 0;
		sint8 h[hex_corner_t::count];
		for (uint8 c = 0; c < hex_corner_t::count; c++) {
			h[c] = hgt + o - (c == (uint8)corner ? f : 0);
		}

		terraformer_t digger(terraformer_t::lower, world());
		digger.add_node(x, y,
			h[hex_corner_t::E], h[hex_corner_t::SE], h[hex_corner_t::SW],
			h[hex_corner_t::W], h[hex_corner_t::NW], h[hex_corner_t::NE]);
		digger.generate_affected_tile_list();

		err = digger.can_lower_all(player);
		if (err) {
			return 0;
		}

		n = digger.apply();
		err = NULL;

		// force world full redraw, or background could be dirty.
		world()->set_dirty();

		if(  min_height > min_hgt(k)  ) {
			min_height = min_hgt(k);
		}
	}
	return (n+3)>>2;
}


namespace {
	struct vertex_height_t {
		hex_vertex_t v;
		sint8 h;
	};
}


// A walk of the vertex graph with a worklist instead of recursion.
// A vertex is checked when it is taken from the list.
void surface_t::raise_vertex_to(sint16 q, sint16 r, hex_corner_t::type c, sint8 h, const map_shape_t &fixed)
{
	const sint8 h_min = get_min_allowed_height();
	vector_tpl<vertex_height_t> worklist(16);
	worklist.append({canonical_vertex({koord(q, r), c}), h});

	while (!worklist.empty()) {
		const vertex_height_t job = worklist.pop_back();
		const hex_vertex_t cv = job.v; // already canonical
		const sint8 hh = job.h;

		if (hh < h_min) continue;
		if (!get_map_shape().contains_vertex(cv)) continue;
		const uint32 slot = vertex_slot_index(cv, cached_grid_size.x);
		if (grid_hgts[slot] >= hh) continue;
		if (fixed.contains_vertex(cv)) continue;
		grid_hgts[slot] = hh;
		if (hh <= h_min) continue; // neighbour h would be out of range

		const sint8 hh1 = hh - 1;
		hex_vertex_t nb[3];
		vertex_neighbours(cv, nb);
		for (int i = 0; i < 3; i++) {
			worklist.append({nb[i], hh1});
		}
	}
}


void surface_t::lower_vertex_to(sint16 q, sint16 r, hex_corner_t::type c, sint8 h, const map_shape_t &fixed)
{
	const sint8 h_max = get_max_allowed_height();
	vector_tpl<vertex_height_t> worklist(16);
	worklist.append({canonical_vertex({koord(q, r), c}), h});

	while (!worklist.empty()) {
		const vertex_height_t job = worklist.pop_back();
		const hex_vertex_t cv = job.v;
		const sint8 hh = job.h;

		if (hh > h_max) continue;
		if (!get_map_shape().contains_vertex(cv)) continue;
		const uint32 slot = vertex_slot_index(cv, cached_grid_size.x);
		if (grid_hgts[slot] <= hh) continue;
		if (fixed.contains_vertex(cv)) continue;
		grid_hgts[slot] = hh;
		if (hh >= h_max) continue;

		const sint8 hh1 = hh + 1;
		hex_vertex_t nb[3];
		vertex_neighbours(cv, nb);
		for (int i = 0; i < 3; i++) {
			worklist.append({nb[i], hh1});
		}
	}
}


bool surface_t::can_flatten_tile(player_t *player, koord k, sint8 hgt, bool keep_water, bool make_underwater_hill)
{
	return flatten_tile(player, k, hgt, keep_water, make_underwater_hill, true /* just check */);
}


// make a flat level at this position (only used for AI at the moment)
bool surface_t::flatten_tile(player_t *player, koord k, sint8 hgt, bool keep_water, bool make_underwater_hill, bool justcheck)
{
	int n = 0;
	bool ok = true;
	const grund_t *gr = lookup_kartenboden(k);
	const slope_t::type slope = gr->get_grund_hang();
	const sint8 old_hgt = make_underwater_hill  &&  gr->is_water() ? min_hgt(k) : gr->get_hoehe();
	const sint8 max_hgt = old_hgt + slope_t::max_diff(slope);

	if(  max_hgt > hgt  ) {

		terraformer_t digger(terraformer_t::lower, world());
		digger.add_node(k.x, k.y, hgt);
		digger.generate_affected_tile_list();

		ok = digger.can_lower_all(player) == NULL;

		if (ok  &&  !justcheck) {
			n += digger.apply();
		}
	}

	if(  ok  &&  old_hgt < hgt  ) {
		terraformer_t digger(terraformer_t::raise, world());
		digger.add_node(k.x, k.y, hgt);
		digger.generate_affected_tile_list();

		ok = digger.can_raise_all(player, keep_water) == NULL;

		if (ok  &&  !justcheck) {
			n += digger.apply();
		}
	}

	// was changed => pay for it
	if(n>0) {
		n = (n+3) / 4;
		player_t::book_construction_costs(player, n * world()->get_settings().cst_alter_land, k, ignore_wt);
	}

	return ok;
}


slope_t::type surface_t::calc_natural_slope( const koord k ) const
{
	if(!is_within_limits(k)) {
		return slope_t::flat;
	}

	sint8 h[hex_corner_t::count];
	for(  uint8 c = 0;  c < hex_corner_t::count;  c++  ) {
		h[c] = lookup_hgt_nocheck(k, (hex_corner_t::type)c);
	}
	sint8 base;
	return slope_t::from_corners(h, base);
}


slope_t::type surface_t::recalc_natural_slope( const koord k, sint8 &new_height ) const
{
	grund_t *gr = lookup_kartenboden(k);
	if(  !gr  ) {
		return slope_t::flat;
	}

	// Rejects the ground of the grid where it would collide with
	// ground stacked above or below the tile.
	slope_t::type new_slope;
	sint8 candidate_height = 0;
	get_height_slope_from_grid(k, candidate_height, new_slope);

	const sint8 max_hdiff = ground_desc_t::double_grounds ? 2 : 1;
	const sint8 old_height = gr->get_hoehe();

	bool not_ok = slope_t::max_diff(new_slope) > max_hdiff;
	if(  candidate_height != old_height  ) {
		not_ok |= lookup(koord3d(k, candidate_height)) != NULL;
		if(  old_height > candidate_height  ) {
			not_ok |= lookup(koord3d(k, old_height - 1)) != NULL;
		}
		if(  old_height < candidate_height  ) {
			not_ok |= lookup(koord3d(k, old_height + 1)) != NULL;
		}
	}

	if(  not_ok  ) {
		new_height = old_height;
		return gr->get_grund_hang();
	}

	new_height = candidate_height;
	return new_slope;
}


void surface_t::init_height_to_climate()
{
	// mark unused as arctic
	memset( num_climates_at_height, 0, lengthof(num_climates_at_height) );

	const settings_t &settings = world()->get_settings();

	// now just add them, the later climates will win (we will do a fineer assessment later
	for( int cl=0;  cl<MAX_CLIMATES;  cl++ ) {
		DBG_DEBUG( "init_height_to_climate()", "climate %i, start %i end %i", cl,  settings.get_climate_borders( cl, 0 ),  settings.get_climate_borders( cl, 1 ) );
		for( sint8 h = max(groundwater, settings.get_climate_borders( cl, 0 )); h < settings.get_climate_borders( cl, 1 ); h++ ) {
			if(  num_climates_at_height[ h - groundwater ] == 0  ) {
				// default climate for this height is the first matching one
				height_to_climate[ h - groundwater ] = (uint8)cl;
			}
			num_climates_at_height[h-groundwater]++;
		}
	}
	for( int h = 0; h < 128; h++ ) {
		if(  num_climates_at_height[h]==0  ) {
			if( h == 0 ) {
				height_to_climate[ h ] = desert_climate;
			}
			else if( h - groundwater > settings.get_climate_borders( arctic_climate, 1 ) ) {
				height_to_climate[ h ] = arctic_climate;
			}
			else {
				height_to_climate[ h ] = temperate_climate;
			}
			num_climates_at_height[ h ] = 1;
		}
		DBG_DEBUG( "init_height_to_climate()", "Height %i, climate %i, num_climates %i", h - groundwater, height_to_climate[ h ], num_climates_at_height[ h ] );
	}
}


void surface_t::rotate_transitions(koord k)
{
	planquadrat_t *pl = access(k);
	if(  !pl  ) {
		return;
	}

	pl->set_climate_corners( hex_corner_t::rotate60( pl->get_climate_corners() ) );
}


void surface_t::recalc_transitions(koord k)
{
	planquadrat_t *pl = access(k);
	if(  !pl  ) {
		return;
	}

	grund_t *gr = pl->get_kartenboden();
	if(  !gr->is_water()  ) {
		uint8 climate_corners = 0;
		const climate climate0 = get_climate(k);
		// the corners next to neighbour d are d and d + 1
		for(  uint8 d = 0;  d < lengthof(koord::neighbours);  d++  ) {
			const koord n = k + koord::neighbours[d];
			if(  is_within_limits(n)  &&  (get_climate(n) == water_climate  ||  get_climate(n) > climate0)  ) {
				climate_corners |= (uint8)((1u << d) | (1u << ((d + 1) % hex_corner_t::count)));
			}
		}
		pl->set_climate_transition_flag( climate_corners != 0 );
		pl->set_climate_corners( climate_corners );
	}

	gr->calc_image();
}


void surface_t::calc_climate(koord k, bool recalc)
{
	planquadrat_t *pl = access(k);
	if(  !pl  ) {
		return;
	}

	if( (unsigned)k.x >= climate_map.get_width()  ||  (unsigned)k.y >= climate_map.get_height()  ) {
		// not initialised yet (may happend during river creation)
		return;
	}

	grund_t *gr = pl->get_kartenboden();
	if(  gr  ) {
		if(  !gr->is_water()  ) {
			bool beach = false;
			climate default_cl = (climate)climate_map.at( k.x, k.y );
			if(  gr->get_pos().z == groundwater  ) {
				for(  size_t i = 0;  i < lengthof(koord::neighbours) && !beach;  i++  ) {
					grund_t *gr2 = lookup_kartenboden( k + koord::neighbours[i] );
					if(  gr2 && gr2->is_water()  ) {
						beach = true;
					}
				}
			}

			if( beach ) {
				pl->set_climate( desert_climate );
			}
			else if(  default_cl>water_climate  &&  default_cl<=arctic_climate  &&  world()->get_settings().get_climate_borders(default_cl,false)<=gr->get_pos().z  &&  world()->get_settings().get_climate_borders(default_cl,true)>gr->get_pos().z  ) {
				// if possible keep (or revert) to original climate
				pl->set_climate( default_cl );
			}
			else {
				pl->set_climate( get_climate_at_height( max( gr->get_pos().z, groundwater + 1 ) ) );
			}
		}
		else {
			pl->set_climate( water_climate );
		}
		pl->set_climate_transition_flag(false);
		pl->set_climate_corners(0);
	}

	if(  recalc  ) {
		recalc_transitions(k);
		for(  size_t i = 0;  i < lengthof(koord::neighbours);  i++  ) {
			recalc_transitions( k + koord::neighbours[i] );
		}
	}
}
