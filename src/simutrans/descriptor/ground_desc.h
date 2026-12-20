/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_GROUND_DESC_H
#define DESCRIPTOR_GROUND_DESC_H


#include "obj_base_desc.h"
#include "image_array.h"
#include "../simtypes.h"
#include "../dataobj/ribi.h"


class grund_t;
class karte_t;


/**
 * The draws that make the ground of a tile, in order:
 * each image drawn whole, or through an alpha cell where it has one.
 * `ground_desc_t::get_composite` is all of them drawn as one image.
 */
struct ground_layers_t
{
	struct layer_t {
		image_id src;       ///< IMG_EMPTY: `animated`
		image_id alpha;     ///< unused where alpha_flags is 0
		uint8 alpha_flags;  ///< ALPHA_RED etc., 0 to draw src whole
	};

	/// The base and the shore,
	/// and no more corner atoms than corners for each of
	/// the climate overlays, the water and the snow.
	static const uint8 MAX_LAYERS = 2 + 3*hex_corner_t::count;

	layer_t layer[MAX_LAYERS];
	uint8 count = 0;

	/// The one src that changes with wasser_t::stage, the water,
	/// kept out of the layers so that they stay the same through the stages.
	image_id animated = IMG_EMPTY;

	/// Leaves out a draw that draws nothing.
	void add(image_id src, image_id alpha = IMG_EMPTY, uint8 alpha_flags = 0, bool is_animated = false);
};


/**
 * Images of all possible surface tiles: slopes, climates, transitions, etc.
 *
 * Child nodes:
 *  0   Name
 *  1   Copyright
 *  2   Image-array
 */
class ground_desc_t : public obj_named_desc_t {
private:
	static karte_t *world;

	static image_id image_offset;

public:
	static uint16 water_animation_stages;
	static sint16 water_depth_levels;

	// only these textures need external access
	static const ground_desc_t *shore; // nicer shore graphics, optional
	static const ground_desc_t *fundament;  // man-made fundament cliff faces, keyed (wall, index)
	static const ground_desc_t *slopes;     // natural cliff faces, keyed (wall, index)
	static const ground_desc_t *fences;
	static const ground_desc_t *marker;
	static const ground_desc_t *borders;
	static const ground_desc_t *sidewalk; // city-road pavement, keyed by raw slope_t
	static const ground_desc_t *way_ground;  ///< per-(axis, slope) ground lightmap for tiles carrying a way; replaces the natural-ground lookup for those tiles. Optional.
	static const ground_desc_t *sea;     // different water depth
	static const ground_desc_t *outside;

	static char const* get_climate_name_from_bit(climate n);

	static bool double_grounds;

	// returns the pointer to an image structure
	const image_t *get_image_ptr(uint16 typ, uint16 stage=0) const
	{
		image_array_t const* const imgarray   = get_child<image_array_t>(2);
		image_list_t   const* const list = imgarray->get_list(typ);
		if(list && list->get_count() > 0) {
			image_t const* const image = imgarray->get_image(typ, stage);
			return image != NULL && image->get_id() != IMG_EMPTY ? image : NULL;
		}
		return NULL;
	}

	// image for all non-climate stuff like foundations ...
	image_id get_image(uint16 typ, uint16 stage=0) const
	{
		image_t const* const image = get_image_ptr(typ, stage);
		return image ? image->get_id() : IMG_EMPTY;
	}

	// image for all ground tiles
	static image_id get_ground_tile(grund_t *gr);

	static image_id get_water_tile(slope_t::type slope, int stage);
	static image_id get_climate_tile(climate cl, slope_t::type slope);
	static image_id get_snow_tile(slope_t::type slope);
	static image_id get_beach_tile(slope_t::type slope, uint8 corners);
	static image_id get_alpha_tile(slope_t::type slope, uint8 corners);
	/// The corners the snow overlay covers: the slope's high ones.
	static uint8 get_snow_corners(slope_t::type slope);

	/**
	 * Calls @p draw with each largest corner atom of @p corners:
	 * every edge with both its corners in the mask,
	 * and every corner with neither neighbour in it.
	 * ShoreTrans and SlopeTrans hold a cell per atom
	 * (`hex_synth.corner_atoms` in the pakset),
	 * 12 a slope where a cell per mask would take 63.
	 * Their alpha is all or nothing (`check_alpha_cell`), so where atoms overlap,
	 * drawing a pixel twice changes nothing.
	 */
	template<class F> static void for_each_corner_atom(uint8 corners, F draw)
	{
		const uint8 n = hex_corner_t::count;
		for(  uint8 ci = 0;  ci < n;  ci++  ) {
			const uint8 here = (uint8)(1u << ci);
			const uint8 next = (uint8)(1u << ((ci + 1) % n));
			const uint8 prev = (uint8)(1u << ((ci + n - 1) % n));
			if(  (corners & here)  &&  (corners & next)  ) {
				draw( (uint8)(here | next) );
			}
			if(  (corners & here)  &&  !(corners & (prev | next))  ) {
				draw( here );
			}
		}
	}

