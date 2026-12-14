/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef WORLD_SURFACE_H
#define WORLD_SURFACE_H


#include "simplan.h"

#include "../dataobj/koord.h"
#include "../dataobj/koord3d.h"
#include "../dataobj/map_shape.h"
#include "../tpl/array2d_tpl.h"


class grund_t;
class player_t;


/// Contains all in-game objects like terrain, buildings and vehicles.
/// Provides low-level access to the in-game world (e.g. for terraforming or map height lookup)
/// Most functions come in two variants: a normal one and a *_nocheck one.
/// The *_nocheck variant should be used if the 2d coordinate is already known to be valid.
class surface_t
{
protected:
	/**
	 * For performance reasons we have the map grid size cached locally, comes from the environment (Einstellungen)
	 * @brief Cached map grid size.
	 * @note Valid grid coords are within (0..x,0..y)
	 */
	koord cached_grid_size;

	/**
	 * For performance reasons we have the map size cached locally, comes from the environment (Einstellungen).
	 * @brief Cached map tile size.
	 * @note Valid tile coords are (0..x,0..y)
	 * @note These values are one less than the size values of the grid.
	 */
	koord cached_size;

	/// @brief The maximum of cached_size.x and cached_size.y.
	/// Maximum size for waiting bars etc.
	sint16 cached_size_max;

	/**
	 * The two cut lines of the W x H x D hexagon (map_shape_t):
	 * on-map tiles have cached_cut_lo <= x + y <= cached_cut_hi.
	 * With D = 1 they cut nothing.  See documentation/map-shape.md.
	 */
	sint32 cached_cut_lo = 0;
	sint32 cached_cut_hi = 0;

	/// The shape the cached values come from.
	map_shape_t cached_shape = map_shape_t(1, 1, 1);

	/// Sets cached_grid_size (the bounding rhombus) and the other
	/// cached extents and cut lines from @p shape.
	void set_cached_shape(const map_shape_t &shape);

	/// the maximum allowed world height. No tile/grid point can be higher than this limit.
	sint8 max_allowed_height;

	/// the minimum allowed world height. No tile/grid point can be lower than this limit.
	sint8 min_allowed_height;

	// @note min_allowed_height <= min_height <= groundwater < max_height <= max_allowed_height
public:
	/// cache the current maximum and minimum height on the map
	sint8 max_height, min_height;

protected:
	/// Water level height.
	sint8 groundwater;

	/// Current snow line height, changes between winter and summer snow line height.
	sint8 snowline;

	/// Current season.
	/// @note 0=winter, 1=spring, 2=summer, 3=autumn
	uint8 season;

	/**
	 * @name Map data structures
	 *       These variables represent the simulated map.
	 * @{
	 */

	/**
	 * Array containing all the map tiles.
	 * @see cached_size
	 */
	planquadrat_t *plan = NULL;

	/**
	 * Per-vertex height array.
	 *
	 * HEX-PORT: layout is `vertex_slot_count(W, H) = 2*(W+1)*(H+2)`
	 * bytes, one slot per world vertex, indexed by canonical
	 * `(tile, corner)` — see `documentation/hex-vertex-storage.md`
	 * and the helpers in `dataobj/koord.h`.  The legacy `(x, y)`
	 * grid-point API reads/writes only the even-indexed slots (the
	 * E canonical corner of each tile), so its per-(x,y) behaviour
	 * is unchanged at the storage layer — the odd slots (SE
	 * canonical corners) are untouched by old callers and available
	 * to new hex-aware callers that pass `(koord tile,
	 * hex_corner_t::type c)`.
	 *
	 * @see cached_grid_size
	 */
	sint8 *grid_hgts = NULL;

