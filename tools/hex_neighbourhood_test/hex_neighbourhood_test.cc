// Checks koord_distance_to_rect and hex_disc::at in dataobj/koord.h against
// a brute-force search over the footprint and against the union of hex discs
// around its tiles.  An axial (q, r) rectangle is a parallelogram: the square
// "(-1..size)^2 ring" that square-grid neighbour loops walk around it has two
// corners, (-1,-1) and (size.x,size.y), that are not adjacent.
//
// Then footprint_t and footprint_ring, the parallelogram a building stands on
// in each of the six orientations of its layouts, against the same searches,
// and the same with cells: a building on some of the parallelogram's tiles.
//
// Also pins pos_list_t / pos_list_wh_t in world/pos_list.h, the outward spiral
// of the placefinder: the hex disc, once each, closest first in the map plane,
// and for a footprint every place that covers a tile, once each.
//
// hex_hull_t, the hexagon around a set of tiles that stands in for its axial
// bounding rectangle: its distance against a search over the tiles inside,
// and the hull of a hex disc, which is the disc again.
//
// And hex_turn_steps, the turn of a route at a tile, which way_builder_t::
// build_river and tool_build_roadsign_t::mark_tiles use to find a route's
// bends.  They used to test whether the delta between the tiles before and
// after is on a hex axis, which a 120 degree turn is.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <utility>

#include "simutrans/dataobj/koord.h"
#include "simutrans/world/pos_list.h"


static int failures = 0;

#define CHECK(cond) do { \
	if (!(cond)) { \
		std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)


static uint32 brute_distance_to_rect(koord p, koord pos, koord size)
{
	uint32 best = 0xFFFFFFFFu;
	for (sint16 y = 0; y < size.y; y++) {
		for (sint16 x = 0; x < size.x; x++) {
			const uint32 d = koord_distance(p, pos + koord(x, y));
			if (d < best) {
				best = d;
			}
		}
	}
	return best;
}


// Clamping into the rectangle finds the nearest footprint tile.
static void test_matches_brute_force()
{
	const koord pos(3, -2);
	for (sint16 w = 1; w <= 5; w++) {
		for (sint16 h = 1; h <= 5; h++) {
			const koord size(w, h);
			for (sint16 y = -14; y <= 14; y++) {
				for (sint16 x = -14; x <= 14; x++) {
					const koord p(x, y);
					CHECK(koord_distance_to_rect(p, pos, size) == brute_distance_to_rect(p, pos, size));
				}
			}
		}
	}
}


// The tiles within n steps of the footprint are the union of hex discs of
// radius n around its tiles, and no other.
static void test_is_minkowski_sum_with_hex_disc()
{
	const koord pos(0, 0);
	for (sint16 w = 1; w <= 4; w++) {
		for (sint16 h = 1; h <= 4; h++) {
			const koord size(w, h);
			for (sint16 n = 0; n <= 5; n++) {
				std::set<std::pair<int, int> > grown;
				for (sint16 y = 0; y < h; y++) {
					for (sint16 x = 0; x < w; x++) {
						for (koord d : hex_disc(n)) {
							const koord t = koord(x, y) + d;
							grown.insert(std::make_pair((int)t.x, (int)t.y));
						}
					}
				}
				for (sint16 y = -12; y <= 12; y++) {
					for (sint16 x = -12; x <= 12; x++) {
						const bool within = koord_distance_to_rect(koord(x, y), pos, size) <= (uint32)n;
						CHECK(within == (grown.count(std::make_pair((int)x, (int)y)) == 1));
					}
				}
			}
		}
	}
}


