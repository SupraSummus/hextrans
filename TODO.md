# TODO

Work still to do,
by the rules in `AGENTS.md` → "TODO file rules".

## Playability: what a player meets on the hex map, outside the geometry port (#449)

### Relief legibility

Plateaus at different heights look alike.
A ground image depends only on slope and climate
(`ground_desc_t::get_ground_tile`),
so the pak's lightmap can shade a slope
but cannot tell height 1 from height 6;
the climate bands are the only cue.
Colouring the ground by height band was turned down.

Terrain casts no shadows,
in an orthographic view the strongest cue to height.
Next move: flag a tile when the ground towards the sun
(south-west, 45° up, `hex_synth.GROUND_SUN` in hextrans-pak128)
rises above the sun's ray through it,
recomputed round a terrain change as `recalc_transitions` is
and on load, without a save field,
and draw flagged tiles from a darker copy of their ground image.
`imagemanager_t::get_image` keeps a recoded copy of an image
for each player whose colours it carries;
a ground image can keep its shadowed copy the same way,
recoded with the day/night table,
so the draw costs memory and no work per pixel.
An overlay blend is no substitute,
as image blends come only at 25, 50 and 75 % (`TRANSPARENT*_FLAG`).

### Scripted network builder

`simutrans/ai/network_builder` grows a railway between towns
for tests and screenshots
(`tools/ai_soak.py --script network_builder --freeplay`).
What its soaks still turn up:

The way builder leaves a gap at a field foundation.
On pak128 seed 4 the route Wells – Lichfield logs
`Cannot remove fundation at (43,88,3) because Not enough fields would remain`
and leaves a gap the script logs (`gap in Wells - Lichfield`).
Next move: have the route search treat a factory field
the factory cannot spare as an obstacle,
so it plans around it instead of failing at build time.

### Found playing through the interface

Gaps a player meets, found while playing through `-a11y`
(`documentation/a11y.md`).

City destination minimaps drawn in axial coordinates.
`gui_city_minimap_t` maps `koord` straight to pixels,
so the hexagon world shows as a sheared parallelogram with black corners,
and a destination cell is smaller than a pixel at the window's size.
Next move: draw it with the projection `minimap_t` uses for the world map,
and paint each destination at least 2×2 pixels.

A stop's "no route" count includes other people's trips.
When a home has no stop, `stadt_t::step_passagiere` books its return trip
as no route at the stop nearest the destination,
so a new stop shows hundreds of stranded passengers
that nobody near it generated.
Next move: book those trips under a stop statistic of their own,
such as "no stop at home",
and show it in the stop window and chart next to the other three.

White curves on the white chart background.
`COL_CITIZENS` and `COL_HAPPY` are white,
and with pak128's theme `SYSCOL_CHART_BACKGROUND` is white too,
so the city's citizens and a stop's happy passengers draw nothing.
Next move: give both a colour that reads on light and dark themes
and check every `*_color` table drawn by `gui_chart_t` for the same clash.

A schedule entry's delete button takes two clicks by node.
On a row that is not selected,
`click W.N` on the button selects the row and a second click deletes the stop,
while `click @X,Y` on the drawn "X" deletes it at once.
Both queue the same click, at the centre of the node's rectangle for `W.N`,
so the rectangle `gui_schedule_entry_t`'s `del` reports
moves when its row is selected.
Next move: print that rectangle for a selected and an unselected row
next to where the "X" is drawn.

A way's info window names directions with one letter each
(`ribi_t::names`: `e S w W N E` for SE, S, SW, NW, N, NE),
so a player reads `W` as west and `E` as east.
Next move: print the two-letter compass names from the edge convention
in `weg_t::info`.

The savegame list deletes a file on one click of "X".
Next move: ask in a small dialog before deleting,
or move the file to a trash folder the list can restore from.

Nothing checks that every window can be read.
A component without its own `a11y` shows as `?`,
and one that reads past its data crashes the game,
yet both surface only when a session happens to open that window.
Next move: a CI job that starts pak64 under `xvfb-run` with `-a11y`,
opens each main-menu tool and each window those open through `tools/a11y.py`,
and fails on a `?` node or a crash.

