/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "terraformer.h"

#include "../dataobj/scenario.h"
#include "../descriptor/ground_desc.h"
#include "../tool/simmenu.h"
#include "simworld.h"

#include <algorithm>


namespace {
	constexpr uint8 HEX_N = hex_corner_t::count; // 6

	// Min and max of a 6-corner height array.
	void min_max_corners(const sint8 h[HEX_N], sint8 &h_min, sint8 &h_max)
	{
		h_min = h[0];
		h_max = h[0];
		for (uint8 c = 1; c < HEX_N; c++) {
			h_min = min(h_min, h[c]);
			h_max = max(h_max, h[c]);
		}
	}

	bool same_vertex(hex_vertex_t a, hex_vertex_t b)
	{
		a = canonical_vertex(a);
		b = canonical_vertex(b);
		return a.tile == b.tile  &&  a.corner == b.corner;
	}
}


/**
 * Plans the dam of a lowering (see dam_t) before anything is written.
 * Reads the ground as the operation leaves it:
 * a vertex the operation moves at its new height,
 * a vertex the dam raises at its dam height,
 * any other from the grid.
 */
class terraformer_t::dam_planner_t
{
public:
	dam_planner_t(const karte_t *welt, const vector_tpl<move_t> &moves, dam_t &dam) :
		welt(welt), moves(moves), dam(dam)
	{
		ceiling_level = 127;
		for(  move_t const& m : moves  ) {
			for(  uint8 c = 0;  c < HEX_N;  c++  ) {
				const hex_vertex_t v = { m.k, (hex_corner_t::type)c };
				if(  m.hn[c] != m.h0[c]  &&  !find(cut, v)  ) {
					cut.append({ v, m.hn[c] });
					ceiling_level = min(ceiling_level, (sint8)(m.hn[c] - 1));
				}
			}
		}
	}

	void plan()
	{
		// Tiles whose surface went down: the water beside them may run onto them.
		vector_tpl<koord> lowered;
		for(  move_t const& m : moves  ) {
			lowered.append(m.k);
		}

		while(  !lowered.empty()  ) {
			const koord t = lowered.pop_back();
			for(  uint8 i = 0;  i < HEX_N;  i++  ) {
				const koord s = t + koord::neighbours[i];
				if(  !welt->is_within_limits(s)  ) {
					continue;
				}
				// Edge i of t runs between its corners i and i+1.
				const sint8 water_s = water(s);
				const sint8 edge = min( hgt({ t, (hex_corner_t::type)i }), hgt({ t, (hex_corner_t::type)((i + 1) % HEX_N) }) );
				const sint8 level_t = level(t);
				if(  water_s <= level_t  ||  edge >= water_s  ) {
					continue;
				}

				// Where the cut keeps a vertex of s below the water,
				// the water runs on through it, and the tile beyond becomes a dam in turn.
				for(  uint8 c = 0;  c < HEX_N;  c++  ) {
					raise({ s, (hex_corner_t::type)c }, water_s);
				}
				set_water(s, level_t);
				lowered.append(s);
			}
		}
	}

private:
	static vertex_hgt_t *find(vector_tpl<vertex_hgt_t> &list, hex_vertex_t v)
	{
		for(  vertex_hgt_t &r : list  ) {
			if(  same_vertex(r.v, v)  ) {
				return &r;
			}
		}
		return NULL;
	}

	const move_t *find_move(koord k) const
	{
		// moves follow the list, which is sorted by node_t::comp
		uint32 lo = 0, hi = moves.get_count();
		while(  lo < hi  ) {
			const uint32 mid = (lo + hi) / 2;
			const koord km = moves[mid].k;
			if(  km.x < k.x  ||  (km.x == k.x  &&  km.y < k.y)  ) {
				lo = mid + 1;
			}
			else {
				hi = mid;
			}
		}
		return lo < moves.get_count()  &&  moves[lo].k == k ? &moves[lo] : NULL;
	}

	/// Names @p v by a tile on the map, if it has one.
	bool on_map(hex_vertex_t &v) const
	{
		hex_vertex_t owners[3];
		vertex_owners(v.tile, v.corner, owners);
		for(  hex_vertex_t const& o : owners  ) {
			if(  welt->is_within_limits(o.tile)  ) {
				v = o;
				return true;
			}
		}
		return false;
	}

	sint8 hgt(hex_vertex_t v)
	{
		if(  const vertex_hgt_t *r = find(dam.raised, v)  ) {
			return r->h;
		}
		if(  const move_t *m = find_move(v.tile)  ) {
			return m->hn[v.corner];
		}
		return welt->lookup_hgt_nocheck(v.tile, v.corner);
	}

