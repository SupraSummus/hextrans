# AGENTS.md

> I conclude that there are two ways of constructing a software design:
> One way is to make it so simple that there are obviously no deficiencies
> and the other way is to make it so complicated
> that there are no obvious deficiencies.
> The first method is far more difficult.
>
> — C. A. R. Hoare, *The Emperor's Old Clothes* (1980 Turing Award lecture)

Aim for the first method.
A change is done when it reads as obviously right:
symmetric where the problem is symmetric,
one mechanism instead of a case per caller,
no special case the geometry does not have.

Code, comments and docs follow the same rule,
each level saying only what the one below cannot.
Code says what names, types and structure can carry.
A comment says what the code cannot:
why, an invariant, the alternative rejected at that spot.
A doc says what no single comment can:
a design or convention spanning files.
Each fact lives once, on the lowest level that can hold it,
and the levels above point down to it.

Canonical agent-facing project doc. `CLAUDE.md` in the repo root
is a symlink to this file so Claude Code's default load path keeps
working — edit `AGENTS.md`, both names resolve to it.

## Project context

This fork of Simutrans is transitioning from the upstream square-tile
grid to a **hexagonal grid**. **`TODO.md`** is the live list of items
still to do;
the pakset, `SupraSummus/hextrans-pak128`,
keeps its own `TODO.md`. Key design decisions (flat-top hex, right-prism
z-stacking, in-place port) are summarised below.

## Approach

Flat-top axial coords `(q, r)`, byte-compatible with the existing
`koord` struct's `(x, y)`. The port is therefore semantic — we redefine
what `koord` means and rewrite the operations on it; storage layout,
`planquadrat_t* plan` indexing, and save-file format all stay.

Hexagonal right prism for z-stacking, *not* FCC close-packing. "Up"
stays a single-cell direction so bridges, tunnels, pillars and
multi-level stations keep working.

No parallel types, no compile-time `HEX` flag. We change the existing
`koord` / `ribi` / `slope_t` in place, accepting a transient period
where the codebase compiles but parts of game logic are inconsistent.
This is a real port, not an experimental side-branch.

## Tripwires over silent shims

The in-place port leaves legacy functions whose signatures still
compile but whose semantics no longer hold under the hex model. The
default move is to replace the body with `dbg->fatal` rather than
quietly route through the wrong slot. The shim becomes a tripwire:
some call paths still work, others fire on first use, and the
ground-truth list of residual sites surfaces as crashes instead of
silent mis-indexing. `surface_t::lookup_hgt` is the canonical
example — see commit `a1a7279` for the move from silent shim to
fatal tripwire and the bugs it shook loose. This is what lets us
defer mass replacing without ending up with green CI propped up by
shims; the codebase compiles, honest paths run, dishonest paths
abort loudly.

