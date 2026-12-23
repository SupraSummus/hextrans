# Balance against upstream

pak128 is balanced on the square grid,
and a rebalancing of our own is out of reach,
so the aim is to keep upstream's proportions.
The hex pakset changes no price, speed, power, capacity,
production, weight or date
(compared with upstream pak128 `3e0530b2`, key by key),
so every difference comes from the engine's geometry or the town rules.

| proportion, hex over square | before | now | corrected in |
|---|---|---|---|
| income of a full convoy per month | 0.89 | 1 | `speed_to_yards` |
| cost of a route per income | 1 | 1 | |
| climb per tile | 1.52 | 1.06 | `terrain_noise` |
| links per factory | 1.19 | 1.11 | `factory_builder_t::build_chain_link` |
| passengers per stop | 0.74 to 1.00 | 0.76 to 0.94 | left, see "Towns" |
| pay for all the map's traffic | 0.8 | 0.8 | left: income, route cost and vehicles needed shrink alike |
| train per platform tile | 1.73 | 1.73 | left, see "Platforms" |

Correct a difference where it arises.
Where the geometry is off for every object alike, that is one constant
in the engine, not a factor on thousands of `.dat` values,
which would end the comparison with upstream key by key.

## Income

Distance paid for is `koord_distance`:
the Manhattan distance upstream, the hex distance here.
Travel time follows the length of the tiles a route crosses:
256 steps straight, 181 on a square diagonal, 222 on a 60° hex bend.
Averaged over all directions, per straight-line distance in tiles:

|                           | square | hex   | ratio |
|---------------------------|--------|-------|-------|
| distance paid for         | 1.273  | 1.103 | 0.866 |
| length travelled          | 1.055  | 1.024 | 0.971 |
| paid per length travelled | 1.207  | 1.077 | 0.892 |

The way builder lays such routes on flat land:
over 300 of them, 45 tiles long, the last ratio is 0.90 for road and rail.
So everything that moves covers 1/0.892 = 1.12 times the distance
at the same km/h.
Raising the speeds instead would move the speed bonus and the ways' limits.
The income itself was not measured in a running game.

The cost of a route needs no correction:
way maintenance, way price and running cost count per tile,
and a shortest route has as many tiles as the distance paid for,
on both grids.

## Towns

From `tools/balance/run.py`, hex over square:
the default map of each engine (as many tiles),
16 towns of one size in 1930, 6 to 12 maps,
standard error mostly 0.01 to 0.05.

| inhabitants per town       | 500  | 2500 | 10000 | 30000 |
|----------------------------|------|------|-------|-------|
| people per town tile       | 1.20 | 1.45 | 1.66  | 2.19  |
| passengers per 1000 people | 1.04 | 0.99 | 0.97  | 0.83  |
| passengers per stop        | 0.76 | 0.85 | 0.89  | 0.94  |
| stops per 1000 people      | 1.35 | 1.18 | 1.09  | 0.89  |
| passenger trip, paid       | 0.83 | 0.80 | 0.84  | 0.85  |

A stop reaches 19 tiles instead of 25 (`station_coverage = 2`);
the next size, 37, is as far off on the other side.
Hex towns stand denser, which makes up for part of it,
the more the larger the town.
But denser means higher houses,
and those send fewer passengers per inhabitant.

The rules in `cityrules.tab` only trade one for the other:
with `road_1.chance` -5 instead of -6
towns up to 10000 gain 0.04 to 0.09 passengers per stop,
and towns of 30000 lose 0.13 passengers per inhabitant.
More side streets, slower building and a lower `renovation_percentage`
gained nothing.

## Platforms

A vehicle's `length` counts sixteenths of the tile's edge,
and a tile is √3 edges long, so 27.7 units fit a tile instead of 16.
The art fixes that unit.
What a stop tile stores is unchanged,
so a platform just long enough for its train fills up sooner,
and dearer platform tiles would charge for that twice.