## City frontage: house rows along axis and chord streets (#415)

### City street grid

Towns grow by the hex-disc rules of `simutrans/config/cityrules.tab`,
which stand in for pak64's square rules and for pak128, which has none.
The first set keeps two rows of houses between streets
and side streets four tiles apart,
but its towns have many dead ends and few straight streets.
The aim is straight streets every third column
crossed square by streets along chords every fifth row
(`documentation/hex-city-frontage.md`).
A town keeps no orientation:
each street goes on from the one it branches off.
In trials a rule that saw two or three tiles of a chord street
took them for a street of another orientation;
with longer windows at branches
towns grew in districts of one orientation each.
A rule may build over a house or a dead end of the town
(the centre symbol), so a stub that stopped can go.
A chord street's first tile joins one of two street tiles
before the tile after it shows which way the street turns,
so such rules need build_road to move that join afterwards.
Next move: write such rules into `cityrules.tab`,
tuned with `tools/city_streets.py`
until districts span several blocks.

### City houses facing a run of road edges

A facade on the chord across the road edges of a house
faces one of 18 ways, set when the house is built,
and city-building layouts give six.
Next move: extend the `tools/city_anisotropy.py` dump
with the road edges around each city building,
count the run shapes in grown towns,
and if single runs dominate,
widen city-building layouts to the 18 facings,
with `orient_city_building` taking the longest run
and a dummy description in `tests/test-pak/`.

### House annex on a chord street

A house meeting a chord street with one edge
stands 1.3 from the carriageway centre, against 1.0 on an axis street.
Next move, after the 18 facings:
let such a house put a second object on the road tile in front,
drawn as a stop on a way is, with back and front images
from the house's own description,
removed with the house or the road.

## AI players on the hex grid (#283)

### C++ AI station sites still square

The C++ AIs (`player/ai*.cc`) run on hex engine pieces
(`koord_distance`, the way builder, hex-disc coverage),
and their station search walks the hex dilation of the factory
and measures runs of stations along all three axes
(`player/ai_site.h`, `tools/hex_ai_site_test`, `tests/tests/test_ai_site.nut`),
but part of their hand-written site selection is still square.

`ai_t::suche_platz` tries the two axes towards the destination,
`(sgn dx, 0)` and `(0, sgn dy)`,
so a rail station beside a factory only runs along N-S or SE-NW,
and a destination to the NE or SW gets a run 60° off its direction.
Next move: take the two of `koord::neighbours`
with the largest `physical_dot_x2` against `target - start`
(as `ai_shore_second_dir` does for harbours)
and add a NE and a SW target to `test_ai_site_station_reaches_factory`.
`ai_goods_t::baue_bahnhof` decides where to start building
by looking at the four axial diagonals `(±1,±1)` of each station tile,
two of which are two steps away,
and none of which is the tile beside it along the run.
Next move: build an own station beside the run in `test_ai_site.nut`
to pin what it is for, then loop over `koord::neighbours`.

### Harbours no test reaches

The harbour path past `ai_t::find_harbour` has no automated check:
`-ai_soak` never builds a harbour in its first three game years
(none in 32 seeds on 128×128),
so `create_ship_transport_vehicle`,
`create_simple_rail_transport` on a NE-SW run
and the vehicle start tile in `create_rail_transport_vehikel`
are only covered by reading.
Next move: let `test_ai_site.nut` build a water factory,
a consumer and a coast with `tool_build_factory`,
run `ai_goods_t::suche_platz1_platz2` and the build steps
through a probe in `api_ai_test.cc`,
and assert the ship line and the rail station on each shore direction.

`sqai`'s harbour code
(`ship_connector_t.build_harbour`, `finder.check_harbour_place`)
is ported by reading only:
`tools/ai_soak.py --script sqai` never picks a ship link it can place.
Next move: a test in `test_ai_scripted.nut`
that builds a coast in each of the six directions,
runs `ship_connector_t.find_anchorage` and `build_harbour` through `ai_eval`
and asserts the dock and its water tiles.