Sites that genuinely cannot port yet take a narrow named escape
hatch — `legacy_*` wrappers that preserve the old slot semantics
for clusters with documented retirement triggers in `TODO.md` (e.g.
"after the save-format bump", "after `recalc_natural_slope`
ports"). One escape-hatch name per cluster, not per call site; the
cluster description lives in `TODO.md`, not duplicated across
synonymous wrappers.

## Engine encoding leads the pakset

Engine-side encoding decisions don't wait on shipped pakset art.
When the hex geometry calls for a wider slot count, a new keyed
layout, or a renamed desc field, the engine takes the move and the
paksets follow.  This is not a tradeoff against red CI: tests run
against pak64 with the `tests/test-pak/` overlay baked on top
(`tools/test.py::ensure_test_pak`), and any descriptor shape the
engine needs for test coverage gets a dummy entry in `test-pak/`.
The headless test path renders nothing (`image[-]=-`), so the
dummies don't need real sprite art — just the .dat keys the
engine reads.  `test_road_double.dat` is the canonical example:
opts a single road into `has_double_slopes=1` for the double-slope
tunnel tests, because pak64 itself does not.

Visible-side gaps in real paksets (missing cliff atlases,
missing way_ground images) are downstream catch-up work,
not engine blockers.

Leading sometimes means a bigger engine change than a slot count,
and building footprint orientation is the worked example.
The square-grid model laid a building out as a rectangle or its transpose,
keyed on `layout & 1`,
so a multi-tile building had no NE-SW orientation.
The engine moved first:
`building_desc_t::get_footprint` turns the parallelogram of `dims`
with the facing of each of the six layouts (`footprint_t` in `dataobj/koord.h`),
and paks follow with images for the facings they lack;
`adjust_layout` folds a missing NE or SW layout onto one they have.
The fold reaches only the images:
`gebaeude_t::get_facing` keeps the side the building faces.
Filling every description up to six layouts at pak load was rejected,
because upstream code reads `get_all_layouts()` as the count a pak ships.

Saves follow the same way.
`-savecheck` (`world/save_check.cc`) checks a loaded save against the pakset,
and with a file name to save to, the pakset wins:
a building it does not draw so is built again as it draws it,
or removed where it fits nowhere.

## Diff against the upstream `simutrans` branch

The pre-port upstream is tracked on the local `simutrans` branch
(read-only reference; not for development). `main` was forked from
it, so the two share a real merge base and upstream fixes can be
merged in normally — but the everyday use of this branch is reading,
not merging, to evaluate divergence on code we are about to touch.

```sh
git show refs/heads/simutrans:src/simutrans/<file> | sed -n 'A,Bp'
git grep -n '<symbol>' refs/heads/simutrans -- 'src/simutrans/<dir>/*'
```

To sync upstream: fetch `simutrans/simutrans` master, fast-forward
the local `simutrans` branch onto it, and push to `origin`. Then
merge `origin/simutrans` into `main` (or cherry-pick targeted
commits when the full set isn't wanted). Conflicts are usually in
files the hex port has already rewritten and are resolved by
keeping the hex side; upstream-only files apply clean.
An upstream save-format change conflicts in `simversion.h`
and takes a new hex save version (the comment there says how).
An upstream fix can fail a test that pins the bug as it stands;
the merge rewrites the test to what the code does then
(`tools/nwc_protocol_test/__init__.py`).

```sh
git fetch https://github.com/simutrans/simutrans master
git push origin FETCH_HEAD:refs/heads/simutrans
git fetch origin simutrans
git merge origin/simutrans   # on main, or on a feature branch
```

The comparison's main value is sharpening claims — when the port
has left a "dead under hex" read or a "this branch only made sense
under square geometry" comment, reading upstream pins down what the
code actually fed and makes "geometric residue vs. real logic"
visible. Use it to confirm a retirement is honest, or to notice
that upstream had a non-geometric reason (save-format
compatibility, an AI heuristic, collision avoidance) that survives
into hex.

Lower diff lowers merge-conflict surface when an upstream sync
eventually happens — a real but soft pressure, not a mandate to
preserve upstream verbatim. Tier the choices:

*Mechanical / incidental divergence.* Stay close. `ribi_t::east` →
`ribi_t::southeast` is the same axial vector under the current
viewport; a future merge sees a localised rename, not restructured
logic.

*Semantic divergence.* Diverge cleanly. `rotate90` is geometrically
wrong under flat-top hex; keeping the name would mislead.
`rotate60` is correct even though the diff grows.

*Abstraction wins.* Best when available: pick a name / signature
that's neutral across both grid models. `rotate_one_step` instead
of either `rotate90` or `rotate60` works in upstream *and* in hex;
the rotation amount becomes an implementation detail. Hex-correct,
upstream-mergeable, organically sorts the layering, and a candidate
for upstreaming back. Reach for this tier when a rename is already
on the table; don't force it where it would be contrived.

*Refactors without a hex reason.* Don't carry them.
A cleanup that only restyles upstream code
widens every future merge
and makes fixes harder to send upstream.
Only the maintainer talks to upstream, on the forum,
and only about changes they judge important;
an agent has no channel there.
So such a change is dropped
unless the maintainer takes it to the forum,
and dropped in the fork too if upstream declines it.
A speed-up without a hex reason counts the same
(PR #261, about 3 ms off a pak64 load, closed).
The NETTOOL retirement (closed PRs #225, #227, #228) is the worked example.
The exception is what the fuzzers find:
the fork fixes it even where upstream has the same bug,
one bug per commit, so the maintainer can take it upstream.

The upstream wiki's development pages
(`https://simutrans-germany.com/wiki/wiki/tiki-browse_freetags.php?tag=development`)
say which class lives where but are thin on FSMs, field semantics and save layout;
read them for orientation only.

## Cross-checking simutrans-extended

`simutrans-extended` is also checked out as a local read-only
reference branch (origin/simutrans-extended, fetched from
`jamespetts/simutrans-extended`). It shares zero commits with our
history — distinct root commit, no merge base — so nothing is
liftable; this is purely for reading.

Extended is not a hex port and most of its divergence is gameplay
depth (passenger routing, signalling, axle loads), orthogonal to
the geometric work. The case where it's worth a look is when we
suspect upstream's solution to a problem is square-grid-specific
*and* extended has had a non-geometric reason to rework the same
code — they may have already factored out a grid-neutral seam we
can copy the *shape* of. Concrete suspects: Manhattan distance
(square-only; extended reportedly uses real distance), turn cost
in the convoy/physics path (90°-only assumptions don't survive
hex), anything else where upstream code reads as "tile counts
standing in for physics".

Don't make this a standing input — it's a targeted probe when a
specific factoring question is already on the table. Read for the
seam, not the code.

## Direction naming convention (pin this — silent-failure landmine)

Flat-top hex has 6 EDGES and 6 VERTICES, and each set has its own
compass labelling. Confusing them gives a 30°-off grid that compiles
fine.

EDGES (and the 6 neighbour directions reached through them):
**N, NE, SE, S, SW, NW**. Flat-top hexes DO have due-N and due-S
edges, so neighbour directions DO include N and S.

VERTICES / CORNERS (6 per tile): **E, SE, SW, W, NW, NE**. Flat-top
hexes have NO due-N or due-S corner; the 6 vertices sit at angles
0°, 60°, 120°, 180°, 240°, 300° from the centre.

`koord::neighbours[]` (in `src/simutrans/dataobj/koord_hex.cc`) is ordered
clockwise starting from the SE neighbour, matching the EDGE convention
above.

## Axial coords vs physical hex symmetry (two cases so far)

`koord(q, r)` is axial, not Cartesian.  `(1, 1)` is NOT a neighbour —
it's two edge-steps (SE+S).  Square-grid intuition treats it as
"diagonally adjacent" and that occasionally leaks into hex reasoning;
PR #201 is the worked example;
`may_run_beside_way` in `tool/simtool.cc` holds the fix.

Tentative framing from that case: pairs of non-opposite hex axes come
in two flavours — **60° apart** (cyclically adjacent: SE↔S, S↔SW, …)
and **120° apart** (skew: SE↔SW, S↔NW, …).  Both classes appear to
be closed under rotation AND reflection — a 60°-pair never maps to a
120°-pair under any hex symmetry.  Sum of axes: `A+B` is itself a
hex axis iff A and B are 120° apart; `A+B` is between axes (a 2-step
"wedge-tip" displacement) iff A and B are 60° apart.  When a
behavioural difference between two inputs looks like anisotropy,
worth checking whether the inputs sit in the same symmetry class
before reaching for a router/detection fix.

The stop-catchment port is a second, confirming instance: the legacy
square catchment loop over `(-cov..cov)^2` has its `(±cov, ±cov)`
corners at 2·cov hex steps (60°-pair sums) but its `(±cov, ∓cov)`
corners exactly on the rim (120°-pair sums) — the two diagonal corner
families sit in different symmetry classes, which is why an axial
square is not a hex disc.  `hex_disc` in `koord.h` iterates the
true disc (`for (koord d : hex_disc(r))`); reach for it in any "all
tiles within n steps" loop.  Around a multi-tile footprint, the same
trap is a ring of the axial rectangle with its `(-1,-1)` and `(size)`
corners: `footprint_t::distance` is the hex distance to the footprint,
and `footprint_ring` walks the tiles that touch it.
Around any other set of tiles, such as a town,
`hex_hull_t` is the hexagon to measure from.
The direction of a displacement is `hex_heading`,
not the signs of its `(q, r)`:
by sign, `(2,-1)` and `(1,-2)` both look NE.
The one edge to step along it is `hex_nearest_edge`.
Scripts have `hex_disc` and `coord_distance` in `simutrans/script/script_base.nut`.
Refresh from PR #201 if a finer symmetry question arises.

## Prose line breaks

Markdown in this repo uses [Semantic Line Breaks](https://sembr.org/):
break the line after every sentence,
and usually after a clause that ends in a comma, semicolon, colon or dash.
Never break inside a hyphenated word
or in a way that changes the rendered text,
such as before a `- `, `+ `, `# ` or `> `
that would then start a list item, heading or quote.
Keep lines under 80 characters unless a link or code span needs more.
A change to one sentence then shows up as a change to one line.

Adopted lazily:
new or rewritten paragraphs use semantic line breaks,
the rest stays as it is until someone edits it for a reason.
No reformatting passes.
`git diff --word-diff` reads well across both styles.

## TODO file rules

`TODO.md` tracks work in flight — port work, gameplay bugs,
upstream-inherited rough edges, anything else worth tracking
centrally rather than as a scattered code comment. Working rules:

It is not a changelog. When an entry is resolved, or becomes outdated,
**delete it**. Do not strike it through, do not leave a "(done)" note.
Git history is the changelog.

Use paragraphs, not bullet lists. Paragraphs are easier to insert and
delete; lists encourage atomic-bullet thinking and accumulate noise.

If you notice something sketchy while working in the code — a wrong
assumption, a TODO comment that should be tracked, a gameplay bug
introduced by a port move — add a paragraph to `TODO.md` rather than
leaving it as a `// HEX-PORT TODO` comment that drifts away from the
context that produced it.

Every entry must name a concrete next move — what the fix would
actually look like. "Verify in-game once a pakset is available" or
"eyeball when somebody runs the game" aren't next moves, they're
hopes. A trigger is useful when one exists (e.g. "lands with the
third-axis bridge bake — see <other entry>"), but a soft trigger
like "when next refactoring this cluster" or "alongside a future
elegance pass" is fine — the bar is that the work is actionable,
not that something automatically fires. "Implemented but needs
testing" without a way to test belongs in the commit message of
the change that landed it, not here. Same for a thin action
("propose upstream", "open a bug") wrapped in a paragraph of
post-landing state — the action belongs in an issue tracker, the
durable context in the commit message or `AGENTS.md`.

The aim is for `TODO.md` to remain a useful, current map of "what
still needs doing". A growing TODO file is fine; a stale one is not.

Work that spans several PRs, or waits on a decision,
also gets a GitHub issue labelled `epic` or `decision`.
`TODO.md` is grouped by epic:
each `##` heading is an epic's issue title and number,
and its sections are the `###` headings under it.
Work a single PR finishes goes under the last heading,
`## Outside any epic`.
An entry that waits on a decision names the decision issue in its text.
The issue holds the goal
and what a file can't hold:
discussion and decisions.
The next moves live once, in the epic's sections.
The progress is the PRs that name the issue in their body,
which its timeline lists.
An epic is done when its heading has no section left;
the PR that deletes the last one deletes the heading
and closes the issue with `Closes #N`.

To surface stale entries, run `git blame -M TODO.md`,
so a paragraph moved within the file keeps its age,
and sort paragraphs (blank-line separated) by their max `author-time`:
the lowest non-header values are the entries no edit has touched longest.

## Commit message rules

Default to short. The diff already shows *what* changed; the message
captures only the *why* a reader can't recover from it. A one-line
subject with no body is the right answer for mechanical fixes and
obvious refactors.

Subject: short, present-tense, scope-prefixed (`hex-port:`,
`hex-port tests:`, `AGENTS.md:`). Keep the prefix consistent across
commits in the same area. ≤ 72 chars, no metrics.

Body: usually 1–2 short paragraphs, often none. Cover the
load-bearing reason, a non-obvious trade-off, a shim's retirement
trigger — anything that would surprise a reader who knows the
codebase but not this commit. Leave out verification narrative,
recaps of the subsystem or the companion commit,
and durable design context, which belongs in `TODO.md` / `AGENTS.md`.
A long body usually means the commit should be split.

Voice — write so the maintainer reading the commit in two years
doesn't hear the chat that produced it. Category labels and
metaphors that come up naturally while thinking through a change
("sink", "shape", "siblings", "footgun", "weaponise nine sites at
once") read as author-voice on the way out; they sound like
security research or refactoring talk rather than a description of
the code. Strip them and say what's there: "custom_fatal calls
syslog with an already-expanded buffer" instead of "the syslog
format-string sink"; "the same pattern repeats in pakset, debug,
message, warning, error" instead of "five siblings of the same
shape". Quoted noun phrases that compress a paragraph into a
label — `the "format is consumed once" invariant` — force the
reader to unpack them; write the sentence instead.

Author identity — don't guess from session context.  `git log
--format="%an <%ae>" | sort -u | grep -i <name>` lists what the
repo already uses for a person; pick the existing identity rather
than inventing a new one (the GitHub `users.noreply` form is the
usual default here).  Ask when in doubt.

## Tests and the hex port

The scenario tests under `tests/` encode gameplay invariants. Many of
those invariants survive the hex port, but the specific assertions
(coord choices, direction constants, slope enum names, neighbour
counts) bake in the square-grid model. When the port breaks a test,
do not paper over the regression by preserving legacy square data
structures — parallel neighbour tables, `#ifdef HEX` forks, or silent
auto-conversion shims. Red CI during the port transition is more
honest than green CI propped up by shims; if the legacy code path
needs to stay alive temporarily, use the tripwire pattern above.

Per-test, decide:

*Migrate* when the invariant survives the port and only the
assertions are square-specific (e.g. asserts 4-way vertex sharing,
4-corner slope names, 8-way neighbour iteration). Comment the entry
out of `tests/all_tests.nut` with a short `// foo: HEX-PORT PENDING.`
tag, leave the function body in place with the same tag above
`function foo()`, and add a paragraph to `TODO.md` with the trigger
for restoration (typically "after per-vertex height storage lands"
or "after ribi widens to 6 bits"). The detail lives in `TODO.md`,
not duplicated per-test. Delete the function, the `all_tests.nut`
comment and the TODO entry together at restoration time.

*Delete* when the invariant is a purely square-grid geometric property
— e.g. a test that asserts the exact shape of an 8-neighbour climate
transition mask. Remove the function and the `all_tests.nut` entry
together, without leaving a commented stub. No TODO.md entry either;
git history has the record.

*Fix* when the test is correct and the code is the regression. Fix the
code.

Test isolation caveat: the scenario runner does not reset world state
between tests. A failure mid-test cascades into every subsequent test
that expects a clean map (via `RESET_ALL_PLAYER_FUNDS`' maintenance
check, leftover buildings, raised grid points, etc.). When triaging a
large failing set, expect most failures to be cascades from a smaller
number of actual hex regressions. Work the cascade head first, rerun,
and see what is left before classifying the tail.
Passing tests leave state too, some of it out of sight:
the climate tool leaves land it turns back from water
with its water table at -1,
and such land floods when lowered.
Raising a tile resets its water table
(`cut_beside_lake` in `tests/tests/test_terraform.nut`).

Hex terrain for a test comes from the scaffolds in `tests/test_helpers.nut`.
For an edge-narrow slope on one tile without lifting it,
`grid_lower` the two corners of that edge
(`test_powerline_build_underground_transformer_on_powerline`).
A test that changes terrain checks it with `aitest_terrain_faults`,
which compares each tile with the vertex grid.
To let the world catch up with a command, a test calls `NEXT_STEP`:
`sleep` may return within the same step.
No test sees a change in what generation makes, such as lost lakes:
compare the `-mapstats` counts of a few seeds before and after.
The test maps have `way_height_clearance` 1 and pak128 has 2;
`debug.set_way_height_clearance` switches it within a test.

## Longer docs

In `documentation/`:

  - `libcurl-port.md` — the HTTP call sites routed through libcurl.
  - `hex-vertex-storage.md` — per-vertex heights on the hex grid.
  - `map-shape.md` — the W×H×D hexagon world (#280).
  - `hex-junctions.md` — what blocks a road vehicle at a hex junction (#286).
  - `world-mutation-deferral.md` — why GUI handlers defer `welt->init()` / `load()` / `destroy()`.
  - `city-anisotropy.md` — measured shape of hex city growth.
  - `moving-object-art.md` — how vehicle, car, pedestrian and animal images are drawn.
  - `hex-city-frontage.md` — how town houses and streets can look on hexes.
  - `balance.md` — how far the hex grid moves upstream's difficulty, and where to correct it.
  - `perf-testing.md` — what an upstream patch costs in speed,
    and where hextrans spends its time.
  - `agent-sessions.md` — how a session runs parallel agents.
  - `a11y.md` — playing through the GUI as text (`-a11y`, `tools/a11y.py`).
  - `fuzz-corpora.md` — what each fuzz corpus holds, and how a finding becomes a commit.
  - `claude-code-web-dev.md`, `codex-local-dev.md` — agent dev setups, incl. the ASAN build.

## Working notes

Compile from the repo root: `cmake --build build -j "$(nproc)"`. The
session-start hook configures `build/` for you.  Makeobj is
`EXCLUDE_FROM_ALL` so it needs an explicit `--target makeobj`.

The cmake build's default warning flags are narrower than the
`src/makeobj/Makefile` set (which adds `-Wall -Wextra
-Wcast-align`).  CI builds makeobj via the Makefile path
(`run-tests.yml` → `make -C src/makeobj`), so lint that's quiet
locally under cmake can fail CI.  Reproduce with `autoconf &&
./configure && CC=clang CXX=clang++ make -C src/makeobj` after a
clean.

`clang-tidy --checks='-*,misc-include-cleaner' -p build <file>.cc`
reports unused and missing direct includes.
Fix both halves together or neither,
and only in a file you are already rewriting
or before an upstream-bound PR,
never as a tree-wide sweep
(see "Refactors without a hex reason").

Each tool's docstring or file header says how to run it.
CI runs these:

  - `tools/test.py` — the scenario suite against pak64, the local loop;
    `--pak128` runs it on the hex pakset, where only part of it passes yet;
    `--net` plays it as the client of a second process,
    so the actions cross the network and both worlds are compared at every step.
    `tests/not_over_the_network.nut` lists the tests left out.
  - `tools/nwc_protocol_test/` — black-box multiplayer wire tests.
  - `tools/hex_*_test/` — standalone self-tests of the hex geometry.
  - `tools/heightfield_import_test.py` — relief-image import against a geometric model.
  - `tools/save_roundtrip_test.py` — terrain unchanged across a save and load.
  - `tools/rotation_check.py` — tool actions in all six rotations of a scene.
  - `tools/ai_soak.py` — the computer players unattended (`-ai_soak`).
  - `src/fuzz/` — AFL++ harnesses, through `tools/fuzz.sh`:
    `replay` runs the seeds and `src/fuzz/corpus/`,
    `campaign` mutates as the night does.

These run by hand:

  - `tools/a11y.py` — the game's own windows as text, for an agent to play through.
  - `tools/ai_learn.py` — fits the AIs' link choices to soak results (`-ai_policy`).
  - `tools/ai_soak.py --script network_builder --freeplay --shots N`
    — a railway that grows between towns, photographed every N months.
  - `tools/city_anisotropy.py` — shape of grown cities.
  - `tools/city_streets.py` — streets of grown towns, with a picture.
  - `tools/mapgen_metrics.py` — climate shares of generated maps.
  - `tools/bench_pak.py` — pakset load time.
  - `tools/balance/run.py` — proportions of generated worlds against upstream's.
  - `tools/bench_upstream/run.py` — speed of an upstream patch on a heavy pak64 world.

Most of them run `build-headless/` when it exists,
so a stale one hides the change just built in `build/`.
Two runs of `tools/ai_soak.py` at once
must not share a seed, size and pakset: they share a user dir.

The engine-side hooks they drive
(`-flatmap`, `-heightfield`, `-mapstats`, `-saveroundtrip`, `-ai_soak`,
`-rotationcheck`)
sit together in `simmain.cc`.

The `hex_*_test` programs compile the production sources they check,
never a copy;
code that cannot build standalone is split into a dependency-free file first,
the way `koord_hex.cc` came out of `koord.cc`.

Real-game GUI play is not testable in this environment;
flag assumptions that depend on a human at the keyboard.
What the game draws can be looked at, though:
`tools/ai_soak.py --exe <engine> --pak pak128 --shots N`
saves screenshots from a virtual display,
with an engine configured with `-DSIMUTRANS_BACKEND=sdl2`
and the nightly zip that `tools/run-hextrans-pak128-nightly.sh` fetches
unpacked into `simutrans/`.

Claude Code on the web checks out a shallow clone — `git log` only
reaches back a handful of commits and `git blame` on older lines
returns "(grafted)". Run `git fetch --unshallow origin` when the
question actually needs history (tracing upstream intent, bisecting
across the port commit); default to staying shallow.
