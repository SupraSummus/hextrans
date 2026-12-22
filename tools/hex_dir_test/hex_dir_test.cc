// Self-test for hex_heading() and hex_nearest_edge() in
// src/simutrans/dataobj/koord_hex.cc and for
// sprite_dir_of() and sprite_index() in
// src/simutrans/descriptor/sprite_dir.h: the headings run clockwise around the
// tile, and in art drawn for the square grid each shows the sprite whose
// screen heading is nearest to its own.
//
// The hex side comes from display/hex_proj.h.  The sprite side comes from the
// square grid that art is drawn for: slot `dir_X` shows an object heading along
// the square step X, which the square 2:1 dimetric view puts on screen at
// ((i - j) * W/2, (i + j) * W/4) (upstream viewport_t::get_screen_coord).

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "simutrans/descriptor/sprite_dir.h"
#include "simutrans/display/hex_proj.h"
#include "simutrans/dataobj/koord.h"
#include "simutrans/dataobj/ribi.h"


static constexpr sint16 W = 64;
static const double PI = std::acos(-1.0);

static int failures = 0;

#define CHECK(cond, ...) do { \
	if (!(cond)) { \
		std::printf("FAIL %s:%d: ", __FILE__, __LINE__); \
		std::printf(__VA_ARGS__); \
		std::printf("\n"); \
		failures++; \
	} \
} while (0)


struct vec { double x, y; };

static vec hex_screen(koord step)
{
	return { (double)hex_screen_dx(step.x, W), (double)hex_screen_dy(step.x, step.y, W) };
}

// Square step shown by each slot, indexed as in sprite_index().
static const koord slot_square_step[8] = {
	koord( 0,  1), // S
	koord(-1,  0), // W
	koord(-1,  1), // SW
	koord( 1,  1), // SE
	koord( 0, -1), // N
	koord( 1,  0), // E
	koord( 1, -1), // NE
	koord(-1, -1), // NW
};
static const char *const slot_name[8] = { "S", "W", "SW", "SE", "N", "E", "NE", "NW" };

static vec slot_screen(int slot)
{
	const koord s = slot_square_step[slot];
	return { (double)((s.x - s.y) * W / 2), (double)((s.x + s.y) * W / 4) };
}

static double angle_deg(vec a, vec b)
{
	const double c = (a.x * b.x + a.y * b.y) / (std::hypot(a.x, a.y) * std::hypot(b.x, b.y));
	return std::acos(std::fmax(-1.0, std::fmin(1.0, c))) * 180.0 / PI;
}

static double deg_atan(double t) { return std::atan(t) * 180.0 / PI; }


// The slot nearest to a screen heading; fails if two slots come within 1°
// of a tie, which would make the table a matter of taste.
static int nearest_slot(vec h, double &err)
{
	int best = -1;
	double best_err = 1e9, second_err = 1e9;
	for (int s = 0; s < 8; s++) {
		const double e = angle_deg(h, slot_screen(s));
		if (e < best_err) {
			second_err = best_err;
			best_err = e;
			best = s;
		}
		else if (e < second_err) {
			second_err = e;
		}
	}
	CHECK(second_err - best_err > 1.0, "heading (%g,%g): slots tie", h.x, h.y);
	err = best_err;
	return best;
}


// The 6 edges: nearest slot, at most atan(1/7) = 8.13° off (NE, SE, SW, NW
// fall between a square axis and a diagonal; N and S hit a diagonal).
static void test_edges()
{
	double max_err = 0;
	for (const koord &step : koord::neighbours) {
		double err;
		const int want = nearest_slot(hex_screen(step), err);
		const uint8 got = sprite_index(sprite_dir_of(hex_heading(step)), 8);
		CHECK(got == want, "edge (%d,%d): slot %s, nearest is %s (%.2f°)",
		      step.x, step.y, slot_name[got], slot_name[want], err);
		max_err = std::fmax(max_err, err);
	}
	CHECK(std::fabs(max_err - deg_atan(1.0 / 7)) < 1e-9, "edges: max error %.4f°", max_err);
	std::printf("edges:  max error %.2f°\n", max_err);
}


