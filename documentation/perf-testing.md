# Measuring the speed cost of a patch

Upstream weighs a change on a hot path by its speed,
so a patch that touches one goes there with a number.
`tools/bench_upstream/run.py` produces that number;
this doc says why it measures the way it does.

## What to measure

Measure the upstream tree the patch is for, not hextrans:
the hex port has changed hot paths,
and only upstream loads the saves its players run.

Build as upstream's Linux nightly does
(`nightly-ubuntu.yml`: cmake `Release`, so `-O3 -DNDEBUG`).
The benchmark builds have no graphics (`SIMUTRANS_BACKEND=none`):
that times the simulation alone,
as a dedicated server runs it,
and overstates a cost relative to a game that also draws.
MSVC, which builds the Windows releases, is not covered.

The world has to be heavy.
`-ai_soak` and the default start map are far too small
(tens of convoys, a run of a second).
`run.py world` builds one with a scenario script:
a flat map with a road grid,
one transfer stop at every crossing
(stops on diagonal neighbours merge into one halt),
bus routes along every road overlapping at their ends,
and cities over the grid.
At 384×384 that is 2304 halts, 1536 convoys and 256 cities,
a game month takes about 15 s of CPU,
and halt ids pass 1024, the first table size.
Roads go through `command_x.build_way(..., straight = true)`:
the default way builder routes onto existing roads.

## Why not time the whole game

A game run to `-until` is a poor clock.
Fast-forward paces itself to `env_t::max_acceleration`
and sleeps when the simulation keeps up,
so wall time measures the cap.
Outside network mode the simulation is not deterministic either
(the RNG seed after a fixed number of steps differs from run to run),
so no two runs do the same work.
On a cloud VM, runs of the same binary spread by ±15%.
`run.py steps` removes the pacing and is still that noisy:
it bounds a cost, it rarely measures one.

## Isolate the hot function

`run.py route` calls `haltestelle_t::search_route` alone
on the loaded world for a fixed list of queries.
That is the densest user of handles and of most per-halt data;
the passenger Dijkstra dominates a big game.
The work is the same in both trees to the instruction:
the checksum of the routes found must match,
and the tool refuses a comparison where it does not.
Runs alternate between the trees, and the ratio is taken per pair,
so drift of the machine during the run cancels.
Eight pairs give a spread of about ±1.5%.

`run.py callgrind` counts the same calls under valgrind,
collecting only inside `search_route` (`--toggle-collect`),
with the cache and branch-predictor simulators on.
The counts are deterministic.
They also say why a cost is small or large:
extra instructions that hit L1 and predict well
cost far less than their count, cache misses far more.

## Worked example: bounds checks in `quickstone_tpl`

PR #358 first checked `entry < size` in `get_rep()`,
on every dereference of every handle.
Upstream rejected it as too slow
and bounded `set_id()` instead, the one place ids come in.
Measured with these tools against the tree before both:

The check per dereference, in `search_route`:

| instructions | branches | L1 misses | mispredicts | time (8 pairs) |
|---|---|---|---|---|
| +8.6% | +18.8% | ±0 | ±0 | +1.4% to +5.9%, median +2.4% |

The whole-game runs put it within their noise.
A check that never misses and always predicts
still costs a few percent in the hottest function.
The check in `set_id()` is not on that path at all:
`search_route` compiles to the same code as before.

## Finding where hextrans spends its time

A game at normal speed spends little on the simulation:
a pak128 128×128 map steps a year in about 2 s of CPU.
The rest is drawing,
as many times a second as `frames_per_second` says.
To profile it, `-load` a save on a virtual display
(`Xvfb :77` and `DISPLAY=:77`)
with an engine configured with `-DSIMUTRANS_BACKEND=sdl2`,
and stop `perf record` with `timeout -s INT`.

A game left running in fast-forward is a poor profile too:
it spends half its samples in `clock_gettime`,
waiting in `karte_t::interactive` for the pace it is held to.
`-ai_soak` steps the world flat out instead,
so a build with frame pointers under `perf` shows the simulation itself:

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_CXX_FLAGS=-fno-omit-frame-pointer
cmake --build build-release -j "$(nproc)" --target simutrans
cd simutrans && SDL_VIDEODRIVER=dummy perf record -g -- \
    ../build-release/simutrans/simutrans -use_workdir -objects pak128 \
    -nosound -nomidi -ai_soak 384 1 -until 1945.1
perf report --children
```

`perf` comes with the kernel's tools (`linux-tools-generic` on Ubuntu).
Unlike a game, the soak steps the world by a fixed 100 ms
(`karte_t::step_unattended`),
so each run of a binary ends at the same RNG state.
Two builds whose last status lines match did the same work,
and `time` on each gives the cost of a change to within a few percent.

In a pak128 `-ai_soak 384 1` to 1945,
about 7% of the CPU goes to deleting private cars.
`~private_car_t` takes the car off its tile with `leave_tile`,
so `obj_t::~obj_t` does not find it there,
logs "Could not remove" and searches every tile.
Upstream does the same.
Setting `not_on_map` after `leave_tile` saves that time;
as a speed-up without a hex reason,
it waits for upstream (`AGENTS.md` → "Refactors without a hex reason").
