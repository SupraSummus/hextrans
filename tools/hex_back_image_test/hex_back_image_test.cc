// Self-test for the back-wall geometry and hide-test helpers in
// src/simutrans/ground/back_wall_geometry.h.

#include <cstdio>
#include <cstdlib>

#include "simutrans/display/hex_proj.h"
#include "simutrans/ground/back_wall_geometry.h"


// grund_t::WALL_IMAGE_COUNT, hard-coded so the test stays stand-alone.
static constexpr uint16 WALL_IMAGES = 11;
static constexpr sint16 FENCE_OFFSET = WALL_IMAGES * WALL_IMAGES * WALL_IMAGES;


static void expect(bool ok, const char *what)
{
	if (!ok) {
		std::fprintf(stderr, "hex_back_image_test: %s\n", what);
		std::abort();
	}
}


// A hex slope from per-corner heights (each 0..3), in hex_corner_t order.
static slope_t::type make_slope(uint8 e, uint8 se, uint8 sw, uint8 w, uint8 nw, uint8 ne)
{
	return (slope_t::type)(e | se << 2 | sw << 4 | w << 6 | nw << 8 | ne << 10);
}


// The hide test reads each wall's shared vertex as the foot of a column
// of the screen through the neighbour, a row (`koord(0, -1)`) high.
static void test_hide_columns()
{
	const auto shared = [](hex_corner_t::type c, koord nbr, hex_corner_t::type nbr_c) {
		hex_vertex_t owners[3];
		vertex_owners(koord(0, 0), c, owners);
		bool found = false;
		for (const hex_vertex_t &o : owners) {
			found |= o.tile == nbr  &&  o.corner == nbr_c;
		}
		return found;
	};
	for (const back_wall_geometry_t &g : back_wall_geometry) {
		expect(shared(g.this_a, g.nbr, g.nbr_a)  &&  shared(g.this_b, g.nbr, g.nbr_b), "a wall's corners are not one vertex");
	}

	const sint16 row = (sint16)-hex_screen_dy(0, -1, 64);
	expect(hex_screen_dx(0, 64) == 0, "a row step is not straight up");
	for (uint8 c = 0; c < hex_corner_t::count; c++) {
		const koord foot = hex_corner_centre_offset((hex_corner_t::type)c);
		hex_corner_t::type above = (hex_corner_t::type)c;
		for (uint8 a = 0; a < hex_corner_t::count; a++) {
			const koord p = hex_corner_centre_offset((hex_corner_t::type)a);
			if (p.x == foot.x  &&  p.y < foot.y) {
				// the 64-unit corners lie a pixel inside the lattice at the bottom
				expect(foot.y - p.y == row - 1, "a column is not a row high");
				above = (hex_corner_t::type)a;
			}
		}
		expect(corner_above((hex_corner_t::type)c) == above, "corner_above is not the corner up the column");
	}
}


static void test_lowest_ground_at_corner()
{
	const slope_t::type s = make_slope(/*e*/0, /*se*/3, /*sw*/3, /*w*/1, /*nw*/3, /*ne*/2);
	const sint16 wall0 = 1, wall1 = WALL_IMAGES, wall2 = WALL_IMAGES * WALL_IMAGES;
	for (uint8 c = 0; c < hex_corner_t::count; c++) {
		expect(lowest_ground_at_corner(s, 0, WALL_IMAGES, (hex_corner_t::type)c) == corner_height(s, (hex_corner_t::type)c), "no wall clamps");
	}
	// a wall reaches down to the lower corner of its edge, on that edge only
	expect(lowest_ground_at_corner(s, wall0, WALL_IMAGES, hex_corner_t::NW) == 1, "wall 0 at NW");
	expect(lowest_ground_at_corner(s, wall0, WALL_IMAGES, hex_corner_t::NE) == 2, "wall 0 at NE");
	expect(lowest_ground_at_corner(s, wall1, WALL_IMAGES, hex_corner_t::NW) == 2, "wall 1 at NW");
	expect(lowest_ground_at_corner(s, wall2, WALL_IMAGES, hex_corner_t::NE) == 0, "wall 2 at NE");
	expect(lowest_ground_at_corner(s, wall2, WALL_IMAGES, hex_corner_t::NW) == 3, "wall 2 at NW");
	expect(lowest_ground_at_corner(s, FENCE_OFFSET - 1, WALL_IMAGES, hex_corner_t::SE) == 3, "all walls at SE");
	expect(lowest_ground_at_corner(s, FENCE_OFFSET + wall0, WALL_IMAGES, hex_corner_t::NW) == 3, "a fence clamps");
}


static void test_hide_test_height()
{
	const sint16 h = 100, z = 16, row = 32;
	expect(hide_test_height(h, make_slope(0, 0, 1, 0, 2, 0), 0, WALL_IMAGES, hex_corner_t::SW, z, row) == h + z,   "foot lowest");
	expect(hide_test_height(h, make_slope(0, 0, 3, 0, 0, 0), 0, WALL_IMAGES, hex_corner_t::SW, z, row) == h + row, "head lowest");
	expect(hide_test_height(h, make_slope(0, 0, 0, 3, 0, 0), 0, WALL_IMAGES, hex_corner_t::W,  z, row) == h + 3*z, "W alone");
}


int main()
{
	test_hide_columns();
	test_lowest_ground_at_corner();
	test_hide_test_height();
	std::printf("hex_back_image_test: all checks passed\n");
	return 0;
}
