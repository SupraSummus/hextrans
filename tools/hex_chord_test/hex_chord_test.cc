// Self-test for src/simutrans/vehicle/screen_chord.h: where a moving object
// is drawn inside the tile it crosses.
//
// The reference geometry comes from display/hex_proj.h (tile centres on
// screen, and hex_screen_to_fractional for the way back) and from the
// regular hex on the ground: axial (q, r) lies at (q sqrt(3) / 2, q / 2 + r)
// tile pitches, with x right and y down the screen.  Nothing here restates
// the per-direction numbers screen_chord.h produces.

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "simutrans/vehicle/screen_chord.h"
#include "simutrans/display/hex_proj.h"
#include "simutrans/dataobj/koord.h"


static int failures = 0;

#define CHECK(cond, ...) do { \
	if (!(cond)) { \
		std::printf("FAIL %s:%d: ", __FILE__, __LINE__); \
		std::printf(__VA_ARGS__); \
		std::printf("\n"); \
		failures++; \
	} \
} while (0)


// Raster widths the engine zooms through that split into W/8 pixels.
static const sint16 widths[] = { 16, 32, 48, 64, 96, 128, 192, 256 };

struct vec { double x, y; };

static vec operator+(vec a, vec b) { return { a.x + b.x, a.y + b.y }; }
static vec operator-(vec a, vec b) { return { a.x - b.x, a.y - b.y }; }
static vec operator*(vec a, double k) { return { a.x * k, a.y * k }; }
static double dot(vec a, vec b) { return a.x * b.x + a.y * b.y; }
static double cross(vec a, vec b) { return a.x * b.y - a.y * b.x; }
static double len(vec v) { return std::hypot(v.x, v.y); }
static vec px(koord k) { return { (double)k.x, (double)k.y }; }

// Middle of the edge towards neighbour e, halfway to its centre, in pixels
// at raster width W.
static vec edge_middle(koord e, sint16 W)
{
	return vec{ (double)hex_screen_dx(e.x, W), (double)hex_screen_dy(e.x, e.y, W) } * 0.5;
}

// A screen vector at raster width W on the ground, in tile pitches.
static vec ground(vec s, sint16 W)
{
	double q, r;
	hex_screen_to_fractional((sint32)std::lround(s.x * 1024), (sint32)std::lround(s.y * 1024), W, q, r);
	q /= 1024;
	r /= 1024;
	return { q * std::sqrt(3.0) / 2, q / 2 + r };
}

static bool side_by_side(koord in, koord out) { return koord_distance(in, out) == 1; }


template<class F> static void for_each_way(F f)
{
	for (const koord &in : koord::neighbours) {
		for (const koord &out : koord::neighbours) {
			if (in != out) {
				f(in, out);
			}
		}
	}
}

#define WAY "in (%d,%d) out (%d,%d): "
#define WAY_ARGS in.x, in.y, out.x, out.y


// The object runs straight from the middle of the edge it enters by to the
// turn, and from there to the middle of the edge it leaves by.  The turn is
// halfway between these, but for edges side by side halfway from the tile
// centre to the corner they share.  It takes as many steps as the way is long
// on the ground, VEHICLE_STEPS_PER_TILE for a whole pitch.
static void test_way()
{
	for_each_way([](koord in, koord out) {
		const tile_way_t way(in, out);
		const uint16 steps = way.get_steps();
		for (const sint16 W : widths) {
			const vec a = edge_middle(in, W), b = edge_middle(out, W);
			const vec turn = (a + b) * (side_by_side(in, out) ? 1.0 / 3 : 1.0 / 2);
			const double pitches = len(ground(turn - a, W)) + len(ground(b - turn, W));
			CHECK(std::fabs(steps - pitches * VEHICLE_STEPS_PER_TILE) < 1.0, WAY "%u steps for %g pitches", WAY_ARGS, steps, pitches);

			for (uint32 s = 0; s <= steps; s++) {
				const bool leaving = 2 * s >= steps;
				const vec from = leaving ? turn : a, line = leaving ? b - turn : turn - a;
				const vec at = a + px(way.get_offset(s, W)) - from;
				const vec heading = px(chord_screen_step(way.get_chord(s)));
				CHECK(cross(at, line) == 0, WAY "W %d step %u: off the line", WAY_ARGS, W, s);
				// lattice vectors are at most (3, 1) eighths of the raster
				CHECK(len(at - line * (2.0 * s / steps - leaving)) <= W * std::sqrt(10.0) / 8, WAY "W %d step %u: elsewhere on the line", WAY_ARGS, W, s);
				CHECK(cross(heading, line) == 0 && dot(heading, line) > 0, WAY "step %u: heads elsewhere", WAY_ARGS, s);
			}
		}
	});
}


// The way back is the same way, and its left lane the right one there.
static void test_way_back()
{
	const sint16 W = 128;
	for_each_way([](koord in, koord out) {
		const tile_way_t way(in, out), back(out, in);
		const uint32 steps = way.get_steps();
		const koord whole = way.get_offset(steps, W);
		for (uint32 s = 0; 2 * s < steps; s++) {
			CHECK(way.get_offset(s, W) == whole + back.get_offset(steps - s, W), WAY "step %u: elsewhere on the way back", WAY_ARGS, s);
			CHECK(way.get_left_offset(s, LANE_OFFSET_STEPS, W) == back.get_left_offset(steps - s, -LANE_OFFSET_STEPS, W), WAY "step %u: other lane back", WAY_ARGS, s);
		}
	});
}