	/**
	 * Per-vertex *natural* height array.
	 *
	 * Same layout and indexing as @c grid_hgts (one byte per canonical
	 * world vertex, `vertex_slot_count(W, H)` slots).  Mirrors
	 * @c grid_hgts for natural-terrain writers — perlin gen,
	 * heightfield import, terraformer, water creation, terraform
	 * tool, save load — but stays unchanged when an *artificial*
	 * writer (set-slope tool, foundation placement) overlays a height
	 * onto @c grid_hgts.  `recalc_natural_slope` reads from this
	 * array so neighbour-driven natural-slope reconstruction is not
	 * contaminated by player-applied overlays at shared vertices.
	 *
	 * Save format: not yet persisted; on load this is initialised
	 * from @c grid_hgts as a best effort.  See `TODO.md`.
	 */
	sint8 *natural_grid_hgts = NULL;

	/**
	 * Array representing the height of water on each point of the grid.
	 * @see cached_grid_size
	 */
	sint8 *water_hgts = NULL;
	/** @} */

	/// Table for fast conversion from height to climate.
	uint8 height_to_climate[256] = {};
	uint8 num_climates_at_height[256] = {};

	/// Contains the intended climate for a tile
	/// (needed to restore tiles after height changes)
	array2d_tpl<uint8> climate_map;

	/// Contains the intended climate for a tile
	/// (needed to restore tiles after height changes)
	array2d_tpl<uint8> humidity_map;

public:
	surface_t();
	~surface_t();

public:
	/// Returns the number of tiles of the map in x and y direction.
	/// @note Valid tile coords are within (0..x-1, 0..y-1)
	inline koord get_size() const { return cached_grid_size; }

	/// The W x H x D hexagon of the map; get_size() is its bounding rhombus.
	/// While karte_t::rotate90 moves the tiles it is still the shape before
	/// the step, the one koord::rotate90 rotates from.
	inline const map_shape_t &get_map_shape() const { return cached_shape; }

	/// Maximum size for waiting bars etc.
	inline sint16 get_size_max() const { return cached_size_max; }

	/**
	 * @return True if the specified coordinate is inside the world tiles(planquadrat_t) limits, false otherwise.
	 * @param x,y Position
	 * @note Inline because called very frequently!
	 */
	inline bool is_within_limits(sint16 x, sint16 y) const {
		// since negative values will make the whole result negative, we can use bitwise or
		// This is faster, since pentiums and other long pipeline processors do not like jumps
		// return x>=0 &&  y>=0  &&  cached_size.x>=x  &&  cached_size.y>=y
		//    &&  x+y>=cached_cut_lo  &&  x+y<=cached_cut_hi;
		return map_shape_t::contains_cached(x, y, cached_size.x, cached_size.y, cached_cut_lo, cached_cut_hi);
	}

	/**
	 * @return True if the specified coordinate is inside the world tiles(planquadrat_t) limits, false otherwise.
	 * @param k Position
	 * @note Inline because called very frequently!
	 */
	inline bool is_within_limits(koord k) const { return is_within_limits(k.x, k.y); }

	/// On-map tiles of row @p y (0 <= y < get_size().y) are
	/// get_row_begin(y) <= x < get_row_end(y): map_shape_t::get_q_begin/end.
	inline sint16 get_row_begin(sint16 y) const { return (sint16)max(0, cached_cut_lo - y); }
	inline sint16 get_row_end(sint16 y) const { return (sint16)min(cached_grid_size.x, cached_cut_hi - y + 1); }

	/// Hex steps from @p k to the map's edge, negative off the map:
	/// map_shape_t::edge_distance.
	inline sint32 get_edge_distance(koord k) const {
		return map_shape_t::edge_distance_cached(k.x, k.y, cached_size.x, cached_size.y, cached_cut_lo, cached_cut_hi);
	}

	/**
	 * True for an on-map tile whose SE, S or SW neighbour is off the map:
	 * the screen-facing map edge (the far rhombus sides, the far cut and
	 * the q = 0 side), where grund_t::display_border draws the wall of
	 * the missing neighbour.
	 */
	inline bool is_front_edge(koord k) const {
		return is_within_limits(k)  &&  (!is_within_limits(k + koord::neighbours[0])
			||  !is_within_limits(k + koord::neighbours[1])  ||  !is_within_limits(k + koord::neighbours[2]));
	}

