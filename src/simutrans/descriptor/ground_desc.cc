/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include <stdio.h>
#include <vector>

#include "../simdebug.h"
#include "../world/simworld.h"
#include "../display/hex_proj.h"
#include "../display/simgraph.h"
#include "../simconst.h"
#include "spezial_obj_tpl.h"
#include "ground_desc.h"
#include "../dataobj/environment.h"
#include "../tpl/hashtable_tpl.h"
#include "../tpl/vector_tpl.h"
#include "../utils/simthread.h"

// Number of possible slope values under the 6-corner base-4 encoding.
// 4^6 = 4096.  Was 81 under square 4-corner base-3.
const int totalslopes = slope_t::max_slopes;


/****************************************************************************************************
* some functions for manipulations/blending images
* maybe they should be put in their own module, even though they are only used here ...
*/

#if COLOUR_DEPTH != 0
#define red_comp(pix)    (((pix)>>10)&0x001f)
#define green_comp(pix)   (((pix)>>5)&0x001f)
#define blue_comp(pix)         ((pix)&0x001f)
#endif


/* combines a texture and a lightmap
 * just weights all pixels by the lightmap
 * @param binary if true, then a binary decision is made: if lightmap is grey then take original pixel, if not set to black
 */
static image_t* create_textured_tile(const image_t* image_lightmap, const image_t* image_texture, bool binary = false)
{
	if(  image_lightmap == NULL  ) {
		image_t *image_dest = image_t::create_single_pixel();
		image_dest->register_image();
		return image_dest;
	}

	image_t *image_dest = image_lightmap->copy_rotate(0);
#if COLOUR_DEPTH != 0
	STORED_PIXVAL* dest = image_dest->get_data();

	STORED_PIXVAL const* const texture = image_texture->get_data();
	sint16        const x_y     = image_texture->get_pic()->w;
	// now mix the images
	for (int j = 0; j < image_dest->get_pic()->h; j++) {
		sint32 x = *dest++;
		assert(x >= 0);
		const sint32 offset = (image_dest->get_pic()->y + j - image_texture->get_pic()->y) * (x_y + 3) + 2; // position of the pixel in a rectangular map
		do
		{
			sint16 runlen = *dest++;
			assert(runlen >= 0);
			for(int i=0; i<runlen; i++) {
				if (!binary) {
					assert(offset+x>0);
					image_t::RGBA mix_rgba = image_texture->get_rgba(texture[offset+x]);
					image_t::RGBA rgba = image_dest->get_rgba(*dest);

					uint16 rc = (rgba.r * (uint16)mix_rgba.r) / 128u;
					rgba.r = (rc > 255) ? 255 : rc;
					uint16 gc = (rgba.g * (uint16)mix_rgba.g) / 128u;
					rgba.g = (gc > 255) ? 255 : gc;
					uint16 bc = (rgba.b * (uint16)mix_rgba.b) / 128u;
					rgba.b = (bc > 255) ? 255 : bc;
					rgba.a = 0;	// ignore alpha for light blending

					// always an ordinary RGB555 colour: a mixed colour that happens to equal
					// a player or light colour must not become one
					*dest++ = ((rgba.r & 0xF8) << 7) | ((rgba.g & 0xF8) << 2) | (rgba.b >> 3);
				}
				else {
					*dest++ = texture[offset + x];
				}
				x ++;
			}
			x += *dest;
		} while(  (*dest++)!=0 );
	}
	assert(dest - image_dest->get_data() == (ptrdiff_t)image_dest->get_pic()->len);
#else
	(void)image_texture;
	(void)binary;
#endif
	image_dest->register_image();
	return image_dest;
}