// Where an object on a lane is at step s, on the ground.
static vec on_lane(const tile_way_t &way, uint32 s, sint32 left)
{
	const sint16 W = 256;
	return ground(px(way.get_offset(s, W) + way.get_left_offset(s, left, W)), W);
}


// A lane crosses either edge where the lane of a straight way does, so it
// goes on from tile to tile.  Between them it is parallel to the way and
// does not jump.
static void test_lanes()
{
	for_each_way([](koord in, koord out) {
		const tile_way_t way(in, out);
		const uint32 steps = way.get_steps(), half = steps / 2;
		for (const sint32 left : { -LANE_OFFSET_STEPS, LANE_OFFSET_STEPS }) {
			CHECK(way.get_left_offset(0, left, 256) == tile_way_t(in, -in).get_left_offset(0, left, 256), WAY "lane %d enters elsewhere", WAY_ARGS, left);
			CHECK(way.get_left_offset(steps, left, 256) == tile_way_t(-out, out).get_left_offset(0, left, 256), WAY "lane %d leaves elsewhere", WAY_ARGS, left);
			for (const uint32 s : { (uint32)0, half }) {
				const vec run = on_lane(way, s + half - 1, left) - on_lane(way, s, left);
				const vec heading = ground(px(chord_screen_step(way.get_chord(s))), 256);
				CHECK(std::fabs(cross(run, heading)) / len(heading) < 0.02 && dot(run, heading) > 0, WAY "lane %d not parallel from step %u", WAY_ARGS, left, s);
			}
			for (uint32 s = 1; s <= steps; s++) {
				CHECK(len(on_lane(way, s, left) - on_lane(way, s - 1, left)) < 0.03, WAY "lane %d jumps at step %u", WAY_ARGS, left, s);
			}
		}
	});
}


// A pedestrian cuts the inside corner of a bend in as many steps as the
// lane on their sidewalk is long.
static void test_sidewalk_corner()
{
	for_each_way([](koord in, koord out) {
		if (out == -in) {
			return;
		}
		const tile_way_t way(in, out);
		const uint32 steps = way.get_steps();
		// y down: turning left is counter-clockwise
		const int inner_side = cross(px(chord_screen_step(-in)), px(chord_screen_step(out))) < 0 ? 1 : -1;
		for (uint16 inset = 0; inset <= STEPS_PER_TILE_EDGE / 2; inset++) {
			const sint32 left = inner_side * (STEPS_PER_TILE_EDGE / 2 - inset);
			const vec turn = on_lane(way, steps / 2, left);
			const double cut = (len(turn - on_lane(way, 0, left)) + len(on_lane(way, steps, left) - turn)) * VEHICLE_STEPS_PER_TILE;
			// three pixels
			CHECK(std::fabs(way.get_sidewalk_steps(inset) - cut) < 6.0, WAY "inset %u: %u steps, cut %g", WAY_ARGS, inset, way.get_sidewalk_steps(inset), cut);
		}
	});
}


// Left is square to the heading on the ground, and VEHICLE_STEPS_PER_TILE
// steps make a tile pitch.
static void test_left()
{
	for_each_way([](koord in, koord out) {
		const koord step = chord_screen_step(out - in);
		const vec heading = ground(px(step), 256);
		const vec left = ground(px(chord_left_offset(step, VEHICLE_STEPS_PER_TILE, 256)), 256);
		CHECK(std::fabs(dot(heading, left)) / len(heading) < 0.01, WAY "not square", WAY_ARGS);
		// y down: heading south, left is east
		CHECK(std::fabs(cross(left, heading) / len(heading) - 1.0) < 0.01, WAY "not a pitch to the left", WAY_ARGS);
	});
}


// Vehicle lengths are sixteenths of a tile edge, tiles are not whole
// numbers of them.  The number of tiles and the length on them agree, so a
// convoi loads completely on exactly the tiles it is said to need.
static void test_carunits()
{
	CHECK(std::fabs(STEPS_PER_TILE_EDGE * std::sqrt(3.0) - VEHICLE_STEPS_PER_TILE) < 1.0, "tile edge of %d steps", STEPS_PER_TILE_EDGE);
	CHECK(carunits_to_steps(CARUNITS_PER_TILE_EDGE) == STEPS_PER_TILE_EDGE, "sixteen carunits make no edge");
	for (unsigned tiles = 1; tiles <= 24; tiles++) {
		const unsigned fits = tiles_to_carunits(tiles);
		CHECK(carunits_to_steps(fits) <= tiles * VEHICLE_STEPS_PER_TILE, "%u carunits stick out of %u tiles", fits, tiles);
		CHECK(carunits_to_tiles(fits) == tiles, "%u carunits need %u tiles, not %u", fits, carunits_to_tiles(fits), tiles);
		CHECK(carunits_to_tiles(fits + 1) == tiles + 1, "%u carunits need %u tiles, not %u", fits + 1, carunits_to_tiles(fits + 1), tiles + 1);
	}
}


int main()
{
	test_way();
	test_way_back();
	test_lanes();
	test_sidewalk_corner();
	test_left();
	test_carunits();
	if (failures) {
		std::printf("hex_chord_test: %d failure(s)\n", failures);
		return EXIT_FAILURE;
	}
	std::printf("hex_chord_test: all OK\n");
	return EXIT_SUCCESS;
}