	sint8 water(koord k) const
	{
		for(  tile_water_t const& d : dam.drained  ) {
			if(  d.k == k  ) {
				return d.water;
			}
		}
		return welt->get_water_hgt_nocheck(k);
	}

	void set_water(koord k, sint8 w)
	{
		for(  tile_water_t &d : dam.drained  ) {
			if(  d.k == k  ) {
				d.water = w;
				return;
			}
		}
		dam.drained.append({ k, w });
	}

	/// The lowest surface the tile shows: its water or its lowest corner.
	sint8 level(koord k)
	{
		sint8 lowest = hgt({ k, (hex_corner_t::type)0 });
		for(  uint8 c = 1;  c < HEX_N;  c++  ) {
			lowest = min(lowest, hgt({ k, (hex_corner_t::type)c }));
		}
		return max(water(k), lowest);
	}

	/**
	 * The lower of @p h and the highest @p v may rise:
	 * a level above the cut per step away from it,
	 * the bound the lowering kept between the cut and the ground around it.
	 * Grows a level at a time from the cut, as far as a question needs.
	 */
	sint8 ceiling(hex_vertex_t v, sint8 h)
	{
		while(  ceiling_level < h - 1  ) {
			ceiling_level++;
			vector_tpl<hex_vertex_t> ring;
			for(  vertex_hgt_t const& r : cut  ) {
				if(  r.h == ceiling_level  ) {
					ring.append(r.v);
				}
			}
			for(  vertex_hgt_t const& r : ceilings  ) {
				if(  r.h == ceiling_level - 1  ) {
					hex_vertex_t nb[3];
					vertex_neighbours(r.v, nb);
					for(  hex_vertex_t n : nb  ) {
						if(  on_map(n)  ) {
							ring.append(n);
						}
					}
				}
			}
			for(  hex_vertex_t const& u : ring  ) {
				if(  !find(ceilings, u)  ) {
					ceilings.append({ u, ceiling_level });
				}
			}
		}
		const vertex_hgt_t *r = find(ceilings, v);
		return r ? min(h, r->h) : h;
	}

	/// Raises @p v towards @p h, and the vertices around it to keep one level between neighbours.
	void raise(hex_vertex_t v, sint8 h)
	{
		vector_tpl<vertex_hgt_t> todo;
		todo.append({ v, h });
		while(  !todo.empty()  ) {
			vertex_hgt_t r = todo.pop_back();
			if(  !on_map(r.v)  ) {
				continue;
			}
			r.h = ceiling(r.v, r.h);
			if(  hgt(r.v) >= r.h  ) {
				continue;
			}

			if(  vertex_hgt_t *d = find(dam.raised, r.v)  ) {
				d->h = r.h;
			}
			else {
				dam.raised.append(r);
			}

			hex_vertex_t nb[3];
			vertex_neighbours(r.v, nb);
			for(  hex_vertex_t const& n : nb  ) {
				todo.append({ n, (sint8)(r.h - 1) });
			}
		}
	}

	const karte_t *welt;
	const vector_tpl<move_t> &moves;
	dam_t &dam;

	vector_tpl<vertex_hgt_t> cut;      ///< the vertices the operation moves, at their new height
	vector_tpl<vertex_hgt_t> ceilings; ///< the vertices whose ceiling is at most ceiling_level
	sint8 ceiling_level;
};


terraformer_t::node_t::node_t() :
	x(-1),
	y(-1),
	changed(0)
{
	for (uint8 c = 0; c < HEX_N; c++) {
		h[c] = 0;
	}
}


terraformer_t::node_t::node_t(sint16 x_, sint16 y_, const sint8 h_[HEX_N], uint8 c) :
	x(x_),
	y(y_),
	changed(c)
{
	for (uint8 i = 0; i < HEX_N; i++) {
		h[i] = h_[i];
	}
}


bool terraformer_t::node_t::operator==(const terraformer_t::node_t &a) const
{
	return (a.x==x) && (a.y==y);
}


terraformer_t::terraformer_t(operation_t op, karte_t *welt) :
	actual_flag(1),
	ready(false),
	op(op),
	welt(welt)
{
}


bool terraformer_t::node_t::comp(const terraformer_t::node_t &a, const terraformer_t::node_t &b)
{
	int diff = a.x - b.x;
	if (diff == 0) {
		diff = a.y - b.y;
	}
	return diff<0;
}


