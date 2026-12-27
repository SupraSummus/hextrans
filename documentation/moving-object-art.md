# Art of things that move

How a vehicle, city car, pedestrian or animal is drawn for the hex grid.
The engine fixes this and paksets follow it;
the code is `descriptor/sprite_dir.h` (images),
`vehicle/screen_chord.h` (where a tile is crossed)
and `vehicle_base_t::add_lane_offset` (lanes).

## Twelve images

An object heads for one of the six edges of its tile,
or along the chord of a 60 degree bend, halfway between two of them.
Each of these twelve headings has its own image,
30 degrees apart on the ground:

    se  se_s  s  s_sw  sw  sw_nw  nw  nw_n  n  n_ne  ne  se_ne

A single name is the edge the object heads for,
a pair the chord between two edges,
spelled as in the image keys of ways.
On screen `n` runs straight up and `se_ne` straight right.
A 120 degree bend is a piece of one such chord and a piece of another,
so the object changes its image halfway.
In a `.dat` they are the keys of
`emptyimage[…]`, `freightimage[…]`, `freightimage[n][…]`
and, for city cars, pedestrians and animals, `image[…]`.
All twelve have to be there:
an object that looks the same from both ends names each image twice.

Windows show `sw`.

## Where the object stands

The image is drawn as that of a flat tile is, with the object on it,
in the projection of `display/hex_proj.h`.

- **Across the way** the object stands on the middle of the way.
  The engine moves a road vehicle to its lane,
  `LANE_OFFSET_STEPS` to the right or left as the map drives,
  and a pedestrian to a sidewalk,
  its `offset` in from the side of a road as wide as the tile's edge.
- **Along the way** its front is a quarter of a tile edge
  ahead of the middle of the tile, whatever its length
  (`VEHICLE_FRONT_CARUNITS`).
  `length` counts sixteenths of a tile edge,
  the unit of everything drawn, so a vehicle keeps its proportions.
  The default 8 is centred,
  and a convoy, whose vehicles follow each other
  by the length of the one in front, closes up without gaps.
- **Height** 0 is the surface of the way, or the water.

## Art drawn for the square grid

An object with eight images, or four, named `s` to `nw`
after the headings of the square grid,
still works: each heading shows the nearest one, up to 18 degrees off.
The names mean other headings than on the hex grid,
so makeobj takes art as hex by its `se_s` image,
which square art cannot have.
Such art has the right-hand lane or the near sidewalk in it,
and the engine moves it from there.