// copy ref texture, copy pixels from image into new texture
static image_t* create_texture_from_tile(const image_t* image, const image_t* ref)
{
	// without a backend the pixels were dropped at load, only the size is left
	if(  COLOUR_DEPTH == 0  ||  image == NULL  ||  image->get_pic()->w < 2  ) {
		image_t *image_dest = image_t::create_single_pixel();
		return image_dest;
	}
#if COLOUR_DEPTH != 0
	// assumes ref is texture image with no clear runs, full rows.
	image_t *image_dest = image_t::copy_image(*ref);
	STORED_PIXVAL *const sp2 = image_dest->get_data();

	assert(ref->w == ref->y + ref->h  &&  ref->x == 0);

	const sint32 ref_w = ref->w;
	const sint32 height= image->get_pic()->h;

	// decode image and put it into dest
	const STORED_PIXVAL* sp = image->get_data();

	for(int y = 0;  y < height;  y++  ) {

		int x = image->x;
		uint16 runlen = *sp++;

		do {
			// we start with a clear run
			x += runlen;

			// now get colored pixels
			runlen = (*sp++);

			for(uint16 i=0; i<runlen; i++) {
				STORED_PIXVAL p = *sp++;

				// The flat sea as the map draws it: image on every hex whose
				// centre is closer than W (4 units) to its own, back to front,
				// so a sloped tile cut from it meets the flat tiles around it.
				// ref fills where image leaves holes.
				hex_for_each_in_rows( -3, 3, -3, 3, [&]( koord d ) {
					const sint32 xx = x + hex_screen_dx(d.x, ref_w);
					const sint32 yy = y + image->y + hex_screen_dy(d.x, d.y, ref_w);
					if(  0 <= xx  &&  xx < ref_w  &&  ref->y <= yy  &&  yy < ref_w  ) {
						size_t const index = (ref_w + 3) * (yy - ref->y) + xx + 2;
						assert(index < image_dest->len);
						sp2[index] = p;
					}
				} );

				x++;
			}
		} while(  (runlen = *sp++)  );
	}
	// image_dest not registered
	return image_dest;
#else
	(void)ref;
#endif
}

/****************************************************************************************************
* the real textures are registered/calculated below
*/

karte_t *ground_desc_t::world = NULL;


// since we only use valid slope (to gain some more image slots) we use this lookup table
// 255 slopes are invalid
/* for double slope it should look like this, and for single slope like above
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
	16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
	32, 33, 34, 35, 36, 37, 38, 39, 255, 255, 40, 255, 255, 41, 42, 43,
	44, 255, 255, 45, 255, 255, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55,
	56, 57, 58, 255, 255, 59, 255, 255, 60, 61, 62, 63, 255, 255, 64, 255, 255
*/
uint16 doubleslope_to_imgnr[totalslopes];


// how many animation stages we got for waves
uint16 ground_desc_t::water_animation_stages = 1;
sint16 ground_desc_t::water_depth_levels = 0;

// are double_grounds available in this pakset ?
bool ground_desc_t::double_grounds = true;

static const ground_desc_t* boden_texture            = NULL;
static const ground_desc_t* hex_light_map            = NULL;
static const ground_desc_t* transition_water_texture = NULL;
static const ground_desc_t* transition_slope_texture = NULL;
const ground_desc_t *ground_desc_t::shore = NULL;
const ground_desc_t *ground_desc_t::fundament = NULL;
const ground_desc_t *ground_desc_t::slopes = NULL;
const ground_desc_t *ground_desc_t::fences = NULL;
const ground_desc_t *ground_desc_t::marker = NULL;
const ground_desc_t *ground_desc_t::borders = NULL;
const ground_desc_t *ground_desc_t::sidewalk = NULL;
const ground_desc_t *ground_desc_t::way_ground = NULL;
const ground_desc_t *ground_desc_t::sea = NULL;
const ground_desc_t *ground_desc_t::outside = NULL;

// Optional descriptors come first; `successfully_loaded` skips them
// via `grounds + N_OPTIONAL_GROUNDS`.  Sidewalk is optional so legacy
// paksets without an `Obj=ground Sidewalk` block (their old
// `Obj=misc Sidewalk` is silently shelved) keep loading; sidewalks
// just don't render under city-road tiles in that case — see the
// NULL guard in `get_sidewalk_image`.  WayGround is optional so
// pak64 (which ships no way-bearing ground atlas) keeps loading;
// `get_way_ground_image` then returns IMG_EMPTY and ways render on
// the unmodified natural-ground tile.
static const int N_OPTIONAL_GROUNDS = 3;
static special_obj_tpl<ground_desc_t> const grounds[] = {
	{ &ground_desc_t::shore,           "Shore"          },
	{ &ground_desc_t::sidewalk,        "Sidewalk"       },
	{ &ground_desc_t::way_ground,      "WayGround"      },
	{ &boden_texture,            "ClimateTexture" },
	{ &hex_light_map,            "LightTexture"   },
	{ &transition_water_texture, "ShoreTrans"     },
	{ &transition_slope_texture, "SlopeTrans"     },
	{ &ground_desc_t::fundament, "Basement"       },
	{ &ground_desc_t::slopes,    "Slopes"         },
	{ &ground_desc_t::fences,    "Fence"          },
	{ &ground_desc_t::marker,    "Marker"         },
	{ &ground_desc_t::borders,   "Borders"        },
	{ &ground_desc_t::sea,       "Water"          },
	{ &ground_desc_t::outside,   "Outside"        },
	{ NULL, NULL }
};