void terraformer_t::add_node_internal(sint16 x, sint16 y, const sint8 h[HEX_N])
{
	if (!welt->is_within_limits(x,y)) {
		return;
	}

	const node_t test(x, y, h, (uint8)(actual_flag^3));
	node_t *other = list.insert_unique_ordered(test, node_t::comp);

	const sint8 factor = (op == terraformer_t::raise) ? +1 : -1;

	if (other) {
		for (uint8 c = 0; c < HEX_N; c++) {
			if (factor * other->h[c] < factor * test.h[c]) {
				other->h[c] = test.h[c];
				other->changed |= (uint8)(actual_flag ^ 3);
				ready = false;
			}
		}
	}
	else {
		ready = false;
	}
}


void terraformer_t::add_vertex_node(koord tile, hex_corner_t::type corner, sint8 h)
{
	hex_vertex_t owners[3];
	vertex_owners(tile, corner, owners);

	const sint8 fill = (op == terraformer_t::raise) ? welt->get_min_allowed_height() : welt->get_max_allowed_height();
	for (uint8 i = 0; i < lengthof(owners); i++) {
		sint8 target[HEX_N];
		for (uint8 c = 0; c < HEX_N; c++) {
			target[c] = fill;
		}
		target[owners[i].corner] = h;
		add_node_internal(owners[i].tile.x, owners[i].tile.y, target);
	}
}


void terraformer_t::add_node(sint16 x, sint16 y, sint8 hE, sint8 hSE, sint8 hSW, sint8 hW, sint8 hNW, sint8 hNE)
{
	const sint8 h[HEX_N] = { hE, hSE, hSW, hW, hNW, hNE };
	add_node_internal(x, y, h);
}


void terraformer_t::add_node(sint16 x, sint16 y, sint8 hgt)
{
	const sint8 h[HEX_N] = { hgt, hgt, hgt, hgt, hgt, hgt };
	add_node_internal(x, y, h);
}


void terraformer_t::generate_affected_tile_list()
{
	while( !ready) {
		actual_flag ^= 3; // flip bits
		// clear new_flag bit
		for(node_t& i : list) {
			i.changed &= actual_flag;
		}

		// process nodes with actual_flag set
		ready = true;
		for(uint32 j=0; j < list.get_count(); j++) {
			node_t& i = list[j];
			if (i.changed & actual_flag) {
				i.changed &= ~actual_flag;
				prepare_node(i);
			}
		}
	}
}


const char *terraformer_t::can_raise_all(const player_t *player, bool keep_water) const
{
	assert(op == terraformer_t::raise);
	assert(ready);

	for(node_t const& i : list) {
		if (const char *err = can_raise_tile_to(i, player, keep_water)) {
			return err;
		}
	}

	vector_tpl<move_t> moves;
	collect_moves(of_tile, moves);
	return are_movable(moves) ? NULL : "";
}


const char *terraformer_t::can_lower_all(const player_t *player) const
{
	assert(op == terraformer_t::lower);
	assert(ready);

	for(node_t const& i : list) {
		if (const char *err = can_lower_tile_to(i, player)) {
			return err;
		}
	}

	vector_tpl<move_t> grid_moves;
	collect_moves(of_grid, grid_moves);
	dam_t dam;
	dam_planner_t(welt, grid_moves, dam).plan();
	for(  tile_water_t const& d : dam.drained  ) {
		if(  !welt->is_plan_height_changeable(d.k.x, d.k.y)  ) {
			return "";
		}
	}
	vector_tpl<move_t> moves;
	collect_moves(of_tile, moves);
	add_dam(dam, moves);
	return are_movable(moves) ? NULL : "";
}


bool terraformer_t::are_movable(const vector_tpl<move_t> &moves) const
{
	for(  move_t const& m : moves  ) {
		// where no corner moves, nothing on the tile is in the way
		if(  !std::equal(m.h0, m.h0 + HEX_N, m.hn)  &&  !welt->are_corners_movable(m.k, m.hn)  ) {
			return false;
		}
	}
	return true;
}


void terraformer_t::collect_moves(heights_t heights, vector_tpl<move_t> &moves) const
{
	for(node_t const& i : list) {
		move_t m;
		if (node_corners(i, heights, m.h0, m.hn)) {
			m.k = koord(i.x, i.y);
			moves.append(m);
		}
	}
}