	/**
	 * @p layers drawn into one image, or IMG_EMPTY until there is one:
	 * an image missing here is made by the next `make_composites`,
	 * so the caller draws the layers themselves in the meantime.
	 * Display threads may call this at once.
	 *
	 * The animated image is not in it, or the water would take an image per stage:
	 * the composite is transparent where it shows,
	 * and the caller draws it whole beneath.
	 *
	 * A hex tile draws a transition per corner atom, each through the whole tile,
	 * where a square tile drew one alpha cell per overlay;
	 * drawing the composite is one plain draw instead of all of them.
	 */
	static image_id get_composite(const ground_layers_t &layers);

	/// Makes the composites asked for since the last call.
	/// Not while anything is drawn: registering an image moves the others.
	static void make_composites();

	static bool register_desc(const ground_desc_t *desc);

	static bool successfully_loaded();

	/**
	 * Generates ground texture images, transition maps, etc.
	 */
	static void init_ground_textures(karte_t *world);

	static image_id get_marker_image(slope_t::type slope_in, bool background)
	{
		// Keyed by normalised raw slope_t like the borders, with the
		// front half at stage 0 and the back half at stage 1.
		return marker->get_image(slope_t::lower_min_corner(slope_in), background ? 1 : 0);
	}

	/// Cliff-face sprite for back-wall @p wall (0 = NW edge,
	/// 1 = N edge, 2 = NE edge) with per-wall image @p index (0..10)
	/// under the encoding produced by `get_back_image_from_diff` in
	/// `grund.cc`: index 0 = no cliff, 1..8 = `(h1, h2)` for
	/// `h1, h2 ∈ {0, 1, 2}` with `index = h1 + 3*h2`, 9..10 = the
	/// middle slopes of double-height stacks.  @p artificial picks
	/// the fundament (man-made platform) palette; false picks the
	/// natural-cliff palette.  Pakset-owned: hex paksets ship the
	/// cliff faces in the legacy `Slopes` / `Basement` descriptors,
	/// rebaked under the hex `Image[<wall>][<index>]` layout.  Used
	/// by `display_boden` for back-walls between neighbours and by
	/// `display_border` for cliffs at the world edge (drawn as the
	/// back-wall of the phantom missing neighbour).
	static image_id get_back_wall_image(uint16 index, bool artificial, uint8 wall)
	{
		return (artificial ? fundament : slopes)->get_image(wall, index);
	}

	/// Multi-step extension cliff segment for back-wall @p wall.
	/// Draws a uniform vertical face one or two height-steps tall
	/// (chosen by @p two_step), used by `grund_t::display_boden` to
	/// stack cliff segments below the final cliff face when a
	/// neighbour is more than two steps higher.  Reuses the per-step
	/// back-wall atlas: index 4 = `(h1=1, h2=1)` is the single-step
	/// uniform cliff, index 8 = `(h1=2, h2=2)` is the double-step
	/// uniform cliff.
	static image_id get_back_wall_extension_image(uint8 wall, bool two_step, bool artificial)
	{
		return get_back_wall_image(two_step ? 8 : 4, artificial, wall);
	}

	/// Full-tile ground sprite for tiles carrying a way along @p axis
	/// (`hex_way_axis_t::NS`, `NE_SW`, `NW_SE`) on tile @p slope (raw
	/// `slope_t`, normalised via `slope_t::lower_min_corner` before
	/// lookup).  The central chord strip is at the way's chord
	/// height; the two off-axis corner triangles slant from the
	/// chord plane up/down to the slope's natural corner heights —
	/// reads as a *cut* when the corner rises above the chord, a
	/// *nasyp* (embankment) when it sinks below.
	///
	/// The pakset cells are Lambert lightmaps; `init_ground_textures`
	/// composes each populated `(axis, slope)` against every climate's
	/// `boden_texture` via `create_textured_tile`, and this accessor
	/// returns the composited image_id for the caller's @p cl — so
	/// the tile shows the same earth/grass texture as a normal ground
	/// tile, Lambert-shaded by face normal.  @p cl is the climate
	/// enum (water_climate..arctic_climate); the lookup picks the
	/// desert variant for `water_climate` (which can't carry a way
	/// anyway) so a misrouted call degrades to a visible sprite
	/// rather than IMG_EMPTY.
	///
	/// Returns IMG_EMPTY when the pakset ships no `WayGround`
	/// descriptor (pak64) or for `(axis, slope)` configurations the
	/// atlas omits — the caller falls back to the natural-ground
	/// `LightTexture` lookup.
	static image_id get_way_ground_image(uint8 axis, slope_t::type slope, climate cl);

	static image_id get_border_image(slope_t::type slope_in)
	{
		return borders->get_image(slope_t::lower_min_corner(slope_in));
	}

	/// City-road pavement under a `weg_t` whose `hat_gehweg()` is true,
	/// and the building footpath sprite via `gebaeude.cc` (slope=flat).
	/// `stage` is 0 = base, 1 = snow, 2 = transition; missing stages
	/// (or a missing descriptor — sidewalk is optional) return
	/// IMG_EMPTY and the caller falls back, see
	/// `boden_t::calc_image_internal`.
	static image_id get_sidewalk_image(slope_t::type slope_in, uint8 stage = 0)
	{
		return sidewalk ? sidewalk->get_image(slope_t::lower_min_corner(slope_in), stage)
		                : IMG_EMPTY;
	}
};

#endif