// the water and seven climates
static const char* const climate_names[MAX_CLIMATES] =
{
	"sea", "desert", "tropic", "mediterran", "temperate", "tundra", "rocky", "arctic"
};

// from this number on there will be all ground images
// i.e. 15 times slopes + 7
image_id ground_desc_t::image_offset = IMG_EMPTY;
static const uint8 number_of_climates = 7;
static slist_tpl<image_t *> ground_image_list;


void ground_layers_t::add(image_id src, image_id alpha, uint8 alpha_flags, bool is_animated)
{
	if(  src == IMG_EMPTY  ||  (alpha_flags  &&  alpha == IMG_EMPTY)  ) {
		return;
	}
	if(  count == MAX_LAYERS  ) {
		dbg->fatal( "ground_layers_t::add", "more than %d layers", MAX_LAYERS );
	}
	if(  is_animated  ) {
		assert( animated == IMG_EMPTY  ||  animated == src );
		animated = src;
		src = IMG_EMPTY;
	}
	layer[count++] = layer_t{ src, alpha_flags ? alpha : IMG_EMPTY, alpha_flags };
}


#if COLOUR_DEPTH != 0
struct ground_layers_hash_t
{
	typedef sint64 diff_type;

	static uint32 hash(const ground_layers_t &key)
	{
		uint32 h = 2166136261u;
		for(  uint8 i = 0;  i < key.count;  i++  ) {
			h = (h ^ key.layer[i].src) * 16777619u;
			h = (h ^ key.layer[i].alpha) * 16777619u;
			h = (h ^ key.layer[i].alpha_flags) * 16777619u;
		}
		return h;
	}

	static diff_type comp(const ground_layers_t &a, const ground_layers_t &b)
	{
		if(  a.count != b.count  ) {
			return (diff_type)a.count - b.count;
		}
		for(  uint8 i = 0;  i < a.count;  i++  ) {
			const ground_layers_t::layer_t &la = a.layer[i], &lb = b.layer[i];
			if(  la.src != lb.src  ) {
				return (diff_type)la.src - lb.src;
			}
			if(  la.alpha != lb.alpha  ) {
				return (diff_type)la.alpha - lb.alpha;
			}
			if(  la.alpha_flags != lb.alpha_flags  ) {
				return (diff_type)la.alpha_flags - lb.alpha_flags;
			}
		}
		return 0;
	}
};

/// IMG_EMPTY for layers that cannot be one image
static hashtable_tpl<ground_layers_t, image_id, ground_layers_hash_t> composites;
static vector_tpl<ground_layers_t> composites_asked;
#ifdef MULTI_THREAD
static pthread_mutex_t composites_asked_mutex = PTHREAD_MUTEX_INITIALIZER;
#endif


/// The channels of an alpha cell that @p alpha_flags reads, as simgraph16's get_alpha_mask.
static STORED_PIXVAL alpha_mask(uint8 alpha_flags)
{
	return ((alpha_flags & ALPHA_RED) ? 0x7c00 : 0) | ((alpha_flags & ALPHA_GREEN) ? 0x03e0 : 0) | ((alpha_flags & ALPHA_BLUE) ? 0x001f : 0);
}


/**
 * @p layers drawn as `grund_t::display_boden` draws them, into one image_t,
 * transparent where the animated image shows;
 * NULL if a layer has partly transparent pixels,
 * which an image drawn over others cannot hold.
 * The alpha cells are all or nothing (`check_alpha_cell`),
 * so a layer copies its pixels where its cell has any of the channels it reads.
 */