// The chords of the 6 bends, each the sum of two neighbouring edge steps:
// nearest slot, at most atan(1/3) = 18.43° off.
// Straights and 120 degree bends have a chord on an edge and are covered by
// test_edges.
static void test_bend_chords()
{
	double max_err = 0;
	for (int i = 0; i < 6; i++) {
		const koord a = koord::neighbours[i];
		const koord b = koord::neighbours[(i + 1) % 6];
		const koord chord(a.x + b.x, a.y + b.y);
		double err;
		const int want = nearest_slot(hex_screen(chord), err);
		const uint8 got = sprite_index(sprite_dir_of(hex_heading(chord)), 8);
		CHECK(got == want, "chord (%d,%d): slot %s, nearest is %s",
		      chord.x, chord.y, slot_name[got], slot_name[want]);
		max_err = std::fmax(max_err, err);
	}
	CHECK(std::fabs(max_err - deg_atan(1.0 / 3)) < 1e-9, "chords: max error %.4f°", max_err);
	std::printf("chords: max error %.2f°\n", max_err);
}


// Twelve images have one per heading, clockwise from SE by 30 degrees; of
// four, the opposite headings share one.
static void test_dirs()
{
	for (uint8 dir = 0; dir < SPRITE_DIRS; dir++) {
		const koord a = koord::neighbours[dir / 2];
		const koord b = dir % 2 ? koord::neighbours[(dir / 2 + 1) % 6] : koord(0, 0);
		const uint8 got = sprite_dir_of(hex_heading(koord(a.x + b.x, a.y + b.y)));
		CHECK(got == dir, "heading %d: got %d", dir, got);
		CHECK(sprite_index(dir, SPRITE_DIRS) == dir, "heading %d: hex image %d", dir, sprite_index(dir, SPRITE_DIRS));
		const uint8 back = (dir + SPRITE_DIRS / 2) % SPRITE_DIRS;
		CHECK(sprite_index(dir, 4) < 4  &&  sprite_index(dir, 4) == sprite_index(back, 4), "heading %d: image %d of 4", dir, sprite_index(dir, 4));
	}
}


// A tile displacement in the plane of the flat-top hexagons.
static vec plane(koord k)
{
	return vec{ 1.5 * k.x, std::sqrt(3.0) * (k.y + 0.5 * k.x) };
}


// hex_heading against angles measured in that plane,
// for every displacement up to 6 steps.
static void test_heading()
{
	for (koord d : hex_disc(6)) {
		ribi_t::ribi want = ribi_t::none;
		if (d != koord(0, 0)) {
			for (int i = 0; i < 6; i++) {
				if (angle_deg(plane(d), plane(koord::neighbours[i])) < 60 - 1e-9) {
					want |= (ribi_t::ribi)(1 << i);
				}
			}
		}
		const ribi_t::ribi got = hex_heading(d);
		CHECK(got == want, "(%d,%d): heading %d, want %d", d.x, d.y, got, want);
	}
}


// hex_nearest_edge against the least angle in the plane,
// a tie going to the edge clockwise of the displacement.
static void test_nearest_edge()
{
	for (koord d : hex_disc(6)) {
		ribi_t::ribi want = ribi_t::none;
		double least = 180;
		for (int i = 0; d != koord(0, 0)  &&  i < 6; i++) {
			const koord e = koord::neighbours[i];
			const bool clockwise = d.x * e.y - d.y * e.x > 0;
			const double angle = angle_deg(plane(d), plane(e)) - (clockwise ? 1e-6 : 0);
			if (angle < least) {
				least = angle;
				want = (ribi_t::ribi)(1 << i);
			}
		}
		const ribi_t::ribi got = hex_nearest_edge(d);
		CHECK(got == want, "(%d,%d): nearest edge %d, want %d", d.x, d.y, got, want);
	}
}


int main()
{
	test_dirs();
	test_edges();
	test_bend_chords();
	test_heading();
	test_nearest_edge();
	if (failures) {
		std::printf("hex_dir_test: %d failure(s)\n", failures);
		return EXIT_FAILURE;
	}
	std::printf("hex_dir_test: all OK\n");
	return EXIT_SUCCESS;
}
