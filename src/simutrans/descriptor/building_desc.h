/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_BUILDING_DESC_H
#define DESCRIPTOR_BUILDING_DESC_H


#include <assert.h>
#include "image_array.h"
#include "obj_base_desc.h"
#include "skin_desc.h"
#include "../dataobj/koord.h"

class building_desc_t;
class tool_t;
class karte_t;
class checksum_t;

/**
 * Data for one tile of a potentially multi-tile building.
 *
 *  Child nodes:
 *   0   Imagelist2D season 0 back
 *   1   Imagelist2D season 0 front
 *   2   Imagelist2D season 1 back
 *   3   Imagelist2D season 1 front
 * ... ...
 */
class building_tile_desc_t : public obj_desc_t {
	friend class tile_reader_t;

	const building_desc_t *building;

	uint8  seasons;
	uint8  phases;  ///< number of animation phases
	uint16 index;
	bool   in_footprint; ///< false for a tile of dims the building leaves out
	uint8  free_corners;

public:
	static bool is_node_type(obj_type type) { return type == obj_tile; }

	void set_desc(const building_desc_t *building_desc) { building = building_desc; }

	const building_desc_t *get_desc() const { return building; }

	uint16 get_index() const { return index; }
	bool is_in_footprint() const { return in_footprint; }

	/// The corners of this tile that its images leave uncovered,
	/// one bit per hex_corner_t (fundament_t::get_shown_slope).
	/// Images do not turn with the building's facing, so neither do these.
	uint8 get_free_corners() const { return free_corners; }
	uint8 get_seasons() const { return seasons; }
	uint8 get_phases() const { return phases; }

	/**
	 * How far this tile's artwork rises above its ground line, in HEIGHT LEVELS.
	 * Computed from the images, not read off the image list, because:
	 *
	 * - the height index of get_background() is not a height level. Each further
	 *   image row lifts the artwork by a whole tile (gebaeude_t::display does
	 *   ypos -= raster_width), which is eight levels in pak128;
	 * - within a row, the artwork's own top edge matters, because makeobj crops
	 *   every image to its opaque bounding box and stores where that box was
	 *   (image_writer.cc). A single-row building can still be several levels tall.
	 *
	 * Needs the base tile raster width, so it can only be called once the pakset
	 * is fully loaded (the "Outside" ground sets it). Used once, to seed the
	 * building's height_clearance; the draw path never calls this.
	 */
	uint8 get_drawn_height() const;

	bool has_image() const {
		return get_background(0,0,0)!=IMG_EMPTY  ||  get_foreground(0,0)!=IMG_EMPTY;
	}

	/**
	 * Does this tile draw anything above the ground storey?
	 * This is the test that decides whether an elevated way may pass over the
	 * building, so it lives here rather than being spelled out at each use.
	 */
	bool has_upper_storey() const {
		return get_background(0, 1, 0) != IMG_EMPTY;
	}

	image_id get_background(uint16 phase, uint16 height, uint8 season) const
	{
		image_array_t const* const imglist = get_child<image_array_t>(0 + 2 * season);
		if(phase>0 && phase<phases) {
			if (image_t const* const image = imglist->get_image(height, phase)) {
				return image->get_id();
			}
		}
		// here if this phase does not exists ...
		image_t const* const image = imglist->get_image(height, 0);
		return image != NULL ? image->get_id() : IMG_EMPTY;
	}

	// returns true, if the background is animated
	bool is_background_animated(uint8 season) const
	{
		image_array_t const* const imglist = get_child<image_array_t>(0 + 2 * season);
		const uint16 max_h = imglist->get_count();
		for(  uint16 phase=1;  phase<phases;  phase++  ) {
			for(  uint16 h=0;  h<max_h;  h++  ) {
				if(  imglist->get_image( h, phase )  ) {
					return true;
				}
			}
		}
		return false;
	}

	image_id get_foreground(uint16 phase, uint8 season) const
	{
		image_array_t const* const imglist = get_child<image_array_t>(1 + 2 * season);
		if(phase>0 && phase<phases) {
			if (image_t const* const image = imglist->get_image(0, phase)) {
				return image->get_id();
			}
		}
		// here if this phase does not exists ...
		image_t const* const image = imglist->get_image(0, 0);
		return image != NULL ? image->get_id() : IMG_EMPTY;
	}

	uint8 get_layout() const;

	/// The facing of this tile's layout (building_desc_t::get_facing).
	ribi_t::ribi get_facing() const;
};

/**
 * Data for one building, consists of potentially more than one tile.
 *
 * Child nodes:
 *  0   Name
 *  1   Copyright
 *  2   Tile 1
 *  3   Tile 2
 * ... ...
 */
