// Self-test for junction_rule_t in src/simutrans/vehicle/junction.h.
//
// On the square grid the rule must give upstream's answer
// for every pair of movements when the car on the tile is moving,
// and never block where upstream lets a stopped car pass.
// Upstream's no_cars_blocking is transcribed below with its square ribis.
// On the hex grid drive-on-left must be the mirror image of drive-on-right.

#include <cstdio>

#include "simutrans/vehicle/junction.h"


static int failures = 0;

#define CHECK(cond, ...) do { \
	if (!(cond)) { \
		std::printf("FAIL %s:%d: ", __FILE__, __LINE__); \
		std::printf(__VA_ARGS__); \
		std::printf("\n"); \
		failures++; \
	} \
} while (0)


// Upstream's square ribis, N, E, S, W clockwise.
namespace square {

enum { none = 0, N = 1, E = 2, S = 4, W = 8, all = 15 };

static const int backwards[16] = { all, S, W, S|W, N, N|S, N|W, W, E, S|E, E|W, S, N|E, E, N, none };
static const int doppelr[16] = { none, N|S, E|W, none, N|S, N|S, none, none, E|W, none, E|W, none, none, none, none, none };

static bool is_single(int x) { return x == N  ||  x == E  ||  x == S  ||  x == W; }
static bool is_straight(int x) { return is_single(x)  ||  x == (N|S)  ||  x == (E|W); }
static int rotate90(int x) { return ((x | x<<4) >> 3) & 15; }
static int rotate90l(int x) { return ((x | x<<4) >> 1) & 15; }
static int rotate45(int x) { return is_single(x) ? x|rotate90(x) : x&rotate90(x); }
static int rotate45l(int x) { return is_single(x) ? x|rotate90l(x) : x&rotate90l(x); }

static bool is_perpendicular(int x, int y)
{
	if(  is_straight(x)  ) {
		return (doppelr[x] | doppelr[y]) == all;
	}
	return x != y  &&  (x - y) % 3 == 0;
}

// The direction of a car crossing the tile, heading @p in and leaving by @p out.
static int chord(int in, int out) { return in == out ? in : in|out; }

// Upstream's vehicle_base_t::no_cars_blocking for a car on a 4-way junction,
// heading @p other_in and leaving by @p other_out,
// against one about to enter heading @p in and leaving by @p out.
static bool blocks(bool drives_on_left, int other_in, int other_out, bool other_moving, int in, int out)
{
	const int current_direction = in;
	const int next_direction = chord(in, out);
	const int next_90direction = out;
	const int other_direction = chord(other_in, other_out);
	const int other_90direction = other_out;

	if(  other_90direction == next_90direction  ) {
		return true;
	}
	const bool across = next_direction == (drives_on_left ? rotate45l(next_90direction) : rotate45(next_90direction));
	const bool other_across = other_direction == (drives_on_left ? rotate45l(other_90direction) : rotate45(other_90direction));
	if(  other_direction == next_direction  &&  !(other_across || across)  ) {
		return true;
	}
	const bool straight = next_direction == next_90direction;
	const int current_90direction = straight ? backwards[next_90direction] : (~(next_direction|backwards[next_90direction]))&0x0F;
	const bool other_straight = other_direction == other_90direction;
	const bool other_exit_same_side = current_90direction == other_90direction;
	const bool other_exit_opposite_side = backwards[current_90direction] == other_90direction;
	if(  across  &&  ((is_perpendicular(current_90direction,other_direction)  &&  other_moving)  ||  (other_across  &&  other_exit_opposite_side)  ||  ((other_across  ||  other_straight)  &&  other_exit_same_side  &&  other_moving) ) )  {
		return true;
	}
	const bool headon = backwards[current_direction] == other_direction;
	const bool other_exit_across = (drives_on_left ? rotate90l(next_90direction) : rotate90(next_90direction)) == other_90direction;
	if(  straight  &&  (is_perpendicular(current_90direction,other_direction)  ||  (other_across  &&  other_moving  &&  (other_exit_across  ||  (other_exit_same_side  &&  !headon))) ) ) {
		return true;
	}
	return other_direction == current_direction  &&  current_90direction == none;
}

}


static void check_square(bool drives_on_left)
{
	const junction_rule_t rule(4, drives_on_left);
	const int dirs[4] = { square::N, square::E, square::S, square::W };
	for(  int oi : dirs  ) {
		for(  int oo : dirs  ) {
			for(  int i : dirs  ) {
				for(  int o : dirs  ) {
					if(  oo == square::backwards[oi]  ||  o == square::backwards[i]  ) {
						continue; // no U-turns on a junction
					}
					for(  bool moving : { true, false }  ) {
						const bool upstream = square::blocks(drives_on_left, oi, oo, moving, i, o);
						// the rule takes the edges a car enters and leaves by
						const bool ours = rule.blocks(square::backwards[oi], oo, moving, square::backwards[i], o);
						if(  moving  ) {
							CHECK(ours == upstream, "square, left %d: other %d->%d, entering %d->%d: upstream %d, rule %d", drives_on_left, oi, oo, i, o, upstream, ours);
						}
						else {
							CHECK(!ours || upstream, "square, left %d: stopped %d->%d blocks %d->%d, upstream does not", drives_on_left, oi, oo, i, o);
						}
					}
				}
			}
		}
	}
}


// Drive-on-left is drive-on-right in a mirror that takes edge k to edge 3 - k.
static void check_hex_mirror()
{
	const junction_rule_t right(6, false), left(6, true);
	auto edge = [](int k) { return ribi_t::nesw[(k + 6) % 6]; };
	for(  int oi = 0;  oi < 6;  oi++  ) {
		for(  int oo = 0;  oo < 6;  oo++  ) {
			for(  int i = 0;  i < 6;  i++  ) {
				for(  int o = 0;  o < 6;  o++  ) {
					const bool r = right.blocks(edge(oi), edge(oo), true, edge(i), edge(o));
					const bool l = left.blocks(edge(3-oi), edge(3-oo), true, edge(3-i), edge(3-o));
					CHECK(r == l, "hex mirror: other %d->%d, entering %d->%d: right %d, left %d", oi, oo, i, o, r, l);
				}
			}
		}
	}
}


int main()
{
	check_square(false);
	check_square(true);
	check_hex_mirror();
	if(  failures  ) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