// The ring one step out from a b x h footprint has 2(b+h)+2 tiles: the
// axial square ring minus its (-1,-1) and (b,h) corners.  For one tile
// that is the six neighbours and not (1,1) or (-1,-1).
static void test_adjacent_ring()
{
	const koord one(1, 1);
	CHECK(koord_distance_to_rect(koord( 1,  1), koord(0, 0), one) == 2);
	CHECK(koord_distance_to_rect(koord(-1, -1), koord(0, 0), one) == 2);
	CHECK(koord_distance_to_rect(koord( 1, -1), koord(0, 0), one) == 1);
	CHECK(koord_distance_to_rect(koord(-1,  1), koord(0, 0), one) == 1);

	for (sint16 w = 1; w <= 5; w++) {
		for (sint16 h = 1; h <= 5; h++) {
			const koord size(w, h);
			int ring = 0;
			for (sint16 y = -1; y <= h; y++) {
				for (sint16 x = -1; x <= w; x++) {
					if (koord_distance_to_rect(koord(x, y), koord(0, 0), size) == 1) {
						ring++;
					}
				}
			}
			CHECK(ring == 2 * (w + h) + 2);
			CHECK(koord_distance_to_rect(koord(-1, -1), koord(0, 0), size) == 2);
			CHECK(koord_distance_to_rect(koord(w, h), koord(0, 0), size) == 2);
			CHECK(koord_distance_to_rect(koord(w, -1), koord(0, 0), size) == 1);
			CHECK(koord_distance_to_rect(koord(-1, h), koord(0, 0), size) == 1);
		}
	}
}


// size() and at() index the disc in iteration order, so one random number
// picks a uniformly random tile of the disc.
static void test_disc_indexing()
{
	for (sint16 r = 0; r <= 12; r++) {
		const hex_disc disc(r);
		uint32 n = 0;
		for (koord d : disc) {
			CHECK(n < disc.size());
			CHECK(disc.at(n) == d);
			CHECK(koord_distance(koord(0, 0), d) <= (uint32)r);
			n++;
		}
		CHECK(n == disc.size());
		CHECK(disc.size() == 3u * r * (r + 1) + 1);
	}
}


// pos_list_t visits the hex disc of radius M around (0, 0) once each, never
// moving to a nearer tile: physical_distance_sq() does not decrease.
static void test_pos_list_is_sorted_disc()
{
	for (sint16 m = 0; m <= 14; m++) {
		pos_list_t list(m);
		std::set<std::pair<int, int> > seen;
		koord k;
		uint32 prev = 0;
		bool first = true;

		while (list.get_next_pos(k)) {
			CHECK(seen.insert(std::make_pair((int)k.x, (int)k.y)).second);
			CHECK(koord_distance(koord(0, 0), k) <= (uint32)m);

			const uint32 d = physical_distance_sq(koord(0, 0), k);
			CHECK(d >= prev);
			prev = d;

			if (first) {
				CHECK(k == koord(0, 0));
				first = false;
			}
		}
		CHECK(seen.size() == hex_disc(m).size());
	}
}


// ... and restart() starts over, so one list serves several searches.
static void test_pos_list_restart()
{
	pos_list_t list(5);
	koord k;
	int first_run = 0;
	while (list.get_next_pos(k)) {
		first_run++;
	}
	list.restart();
	int second_run = 0;
	while (list.get_next_pos(k)) {
		second_run++;
	}
	CHECK(first_run == (int)hex_disc(5).size());
	CHECK(second_run == first_run);
}


// The physical distance (squared) from the origin to the nearest tile of the
// footprint placed with its origin at `a`, found by looking at every tile.
static uint32 brute_footprint_distance(koord a, const footprint_t &fp)
{
	uint32 best = 0xFFFFFFFFu;
	for (koord d : fp) {
		const uint32 dist = physical_distance_sq(koord(0, 0), a + d);
		if (dist < best) {
			best = dist;
		}
	}
	return best;
}


