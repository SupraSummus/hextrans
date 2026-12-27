# Per-vertex height storage on the hex grid

Design doc for the replacement of `surface_t::grid_hgts`.  Once the
accessor rewrite lands this doc describes live behaviour, not a plan —
the plan part lives in `TODO.md`.

## Why a canonical owner is needed

On the square grid every world vertex belongs to up to 4 tiles as a
named corner (NW of one, NE of its west neighbour, SW of its north-west
neighbour, SE of its north neighbour).  Simutrans resolves the naming
ambiguity by ignoring the tile-corner view entirely for storage: the
height lives in a flat `(W+1) × (H+1)` array of grid points, and each
tile reads its four corners by offsetting into that array.

On a flat-top hex grid every interior world vertex belongs to exactly
3 tiles as a named corner.  We keep the same "one slot per world
vertex" invariant — storing per-tile slopes is not an option, because
terraforming a shared vertex would leave the three neighbours with
inconsistent heights.  The question this doc answers is: given a
`hex_vertex_t` (a (tile, corner) pair), how do we pick the one
canonical owner out of the three, and how do we lay out the storage?

Upstream code that writes or tests only a tile's NW grid point
does not choose a corner:
that point is the one the tile owns in the square array.
Here a tile reads and writes all six corners,
so such code ports to all six corners, or to any of them in a test.
The canonical owner below is a storage detail,
never a reason to treat corners E and SE apart from the rest.

## Canonical ownership: lex-min over tile coords

Of the three (tile, corner) names for a world vertex, we pick the one
whose tile is lex-smallest under `(x, y)` ordering.  Working this out
from `vertex_owners()` in `src/simutrans/dataobj/koord_hex.cc` gives a
short table — at any tile `(q, r)`, the corners `E` and `SE` are
always canonical, and the other four corners are just aliases for an
E-or-SE corner of a neighbour:

    corner of (q, r)      canonical (tile, corner)
    ------------------    ------------------------
    E   (angle   0°)      (q,   r),   E
    SE  (angle  60°)      (q,   r),   SE
    SW  (angle 120°)      (q-1, r+1), E
    W   (angle 180°)      (q-1, r),   SE
    NW  (angle 240°)      (q-1, r),   E
    NE  (angle 300°)      (q,   r-1), SE

Geometrically: every world vertex is the east-end of some edge, and
the tile sitting immediately west of that east-end is the one with
the smallest x-coord among the three owners; it owns the vertex as
its E or SE corner depending on whether the edge runs slightly
north-east or slightly south-east.

This particular convention was picked because (a) it matches the
hex-axial `+q` axis pointing 30° south of due-east, so E and SE are
the "downstream" corners under the natural sweep direction, and (b)
it needs no modular arithmetic at runtime — the mapping is a 6-way
switch on the corner enum.  The `vertex_owners()` primitive is still
the source of truth for correctness; `canonical_vertex()` is an
optimised restatement.

## Array layout

Storage is a flat `sint8` array sized `(W+1) * (H+2) * 2`, row-major
to match the legacy `grid_hgts[x + y*(W+1)]` stride convention:

    slot(q, r, c) = ((q+1) + (r+1) * (W+1)) * 2 + (c == SE ? 1 : 0)

The canonical tile coord `(q, r)` ranges over `[-1, W-1] × [-1, H]`.
The `q = -1` column and `r = -1` row are the familiar boundary
padding (N and W map edges).  The `r = H` row is less familiar but
unavoidable: the SW corner of a south-edge tile `(q, H-1)`
canonicalises to `(q-1, H)`, one row past the tile grid.  Flat-top
hex geometry shifts `+r` in the SW direction but never shifts `+q`,
so only the south edge needs the extension.

A save holds the array slot by slot,
ahead of the tiles (`karte_t::rdwr_gamestate`),
so a change to this layout needs a new hex save version (`simversion.h`).

The total is `2 · (W+1) · (H+2)` slots — a little more than twice
the square grid's `(W+1) · (H+1)`.  Along the transition the even
slots (the E canonical corners of each tile) are still addressable
by the old `grid_hgts[x + y*(W+1)] → slot[2 · (x + y*(W+1))]`
formula: the old `(x, y)` grid point becomes the E corner of tile
`(x-1, y-1)`, and that mapping is injective, so the legacy API
continues to route each `(x, y)` to a consistent slot.

## Using the helpers

`canonical_vertex(v)` takes any of the three `hex_vertex_t` names and
returns the canonical one.  `vertex_slot_index(v, W, H)` takes a
canonical vertex and the map size and returns the flat array offset.
`vertex_slot_count(W, H)` returns the total slot count, for
allocation.  All three are pure functions and live in
`src/simutrans/dataobj/koord.{h,cc}` alongside `vertex_owners`.

Call sites that currently reach into `grid_hgts` by grid-point `(x,
y)` will migrate to `get_hoehe(koord tile, hex_corner_t::type c)` —
that rewrite is tracked separately in `TODO.md` under "Per-vertex
height storage".  This doc covers only the pure topology primitives
underneath it.

## Under water

The vertex grid holds the ground, the floor under water included.
A tile shows its ground,
lifted to the water level where the ground lies under the water.
So a tile under water does not match the grid,
and changing the water changes only the tile.
`surface_t::set_water_over_ground_nocheck` shows a tile that way,
for `tool_change_water_height_t` and for the terraformer,
which reads and writes the ground in the grid alone.

## Under a foundation

A foundation shows its floor where its building covers the tile,
not the ground under it,
and walls fill the step to the ground beside it (`grund_t::calc_back_image`).
`surface_t::find_floor` picks the height of the floor.
At a corner the building's images leave uncovered
the foundation shows the ground:
a pak names those corners per tile, `free_corners[l][y][x]=E,SE` in the `.dat`
(`fundament_t::get_shown_slope`).
The building stands on the floor either way,
so the ground under it moves as open ground does:
it can fall until the building stands on a pillar,
or rise until it sits in a pit.
A rule that lets the ground move only towards the floor was turned down (#526):
no move under it could be undone.
A free corner shows at most one level from the floor,
the step between neighbouring corners anywhere on the grid;
a wall fills the rest.
A lowered free corner puts the lowest corner of the ground below the floor,
so the ground is drawn lower than the tile stands (`grund_t::get_shown_yoff`).

## Under a set slope

`set_slope` gives one tile heights of its own and leaves the grid as it is,
so the neighbours keep their ground and the tile stands as a cliff (#525).
Nothing marks such a tile.
For every tile, the ground above the water is what the tile shows,
and the ground under the water is in the grid (`surface_t::get_ground_hgt`).
So a set slope that was flooded and drained again falls back to the grid.

Raising or lowering a vertex past the height of a set corner
takes the corner along;
stopping short of it moves only the ground beside the cliff.

## Under a way

The corners of the edges a road, track or canal crosses stay,
and the others move while a way could be built on the new slope
(`surface_t::are_corners_movable`).
Lowering one can lower the tile itself,
whose position is the height of its lowest corner:
the way then lies above its tile, as one built on such a slope does.

A river's banks belong no lower than the water beside it
(`slope_way_bank_h`).
Map generation raises them there (`raise_beside_river` in `builder/wegbauer.cc`).
A player may move them below it.