	/// Edge distance of the footprint @p pos .. @p pos + @p size - (1,1):
	/// each half-plane is monotone in q and r, so the two extreme
	/// corners decide.
	inline sint32 get_edge_distance(koord pos, koord size) const {
		return min(get_edge_distance(pos), get_edge_distance(pos + size - koord(1, 1)));
	}

	/**
	 * Calls @p f(koord) for each on-map tile in rows y_min <= y < y_max
	 * and columns x_min <= x < x_max, row by row; the bounds are clipped
	 * to the map.  The whole-map loop of the W x H x D hexagon: the
	 * bounding rhombus minus the cut corners, whose cells have no ground.
	 */
	template<class F> void for_each_tile(sint16 x_min, sint16 x_max, sint16 y_min, sint16 y_max, F f) const
	{
		y_min = (sint16)max(y_min, 0);
		y_max = (sint16)min(y_max, cached_grid_size.y);
		for(  sint16 y = y_min;  y < y_max;  y++  ) {
			const sint16 x_end = (sint16)min(x_max, get_row_end(y));
			for(  sint16 x = (sint16)max(x_min, get_row_begin(y));  x < x_end;  x++  ) {
				f(koord(x, y));
			}
		}
	}

	/// for_each_tile over the whole map.
	template<class F> void for_each_tile(F f) const
	{
		for_each_tile(0, cached_grid_size.x, 0, cached_grid_size.y, f);
	}

	/**
	 * @return True if the specified coordinate is inside the world height grid limits, false otherwise.
	 * @param x,y Position
	 * @note Inline because called very frequently!
	 */
	inline bool is_within_grid_limits(sint16 x, sint16 y) const {
		// Since negative values will make the whole result negative, we can use bitwise or
		// This is faster, since pentiums and other long pipeline processors do not like jumps
		// return x>=0 &&  y>=0  &&  cached_grid_size.x>=x  &&  cached_grid_size.y>=y;
		return (x|y|(cached_grid_size.x-x)|(cached_grid_size.y-y))>=0;
	}

	/**
	 * @return True if the specified coordinate is inside the world height grid limits, false otherwise.
	 * @param k (x,y) coordinate.
	 * @note Inline because called very frequently!
	 */
	inline bool is_within_grid_limits(const koord &k) const { return is_within_grid_limits(k.x, k.y); }

	/**
	 * @return True if the specified coordinate is inside the world height grid limits, false otherwise.
	 * @param x X coordinate.
	 * @param y Y coordinate.
	 * @note Inline because called very frequently!
	 */
	inline bool is_within_grid_limits(uint16 x, uint16 y) const {
		return (x<=(unsigned)cached_grid_size.x && y<=(unsigned)cached_grid_size.y);
	}

	/// @returns the closest coordinate to @p outside_pos that is within the world
	koord get_closest_coordinate(koord outside_pos) const;

	/// A uniformly random on-map tile: koord_random over the bounding
	/// rhombus, drawn again while it lands in a cut corner.
	koord get_random_tile() const;

	/**
	 * Absolute height of the world vertex @p v from each owning tile's
	 * kartenboden slope (climate / snowline transitions).  Uses
	 * `canonical_vertex` then clamps the tile like legacy neighbour walks
	 * so border vertices agree with `climate_at_clamped`.
	 */
	sint8 vertex_corner_height(hex_vertex_t v) const;

	/// Climate at @p k, clamped to the map rectangle (legacy neighbour walks).
	climate climate_at_clamped(koord k) const;

public:
	/**
	 * @return grund an pos/hoehe
	 * @note Inline because called very frequently!
	 */
	inline grund_t *lookup(const koord3d &pos) const
	{
		const planquadrat_t *plan = access(pos.x, pos.y);
		return plan ? plan->get_boden_in_hoehe(pos.z) : NULL;
	}