// pos_list_wh_t walks the placements of a footprint whose nearest tile in
// steps is within M steps of the origin, once each, and never moves to a
// nearer one: the physical distance to the nearest tile does not decrease.
// The nearest tile in steps is not the nearest in the map plane when q and r
// have opposite signs: a box at (2..4, -6) is nearest at (3, -6).
static void check_pos_list_wh(const footprint_t &fp)
{
	const sint16 m = 6;
	pos_list_wh_t list(m, fp);
	std::set<std::pair<int, int> > seen;
	koord k;
	uint32 prev = 0;
	uint32 containing = 0;
	while (list.get_next_pos(k)) {
		CHECK(seen.insert(std::make_pair((int)k.x, (int)k.y)).second);

		const uint32 d = brute_footprint_distance(k, fp);
		CHECK(d >= prev);
		prev = d;
		containing += d == 0;
	}
	CHECK(containing == fp.count());

	// restart() starts over
	list.restart(fp);
	uint32 again = 0;
	while (list.get_next_pos(k)) {
		again++;
	}
	CHECK(again == seen.size());

	std::set<std::pair<int, int> > expected;
	for (sint16 y = -3 * m; y <= 3 * m; y++) {
		for (sint16 x = -3 * m; x <= 3 * m; x++) {
			if (fp.distance(koord(0, 0) - koord(x, y)) <= (uint32)m) {
				expected.insert(std::make_pair((int)x, (int)y));
			}
		}
	}
	CHECK(seen == expected);
}


// The turn of a route is the number of 60 degree steps between the two
// neighbour steps; neighbours[] runs clockwise.
static void test_turn_steps()
{
	for (int i = 0; i < 6; i++) {
		for (int j = 0; j < 6; j++) {
			const koord in = koord::neighbours[i], out = koord::neighbours[j];
			const int d = (j - i + 6) % 6;
			const uint32 expected = (uint32)(d <= 3 ? d : 6 - d);
			CHECK(hex_turn_steps(in, out) == expected);

			// the same turn after a rotation, and after a reflection (q <-> r)
			CHECK(hex_turn_steps(hex_axial_rotate(in, 1), hex_axial_rotate(out, 1)) == expected);
			CHECK(hex_turn_steps(koord(in.y, in.x), koord(out.y, out.x)) == expected);
			// and from the other end of the route
			CHECK(hex_turn_steps(-out, -in) == expected);
		}
	}
}


// ribi_type(delta between the tiles before and after) != straight, the test
// the callers used to make: the sum of the two steps is on a hex axis.
static bool legacy_is_bend(koord in, koord out)
{
	const koord sum = in + out;
	const bool on_axis = sum.x == 0  ||  sum.y == 0  ||  sum.x + sum.y == 0;
	return sum == koord(0, 0)  ||  !on_axis;
}


static void test_turn_steps_vs_legacy_bend()
{
	const koord se = koord::neighbours[0], s = koord::neighbours[1], sw = koord::neighbours[2];

	// straight on is straight in both
	CHECK(!legacy_is_bend(se, se));
	CHECK(hex_turn_steps(se, se) == 0);
	// a 60 degree turn (SE then S) is off the axes in both
	CHECK(legacy_is_bend(se, s));
	CHECK(hex_turn_steps(se, s) == 1);
	// a 120 degree turn (SE then SW) adds up to the S step: straight in the
	// legacy test, a bend in hex_turn_steps
	CHECK(se + sw == s);
	CHECK(!legacy_is_bend(se, sw));
	CHECK(hex_turn_steps(se, sw) == 2);

	// exactly the 120 degree turns differ
	for (int i = 0; i < 6; i++) {
		for (int j = 0; j < 6; j++) {
			const koord in = koord::neighbours[i], out = koord::neighbours[j];
			const bool differs = legacy_is_bend(in, out) != (hex_turn_steps(in, out) != 0);
			CHECK(differs == (hex_turn_steps(in, out) == 2));
		}
	}
}


// A route cuts a chord through a tile, from the middle of the edge it enters
// by to the middle of the edge it leaves by.  In half tiles (tile centres a
// tile apart, so the middle of an edge is half a tile from the centre) its
// length is the physical length of in + out: 2 straight on, sqrt(3) for a 60
// degree turn, 1 for a 120 degree turn.  The signal spacing counts 2, 2, 1.
static void test_turn_steps_chord_weight()
{
	for (int i = 0; i < 6; i++) {
		for (int j = 0; j < 6; j++) {
			const koord in = koord::neighbours[i], out = koord::neighbours[j];
			const uint32 turn = hex_turn_steps(in, out);
			if (turn == 3) {
				continue;
			}
			const double chord = std::sqrt((double)physical_distance_sq(in + out, koord(0, 0)));
			const sint32 weight = turn >= 2 ? 1 : 2;
			CHECK(weight == (sint32)std::floor(chord + 0.5));
		}
	}
}