### `sqai_rail` refuses to load

`sqai_rail` refuses to load on the hex grid
(a `throw` at the top of its `ai.nut`):
its double track and station extensions are built on square offsets
and the old straight ribis 5 / 10,
and its `check_station` reads the removed `dir.east` / `dir.west`.
Whether to port it, keep it refusing or remove it is decision #420.
A port rebuilds those parts on the three hex axes
and drives its `rail_connector_t` through `ai_eval` in `test_ai_scripted.nut`.

### Passenger AI measures a town by its box

The passenger AI's hub test and hub search
(`ai_passenger_t::get_our_hub` and `find_area_for_hub`)
share the axial rectangle `get_linksoben()`/`get_rechtsunten()` of `stadt_t`,
a sheared box round the town's hexagon,
and `find_airport_pos` / `find_harbour_pos` measure "out of town"
against it too.
The hub test has to use whatever the search uses,
or the AI stops finding the hubs it builds.
Next move: measure all four with `stadt_t::get_area()`,
the hexagon that `find_nearest_city` and stop names already use.

### Passenger AI skips streets along chords

A stop with 9, 36 or 72 layouts can stand on a 60° bend,
but the passenger AI looks for straight road tiles only
(`ai_passenger_t::find_area_for_hub` and `walk_city`),
so a street along a chord gets none of its stops.
Both pick the tile before they pick the stop.
Next move: pick the stop first
and take the tiles where its `get_through_line` finds a line.

### Passenger AI reuses and removes the wrong tiles

Reusing a harbour or airport the AI already built reads the wrong tile.
`create_water_transport_vehicle` takes `get_basis_pos()` of a halt
that has a dock as the dock tile,
but that is the tile nearest the halt's centre
(`haltestelle_t::recalc_basis_pos`),
which can be its bus stop,
so the route test for the ship would start on land
and no second ferry from the town gets built.
The end-city branch of `create_water_transport_vehicle`
and `create_air_transport_vehicle` also assigns `start_hub = h`
where it means `end_hub`, as upstream does.
Next move: take the dock tile from the halt's tiles by station type,
assign `end_hub`,
and soak a map where one town gets a second route.

When the second airport of a new air link cannot be built,
`create_air_transport_vehicle` removes the first one
by clearing air ways in the axial 3×3 box
around the halt's `get_basis_pos()`,
a tile of the halt, not the airport's centre,
so the box misses part of the taxiways and the runway,
and the leftovers cost the AI upkeep.
Next move: remove the air ways connected to the halt's air stops,
walking the taxiways from them as a flood fill over `air_wt`.

## Learned AI: goods AI link choice fitted from long soaks (#346)

### AI policy learning

`-ai_policy`, `-ai_policy_passenger` and `tools/ai_learn.py`
fit the AIs' link choices to what links earned in soaks.

Some links the goods AI builds never carry anything.
`-ai_soak 128 5 -ai_policy tools/ai_policies/pak64-goods.policy`
builds Kohle from (27,39) to (16,24) in 1930.06,
and its trucks earn nothing until they are retired after six empty months.
`policy_tried` keeps the policy from building it again,
which hides the cause.
Until road vehicles on SE-S bends had a direction,
trucks meeting head on there stood for good;
that may have been it.
Next move: load that map at the build month,
check whether both stops cover their factory
and whether the trucks find a route,
against the square site selection in "C++ AI station sites still square".