terraformer_t::move_t &terraformer_t::move_of(koord k, vector_tpl<move_t> &moves) const
{
	for(  move_t &m : moves  ) {
		if(  m.k == k  ) {
			return m;
		}
	}
	move_t m;
	m.k = k;
	for(  uint8 c = 0;  c < HEX_N;  c++  ) {
		m.h0[c] = m.hn[c] = get_hgt(of_tile, k, (hex_corner_t::type)c);
	}
	moves.append(m);
	return moves.back();
}


// The tiles join the moves behind those of the nodes, unless a node moves them already:
// the dam raises no vertex the nodes move, but it may raise one of their other corners.
vector_tpl<koord> terraformer_t::add_dam(const dam_t &dam, vector_tpl<move_t> &moves) const
{
	vector_tpl<koord> tiles;
	for(  vertex_hgt_t const& r : dam.raised  ) {
		hex_vertex_t owners[3];
		vertex_owners(r.v.tile, r.v.corner, owners);
		for(  hex_vertex_t const& o : owners  ) {
			if(  welt->is_within_limits(o.tile)  ) {
				sint8 &h = move_of(o.tile, moves).hn[o.corner];
				h = max(h, r.h);
				tiles.append_unique(o.tile);
			}
		}
	}
	for(  tile_water_t const& d : dam.drained  ) {
		move_of(d.k, moves);
		tiles.append_unique(d.k);
	}
	return tiles;
}


int terraformer_t::apply()
{
	assert(ready);

	// The nodes share vertices, so each reads the ground before any of them writes it.
	vector_tpl<move_t> moves(list.get_count());
	collect_moves(of_tile, moves);
	vector_tpl<move_t> grid_moves(list.get_count());
	collect_moves(of_grid, grid_moves);

	dam_t dam;
	if(  op == terraformer_t::lower  ) {
		dam_planner_t(welt, grid_moves, dam).plan();
	}

	const sint8 factor = (op == terraformer_t::raise) ? +1 : -1;
	int n = 0;
	for(move_t const& m : moves) {
		for (uint8 c = 0; c < HEX_N; c++) {
			n += factor * (m.hn[c] - m.h0[c]);
		}
	}

	// The dam is free, as upstream.
	const uint32 node_moves = moves.get_count();
	const vector_tpl<koord> dam_tiles = add_dam(dam, moves);

	for(  move_t const& m : grid_moves  ) {
		for(  uint8 c = 0;  c < HEX_N;  c++  ) {
			welt->set_grid_hgt_nocheck(m.k, (hex_corner_t::type)c, m.hn[c]);
		}
	}
	for(  vertex_hgt_t const& r : dam.raised  ) {
		welt->set_grid_hgt_nocheck(r.v.tile, r.v.corner, r.h);
	}

	for(  uint32 i = 0;  i < node_moves;  i++  ) {
		settle_tile(moves[i]);
	}

	for(  tile_water_t const& d : dam.drained  ) {
		welt->set_water_hgt_nocheck(d.k, d.water);
	}
	for(  koord k : dam_tiles  ) {
		show_tile(k, move_of(k, moves).hn, welt->get_water_hgt_nocheck(k));
	}

	return n;
}


sint8 terraformer_t::get_hgt(heights_t heights, koord k, hex_corner_t::type c) const
{
	return heights == of_grid ? welt->lookup_hgt_nocheck(k, c) : welt->get_ground_hgt(k, c);
}


// A node can sit in the list with every target already met: propagation
// reaches all three tiles of a vertex, and some of them already have it
// where the target lies.  Such a node changes nothing, so it neither
// propagates, nor is vetoed by what stands on its tile, nor is applied.
bool terraformer_t::node_corners(const node_t &node, heights_t heights, sint8 h0[HEX_N], sint8 hn[HEX_N]) const
{
	bool moves = false;
	for (uint8 c = 0; c < HEX_N; c++) {
		h0[c] = hn[c] = get_hgt(heights, koord(node.x, node.y), (hex_corner_t::type)c);
		if (is_beyond(node.h[c], h0[c])) {
			hn[c] = node.h[c];
			moves = true;
		}
	}
	return moves;
}