// footprint_t, the tiles of a building on two of the hex axes.
// SE, S, SW: koord::neighbours[0..2], spelt out against static init order
static const koord south[3] = { koord(1, 0), koord(0, 1), koord(-1, 1) };

static void for_each_footprint(void (*check)(const footprint_t &))
{
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 3; j++) {
			if (i == j) {
				continue;
			}
			for (sint16 w = 1; w <= 4; w++) {
				for (sint16 h = 1; h <= 4; h++) {
					check(footprint_t(koord(w, h), south[i], south[j]));
				}
			}
		}
	}
}


// Convex sets of tiles in their bounding parallelogram: the hex disc round
// the middle of a 3x3, and a 2x2 and a 3x2 without an acute corner.  Flags
// go by index, so a set takes different flags along different axes.
static void for_each_footprint_with_cells(void (*check)(const footprint_t &))
{
	enum { DISC, TRIANGLE, CUT_CORNER };
	const struct { int shape; koord size; } shapes[] = {
		{ DISC, koord(3, 3) }, { TRIANGLE, koord(2, 2) }, { CUT_CORNER, koord(3, 2) },
	};
	for (const auto &s : shapes) {
		for (int i = 0; i < 3; i++) {
			for (int j = 0; j < 3; j++) {
				if (i == j) {
					continue;
				}
				const footprint_t box(s.size, south[i], south[j]);
				uint8 cells[9];
				for (uint32 n = 0; n < box.area(); n++) {
					cells[n] = 1;
				}
				if (s.shape == DISC) {
					for (uint32 n = 0; n < box.area(); n++) {
						cells[n] = koord_distance(box.at(n), box.at(1, 1)) <= 1;
					}
				}
				else {
					// an acute corner has two neighbours in the box
					for (uint32 n : { box.area() - 1, (uint32)s.size.x - 1 }) {
						uint32 neighbours = 0;
						for (koord d : box) {
							neighbours += koord_distance(d, box.at(n)) == 1;
						}
						if (neighbours == 2) {
							cells[n] = 0;
							break;
						}
					}
				}
				const footprint_t fp(s.size, south[i], south[j], cells);
				CHECK(fp.count() == (s.shape == DISC ? 7u : box.area() - 1));
				check(fp);
			}
		}
	}
}


// Each tile once, in index order and only those flagged; tile_at inverts at;
// the origin of the parallelogram is its northmost tile (screen height
// q/2 + r).
static void check_tiles(const footprint_t &fp)
{
	std::set<std::pair<int, int>> seen;
	sint32 last = -1;
	for (koord d : fp) {
		const koord t = fp.tile_at(d);
		const sint32 index = t.y * fp.size.x + t.x;
		CHECK(index > last);
		last = index;
		CHECK(d == fp.at((uint32)index));
		CHECK(fp.has(t.x, t.y));
		CHECK(fp.contains(d));
		CHECK(d == koord(0, 0)  ||  d.x + 2 * d.y > 0);
		seen.insert(std::make_pair(d.x, d.y));
	}
	uint32 flagged = 0;
	for (uint32 i = 0; i < fp.area(); i++) {
		flagged += fp.cells == NULL  ||  fp.cells[i];
	}
	CHECK(seen.size() == flagged);
	CHECK(fp.count() == flagged);
	CHECK(fp.far_corner() == fp.at(fp.area() - 1));
	CHECK(fp.is_convex());
}