static image_t *compose(const ground_layers_t &layers)
{
	// A layer's pixels and where they are: its src, or for the animated image its alpha cell,
	// which the screen walks in step with the src it cuts, so they share their shape.
	scr_rect rect[ground_layers_t::MAX_LAYERS];
	const STORED_PIXVAL *shape[ground_layers_t::MAX_LAYERS];
	const STORED_PIXVAL *alpha[ground_layers_t::MAX_LAYERS];
	scr_coord_val x0 = 0, y0 = 0, x1 = 0, y1 = 0;
	for(  uint8 i = 0;  i < layers.count;  i++  ) {
		const ground_layers_t::layer_t &l = layers.layer[i];
		const image_id shape_id = l.src != IMG_EMPTY ? l.src : l.alpha;
		rect[i] = gfx->get_base_image_offset( shape_id );
		shape[i] = gfx->get_base_image_data( shape_id );
		alpha[i] = l.alpha_flags ? gfx->get_base_image_data( l.alpha ) : NULL;
		if(  shape[i] == NULL  ||  (l.alpha_flags  &&  alpha[i] == NULL)  ) {
			return NULL;
		}
		if(  i == 0  ) {
			x0 = rect[i].x;  y0 = rect[i].y;
			x1 = rect[i].get_right();  y1 = rect[i].get_bottom();
		}
		else {
			x0 = min( x0, rect[i].x );  y0 = min( y0, rect[i].y );
			x1 = max( x1, rect[i].get_right() );  y1 = max( y1, rect[i].get_bottom() );
		}
	}
	const scr_coord_val w = x1 - x0, h = y1 - y0;
	if(  w <= 0  ||  h <= 0  ) {
		return NULL;
	}

	std::vector<STORED_PIXVAL> pix( w*h );
	std::vector<bool> set( w*h );

	for(  uint8 i = 0;  i < layers.count;  i++  ) {
		const ground_layers_t::layer_t &l = layers.layer[i];
		const STORED_PIXVAL mask = alpha_mask( l.alpha_flags );
		const STORED_PIXVAL *sp = shape[i];
		for(  scr_coord_val row = 0;  row < rect[i].h;  row++  ) {
			const sint32 line = (rect[i].y + row - y0) * w;
			scr_coord_val x = rect[i].x - x0;
			uint16 runlen = *sp++;
			do {
				x += runlen & ~TRANSPARENT_RUN;
				runlen = *sp++;
				if(  runlen & TRANSPARENT_RUN  ) {
					return NULL;
				}
				for(  uint16 k = 0;  k < runlen;  k++  ) {
					if(  l.alpha_flags  &&  !(alpha[i][sp - shape[i] + k] & mask)  ) {
						continue;
					}
					const sint32 p = line + x + k;
					pix[p] = sp[k];
					set[p] = l.src != IMG_EMPTY;  // or the animated image shows
				}
				sp += runlen;
				x += runlen;
			} while(  (runlen = *sp++)  );
		}
	}

	// encode as makeobj does: per row (clear run, coloured run, pixels)... 0,
	// the first pair always there, a trailing clear run left out
	std::vector<STORED_PIXVAL> out;
	for(  scr_coord_val row = 0;  row < h;  row++  ) {
		const sint32 line = row * w;
		scr_coord_val x = 0;
		bool first = true;
		while(  x < w  ) {
			const scr_coord_val clear_start = x;
			while(  x < w  &&  !set[line + x]  ) {
				x++;
			}
			const scr_coord_val start = x;
			while(  x < w  &&  set[line + x]  ) {
				x++;
			}
			if(  x == start  &&  !first  ) {
				break;
			}
			out.push_back( (STORED_PIXVAL)(start - clear_start) );
			out.push_back( (STORED_PIXVAL)(x - start) );
			for(  scr_coord_val k = start;  k < x;  k++  ) {
				out.push_back( pix[line + k] );
			}
			first = false;
		}
		out.push_back( 0 );
	}

	image_t *image = new image_t( out.size() );
	image->x = x0;
	image->y = y0;
	image->w = w;
	image->h = h;
	image->zoomable = 1;
	memcpy( image->data, out.data(), out.size() * sizeof(STORED_PIXVAL) );
	return image;
}
#endif


image_id ground_desc_t::get_composite(const ground_layers_t &layers)
{
	if(  layers.count == 1  &&  !layers.layer[0].alpha_flags  &&  layers.animated == IMG_EMPTY  ) {
		return layers.layer[0].src;
	}
#if COLOUR_DEPTH != 0
	if(  const image_id *composite = composites.access( layers )  ) {
		return *composite;
	}
#ifdef MULTI_THREAD
	pthread_mutex_lock( &composites_asked_mutex );
#endif
	composites_asked.append( layers );
#ifdef MULTI_THREAD
	pthread_mutex_unlock( &composites_asked_mutex );
#endif
#endif
	return IMG_EMPTY;
}


void ground_desc_t::make_composites()
{
#if COLOUR_DEPTH != 0
	for(  ground_layers_t const& layers : composites_asked  ) {
		if(  composites.access( layers )  ) {
			continue;  // asked for twice
		}
		image_id id = IMG_EMPTY;
		if(  image_t *image = compose( layers )  ) {
			image->register_image();
			ground_image_list.append( image );
			id = image->get_id();
		}
		composites.put( layers, id );
	}
	composites_asked.clear();
#endif
}


static image_id climate_image[32], water_image;