// Propagate along the hex vertex graph, not whole tiles.  Raising a
// vertex to H requires its 3 adjacent vertices to be at least H-1;
// lowering to H requires them to be at most H+1.  Direction `factor`
// (+1 raise, -1 lower) flips the neighbour-step sign — same convention
// as `add_node_internal`.
void terraformer_t::prepare_node(const node_t node)
{
	const koord k(node.x, node.y);
	assert(welt->is_within_limits(k));

	const sint8 factor = (op == terraformer_t::raise) ? +1 : -1;

	for (uint8 i = 0; i < HEX_N; i++) {
		const hex_corner_t::type c = (hex_corner_t::type)i;
		const sint8 h = node.h[c];
		if (!is_beyond(h, get_hgt(of_tile, k, c))  &&  !is_beyond(h, get_hgt(of_grid, k, c))) {
			continue;
		}
		add_vertex_node(k, c, h);

		hex_vertex_t nb[3];
		vertex_neighbours(canonical_vertex({ k, c }), nb);
		for (hex_vertex_t const& n : nb) {
			add_vertex_node(n.tile, n.corner, (sint8)(h - factor));
		}
	}
}


const char *terraformer_t::can_raise_tile_to(const node_t &node, const player_t *player, bool keep_water) const
{
	assert(welt->is_within_limits(node.x,node.y));

	const grund_t *gr = welt->lookup_kartenboden_nocheck(node.x,node.y);
	const sint8 water_hgt = welt->get_water_hgt_nocheck(node.x,node.y);

	sint8 h0[HEX_N], hn[HEX_N];
	if (!node_corners(node, of_tile, h0, hn)) {
		return NULL;
	}

	sint8 min_hgt, max_hgt;
	min_max_corners(hn, min_hgt, max_hgt);

	if(  gr->is_water()  &&  keep_water  &&  max_hgt > water_hgt  ) {
		return "";
	}

	return can_raise_plan_to(player, node.x, node.y, max_hgt);
}


const char* terraformer_t::can_lower_tile_to(const node_t &node, const player_t *player) const
{
	assert(welt->is_within_limits(node.x,node.y));

	sint8 h0[HEX_N], hn[HEX_N];
	if (!node_corners(node, of_tile, h0, hn)) {
		return NULL;
	}

	sint8 hneu, max_hgt_ignored;
	min_max_corners(hn, hneu, max_hgt_ignored);

	if( hneu < welt->get_min_allowed_height() ) {
		return "Maximum tile height difference reached.";
	}

	return can_lower_plan_to(player, node.x, node.y, hneu);
}


void terraformer_t::settle_tile(const move_t &m)
{
	const koord k = m.k;
	sint8 hneu, hmax_ignored;
	min_max_corners(m.hn, hneu, hmax_ignored);

	grund_t *gr = welt->lookup_kartenboden_nocheck(k);
	if(  gr->get_typ() == grund_t::fundament  ) {
		show_tile(k, m.hn, welt->get_water_hgt_nocheck(k));
		return;
	}

	// With no ground left under its water, a raised tile loses the water,
	// and a lowered one takes its water table from its neighbours.
	sint8 water = welt->get_water_hgt_nocheck(k);
	if(  hneu >= water  ) {
		water = (op == terraformer_t::raise) ? welt->get_groundwater() - 4 : lowered_water_table(m, water);
	}

	// ways stay: are_corners_movable let only the ground beside them move
	if(  !gr->hat_wege()  ) {
		gr->obj_loesche_alle(NULL);
	}
	show_tile(k, m.hn, water);
}


void terraformer_t::show_tile(koord k, const sint8 ground[HEX_N], sint8 water)
{
	grund_t *gr = welt->lookup_kartenboden_nocheck(k);
	if(  gr->get_typ() == grund_t::fundament  ) {
		// the floor stays; the ground shows at the corners the building leaves free
		gr->calc_image();
		grund_t::recalc_back_wall_dependants(k);
		return;
	}

	const bool was_water = gr->is_water();
	welt->show_ground_nocheck(k, ground, water);

	const bool recalc_climate = welt->get_settings().get_climate_generator() == settings_t::HEIGHT_BASED  ||
		was_water != welt->lookup_kartenboden_nocheck(k)->is_water();

	if(  recalc_climate  ) {
		welt->calc_climate( k, false );
		for(  koord d : koord::neighbours  ) {
			welt->calc_climate( k + d, false );
		}
	}

	// recalc landscape images - the climate and water changes above reach
	// the neighbours, and their transitions look at their neighbours in turn
	for(  koord d : hex_disc( 2 )  ) {
		if(  welt->is_within_limits( k + d )  ) {
			welt->recalc_transitions( k + d );
		}
	}
	grund_t::recalc_back_wall_dependants(k);
}


