// Self-test for ground_surface::ground_height_at in
// src/simutrans/ground/ground_surface.h: the height of the ground the
// pakset draws at a point of a tile, which a tree stands on.

#include <cstdio>

#include "simutrans/ground/ground_surface.h"


static int failures = 0;

#define CHECK(cond) do { \
	if (!(cond)) { \
		std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)


using ground_surface::corner_x;
using ground_surface::corner_y;
using ground_surface::ground_height_at;


static int corner(slope_t::type s, int c)
{
	return corner_height(s, (hex_corner_t::type)c);
}


/// The ground passes through every corner of every slope.
static void test_corners()
{
	for (int s = 0; s < slope_t::max_slopes; s++) {
		for (int c = 0; c < hex_corner_t::count; c++) {
			CHECK(ground_height_at(s, corner_x[c], corner_y[c], 1) == corner(s, c));
		}
	}
}


/// A slope whose corners lie in one plane is drawn as that plane, so its
/// centre stands at the corners' mean.  In a plane each corner is its two
/// neighbours less the centre, as c_{i+1} = c_i + c_{i+2}.
static void test_planes()
{
	int planes = 0;
	for (int s = 0; s < slope_t::max_slopes; s++) {
		int sum = 0;
		for (int c = 0; c < 6; c++) {
			sum += corner(s, c);
		}
		bool plane = true;
		for (int c = 0; c < 6; c++) {
			plane &= 6 * corner(s, (c + 1) % 6) == 6 * (corner(s, c) + corner(s, (c + 2) % 6)) - sum;
		}
		if (plane) {
			planes++;
			CHECK(ground_height_at(s, 0, 0, 6) == sum);
		}
	}
	CHECK(planes > 6);
}


/// A slope raised at one corner is the triangle of that corner and its
/// two neighbours, tilted up; the rest of the tile stays level.  The
/// square-era bilinear rule left the E and W corners out.
static void test_single_corner()
{
	const slope_t::type raised[hex_corner_t::count] = {
		slope_t::raised_E, slope_t::raised_SE, slope_t::raised_SW,
		slope_t::raised_W, slope_t::raised_NW, slope_t::raised_NE,
	};
	for (int c = 0; c < hex_corner_t::count; c++) {
		CHECK(ground_height_at(raised[c], 0, 0, 2) == 0);
		CHECK(ground_height_at(raised[c], corner_x[c] / 2, corner_y[c] / 2, 2) == 0);
		CHECK(ground_height_at(raised[c], 3 * corner_x[c] / 4, 3 * corner_y[c] / 4, 2) == 1);
	}
}


/// Corner @p c carried by the turn by @p k corners, or by the mirror that
/// sends corner 0 to corner @p k.
static int carry(int c, int k, bool mirror)
{
	return (mirror ? k + 6 - c : k + c) % 6;
}


static slope_t::type carry_slope(slope_t::type s, int k, bool mirror)
{
	int carried = 0;
	for (int c = 0; c < 6; c++) {
		carried += corner(s, c) << (2 * carry(c, k, mirror));
	}
	return (slope_t::type)carried;
}


/// Whether every edge of @p s rises at most one step, as on terrain.
static bool gentle(slope_t::type s)
{
	for (int c = 0; c < 6; c++) {
		const int d = corner(s, c) - corner(s, (c + 1) % 6);
		if (d > 1 || d < -1) {
			return false;
		}
	}
	return true;
}


/// The ground of a turned or mirrored slope is the turned or mirrored
/// ground, checked at the points (a c_i + b c_j) / 4 between the centre
/// and two corners one or two apart.
static void test_symmetry()
{
	for (int s = 0; s < slope_t::max_slopes; s++) {
		if (!gentle(s)) {
			continue;
		}
		for (int k = 0; k < 6; k++) {
			for (int mirror = 0; mirror < 2; mirror++) {
				const slope_t::type t = carry_slope(s, k, mirror);
				for (int i = 0; i < 6; i++) {
					for (int j : {(i + 1) % 6, (i + 2) % 6}) {
						const int ti = carry(i, k, mirror), tj = carry(j, k, mirror);
						for (int a = 0; a <= 4; a++) {
							for (int b = 0; a + b <= 4; b++) {
								CHECK(ground_height_at(s, (a * corner_x[i] + b * corner_x[j]) / 4, (a * corner_y[i] + b * corner_y[j]) / 4, 48)
								   == ground_height_at(t, (a * corner_x[ti] + b * corner_x[tj]) / 4, (a * corner_y[ti] + b * corner_y[tj]) / 4, 48));
							}
						}
					}
				}
			}
		}
	}
}


/// Each cut of alternating corners into three planes is a 120° turn of
/// another, so the ground takes four: a level triangle through the low
/// corners and a plane up to each high one.
static void test_alternating()
{
	const slope_t::type s = slope_t::raised_E + slope_t::raised_SW + slope_t::raised_NW;
	CHECK(ground_height_at(s, 0, 0, 1) == 0);
	CHECK(ground_height_at(s, 3 * corner_x[0] / 4, 3 * corner_y[0] / 4, 2) == 1);
}


/// Under a bend or junction the ground is level at the way's height
/// between all corners of the edges it crosses,
/// so `ground_desc_t::get_shape` gives them that of the bare slope.
static void test_bends()
{
	for (int s = 1; s < slope_t::max_slopes; s++) {
		for (int r = 1; r < 64; r++) {
			const ribi_t::ribi ribi = (ribi_t::ribi)r;
			if (ribi_t::straight_axis(ribi) || !slope_allows_ribi(s, ribi)) {
				continue;
			}
			const int h = slope_flat_way_chord_h(s, ribi);
			const int corners = ribi_corners(ribi);
			for (int i = 0; i < 6; i++) {
				for (int j = 0; j <= i; j++) {
					if ((corners >> i) & (corners >> j) & 1) {
						const int x = (corner_x[i] + corner_x[j]) / 2;
						const int y = (corner_y[i] + corner_y[j]) / 2;
						CHECK(ground_height_at(s, x, y, 2) == 2 * h);
					}
				}
			}
		}
	}
}


int main()
{
	test_corners();
	test_planes();
	test_single_corner();
	test_symmetry();
	test_alternating();
	test_bends();
	if (failures) {
		std::fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	std::printf("hex_ground_surface_test: ok\n");
	return 0;
}