// Way-ground composited atlas.  `way_ground` ships as Lambert
// lightmaps (per-face grey in RGB, coverage in alpha) keyed by
// `(axis, slope)`; at startup we compose each populated cell
// against every climate texture via `create_textured_tile`, so the
// way-bearing ground tile reads as the local biome's earth.  Lookup
// mirrors the natural-ground pattern: `way_ground_image_base[axis]
// [climate_nr]` is the base image_id of the contiguous (slope-
// ordered) run, `way_ground_slope_to_imgnr[axis][slope]` is the
// per-slope offset within that run, or `WAY_GROUND_NO_SLOPE` for
// absent cells.  The slope→offset map is shared across climates
// because every climate registers the same set of slopes in the
// same canonical order.
static const int N_WAY_GROUND_AXES = 3; // 0=NS, 1=NE_SW, 2=NW_SE
static const uint16 WAY_GROUND_NO_SLOPE = 0xFFFFu;
static uint16 way_ground_slope_to_imgnr[N_WAY_GROUND_AXES][totalslopes];
static image_id way_ground_image_base[N_WAY_GROUND_AXES][number_of_climates];


/*
 *      called every time an object is read
 *      the object will be assigned according to its name
 */
bool ground_desc_t::register_desc(const ground_desc_t *desc)
{
	if(strcmp("Outside", desc->get_name())==0) {
		image_t const* const image = desc->get_child<image_array_t>(2)->get_image(0,0);
		if(  !hex_lattice_fits_raster(image->get_pic()->w)  ) {
			dbg->fatal("ground_desc_t::register_desc()", "raster width %i is not a multiple of 4", image->get_pic()->w);
		}
		dbg->message("ground_desc_t::register_desc()", "setting raster width to %i", image->get_pic()->w);
		gfx->set_base_raster_width(image->get_pic()->w);
	}
	// find out water animation stages
	if(strcmp("Water", desc->get_name())==0) {
		water_animation_stages = 0;
		while(  desc->get_image(0, water_animation_stages)!=IMG_EMPTY  ) {
			DBG_MESSAGE( "water", "image(0,%i)=%u", water_animation_stages, desc->get_image(0, water_animation_stages) );
			water_animation_stages ++;
		}
		// then ignore all ms settings
		if(water_animation_stages==1) {
			env_t::water_animation = 0;
		}
		water_depth_levels = desc->get_child<image_array_t>(2)->get_count()-2;
		if(water_depth_levels<=0) {
			water_depth_levels = 0;
		}
	}
	return ::register_desc(grounds, desc);
}


/*
 * called after loading; usually checks for completeness
 * however, we have to calculate all textures
 * and put them into images
 */
bool ground_desc_t::successfully_loaded()
{
	DBG_MESSAGE("ground_desc_t::successfully_loaded()","boden");
	return ::successfully_loaded(grounds + N_OPTIONAL_GROUNDS);
}


/* returns the untranslated name of the matching climate
 */
char const* ground_desc_t::get_climate_name_from_bit(climate n)
{
	return n<MAX_CLIMATES ? climate_names[n] : NULL;
}


#if COLOUR_DEPTH != 0
static void check_alpha_cell(const ground_desc_t *alpha, const char *name, int dslope, uint8 corners, const image_t *lightmap)
{
	const image_t* const cell = alpha->get_image_ptr( (uint16)dslope, corners );
	if(  cell == NULL  ) {
		dbg->fatal( "ground_desc_t::init_ground_textures", "%s has no cell [%d][%d]", name, dslope, corners );
	}
	if(  cell->w != lightmap->w  ||  cell->h != lightmap->h
	  ||  cell->x != lightmap->x  ||  cell->y != lightmap->y
	  ||  cell->len != lightmap->len  ) {
		dbg->fatal( "ground_desc_t::init_ground_textures",
			"%s[%d][%d] shape (x=%d y=%d w=%d h=%d len=%lu) "
			"differs from LightTexture[%d] (x=%d y=%d w=%d h=%d len=%lu)",
			name, dslope, corners,
			cell->x, cell->y, cell->w, cell->h, (unsigned long)cell->len,
			dslope,
			lightmap->x, lightmap->y, lightmap->w, lightmap->h, (unsigned long)lightmap->len );
	}
	// all or nothing: `for_each_corner_atom` draws overlapping atoms, and a composite copies
	const STORED_PIXVAL *sp = cell->data;
	for(  scr_coord_val row = 0;  row < cell->h;  row++  ) {
		uint16 runlen = *sp++;
		do {
			runlen = *sp++ & ~TRANSPARENT_RUN;
			for(  uint16 k = 0;  k < runlen;  k++  ) {
				const STORED_PIXVAL v = sp[k];
				const STORED_PIXVAL full = (red_comp(v) ? 0x7c00 : 0) | (green_comp(v) ? 0x03e0 : 0) | (blue_comp(v) ? 0x001f : 0);
				if(  v != full  ) {
					dbg->fatal( "ground_desc_t::init_ground_textures",
						"%s[%d][%d] has the alpha %04x, not all or nothing", name, dslope, corners, v );
				}
			}
			sp += runlen;
		} while(  (runlen = *sp++)  );
	}
}
#endif


