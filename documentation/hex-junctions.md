# Road junctions on the hex grid

What blocks a road vehicle about to enter a junction tile (#286),
the question `vehicle_base_t::no_cars_blocking` answers.
Y- and 6-way junctions are first-class.
`vehicle/junction.h` holds the rule
and `tools/hex_junction_test` checks it against upstream's.

## The rule

A vehicle crosses a tile from an entry edge to an exit edge.
Where one of the two is not known,
it goes straight on:
a vehicle that ends its route on the tile has no exit,
and one put on the tile, at the start of its route
or as a private car loaded from a save, has no entry.
A car with neither has no movement and blocks nothing.

Put two lane points on every edge of the tile,
inbound then outbound in clockwise order when driving on the right,
outbound then inbound when driving on the left.
A movement is the chord from the inbound point of its entry edge
to the outbound point of its exit edge.

A car on the tile blocks a car about to enter it
when both leave by the same edge,
or when the car on the tile is moving and their chords cross,
that is, their four endpoints are distinct and interleave.

From that:

- the rule is the same in every rotation of the junction,
  and drive-on-left is its mirror image;
- a turn to the adjacent edge on the near side crosses nothing,
  and opposite straight movements do not conflict;
- two cars from the same arm block each other only when they leave together;
- the rule works for any number of edges,
  so the code could go upstream unchanged.

A car stands on a junction tile because its exit lane is full.
Blocking only that lane lets crossing traffic past it,
so a jam in one direction does not lock the whole junction.

## Where it comes from

Upstream runs five rules on chord directions
(`rotate45` for turning across, `rotate90` for perpendicular).
On a square 4-way junction they give this rule's answer
for every pair of movements when the car on the tile is moving.
For a car that stands still upstream is lenient in 20 of the conflicting pairs;
this rule is lenient in 12 more,
8 pairs of crossing straight movements and 4 of crossing left turns.

## Not stopping on a junction

A car does not enter a junction tile it cannot leave
(the look-ahead in `road_vehicle_t::can_enter_tile`).
Standing on the tile, it would block every movement that leaves by its exit,
and with three or more arms some other arm has one,
so the test is `ribi_t::is_threeway` alone.
Upstream also asks for a near-side arm, a turn or a traffic light;
only a car going straight past a side road on its far side differs,
which upstream lets stop in the junction.

## Pedestrians

A pedestrian turning towards its own sidewalk's side stays on it;
any other turn crosses to the other sidewalk.

## Priority

No arm has priority, as in upstream:
the first car on the tile goes, and the rule decides who waits.
Traffic lights give green per axis (`roadsign_t::sync_step`),
so a Y junction lets one arm in at a time
and a 6-way junction two opposite arms.

## What each vehicle carries

The exit edge of a car on the tile is the step to its `pos_next`,
the entry edge is `vehicle_base_t::entry_edge`.