A link's value depends on the rest of the network.
A link into a factory whose output nobody moves fills the factory's input store,
and its trucks stand:
in the fitted data, 9% of links into intermediate factories paid back,
against 27% into end consumers,
and the `downstream` feature (the consumer's output moved last month)
did not separate them.
Next move: a candidate that builds a chain the AI can sell at the end,
supplier → factory together with factory → consumer,
scored and logged as one decision with both links' convoys.

Some tries still fail, mostly with `no_place`
(`suche_platz1_platz2` found no stop place): 8 of 108 in a learning round.
Each costs a month's decision.
Next move: have `pick_by_policy` look for the stop places of its best candidate
and fall back to the next one when there are none.

The labels `ai_learn.py` fits charge a link the maintenance it added when built,
so a road a later link shares is charged to the first one only.
Next move: log with each link's closing, and at the end of the soak,
the upkeep of what `remove_dead_end_road` would remove from its stops,
and charge that instead.

The passenger AI's links do not pay in pak64 from 1930.
It goes bankrupt in every soak within two years,
scoring -0.85 on 128x128 seeds 9-24
(`tools/ai_learn.py --ai passenger --eval none`).
Its stops cost most of its upkeep:
in `-ai_soak 128 3` at 1932,
19 stop buildings are 70% of its monthly maintenance
and 313 road tiles 15%, one stop costing as much as about 76 road tiles.
With `-ai_policy_passenger` exploring,
4 of 59 town pairs paid back over ten years, the best by 31 000;
without the in-town lines (`city_stops = 0`) 3 of 25,
all on stops it already had, by under 3 000.
So the fitted policy never builds, and keeps the starting money.
Next move: find what a bus earns per passenger and trip
against what pak64's square-grid games show,
to tell the pakset's economy from a smaller hex catchment
(19 tiles against 25 at radius 2) or a passenger routing fault.

A closed intercity bus line leaves its road and its upkeep:
both ends join town streets, so `remove_dead_end_road` keeps it.
Next move: hand such a road to the public player,
as `player_t::ai_bankrupt` does with a bankrupt player's roads.

Only part of the AI has a policy.
The goods AI in slot 2 never builds rail (`rail_transport = nr > 2`);
one `-ai_policy` file drives the one goods AI.
Next move: `-ai_policy SLOT=FILE` per player,
so that soaks with several goods AIs on one map
fit policies that compete for the same suppliers.

## Robustness: fuzzing, sanitizers and network hardening (outside the port) (#380)

### fuzz_pak has no seed source

`fuzz_pak` starts from its reproducers alone
(`documentation/fuzz-corpora.md`),
so a campaign has to find the well-formed node of each reader by mutation,
and whole versions of them stay unreached.
Next move: a seed source that `tools/fuzz.sh` writes,
one object per reader type with all the children
its descriptor asks for through `get_child`.

### A campaign cannot cut its corpus in one build of 64

`afl-cmin` gives the harness a coverage map one byte too small,
which only matters when the size is a multiple of 64.
It then stops with "Unable to request new process from fork server",
and the night fails without a finding and keeps its old corpus.
Next move: in `afl_tool` of `tools/fuzz.sh`,
hide the harness's own map size from `afl-cmin`,
so that it uses the larger `AFL_MAP_SIZE` set there.

### A tunnel portal on a way it cannot cross stops the server

`tunnel_builder_t::build_tunnel_portal` lays a road over a water way,
and `grund_t::neuen_weg_bauen` calls `dbg->fatal`
when the pakset has no crossing for the two.
`fuzz_command` finds it.
Next move: refuse such an end tile before building anything,
through `crossing_logic_t::get_crossing` as `way_builder_t` does.

### Removing a tunnel portal at the map edge stops the server

`tunnel_builder_t::remove` redraws the tile the portal faced,
and reads a null tile when that lies off the map.
`fuzz_command` finds it.
Next move: skip the redraw where `welt->lookup_kartenboden` finds no ground.

### A tunnel dragged off the map stops the server

`tool_build_tunnel_t::do_work` marks the end tile,
and `way_builder_t::intern_calc_straight_route` reads each tile on the way,
without asking whether they are on the map.
`fuzz_command` finds both.
Next move: refuse an end off the map at the top of `do_work`,
and end the route at the edge.

### Power lines crash after changes to the ground under them

`fuzz_command` finds two crashes:
the remover deletes a power net that was already freed,
and `leitung_t::gimme_neighbours` finds no ground at a line being built.
Closed PR #390 fixed a double free behind a bridge ramp
by counting the members of a net.
Next move: minimize an input of each crash,
and check whether that fix covers the first.

### No fuzzed command reaches a line or a schedule

`TOOL_CHANGE_LINE` and `TOOL_CHANGE_CONVOI` take a text
that names lines, convoys and stops by number and position,
which mutation does not guess.
Next move: spell it from choices in `fuzz_command.cc`,
as `depot_order` does for a depot,
starting with a schedule for a convoy, so that one can leave its depot.

### fuzz_pak CMake source-list inheritance fragility

`src/fuzz/CMakeLists.txt` builds `fuzz_pak`
(and the `fuzz_simutrans` object library behind the other world harnesses,
which reuses the same `_SIM_*` variables)
by copying the simutrans target's `SOURCES` / `COMPILE_DEFINITIONS` /
`COMPILE_OPTIONS` / `LINK_LIBRARIES` via `get_target_property`,
because the readers must all link
to populate the `obj_reader_t::registered_readers` table.
This works today
but silently misses anything added through INTERFACE properties,
target-level `$<...>` generator-expression sources,
or new backend-specific quirks;
a future regression would appear as fuzz_pak missing a translation unit
rather than a build error.
Cleaner fix: restructure `simutrans` as `add_library(... OBJECT ...)`
plus a thin executable,
and have `fuzz_pak` link the OBJECT target
via `$<TARGET_OBJECTS:simutrans_objects>`.
Requires extracting the per-backend `main()`
(currently in `simsys_posix.cc` / `simsys_s2.cc` / `simsys_w.cc`)
into its own file so it can be added to the executable target only —
the `SIMUTRANS_NO_MAIN` guard in `simsys_posix.cc` is an interim shim
that survives only as long as the fuzzers are linux-only.
Three targets copy the engine's sources this way
(`fuzz_pak`, `fuzz_simutrans`, and `bench_pak` in `src/bench/CMakeLists.txt`),
so the dedup is no longer hypothetical;
do it when a propagation gap actually bites
or when touching this CMake file for another reason.

### Freelists hide use-after-free from ASAN

`freelist_t` and `freelist_tpl` keep freed nodes for reuse,
so ASAN never sees the free,
and a dangling pointer to a reused node reads as a live object.
A convoy loaded as in a depot with vehicles still on the map
left those vehicles in the tiles' object lists after deleting them;
`fuzz_savegame` saw that only as a UBSAN vptr mismatch,
and saw who freed them only with the freelist bypassed.
Next move: give every node straight to `malloc` and `free`
in builds with ASAN (`__SANITIZE_ADDRESS__`, or `__has_feature` on clang),
then run the scenario suite and the AI soaks under it
and fix the use-after-free they turn up.

### A city founded with a million citizens stops the server

`stadt_t::step_grow_city` tries up to 1000 buildings per new citizen,
all in vain once the town has no room left.
The number comes unchecked from the parameter
of `tool_add_city_t` and `tool_change_city_size_t`,
so one command of a client can block the server for minutes.
Two ways out do not work.
A limit on the number: the new-world dialog itself allows 999999.
Giving up after many vain tries:
even 10000 in a row changes how ordinary towns grow
(`tools/city_anisotropy.py --run`).
Next move: outside map generation,
let `step_grow_city` add a bounded number of citizens per call
and leave the rest in `unsupplied_city_growth` for the next `stadt_t::step`.

### Network play: the whole suite, and actions in any order

CI plays part of the suite with `tools/test.py --net`;
all of it takes some 20 minutes,
or 4 as eight parts at once, since it mostly waits.
The suite also plays one client,
and only sequences of actions somebody thought of.
Next move: a job in `fuzz-campaign.yml` that plays the whole suite at night.
After that, a script that has two clients
send random commands from a seed at the same time;
it needs no assertions,
since `-heavy 1` already compares the worlds.

### The world depends on memory addresses

Runs of the computer players from one seed do not always end alike:
at `f153b1a`, `tools/ai_soak.py 3 --until 1932.6`
gave another world in 6 of 30 runs,
and the same one in 40 of 40 under `setarch -R`,
which keeps the addresses fixed.
Something orders or hashes by pointer;
in network play that is a desync.
Next move: compare the `rng=` of the monthly `ai_soak:` lines
for the first month that differs,
save the month before,
and log the callers of `simrand` in two runs from there.

### TRACK_DESCRIPTORS engine teardown: verify and extend to reload

`free_all_descriptors()` is wired into `simu_main`'s shutdown under
`TRACK_DESCRIPTORS` (after `gfx->exit()`) and is compile-verified, but
its leak-cleanliness on a real engine run is not — this env can't run
the GUI.  The risk is a static descriptor-holder still dereferencing a
freed node *after* the free call (`skinverwaltung_t`, the tool lists,
anything registered at static init), which would surface as an ASAN
use-after-free at exit.  Next move: build `-DSIMUTRANS_TRACK_DESCRIPTORS=ON`
with ASAN, run a headless load-then-quit, and resolve any post-free
deref by reordering the call or clearing the offending holder before it.

A pak loaded after `free_all_descriptors()`
hits a heap-use-after-free:
`free_all_descriptors()` frees the descriptors,
but the per-type tables they were registered into
(`bridge_builder_t::desc_table`, the ground-object list, …)
keep their name pointers,
and the next `register_desc` calls `remove(name)` on them.
No fuzz harness reaches it, as each loads one input per process.
Next move: clear those tables in `free_all_descriptors()`
(one `clear` per `register_desc` owner).

The production payoff that motivated the engine-side option is freeing
on *pakset reload* (GUI pakset switch, server map reload), where the
loading registries are overwritten without freeing the previous
descriptors — a real in-process leak / RSS growth, not just an exit-time
diagnostic.  Once the shutdown path is confirmed clean, call
`free_all_descriptors()` at the reload site, guarded by the same
no-live-world precondition (descriptors must not be referenced by an
existing `karte_t` when freed).

### libcurl rollback gate retirement

Legacy in-house HTTP socket code in `network_file_transfer.cc`
(the `network_http_get` / `_post` / `_get_file` bodies)
and the desktop fan-out in `pakset_downloader.cc`
(urlmon / PowerShell / system curl)
live under `#else USE_CURL` as a downstream fallback
(`-DSIMUTRANS_USE_CURL=OFF`).
`parse_http_url` is compiled unconditionally,
but its only caller is the legacy fan-out in `pakset_downloader.cc`,
so it retires with it.
Delete the legacy branch together with the cmake / autoconf gate
after the next release has shipped
without a regression report against the libcurl path.
The three `network_http_get_file` bugs called out
in `documentation/libcurl-port.md`
(relative-redirect dropout, `:80`-double-append, mis-tagged error string)
remain present in the legacy branch —
fixing them there is wasted work ahead of retirement.

### Pakset download hardening leftovers

The `#if 0` block at the bottom of `pakset_downloader.cc` (the
"curl code broken for now" libcurl+libzip variant) carries its own
`extract_pak_from_zip` that builds the output path as
`sprintf("%s%s", env_t::install_dir, target_filename)` with no `..`
check — the same Zip Slip the live miniz path was just fixed for
(`pak_entry_name_is_safe`). It is dead today, but if anyone revives
it they reintroduce the hole. Next move: delete the block (the live
`USE_CURL` path supersedes it) or route it through
`pak_entry_name_is_safe` before the first write. Delete is
preferred — nothing references it.

Defense-in-depth: the `src/paksetinfo.h` catalogue ships almost
entirely `http://` URLs, so a passive MITM can swap the downloaded
archive. The traversal guard now contains the blast radius to "a
malicious-but-in-tree pakset" (same trust level as any downloaded
pak), but switching the generator (`get_pak.sh`) to emit `https://`
where the mirror supports it closes the swap itself. Deferred:
needs a per-mirror TLS check (sourceforge / github / codeberg do;
some of the smaller hosts may not) so it can't be a blind
find-replace.