void ground_desc_t::init_ground_textures(karte_t *world)
{
	ground_desc_t::world = world;

	DBG_DEBUG("ground_desc_t::init_ground_textures()", "Calculating ground textures ...");

	// free old ones
	if(image_offset!=IMG_EMPTY) {
		gfx->free_all_images_above(image_offset);
	}
#if COLOUR_DEPTH != 0
	while (!ground_image_list.empty()) {
		delete ground_image_list.remove_first();
	}
	// their images were among those just freed
	composites.clear();
	composites_asked.clear();
#endif

	// not the wrong tile size?
	assert(boden_texture->get_image_ptr(0)->get_pic()->w == ground_desc_t::outside->get_image_ptr(0)->get_pic()->w);
	const ground_desc_t* const ground_light_map = hex_light_map;

	// `doubleslope_to_imgnr`: the slope's index among the generated
	// water, climate and snow tiles
	doubleslope_to_imgnr[0] = 0;
	for(  int slope = 1, slopeimgnr=1;  slope < totalslopes;  slope++  ) {
		doubleslope_to_imgnr[slope] = 255;

		if(  slope != slope_t::all_up_two  &&  slope_t::is_all_up(slope)  ) {
			// no need to initialize unneeded slopes — all_up_two is
			// kept as a special case (bridgehead / flat-top).
			continue;
		}

		if(  ground_light_map->get_image_ptr((uint16)slope) == NULL  ) {
			// Sparse hex paksets intentionally leave absent slopes as
			// empty slots.  Missing display-time slopes trip in the
			// lookup helpers below rather than falling back to square
			// lightmaps.
			continue;
		}

		doubleslope_to_imgnr[slope] = slopeimgnr++;
	}

#if COLOUR_DEPTH == 0
	// no textures to generate, but get_climate_tile and friends still read
	// doubleslope_to_imgnr at runtime, so it is set up above this return
	return;
#else
	image_t *final_tile = NULL;

	// from here on the images are generated by us => deletion also by us then
	image_offset = gfx->get_image_count();
	DBG_MESSAGE("ground_desc_t::init_ground_textures()","image_offset=%d", image_offset );

	// water images for water and overlay
	water_image = image_offset;

	image_t **water_stage_texture = new image_t*[water_animation_stages];
	for(uint16 stage = 0; stage < water_animation_stages; stage++) {
		water_stage_texture[stage] = create_texture_from_tile(sea->get_image_ptr(0 /*depth*/, stage), boden_texture->get_image_ptr(water_climate));
	}
	for(  int dslope = 0;  dslope < totalslopes - 1;  dslope++  ) {
		for(uint16 stage = 0; stage < water_animation_stages; stage++) {
			if(  doubleslope_to_imgnr[dslope] != 255  ) {
				final_tile = create_textured_tile( ground_light_map->get_image_ptr( dslope ), water_stage_texture[stage], true);
				ground_image_list.append( final_tile );
			}
		}
	}
	for(uint16 stage = 0; stage < water_animation_stages; stage++) {
		delete water_stage_texture[stage];
	}
	delete [] water_stage_texture;

	// now the other transitions
	for(  int i=0;  i < number_of_climates;  i++  ) {
		// normal tile (no transition, not snow)
		climate_image[i] = gfx->get_image_count();
		for(  int dslope = 0;  dslope < totalslopes - 1;  dslope++  ) {
			if(  doubleslope_to_imgnr[dslope] != 255  ) {
				final_tile = create_textured_tile( ground_light_map->get_image_ptr( dslope ), boden_texture->get_image_ptr( i+1 ) );
				ground_image_list.append( final_tile );
			}
		}
	}
	// finally full snow
	climate_image[number_of_climates] = final_tile->get_id() + 1;
	for(  int dslope = 0;  dslope < totalslopes - 1;  dslope++  ) {
		if(  doubleslope_to_imgnr[dslope] != 255  ) {
			final_tile = create_textured_tile( ground_light_map->get_image_ptr( dslope ), boden_texture->get_image_ptr( arctic_climate ) );
			ground_image_list.append( final_tile );
		}
	}

	// Every atom any mask is drawn as, shaped as its `LightTexture`
	// cell: `draw_alpha` walks the alpha cell and the source tile in
	// lockstep.
	for(  int dslope = 0;  dslope < totalslopes - 1;  dslope++  ) {
		const image_t* const lightmap = ground_light_map->get_image_ptr( dslope );
		if(  lightmap == NULL  ) {
			continue;
		}
		for(  uint8 corners = 1;  corners < (1u << hex_corner_t::count);  corners++  ) {
			for_each_corner_atom( corners, [&]( uint8 atom ) {
				check_alpha_cell( transition_water_texture, "ShoreTrans", dslope, atom, lightmap );
				check_alpha_cell( transition_slope_texture, "SlopeTrans", dslope, atom, lightmap );
			} );
		}
	}

	for(  int slope = 1;  slope < totalslopes;  slope++  ) {
		if(  doubleslope_to_imgnr[slope] != 255  ) {
			continue;
		}

		slope_t::type hex_slope = (slope_t::type)slope;
		if(  slope <= LEGACY_SLOPE4_MAX  ) {
			hex_slope = slope_from_legacy_slope4_table((sint16)slope);
		}
		hex_slope = slope_t::lower_min_corner(hex_slope);
		if(  hex_slope >= 0
		  &&  hex_slope < totalslopes
		  &&  hex_slope != slope
		  &&  doubleslope_to_imgnr[hex_slope] != 255  ) {
			doubleslope_to_imgnr[slope] = doubleslope_to_imgnr[hex_slope];
		}
	}

	// Way-ground lightmaps × climate texture.  The descriptor is
	// optional (pak64 ships none); skipping leaves every
	// `way_ground_image_base` slot at IMG_EMPTY and every per-slope
	// slot at `WAY_GROUND_NO_SLOPE`, which `get_way_ground_image`
	// returns as IMG_EMPTY (caller falls back to the natural-ground
	// tile).  For each axis we fill the slope→offset table once,
	// then register one contiguous run per climate against that
	// climate's `boden_texture` — same shape as the climate_image
	// loop just above.
	for(int axis = 0; axis < N_WAY_GROUND_AXES; axis++) {
		for(int cl_nr = 0; cl_nr < number_of_climates; cl_nr++) {
			way_ground_image_base[axis][cl_nr] = IMG_EMPTY;
		}
		for(int slope = 0; slope < totalslopes; slope++) {
			way_ground_slope_to_imgnr[axis][slope] = WAY_GROUND_NO_SLOPE;
		}
	}
	if(  ground_desc_t::way_ground  ) {
		const ground_desc_t* const desc = ground_desc_t::way_ground;
		for(int axis = 0; axis < N_WAY_GROUND_AXES; axis++) {
			uint16 idx = 0;
			for(int slope = 0; slope < totalslopes; slope++) {
				if(desc->get_image_ptr((uint16)axis, (uint16)slope)) {
					way_ground_slope_to_imgnr[axis][slope] = idx++;
				}
			}
			for(int cl_nr = 0; cl_nr < number_of_climates; cl_nr++) {
				way_ground_image_base[axis][cl_nr] = gfx->get_image_count();
				const image_t* const climate_texture = boden_texture->get_image_ptr(cl_nr + 1);
				for(int slope = 0; slope < totalslopes; slope++) {
					const image_t* const lightmap = desc->get_image_ptr((uint16)axis, (uint16)slope);
					if(!lightmap) {
						continue;
					}
					image_t* composed = create_textured_tile(lightmap, climate_texture);
					ground_image_list.append(composed);
				}
			}
		}
	}

	//dbg->message("ground_desc_t::calc_water_level()", "Last image nr %u", final_tile->get_pic()->imageid);
	DBG_DEBUG("ground_desc_t::init_ground_textures()", "Init ground textures successful");
#endif
}