// A set with a dent is not convex: three tiles in a bent row, which a 2x2
// without an obtuse corner is, or a 3x3 without both obtuse corners.
static void test_footprint_not_convex()
{
	static const uint8 bent[4] = { 1, 0, 1, 1 };       // SE, S: (1, 0) is obtuse
	CHECK(!footprint_t(koord(2, 2), south[0], south[1], bent).is_convex());
	static const uint8 dented[9] = { 0, 1, 1, 1, 1, 1, 1, 1, 0 }; // SE, SW: (0, 0) is obtuse
	CHECK(!footprint_t(koord(3, 3), south[0], south[2], dented).is_convex());
	CHECK(footprint_t(koord(3, 3), south[0], south[1], dented).is_convex());
}


// contains agrees with the tiles, and footprint_ring walks the tiles one
// step away from them, once each.
static void check_ring(const footprint_t &fp)
{
	std::set<std::pair<int, int>> ring, expected;
	for (sint16 y = -8; y <= 8; y++) {
		for (sint16 x = -8; x <= 8; x++) {
			const koord p(x, y);
			uint32 best = 0xFFFFFFFFu;
			for (koord d : fp) {
				best = std::min(best, koord_distance(p, d));
			}
			CHECK(fp.contains(p) == (best == 0));
			if (best == 1) {
				expected.insert(std::make_pair(x, y));
			}
		}
	}
	uint32 n = 0;
	for (koord d : footprint_ring(fp)) {
		ring.insert(std::make_pair(d.x, d.y));
		n++;
	}
	CHECK(ring == expected);
	CHECK(n == ring.size());
	// a parallelogram has two acute and two obtuse corners
	CHECK(fp.cells  ||  n == 2u * (uint32)(fp.size.x + fp.size.y) + 2u);
}


// footprint_t::is_ahead: the tiles one step in a direction from the
// footprint.  Its sides along u and v have size.y and size.x of them; the two
// directions between the axes meet it at a corner and see one side of each,
// size.x + size.y - 1 tiles.  The six directions together see the ring.
static void check_ahead(const footprint_t &fp)
{
	std::set<std::pair<int, int>> seen, ring;
	for (koord d : footprint_ring(fp)) {
		ring.insert(std::make_pair(d.x, d.y));
	}
	for (koord dir : koord::neighbours) {
		uint32 n = 0;
		for (koord d : footprint_ring(fp)) {
			if (fp.is_ahead(d, dir)) {
				seen.insert(std::make_pair(d.x, d.y));
				n++;
			}
		}
		const koord t = fp.tile_at(dir);
		const uint32 expected = t.y == 0 ? fp.size.y : t.x == 0 ? fp.size.x : fp.size.x + fp.size.y - 1;
		CHECK(fp.cells  ||  n == expected);
	}
	CHECK(seen == ring);
}


// Footprints are equal when their tiles are.
static void test_footprint_equality()
{
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 3; j++) {
			if (i == j) {
				continue;
			}
			// one tile, whatever the axes
			CHECK(footprint_t(koord(1, 1), south[i], south[j]) == footprint_t(koord(1, 1)));
			// transposed along swapped axes
			CHECK(footprint_t(koord(3, 2), south[i], south[j]) == footprint_t(koord(2, 3), south[j], south[i]));
			CHECK(footprint_t(koord(3, 2), south[i], south[j]) != footprint_t(koord(3, 2), south[j], south[i]));
			// a row along u, whatever v
			const int k = 3 - i - j;
			CHECK(footprint_t(koord(3, 1), south[i], south[j]) == footprint_t(koord(3, 1), south[i], south[k]));
		}
	}
	CHECK(footprint_t(koord(2, 2)) != footprint_t(koord(2, 2), south[1], south[2]));
}