## Outside any epic

### A bridge between two neighbouring tiles depends on their height

`can_span_bridge` refuses a level deck between two flat neighbours
only at height 0, as it compares `height` with 0 and not with `start_pos.z`;
upstream has the same code.
At any other height the bridge tool lays plain track there,
and at height 0 it builds two ramps back to back.
Next move: compare with `start_pos.z`,
and refuse the two ramps as well, with "No bridge is needed here.".

### Stray scroll arrows in a depot without a convoy

With "New convoy" chosen, the depot window shows two scroll arrows
at its left edge, where the pictures of the convoy would be;
upstream has the same code.
Next move: in `depot_frame_t::update_data`,
let `scrolly_convoi` show its horizontal scrollbar
only while the convoy has vehicles.

### Double-click in the depot can leave a wagon behind

A double-click on a vehicle of a convoy removes it and all behind it,
but the depot window sends a command for each of the two clicks as well,
and each names the place under the mouse, not the vehicle.
On the rear of a coupled pair the first click removes both,
the vehicles behind move up two places,
and the first of them ends up in front of the mouse and stays.
Next move: remove to the end with Ctrl-click,
as the start and sell buttons of the window do for "all",
and drop the double-click from `depot_frame_t::action_triggered`.

### Generated terrain has twice as much ground at level 0