class building_desc_t : public obj_desc_timelined_t {
	friend class building_reader_t;

public:
	static bool is_node_type(obj_type type) { return type == obj_building; }

		/**
		 * Building types
		 */
		enum btype : uint8
		{
			unknown           =  0,
			attraction_city   =  1,
			attraction_land   =  2,
			monument          =  3,
			factory           =  4,
			townhall          =  5,
			others            =  6, ///< monorail foundation
			headquarters      =  7,
			dock              = 11, ///< dock, build on sloped coast
			// in these, the extra data points to a waytype
			depot             = 33,
			generic_stop      = 34,
			generic_extension = 35,
			flat_dock         = 36, ///< dock, but can start on a flat coast line
			// city buildings
			city_res          = 37, ///< residential city buildings
			city_com          = 38, ///< commercial  city buildings
			city_ind          = 39  ///< industrial  city buildings
		};


		enum flag_t : uint8 {
			FLAG_NULL        = 0,
			FLAG_NO_INFO     = 1 << 0, ///< do not show info window
			FLAG_NO_PIT      = 1 << 1, ///< do not show construction pit
			FLAG_NEED_GROUND = 1 << 2, ///< not read: every foundation draws its ground
			FLAG_HAS_CURSOR  = 1 << 3  ///< there is cursor/icon for this
		};
private:
	/**
	 * Old named constants, only used for compatibility to load very old paks.
	 * These will be converted in building_reader_t::register_obj to a valid btype.
	 */
	enum old_building_types_t {
			bahnhof           =  8,
			bushalt           =  9,
			ladebucht         = 10,
			binnenhafen       = 12,
			airport           = 13,
			monorailstop      = 14,
			bahnhof_geb       = 16,
			bushalt_geb       = 17,
			ladebucht_geb     = 18,
			hafen_geb         = 19,
			binnenhafen_geb   = 20,
			airport_geb       = 21,
			monorail_geb      = 22,
			wartehalle        = 30,
			mail              = 31,
			lagerhalle        = 32
		};

	building_desc_t::btype type;
	uint16 animation_time; // in ms
	uint32 extra_data;
		// extra data:
		// minimum population to build for city attractions,
		// waytype for depots
		// player level for headquarters
		// cluster number for city buildings (0 means no clustering)
	koord  size;
	flag_t flags;
	uint16 level;               // or passengers;
	uint8  layouts;             // 1 2, 4, 8  or 16
	uint8  enables;             // if it is a stop, what is enabled ...
	uint8  distribution_weight; // chance to build, special buildings, only other is weight factor


	/**
	 * Additional fields for separate capacity/maintenance
	 * If these are not specified in the .dat file, they are set to
	 * PRICE_MAGIC then calculated from the "level" in the old way.
	 */

	sint32 price;
	sint32 maintenance;
	uint16 capacity;

#define PRICE_MAGIC (2147483647)


	climate_bits allowed_climates;

	/**
	 * Whether this building can or must be built underground.
	 * Only relevant for stations (generic_stop).
	 * 0 = cannot be built underground
	 * 1 = can only be built underground
	 * 2 = can be built either underground or above ground.
	 */
	uint8 allow_underground;

	uint16 preservation_year_month;

	/// @see get_height_clearance
	uint8 height_clearance;

	bool is_type(building_desc_t::btype u) const {
		return type == u;
	}

	tool_t *builder;

	/// One flag per tile of layout 0, whether the building stands on it;
	/// NULL when it stands on all of them.
	uint8 *cells = NULL;

	/// Whether the tiles and free corners of each layout are those of
	/// layout 0 turned with the map (turn_layout).
	bool tiles_take_steps() const;

	/**
	 * The layout of a building in @p layout and facing @p facing
	 * (gebaeude_t::get_facing) after one 60° step of the map: the turned
	 * side, or for a through stop the turned axis.  A through stop keeps
	 * its platform ends and side; they are counted from its end towards S,
	 * SE or SW, so they swap when that end is SW and turns into NW.
	 */
	uint8 get_step_turned_layout(uint8 layout, ribi_t::ribi facing) const;

	/// Whether get_facing_layouts counts @p layout.
	bool offers_layout(uint8 layout) const;

public:
	~building_desc_t() { delete [] cells; }

	koord get_size(uint8 layout = 0) const {
		return (layout & 1) ? koord(size.y, size.x) : size;
	}

	// size of the building
	sint16 get_y(uint8 layout = 0) const {
		return (layout & 1) ? size.x: size.y;
	}