	/**
	 * @return grund an pos/hoehe
	 * @note Inline because called very frequently!
	 * For speed no checks are performed that 2d coordinates are valid
	 * (This function may still return NULL if there is no ground at pos.z)
	 */
	inline grund_t *lookup_nocheck(const koord3d &pos) const
	{
		return access_nocheck(pos.x, pos.y)->get_boden_in_hoehe(pos.z);
	}

	/**
	 * This function takes grid coordinates as a parameter and a desired height (koord3d).
	 * Will return the ground_t object that intersects with it in its northern corner if possible.
	 * If that tile doesn't exist, returns the one that intersects with it in another corner.
	 *
	 * @param pos Grid coordinates to check for, the z points to the desired height.
	 * @see lookup_kartenboden_gridcoords
	 * @see corner_to_operate
	 * @note Inline because called very frequently!
	 */
	inline grund_t *lookup_gridcoords(const koord3d &pos) const
	{
		if ( ( pos.x != cached_grid_size.x )  &&  ( pos.y != cached_grid_size.y ) ){
			return lookup(koord3d(pos.x, pos.y, pos.z));
		}

		if ( ( pos.x == cached_grid_size.x )  &&  ( pos.y == cached_grid_size.y ) ) {
			return lookup(koord3d(pos.x-1, pos.y-1, pos.z));
		}
		else if ( pos.x == cached_grid_size.x ) {
			return lookup(koord3d(pos.x-1, pos.y, pos.z));
		}
		return lookup(koord3d(pos.x, pos.y-1, pos.z));
	}

	/**
	 * This function takes 2D grid coordinates as a parameter, will return the ground_t object that
	 * intersects with it in it's north corner if possible. If that tile doesn't exist, returns
	 * the one that intersects with it in other corner.
	 * @param pos Grid coordinates to check for.
	 * @see corner_to_operate
	 * @see lookup_gridcoords
	 * @return The requested tile, or the immediately adjacent in case of lower border.
	 * @note Inline because called very frequently!
	 */
	inline grund_t *lookup_kartenboden_gridcoords(const koord &pos) const
	{
		if ( ( pos.x != cached_grid_size.x )  &&  ( pos.y != cached_grid_size.y ) ){
			return lookup_kartenboden(pos);
		}

		if ( ( pos.x == cached_grid_size.x )  &&  ( pos.y == cached_grid_size.y ) ) {
			return lookup_kartenboden(koord(pos.x-1, pos.y-1));
		}
		else if ( pos.x == cached_grid_size.x ) {
			return lookup_kartenboden(koord(pos.x-1, pos.y));
		}
		return lookup_kartenboden(koord(pos.x, pos.y-1));
	}

public:
	/**
	 * @return grund at the bottom (where house will be build)
	 * @note Inline because called very frequently! - nocheck for more speed
	 */
	inline grund_t *lookup_kartenboden_nocheck(const sint16 x, const sint16 y) const
	{
		return plan[x+y*cached_grid_size.x].get_kartenboden();
	}

	inline grund_t *lookup_kartenboden_nocheck(const koord &pos) const { return lookup_kartenboden_nocheck(pos.x, pos.y); }

	/**
	 * @return grund at the bottom (where house will be build)
	 * @note Inline because called very frequently!
	 */
	inline grund_t *lookup_kartenboden(const sint16 x, const sint16 y) const
	{
		return is_within_limits(x, y) ? plan[x+y*cached_grid_size.x].get_kartenboden() : NULL;
	}

	inline grund_t *lookup_kartenboden(const koord &pos) const { return lookup_kartenboden(pos.x, pos.y); }

public:
	inline planquadrat_t *access_nocheck(sint16 x, sint16 y) const {
		return &plan[x + y*cached_grid_size.x];
	}

	inline planquadrat_t *access_nocheck(koord k) const { return access_nocheck(k.x, k.y); }