`karte_t::perlin_hoehe` cuts the height off towards zero, as upstream does,
so level 0 takes the noise of two levels:
about 31% of the ground, where levels -1 and 1 have 13% each.
Next move: round to the nearest level instead
(`lround` of the noise times the mountain height, over 16),
and compare `tools/mapgen_metrics.py` before and after.
It costs flat land to build on and adds water,
so lower the default `groundwater` or drop the idea if the maps play worse.

### Climate corners are stored but only tested for zero

`planquadrat_t` keeps six climate corner bits,
two of them in a byte of their own in the save (`grund_t::rdwr`),
and a transition flag that nothing reads.
Drawing and the beach sound only ask whether any bit is set;
drawing then works out each corner itself (`surface_t::get_corner_climates`).
Next move: with the next change of the save format,
keep the flag, set by `surface_t::recalc_transitions`,
and drop the corner bits, their save byte and `surface_t::rotate_transitions`.

### Scenario suite on pak128

The suite runs on pak64, which has no hex art,
so a test of what is drawn needs its own art in `tests/test-pak/`.
`tools/test.py --pak128` runs it on `SupraSummus/hextrans-pak128`;
319 of 453 tests pass there, each run alone.
Most of the other 134 stop at an object pak64 has and pak128 has not;
none has been looked at one by one.
The most are in `test_halt.nut` (35), `test_way_road.nut` (10),
`test_city.nut` and `test_building.nut` (9 each).
Next move:
port one file at a time, starting with `test_halt.nut`,
asking for an object by its properties
or taking it from `tests/test-pak/` instead of by a pak64 name.
Once all pass, CI and the default of `tools/test.py` change to pak128.