	sint16 get_x(uint8 layout = 0) const {
		return (layout & 1) ? size.y : size.x;
	}

	sint32 get_area() const { return size.x * size.y; }

	/// Number of tiles the building stands on, the same in every layout.
	sint32 get_tile_count() const { return (sint32)get_footprint(0).count(); }

	/// The side @p layout faces (ribi_t::layout_to_ribi), or the axis a
	/// through stop or depot lies on.  A layout the building lacks faces
	/// its own side all the same: adjust_layout() folds only its images.
	ribi_t::ribi get_facing(uint8 layout) const;

	/**
	 * The tiles of this building facing @p facing: those of layout 0, which
	 * are size.x wide towards SE and size.y deep towards S, turned with the
	 * map about the origin.  The images have their own numbering of the
	 * tiles (get_image_grid).
	 */
	footprint_t get_footprint_facing(ribi_t::ribi facing) const;

	footprint_t get_footprint(uint8 layout) const { return get_footprint_facing(get_facing(layout)); }

	/// The tiles as the pak numbers the images of @p layout, round the origin
	/// of this building facing @p facing: tile (x, y) of it shows
	/// get_tile(layout, x, y).  It counts from the northmost corner of the
	/// dims, whatever the facing.
	footprint_t get_image_grid(uint8 layout, ribi_t::ribi facing) const;

	footprint_t get_image_grid(uint8 layout) const { return get_image_grid(layout, get_facing(layout)); }

	/// The tile at offset @p d from the origin.
	const building_tile_desc_t *get_tile_at(uint8 layout, ribi_t::ribi facing, koord d) const;

	const building_tile_desc_t *get_tile_at(uint8 layout, koord d) const { return get_tile_at(layout, get_facing(layout), d); }

	/// Collects which tiles the building stands on from its tiles, and
	/// fails on a set the engine cannot place (hausbauer_t::register_desc)
	/// or free corners that do not turn with the map.
	void init_cells();

	/// The first of the layouts get_facing_layouts counts on each footprint
	/// into @p first; returns how many footprints: one per axis, or per side
	/// where a half turn changes more than the origin.
	/// Only for a building whose layout names its side (layout_is_side):
	/// those of a through building name two axes.
	uint8 get_footprint_layouts(uint8 first[6]) const;

	uint8 get_all_layouts() const { return layouts; }

	/**
	 * How many layouts a player is offered and the world picks from
	 * (hausbauer_t::random_layout, get_footprint_layouts): those whose tiles
	 * show the images of the layout they fold onto (adjust_layout) where
	 * those were drawn.  On one tile that is all six; on more, a side and
	 * its half turn.  A through building's layout names an axis: the first
	 * four, the rest of 8 and 16 are platform ends.
	 * Where faces_side(), these are sides, as a layout names them.
	 */
	uint8 get_facing_layouts() const;

	/// The @p i th of the layouts get_facing_layouts counts.
	uint8 get_facing_layout(uint8 i) const;

	uint32 get_extra() const { return extra_data; }

	/** Returns waytype used for finance stats (distinguishes between tram track and train track) */
	waytype_t get_finance_waytype() const;

	// no construction stage
	bool no_construction_pit() const { return (flags & FLAG_NO_PIT) != 0; }

	// do not open info for this
	bool no_info_window() const { return (flags & FLAG_NO_INFO) != 0; }

	// never replace this building for renovation (to create historic city centres)
	uint16 no_renovation_month() const { return preservation_year_month; }

	building_desc_t::btype get_type() const { return type; }

	bool is_townhall()      const { return is_type(townhall); }
	bool is_headquarters()   const { return is_type(headquarters); }
	bool is_attraction() const { return is_type(attraction_land) || is_type(attraction_city); }
	bool is_monument()      const { return is_type(monument); }
	bool is_factory()       const { return is_type(factory); }
	bool is_city_building() const { return is_type(city_res) || is_type(city_com) || is_type(city_ind); }
	bool is_transport_building() const { return type > headquarters  && type <= flat_dock; }
	bool is_depot() const { return is_type(depot); }