image_id ground_desc_t::get_way_ground_image(uint8 axis, slope_t::type slope, climate cl)
{
	slope = slope_t::lower_min_corner(slope);
	if(  slope < 0  ||  slope >= totalslopes  ||  axis >= N_WAY_GROUND_AXES  ) {
		return IMG_EMPTY;
	}
	const uint16 idx = way_ground_slope_to_imgnr[axis][slope];
	if(  idx == WAY_GROUND_NO_SLOPE  ) {
		return IMG_EMPTY;
	}
	// Map climate enum (water=0, desert=1, …, arctic=7) to climate_nr
	// (desert=0, …, arctic=6) the same way `get_climate_tile` does.
	// Water can't carry a way, but clamp defensively so a misrouted
	// lookup degrades to the desert texture rather than indexing OOB.
	const int cl_nr = (cl <= 0) ? 0 : (cl - 1);
	if(  cl_nr >= number_of_climates  ) {
		return IMG_EMPTY;
	}
	return way_ground_image_base[axis][cl_nr] + idx;
}


/* returns a ground image for all ground tiles
 * current is the current climate
 * transition is true, if the next level is another climate
 * snow is true, if above slowline
 *
 * Since not all of the climates are used in their numerical order, we use a
 * private (static table "height_to_texture_climate" for lookup)
 */