	inline planquadrat_t *access(sint16 x, sint16 y) const {
		return is_within_limits(x, y) ? &plan[x + y*cached_grid_size.x] : NULL;
	}

	inline planquadrat_t *access(koord k) const { return access(k.x, k.y); }

public:
	// HEX-PORT: the legacy grid-point `(x, y)` accessors used to route
	// each `(x, y)` to the E canonical slot at index `2 * (x + y*(W+1))`.
	// That shim preserved "same (x, y) → same value" for every old
	// caller while the storage moved to per-hex-vertex, so the "tile
	// reference height" readers (grund.cc, simtool.cc, wasser.cc,
	// wegbauer.cc, ...) and their paired NW-corner-only writers
	// (hausbauer.cc:457, simtool.cc:1600) silently agreed on a single
	// wrong slot.  These forms are now fatal — every residual call
	// site is a crash so we get a ground-truth list of what still
	// reads/writes via grid point.  See TODO.md's "Tile reference
	// height readers" cluster.  New callers must use the
	// `(koord tile, hex_corner_t::type c)` overloads below.

	/**
	 * @return Height at the grid point x,y - versions without checks for speed
	 */
	sint8 lookup_hgt_nocheck(sint16 x, sint16 y) const;
	sint8 lookup_hgt_nocheck(koord k) const;

	/**
	 * @return Height at the grid point x,y
	 */
	sint8 lookup_hgt(sint16 x, sint16 y) const;
	sint8 lookup_hgt(koord k) const;

	/**
	 * Sets grid height.
	 * Never set grid_hgts manually, always use this method!
	 */
	void set_grid_hgt_nocheck(sint16 x, sint16 y, sint8 hgt);
	void set_grid_hgt_nocheck(koord k, sint8 hgt);

	// HEX-PORT: hex-aware per-vertex reader/writer.  Reads/writes the
	// height at world vertex `(tile, corner)` via its canonical slot
	// — see `documentation/hex-vertex-storage.md`.  The three owners
	// of a shared world vertex all resolve to the same storage slot,
	// so terraforming stays consistent across tile boundaries.
	//
	// The writer updates *both* the visible (`grid_hgts`) and natural
	// (`natural_grid_hgts`) channels; the natural channel exists so
	// `recalc_natural_slope` can read pristine ground heights even
	// after a player applies an artificial overlay (set-slope tool).
	// Map gen, terraformer, water creation, rdwr load — all natural
	// writers — use this default form.  Artificial overlay sites
	// (the set-slope tool's 6-corner grid-height correction) call
	// `set_grid_hgt_visible_only` instead.
	inline sint8 lookup_hgt_nocheck(koord tile, hex_corner_t::type c) const {
		return grid_hgts[vertex_slot_index(canonical_vertex({tile, c}), cached_grid_size.x)];
	}

	inline void set_grid_hgt_nocheck(koord tile, hex_corner_t::type c, sint8 hgt) {
		const uint32 slot = vertex_slot_index(canonical_vertex({tile, c}), cached_grid_size.x);
		grid_hgts[slot] = hgt;
		natural_grid_hgts[slot] = hgt;
	}

	// Natural-channel reader.  Same canonical `(tile, corner)` slot
	// indexing as `lookup_hgt_nocheck` but routes to
	// `natural_grid_hgts`.  Used by `recalc_natural_slope` and the
	// foundation-removal land-restore path.
	inline sint8 lookup_natural_hgt_nocheck(koord tile, hex_corner_t::type c) const {
		return natural_grid_hgts[vertex_slot_index(canonical_vertex({tile, c}), cached_grid_size.x)];
	}

	// Artificial-overlay writer: touches only the visible channel,
	// leaving the natural channel as the pre-overlay baseline so
	// `recalc_natural_slope` can still recover it.  Only the
	// set-slope tool's 6-corner grid-height correction calls this.
	inline void set_grid_hgt_visible_only(koord tile, hex_corner_t::type c, sint8 hgt) {
		grid_hgts[vertex_slot_index(canonical_vertex({tile, c}), cached_grid_size.x)] = hgt;
	}