	/// A stop or depot with 4 or 6 layouts sits on a dead end and faces
	/// its exit: layouts 0..5 face S, SE, N, NW, NE, SW (ribi_t::layout_to_ribi),
	/// with NE and SW folded onto N and S where there are only 4.
	bool is_terminal() const { return layouts == 4  ||  layouts == 6; }
	/// Whether the building faces a side, as any but a through stop or depot
	/// does: those lie on an axis, both ways alike, which a building of
	/// several tiles with its origin at one of them does not.
	/// Tools name the side as a layout names it (ribi_t::layout_to_ribi),
	/// and get_side_layout() draws it.
	bool faces_side() const { return !is_transport_building()  ||  get_area() > 1  ||  is_terminal()  ||  type == dock  ||  type == flat_dock; }
	/// Whether the layout names that side:
	/// not for a dock with has_dock_layouts(), whose layouts name images.
	bool layout_is_side() const { return faces_side()  &&  !has_dock_layouts(); }
	/// A through stop with 8 or 16 layouts has images for the ends of a
	/// platform, picked by bits 1 and 2 of the layout.
	bool has_platform_ends() const { return layouts >= 8  &&  layouts != 9; }
	/// A through depot with 3 layouts or a through stop with 12 or 24 has
	/// them per hex axis: along the way from S, SE and SW lie layouts 0, 1, 2
	/// of the depot and 0, 4, 8 of the stop, plus its platform ends, plus
	/// 12 for a platform on the other side of the way.
	bool has_axis_layouts() const { return layouts == 3  ||  layouts == 12  ||  layouts == 24  ||  has_bend_layouts(); }
	/// A through stop with 9, 36 or 72 layouts can stand on a 60 degree bend,
	/// where the way crosses the tile off its centre, along the chord between
	/// two edges.  The chords follow the axes in the order of ribi_t::lines:
	/// layouts 3 to 8 of 9, or 12, 16, ... 32 of 36, plus the platform ends,
	/// plus 36 for the other side.
	bool has_bend_layouts() const { return layouts == 9  ||  layouts == 36  ||  layouts == 72; }
	/// A through stop with 16, 24 or 72 layouts has its platform on one side
	/// of the way, picked by get_platform_side().
	bool has_platform_sides() const { return layouts == 16  ||  layouts == 24  ||  layouts == 72; }
	/// A dock faces the water.  With 16 layouts its images are those of a
	/// through stop drawn for S, SE, N and NW water (get_side_layout), and
	/// its facing keeps the side they fold from.
	bool has_dock_layouts() const { return (type == dock  ||  type == flat_dock)  &&  layouts == 16; }

	bool is_connected_with_town() const;

	/// @returns headquarters level (or -1 if building is not headquarters)
	sint32 get_headquarters_level() const  { return (is_headquarters() ? get_extra() : -1) ; }

	/**
	* the level is used in many places: for price, for capacity, ...
	*/
	uint16 get_level() const { return level; }

	/**
	 * Mail generation level
	 */
	uint16 get_mail_level() const;

	// how often will this appear
	uint8 get_distribution_weight() const { return distribution_weight; }

	const building_tile_desc_t *get_tile(uint16 index) const {
		assert(index < layouts * size.x * size.y);
		return get_child<building_tile_desc_t>(index + 2);
	}

	/**
	 * The clearance this building needs above its ground, in height levels: the
	 * tallest of its tiles, over every layout.
	 *
	 * It is the whole building and not the single tile on purpose. A tile that
	 * draws nothing above the ground may still belong to a tower, and asking
	 * only the tile a way happens to cross lets the way through the low corner
	 * of a tall building. In pak128.german, 90 of the 128 multi-tile city
	 * buildings have a one-row tile beside a taller one.
	 */
	uint8 get_height_clearance() const { return height_clearance; }

	/// Derive get_height_clearance() from the tiles. @see building_tile_desc_t::calc_height_levels
	void calc_height_clearance();

	const building_tile_desc_t *get_tile(uint8 layout, sint16 x, sint16 y) const;

	/**
	 * Does any tile of this building draw above the ground storey?
	 * An elevated way cannot pass over such a building (see way_builder_t),
	 * so a replacement chosen for a spot that already has one overhead must
	 * not have an upper storey either.
	 */
	bool has_upper_storey() const {
		for(  uint16 i = 0;  i < layouts * size.x * size.y;  i++  ) {
			if(  get_tile(i)->has_upper_storey()  ) {
				return true;
			}
		}
		return false;
	}

	/**
	 * The layout a building that lacks the NE and SW faces shows for
	 * layout 4 (NE) or 5 (SW): N for NE and S for SW, the faces 60° away.
	 * Any other layout is returned as it is.
	 * Upstream's `layout - 4` (NE onto S, SW onto SE, where its layouts
	 * 4..7 were corner variants of 0..3) is 120° from the road and does not
	 * commute with the half turn of the map, which swaps NE with SW and S
	 * with N.  NE onto SE and SW onto NW would commute as well; N and S are
	 * what the legacy art heads for NE and SW on screen (pak N is
	 * upper-right, pak S is lower-left).
	 */
	static uint8 fold_ne_sw_layout(uint8 layout);

