# City frontage on the hex grid

How a town on the hex grid can look like an old European town
rather than a honeycomb,
while every picture stays the image of one tile.
The next moves are in `TODO.md` under "City frontage".

## What a picture may depend on

The engine places objects on whole tiles.
It draws the ground of every tile first,
then the objects tile by tile, each after the tiles behind it
(`display/simview.cc`, `planquadrat_t::display_obj`).
So every part of a picture has to lie inside its tile's prism,
and the picture can depend only on what the tile holds
and on what was fixed when that was built.

## Streets

A road tile's carriageway runs between the edges of its ribi,
and the rest of the hex is sidewalk.
Two kinds of street are straight:

- through the tile centres, along one of the three axes;
- along the chords between edges 120° apart:
  the tiles zigzag, the carriageway does not,
  and the street runs in a corner direction (0°, 60° or 120°),
  which the axes do not give, east-west among them.
  Vehicles already cross such a tile on the chord
  (`vehicle/screen_chord.h`),
  but the pakset draws the bend as an arc,
  so on screen the street waves.

A chain of chords between neighbouring edges is straight too,
but it runs parallel to an axis, half a row off.
It gives no new direction
and leaves most of every road tile it uses empty,
so it is not a street type.

## Facades

A house tile meets a street with a run of consecutive edges.
Its facade runs along the chord between the end corners of the run,
and the part of the tile in front of it is paved.
Along a straight street these chords line up into one frontage:

- An axis street meets each house with two edges.
  The chords lie 0.5 from the house centres, 1.0 from the street's centre line.
- A chord street meets its houses with three edges and one edge in turn.
  The chord of three edges passes through the house centre,
  and the chord of one edge is that edge.
  Both lie on one line, 1.3 from the street's centre line.

A run of L edges gives a chord cos(30°·L) from the tile centre.
For odd L it is parallel to an edge, at 0.866 or through the centre;
for even L it crosses a corner direction, at 0.5.
So the facade of a run of one to three edges is one of 18:
an edge side at the edge, an edge side through the centre,
or a corner side at 0.5.
A run of four leaves a sixth of the tile behind its facade,
too little for a house.

The house stands a fixed depth behind its facade,
so its back wall runs parallel to the street,
and the rest of the tile is yard.
Houses that reach the side edges of their tiles make a terraced town,
and not every town is one:
some build their houses apart, some mix the two.
In a terraced town a side wall stands on a hex edge and has no windows,
the way the end walls of terraced houses have none;
where the neighbour is lower or shallower, it shows.
A detached house keeps the facade and the depth
but stops short of its side edges,
with windows in its side walls and a gap to the next house.
Neither needs to know the neighbours,
so it is the building's choice, or the town's,
not the tile's.

## What a house is not chosen by

A house whose image depends on its neighbours was rejected.
Classifying each edge as house, open or paved,
and noting whether two paved neighbours join,
gives 1520 keys a pak building would need images for,
321 house shapes if side and back walls look alike.
The image would also have to change
whenever a neighbour's road or building does.
A house keeps only what is fixed when it is built,
like its layout today (`stadt_t::orient_city_building`).

The 18 facings above are such a choice,
fixed at build time from the road edges around the tile.
They cover a house on a single run of one to three edges.
A house on two runs gets the facade of one of them.

## Standing at a chord street

On a chord street the facades stand 1.3 from the centre line,
against 1.0 on an axis street.
To stand at 1.0, a house that meets the street with one edge
would take the wedge of the road tile in front of it.
Three ways were weighed:

- An image reaching beyond its tile fails the draw order:
  vehicles and the objects of later tiles cover it, or it covers them,
  depending on direction.
- The road tile drawing the piece of house
  would need the neighbour's colour, height and style in its key.
- The house puts a second object on the road tile,
  as a stop stands on a way:
  the back image before the vehicles, the front image after them,
  both from the house's own description.

The third is the one the engine can draw.

## Multi-tile buildings and squares

Town hall, church and station are ordinary multi-tile buildings
(`building_desc_t::get_footprint`),
baked by rendering one model clipped to each tile
(`tools/threed/building.py` in the pakset).
Their content follows the building, not the grid.
The squares in front of them are paved tiles of their own;
the engine has no such tile.

The camera looks from the south,
so an east-west street hides behind the houses on its south side.
That is the projection, not the frontage.