### Test leftovers

**`ASSERT_THROWS` helper for scenario tests.**
45 sites across `tests/tests/*.nut` hand-roll the same
`local caught = false; try { ... } catch (e) { ASSERT_EQUAL(e, "<msg>"); caught = true } ASSERT_TRUE(caught)`
block to assert a tool call throws an expected message.
Add `ASSERT_THROWS(expected_msg, callable)` to `test_helpers.nut`
and collapse the sites to one line each.
Soft trigger:
fold in next time a test file in this set is being rewritten anyway.

Sessions test a Debug build without sanitizers,
CI an autoconf build under ASAN and UBSAN,
so a sanitizer bug shows only in CI.
Next move: configure `build/` in `.claude/hooks/session-start.sh`
with `SIMUTRANS_SANITIZE_ADDRESS` and `SIMUTRANS_SANITIZE_UNDEFINED`
and CI's `-fno-sanitize-recover=all -fno-sanitize=shift,function`,
and time `tools/test.py` against today's;
if it stays tolerable, drop the pointer to CI's steps
from `documentation/claude-code-web-dev.md`.

### Searched elevated routes skip the check of whole tiles

`way_builder_t::intern_calc_route` asks `get_tile_fault` about each tile,
and `calc_straight_route` does so for elevated ways too,
but `intern_calc_route_elevated` only checks single steps.
So a searched elevated way can bend on a slope or a powerline crossing
where a straight drag is refused.
Next move: ask `get_tile_fault` there with the ground tile of each node,
and add an elevated case to `test_way_road_crossing_no_bend`.

