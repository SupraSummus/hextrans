# City growth anisotropy

Measured state of the hex city-growth shape,
moved here from `TODO.md` once its fixes landed;
`tools/city_anisotropy.py` (see AGENTS.md) reproduces the numbers.

City footprints come out elongated rather than round.
`tools/city_anisotropy.py` measures it: `--run` generates a flat empty
map (via the `-flatmap` headless hook), grid-seeds cities, grows each,
and dumps their building tiles; it maps the axial `(q, r)` through the
flat-top basis and reports the gyration tensor in both the axial and
physical frame plus the m=2/m=4/m=6 angular modes.  Reporting both
frames is the point — physical elongation with a round axial blob means
the basis shear, physical elongation with an elongated axial blob means
the growth algorithm itself biases a direction.  The tool's
`--self-test` validates the math (an axial-isotropic disk reads as
physical aspect sqrt3 at bearing 60 deg).

The gross elongation is fixed.  Pre-fix baseline (flat 192x192, 25
cities spaced 40 to stay clear of each other): physical aspect 1.68
along ~60°.  Two fixes landed: `bewerte_pos`/`bewerte_loc` widened from
4 to 6 rotations, and `build()`'s candidate-start sampling confined to
a physical disk (`koord.h`'s `physical_distance_sq`, the Euclidean
metric, not the hex-step `koord_distance`).  Physical aspect is now
~1.2 (round); axial rose to ~1.7, the footprint deliberately
axial-elongated to cancel the basis shear.  The aspect number is only
honest at spacing that keeps neighbours from colliding (spacing 30 reads
~2.3 from competition for ground).

The disk was first the one inscribed in the axial box `[lo,ur]`.
It is now the disk inscribed in the hex disc of `get_area().radius()`
round `get_area().center()`,
drawn from that hex disc until a draw lands inside.
Other starts were measured and dropped
(default `--run`, mean physical aspect and tiles per city
at `--pop` 3000 / 7000 / 12000;
"6 draws" keeps the sixth draw when none lands inside):

| start of the rule search                     | aspect           | tiles       |
|----------------------------------------------|------------------|-------------|
| disk inscribed in `[lo,ur]`, 6 draws         | 1.29, 1.22, 1.28 | 60, 96, 143 |
| disk inscribed in hex disc `radius()`        | 1.25, 1.21, 1.21 | 53, 99, 146 |
| hex disc `radius()`                          | 1.55, 1.57, 1.54 | 71, 137, 198 |
| disk inscribed in the hexagon                | 1.24, 1.19, 1.29 | 33, 53, 64  |
| hex disc inscribed in the hexagon            | 1.22, 1.45, 1.24 | 55, 75, 120 |

Drawing from the whole hexagon read 1.39 at 7000:
a town grown along one axis grows on along it.
A disk that fits inside the hexagon shrinks with the town's short side,
and the town packs tight.

The per-city m=2 angular-density mode (not a hex symmetry) is the only
residual the gyration aspect can't see, and it is now understood, not
pending.  It used to be elevated in small cities (~0.3-0.4 below ~50
tiles) by the founding skeleton: pak64's 1-layout townhall always seeded
its road South (bearings {30°,90°} — a 2-fold set, exactly what m=2
reads).  Seeding the founding road isotropically over all 6 hex faces
(`check_bau_townhall`) fixed that — `--series` now reads m=2 ~0.18 for
small cities rising to ~0.32 for large (Pearson r = +0.26), i.e. the
remaining m=2 is intrinsic street-layout texture (houses lining up along
straight streets, read from building-tile coords) that grows with the
street network, not a removable bias.  Both tile-placement layers are
isotropic anyway (rules are hex discs matched in all twelve symmetries;
`physical_distance_sq`
= q^2+qr+r^2 makes the `build()` sampling disk a true physical circle).
Don't chase it further: the multi-tile-townhall NE/SW orientation
AGENTS.md flags is a footprint-model change, not an m=2 lever.