	uint8 adjust_layout(uint8 layout) const;

	/**
	 * The layout of this building in @p layout after @p steps 60° steps of
	 * the map (turn_layout).
	 */
	uint8 get_turned_layout(uint8 layout, uint8 steps) const;

	/// Faces this building in @p layout at @p origin the other way on the
	/// same tiles, or returns false if a half turn has others.
	bool turn_back_to_front(uint8 &layout, koord &origin) const;

	/// Turns @p layout and @p facing by @p steps 60° steps of the map.
	/// The origin stays the origin, and the offsets from it turn along.
	void turn_layout(uint8 &layout, ribi_t::ribi &facing, uint8 steps = 1) const;

	/// The line, both ends, on which a through building stands on a way with
	/// the edges @p way, or none if it can't: a bend needs has_bend_layouts().
	ribi_t::ribi get_through_line(ribi_t::ribi way) const;

	/// Layout of a through building on the line @p x (ribi_t::axis_to_layout,
	/// or with has_axis_layouts() the place of the axis or bend).
	uint8 get_through_layout(ribi_t::ribi x) const;

	/// The axis or bend of a through building's @p layout, both ends.
	ribi_t::ribi get_through_axis(uint8 layout) const;

	/// The layout of a building facing @p side (faces_side), with the open
	/// platform @p ends, by default a lone tile's: the side itself, but with
	/// has_dock_layouts() 15 - side for S and SE, 9 - side for N and NW,
	/// less the ends it lacks; NE and SW fold onto N and S.
	uint8 get_side_layout(ribi_t::ribi side, uint8 ends = 6) const;

	/// The end, 2 or 4, of the platform of a stop facing @p facing
	/// that lies across its @p edge, or 0 for none.
	/// A stop's platform runs along its way, 2 at the line's first end
	/// (ribi_t::lines).
	/// A dock's runs along the shore, which may leave it by either edge
	/// on each side of the water, 4 clockwise of it.
	uint8 get_platform_end(ribi_t::ribi facing, ribi_t::ribi edge) const;

	/// The open platform ends @p layout shows (get_platform_end),
	/// both for a lone tile.
	uint8 get_platform_ends(uint8 layout) const;

	/// @p layout showing the platform ends @p ends (2 and 4 as above).
	uint8 with_platform_ends(uint8 layout, uint8 ends) const;

	/// The side of the way a one-sided platform stands on, 0 or 1.  With 16
	/// layouts 0 is the far side on screen, 1 the near one; with 24 or 72, 0
	/// is left of the way looking from its platform end 2 and 1 right of it,
	/// so a half turn swaps them on an axis.  On a bend 0 is the side of the
	/// tile's centre and 1 the inside, a quarter of a tile wide.
	uint8 get_platform_side(uint8 layout) const;

	/// @p layout with its platform on @p side.
	uint8 with_platform_side(uint8 layout, uint8 side) const;

	/**
	* Skin: cursor (index 0) and icon (index 1)
	*/
	const skin_desc_t * get_cursor() const {
		return flags & FLAG_HAS_CURSOR ? get_optional_child<skin_desc_t>(2 + size.x * size.y * layouts) : 0;
	}

	// the right house for this area?
	bool is_allowed_climate( climate cl ) const { return ((1<<cl)&allowed_climates)!=0; }

	// the right house for this area?
	bool is_allowed_climate_bits( climate_bits cl ) const { return (cl&allowed_climates)!=0; }

	// needed by place_finder
	climate_bits get_allowed_climate_bits() const { return allowed_climates; }

	/**
	* @return station flags (only used for station buildings and oil rigs)
	*/
	uint8 get_enabled() const { return enables; }

	/**
	* @return time for doing one step
	*/
	uint16 get_animation_time() const { return animation_time; }

	/**
	* @see above for maintenance/price/capacity variable information
	*/
	sint32 get_maintenance(karte_t *world) const;
	sint32 get_price(karte_t *world) const;
	uint16 get_capacity() const { return capacity; }


	// default tool for building
	tool_t *get_builder() const {
		return builder;
	}
	void set_builder( tool_t *tool )  {
		builder = tool;
	}

	void calc_checksum(checksum_t *chk) const;

	bool can_be_built_underground() const { return allow_underground > 0; }
	bool can_be_built_aboveground() const { return allow_underground != 1; }

	uint32 get_clusters() const {
		// Only meaningful for res, com, ind
		return is_city_building() ? extra_data : 0;
	}
};

ENUM_BITSET(building_desc_t::flag_t)

#endif