// A turn by 60 degrees steps takes the cells of the (SE, S) footprint onto
// one of the three pairs of southward axes, up to a shift.
static void test_footprint_turns()
{
	const koord size(3, 2);
	const footprint_t base(size);
	for (int steps = 0; steps < 6; steps++) {
		// the turned cells, moved so that the northmost one is at the origin
		std::set<std::pair<int, int>> turned;
		koord north(0, 0);
		bool first = true;
		for (koord d : base) {
			const koord t = hex_axial_rotate(d, steps);
			if (first  ||  t.x + 2 * t.y < north.x + 2 * north.y) {
				north = t;
				first = false;
			}
		}
		for (koord d : base) {
			const koord t = hex_axial_rotate(d, steps) - north;
			turned.insert(std::make_pair(t.x, t.y));
		}
		// size.x along the k-th southward direction, size.y along the next
		const int k = steps % 3;
		std::set<std::pair<int, int>> expected;
		for (koord d : footprint_t(size, south[k], south[(k + 1) % 3])) {
			expected.insert(std::make_pair(d.x, d.y));
		}
		CHECK(turned == expected);
	}
}


// distance() is the hex distance to the nearest tile inside.
static void test_hull_distance_matches_brute_force()
{
	const koord sets[][3] = {
		{ koord(0, 0), koord(0, 0), koord(0, 0) },
		{ koord(0, 0), koord(3, 0), koord(0, 0) },
		{ koord(0, 0), koord(2, 2), koord(0, 0) },
		{ koord(1, -3), koord(-2, 1), koord(3, 2) },
		{ koord(-1, -1), koord(2, -4), koord(-3, 3) },
	};
	for (const auto &set : sets) {
		for (sint16 margin = 0; margin <= 2; margin++) {
			hex_hull_t hull(set[0]);
			hull.include(set[1]);
			hull.include(set[2]);
			hull.grow(margin);
			for (const koord &t : set) {
				CHECK(hull.distance(t) == 0);
			}
			for (sint16 y = -12; y <= 12; y++) {
				for (sint16 x = -12; x <= 12; x++) {
					uint32 best = 0xFFFFFFFFu;
					for (sint16 ty = -20; ty <= 20; ty++) {
						for (sint16 tx = -20; tx <= 20; tx++) {
							if (hull.distance(koord(tx, ty)) == 0) {
								best = std::min(best, koord_distance(koord(x, y), koord(tx, ty)));
							}
						}
					}
					CHECK(hull.distance(koord(x, y)) == best);
				}
			}
		}
	}
}


// The hull of a hex disc is the disc: unlike the axial rectangle around
// it, it reaches no further along one diagonal than along the other.
static void test_hull_of_disc_is_disc()
{
	const koord c(2, -1);
	for (sint16 r = 0; r <= 4; r++) {
		hex_hull_t hull(c);
		for (koord d : hex_disc(r)) {
			hull.include(c + d);
		}
		hex_hull_t grown(c);
		grown.grow(r);
		for (sint16 y = -10; y <= 10; y++) {
			for (sint16 x = -10; x <= 10; x++) {
				const koord p(x, y);
				const uint32 d = koord_distance(p, c);
				const uint32 expected = d > (uint32)r ? d - r : 0;
				CHECK(hull.distance(p) == expected);
				CHECK(grown.distance(p) == expected);
			}
		}
	}
}


int main()
{
	test_pos_list_is_sorted_disc();
	test_pos_list_restart();
	test_disc_indexing();
	test_matches_brute_force();
	test_is_minkowski_sum_with_hex_disc();
	test_adjacent_ring();
	test_hull_distance_matches_brute_force();
	test_hull_of_disc_is_disc();
	test_turn_steps();
	test_turn_steps_vs_legacy_bend();
	test_turn_steps_chord_weight();
	for_each_footprint(check_tiles);
	for_each_footprint(check_ring);
	for_each_footprint(check_ahead);
	for_each_footprint(check_pos_list_wh);
	for_each_footprint_with_cells(check_tiles);
	for_each_footprint_with_cells(check_ring);
	for_each_footprint_with_cells(check_ahead);
	for_each_footprint_with_cells(check_pos_list_wh);
	test_footprint_turns();
	test_footprint_not_convex();
	test_footprint_equality();

	if (failures) {
		std::fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	std::printf("hex_neighbourhood_test: all checks passed\n");
	return 0;
}