	// Copy `grid_hgts` over `natural_grid_hgts` wholesale — seeds the
	// natural channel from visible after raw-indexing writes that
	// don't go through the per-vertex API.  The per-vertex writer
	// above already keeps the channels in sync, so most callers don't
	// need this; the live caller is the legacy < 102.2 save-load path.
	void reset_natural_to_visible();

public:
	/// @return water height - versions without checks for speed
	inline sint8 get_water_hgt_nocheck(sint16 x, sint16 y) const {
		return water_hgts[x + y * (cached_grid_size.x)];
	}

	inline sint8 get_water_hgt_nocheck(koord k) const { return get_water_hgt_nocheck(k.x, k.y); }

	/// @return water height
	inline sint8 get_water_hgt(sint16 x, sint16 y) const {
		return is_within_limits( x, y ) ? water_hgts[x + y * (cached_grid_size.x)] : groundwater;
	}

	inline sint8 get_water_hgt(koord k) const { return get_water_hgt(k.x, k.y); }

	/**
	 * Sets water height.
	 * 
	 * @param x,y tile position
	 * @param hgt
	 */ 
	void set_water_hgt_nocheck(sint16 x, sint16 y, sint8 hgt) { water_hgts[x + y * cached_grid_size.x] = hgt; }

	inline void set_water_hgt_nocheck(koord k, sint8 hgt) { water_hgts[k.x + k.y * cached_grid_size.x] = hgt; }

public:
	/**
	 * Returns the current waterline height.
	 */
	sint8 get_groundwater() const { return groundwater; }

	/// @returns the minimum allowed height on the map.
	sint8 get_min_allowed_height() const { return min_allowed_height; }

	/// @returns the maximum allowed world height.
	sint8 get_max_allowed_height() const { return max_allowed_height; }

public:
	/// @return true, if every tile of @p fp with its origin at @p pos is water.
	bool is_water(koord pos, const footprint_t &fp) const;

	/// @return true, if every tile of @p fp with its origin at @p pos is constructible.
	bool footprint_is_free(koord pos, const footprint_t &fp, climate_bits cl) const;

	/// @return true, if all tiles within @p radius hex steps of @p centre are
	/// constructible, as footprint_is_free tests them with @p centre as its first tile.
	bool disc_is_free(koord centre, sint16 radius, climate_bits cl) const;

private:
	/// @return true, if the tile at @p k can be built on as part of a site whose
	/// first tile has base height @p platz_base_h and maximum height @p platz_max_h.
	bool tile_is_free(koord k, sint16 platz_base_h, sint16 platz_max_h, climate_bits cl) const;

public:
	/// @returns Minimum height of the planquadrat (tile) at @p k.
	/// For speed no checks performed that coordinates are valid
	sint8 min_hgt_nocheck(koord k) const;

	/// @return Maximum height of the planquadrats (tile) at @p k.
	/// For speed no checks performed that coordinates are valid
	sint8 max_hgt_nocheck(koord k) const;

	/// @return Minimum height of the planquadrat (tile) at @p k.
	sint8 min_hgt(koord k) const;

	/// @return Maximum height of the planquadrat (tile) at @p k.
	sint8 max_hgt(koord k) const;

public:
	void get_height_slope_from_grid(koord k, sint8 &hgt, slope_t::type &slope) const;

	// Same shape as `get_height_slope_from_grid` but reads from the
	// natural channel.  Used by `recalc_natural_slope` so an artificial
	// overlay at a shared vertex does not contaminate a neighbour's
	// natural-slope reconstruction.
	void get_natural_height_slope_from_grid(koord k, sint8 &hgt, slope_t::type &slope) const;