sint8 terraformer_t::lowered_water_table(const move_t &m, sint8 water_hgt) const
{
	const koord k = m.k;
	sint8 h0_min, hneu, h_ignored;
	min_max_corners(m.h0, h0_min, h_ignored);
	min_max_corners(m.hn, hneu, h_ignored);

	// calculate water table from surrounding tiles - start off with the water the tile stood in
	sint8 water_table = h0_min <= water_hgt ? water_hgt : welt->get_groundwater() - 4;

	// For each corner that bottoms out at the new tile minimum
	// height, the 2 neighbours sharing that corner are candidates
	// for water-table propagation: corner c is shared with
	// neighbours at edges (c+5)%6 and c.
	uint8 neighbour_flags = 0; // 6 bits, one per neighbour
	for (uint8 c = 0; c < HEX_N; c++) {
		if (m.hn[c] == hneu) {
			neighbour_flags |= (uint8)(1 << ((c + HEX_N - 1) % HEX_N));
			neighbour_flags |= (uint8)(1 << c);
		}
	}

	for(  size_t i = 0;  i < lengthof(koord::neighbours) ;  i++  ) {
		const koord neighbour = k + koord::neighbours[i];
		if(  welt->is_within_limits( neighbour )  &&  ((neighbour_flags >> i) & 1)  ) {
			grund_t *gr2 = welt->lookup_kartenboden_nocheck( neighbour );
			const sint8 water_hgt_neighbour = welt->get_water_hgt_nocheck( neighbour );
			if(  gr2  &&  (water_hgt_neighbour >= gr2->get_hoehe())  &&  water_hgt_neighbour <= hneu  ) {
				water_table = max( water_table, water_hgt_neighbour );
			}
		}
	}

	for(  size_t i = 0;  i < lengthof(koord::neighbours) ;  i++  ) {
		const koord neighbour = k + koord::neighbours[i];
		if(  welt->is_within_limits( neighbour )  ) {
			grund_t *gr2 = welt->lookup_kartenboden_nocheck( neighbour );
			if(  gr2  &&  gr2->get_hoehe() < water_table  ) {
				water_table = welt->get_groundwater() - 4;
				break;
			}
		}
	}

	// only allow water table to be lowered (except for case of sea level)
	// this prevents severe (errors!
	return min( water_table, water_hgt );
}


const char *terraformer_t::can_lower_plan_to(const player_t *player, sint16 x, sint16 y, sint8 h) const
{
	const planquadrat_t *plan = welt->access(x,y);
	const settings_t &settings = welt->get_settings();

	if(  plan==NULL  ) {
		return "";
	}

	if(  h < welt->get_groundwater() - 3  ) {
		return "Watertable reached";
	}

	const sint8 hmax = plan->get_kartenboden()->get_hoehe();
	if(  hmax == h  ||  hmax == h - 1  ) {
		return NULL;
	}

	// tunnel slope below?
	const grund_t *gr = plan->get_boden_in_hoehe( h - 1 );
	if(  !gr  ) {
		gr = plan->get_boden_in_hoehe( h - 2 );
	}

	if(  !gr  && settings.get_way_height_clearance()==2  ) {
		gr = plan->get_boden_in_hoehe( h - 3 );
	}

	if(  gr  &&  h < gr->get_pos().z + slope_t::max_diff( gr->get_weg_hang() ) + settings.get_way_height_clearance()  ) {
		return "";
	}

	// tunnel below?
	while(h < hmax) {
		if(plan->get_boden_in_hoehe(h)) {
			return "";
		}
		h ++;
	}

	// check allowance by scenario
	if (welt->get_scenario()->is_scripted()) {
		return welt->get_scenario()->is_work_allowed_here(player, TOOL_LOWER_LAND|GENERAL_TOOL, ignore_wt, 0, plan->get_kartenboden()->get_pos());
	}

	return NULL;
}


const char *terraformer_t::can_raise_plan_to(const player_t *player, sint16 x, sint16 y, sint8 h) const
{
	const planquadrat_t *plan = welt->access(x,y);
	if(  plan == NULL  ) {
		return "";
	}

	// irgendwo eine Bruecke im Weg?
	const sint8 hmin = plan->get_kartenboden()->get_hoehe();
	while(h > hmin) {
		if(plan->get_boden_in_hoehe(h)) {
			return "";
		}
		h --;
	}

	// check allowance by scenario
	if (welt->get_scenario()->is_scripted()) {
		return welt->get_scenario()->is_work_allowed_here(player, TOOL_RAISE_LAND|GENERAL_TOOL, ignore_wt, 0, plan->get_kartenboden()->get_pos());
	}

	return NULL;
}