// Ground lookup.  LightTexture owns ground imagery; missing slots
// resolve to IMG_EMPTY so paksets that don't ship a hex-aware
// LightTexture (e.g. stock pak64) still boot and render the slopes
// they do cover.
static image_id pick_ground_image(slope_t::type slope, sint16 climate_nr)
{
	if(  slope < 0  ||  slope >= totalslopes  ||  doubleslope_to_imgnr[slope] == 255  ) {
		return IMG_EMPTY;
	}
	return climate_image[climate_nr] + doubleslope_to_imgnr[slope];
}


static void require_normalized_ground_slope(slope_t::type slope, const char *caller)
{
	const uint8 h = slope_t::min_corner_height(slope);
	if(  h != 0  ) {
		dbg->fatal(caller, "non-normalized ground slope %d has common corner height %u", slope, h);
	}
}


image_id ground_desc_t::get_ground_tile(grund_t *gr)
{
	slope_t::type slope = gr->get_shown_slope();
	require_normalized_ground_slope(slope, "ground_desc_t::get_ground_tile");
	sint16 height = gr->get_hoehe();
	koord k = gr->get_pos().get_2d();
	const sint16 tile_h = height - world->get_water_hgt(k);
	if(  tile_h < 0  ||  (tile_h == 0  &&  slope == slope_t::flat)  ) {
		// deep water
		image_array_t const* const list = sea->get_child<image_array_t>(2);
		int nr = min( -tile_h, list->get_count() - 2 );
		return list->get_image( nr, 0 )->get_id();
	}
	const bool snow = height >= world->get_snowline();
	const sint16 climate_nr = snow ? number_of_climates : (world->get_climate(k) > 1 ? world->get_climate(k) - 1 : 0);
	return pick_ground_image(slope, climate_nr);
}


image_id ground_desc_t::get_water_tile(slope_t::type slope, int stage)
{
	require_normalized_ground_slope(slope, "ground_desc_t::get_water_tile");
	if(  slope < 0  ||  slope >= totalslopes  ||  doubleslope_to_imgnr[slope] == 255  ) {
		return IMG_EMPTY;
	}
	return water_image + stage + water_animation_stages*doubleslope_to_imgnr[slope];
}


image_id ground_desc_t::get_climate_tile(climate cl, slope_t::type slope)
{
	require_normalized_ground_slope(slope, "ground_desc_t::get_climate_tile");
	return pick_ground_image(slope, cl <= 0 ? 0 : cl - 1);
}


image_id ground_desc_t::get_snow_tile(slope_t::type slope)
{
	require_normalized_ground_slope(slope, "ground_desc_t::get_snow_tile");
	return pick_ground_image(slope, number_of_climates);
}


image_id ground_desc_t::get_beach_tile(slope_t::type slope, uint8 corners)
{
	require_normalized_ground_slope(slope, "ground_desc_t::get_beach_tile");
	// `corners` is one corner atom (`for_each_corner_atom`)
	return transition_water_texture->get_image((uint16)slope, (uint16)corners);
}


image_id ground_desc_t::get_alpha_tile(slope_t::type slope, uint8 corners)
{
	require_normalized_ground_slope(slope, "ground_desc_t::get_alpha_tile");
	// `corners` is one corner atom (`for_each_corner_atom`)
	return transition_slope_texture->get_image((uint16)slope, (uint16)corners);
}


uint8 ground_desc_t::get_snow_corners(slope_t::type slope)
{
	// slopes are normalised to `min(ch) == 0`
	uint8 corners = 0;
	for(  uint8 ci = 0;  ci < (uint8)hex_corner_t::count;  ci++  ) {
		if(  corner_height( slope, (hex_corner_t::type)ci ) > 0  ) {
			corners |= (uint8)(1u << ci);
		}
	}
	return corners;
}