	//
	// Terraforming related
	//
public:
	/**
	 * Checks if the whole planquadrat (tile) at coordinates (@p x, @p y) height can
	 * be changed ( for example, water height can't be changed ).
	 */
	bool is_plan_height_changeable(sint16 x, sint16 y) const;

	/**
	 * Raises one of the 6 hex corners of the grid coordinate by one
	 * step.  The picked corner rises; the other 5 corners and all
	 * neighbouring tiles flow from the terraformer's 6-edge propagation.
	 *
	 * @param player player
	 * @param pos Grid coordinate.
	 * @param corner Which of the 6 hex corners to raise.
	 * @param[out] err
	 */
	int grid_raise(const player_t *player, koord pos, hex_corner_t::type corner, const char *&err);

	/**
	 * Mirror of `grid_raise` — lowers the picked corner of the grid
	 * coordinate by one step.
	 */
	int grid_lower(const player_t *player, koord pos, hex_corner_t::type corner, const char *&err);

	/**
	 * Raise vertex (q,r,c) to height @p h and propagate the per-edge ≤ 1
	 * constraint to the 3 adjacent hex vertices.
	 */
	void raise_vertex_to(sint16 q, sint16 r, hex_corner_t::type c, sint8 h);

	/**
	 * Lower vertex (q,r,c) to height @p h and propagate the per-edge ≤ 1
	 * constraint to the 3 adjacent hex vertices.
	 */
	void lower_vertex_to(sint16 q, sint16 r, hex_corner_t::type c, sint8 h);

	// mostly used by AI: Ask to flatten a tile
	bool can_flatten_tile(player_t *player, koord k, sint8 hgt, bool keep_water=false, bool make_underwater_hill=false);
	bool flatten_tile(player_t *player, koord k, sint8 hgt, bool keep_water=false, bool make_underwater_hill=false, bool justcheck=false);

public:
	/**
	 * Returns the natural slope a a position using the grid.
	 * @note No checking, and only using the grind for calculation.
	 */
	slope_t::type calc_natural_slope( const koord k ) const;

	/**
	 * @return The natural slope at a position.
	 * @note Uses the corner height for the best slope.
	 */
	slope_t::type recalc_natural_slope( const koord k, sint8 &new_height ) const;

protected:
	/**
	 * Initializes the height_to_climate field from settings.
	 */
	void init_height_to_climate();

	/// Rotates climate and water transitions for a tile
	void rotate_transitions(koord k);

public:
	/// Recalculate climate and water transitions for a tile
	void recalc_transitions(koord k);

public:
	/**
	 * Returns the climate for a given height, ruled by world creation settings.
	 * Used to determine climate when terraforming, loading old games, etc.
	 */
	climate get_climate_at_height(sint16 height) const
	{
		const sint16 h=height-groundwater;
		if(h<0) {
			return water_climate;
		}
		else if(  (uint)h >= lengthof(height_to_climate)  ) {
			return arctic_climate;
		}
		return (climate)height_to_climate[h];
	}

	/**
	 * returns the current climate for a given koordinate
	 */
	inline climate get_climate(koord k) const {
		const planquadrat_t *plan = access(k);
		return plan ? plan->get_climate() : water_climate;
	}

	/**
	 * sets the current climate for a given koordinate
	 */
	inline void set_climate(koord k, climate cl, bool recalc) {
		planquadrat_t *plan = access(k);
		if(  plan  ) {
			plan->set_climate(cl);
			if(  recalc  ) {
				recalc_transitions(k);
				for(  size_t i = 0;  i < lengthof(koord::neighbours);  i++  ) {
					recalc_transitions( k + koord::neighbours[i] );
				}
			}
		}
	}

	/// Calculates appropriate climate for a tile
	void calc_climate(koord k, bool recalc);

private:
	/**
	 * Dummy method, to generate compiler error if someone tries to call get_climate( int ),
	 * as the int parameter will silently be cast to koord...
	 */
	climate get_climate(sint16) const = delete;
};


#endif