### City houses facing sides their images do not fit

`stadt_t::orient_city_building` weighs all six sides,
so a city building of several tiles with fewer than six layouts
can face a side its images were not drawn for.
It shows cut images there, and `-savecheck` reports it.
pak128's city houses are all one tile, so its towns do not show it.
Next move: weigh only the layouts `get_facing_layouts` counts,
turned with the map as in `placefinder_t::find_place`,
and compare grown towns with `tools/city_anisotropy.py` before and after.
`TEST_RES_2x2` then needs six layouts in `tests/test-pak/`
for `test_city_place_2x2_on_all_axes` to keep its three pairs of axes.

### Power lines hold the ground of their whole tile

Beside a road, track or canal the corners off the crossed edges move
(`ways_stay` in `world/surface.cc`);
under a power line no corner does.
Next move: let `holds_only_ways` admit a `leitung_t`,
and have `ways_stay` treat its `get_ribi` as that of a way,
with a case in `test_terraform_raise_lower_land_below_way`.

### Save check of factories, stops and depots

`-savecheck` (`world/save_check.cc`) checks buildings
but leaves out factories, stops and depots.
A factory builds its tiles from `fabrik_t::rotate` when it loads,
so a rotation the pakset offers no images for
shows the same cut images a town hall did.
Next move: a `check_factories` beside `check_buildings`,
called from `save_check`, that tests `fabrik_t::rotate`
as `is_offered` tests a building's layout,
and turns the factory to the nearest offered rotation
where its footprint, fields left out, is free.
A stop or depot faces the way it stands on,
so its check compares its layout with the one
`hausbauer_t::get_facing_ribi` reads from its ways.

### Save check of ways on slopes that forbid them

A save can hold a way whose slope and ribi `slope_allows_ribi` rejects,
crafted or written before a rule tightened;
it only draws wrong.
Next move: report such ways in `-savecheck` (`world/save_check.cc`),
and with a file name to save to,
drop the ribi of the edges the slope does not admit.

### Town housing and jobs

A town's housing and jobs (`won`, `arb`) drop when the town replaces
or tears down a house, but not when a player removes one,
so they drift up with every house a player clears.
The tally by building type is written out
wherever `simcity.cc` builds, replaces or tears down a house.
Next move: keep it where the town's building list changes
(`add_gebaeude_to_stadt`, `update_gebaeude_from_stadt`, `remove_gebaeude_from_stadt`)
and drop the copies, then offer the fix upstream.

### Scripts of normal players cannot change the climate over the network

`command_x.change_climate_at` clicks twice on the same tile,
but in a network game only the public player may drag the climate tool,
so for anyone else the call fails with "First click has side effects".
Next move: in `param<call_tool_work>::push`,
drop the second click when both are on one tile and the first would do the work,
and let `test_climate_flat` call it as player 0 again.

### New-world dialogs that show the same settings

The new-world dialog, its climate dialog and the settings dialog
all edit one `settings_t`,
and the settings dialog writes every row it shows when it closes,
so it undoes what the other two changed meanwhile
(the sea level, the start year, the beginner mode).
The other way round works:
when the settings dialog loads settings,
the other two show them again (`show_settings`).
Next move: the settings dialog writes a row only when its input changed.
