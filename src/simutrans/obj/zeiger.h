/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef OBJ_ZEIGER_H
#define OBJ_ZEIGER_H


#include "simobj.h"
#include "../simtypes.h"
#include "../display/simimg.h"

/** @file zeiger.h object to mark tiles */

/**
 * These objects mark tiles for tools. It marks the current tile
 * pointed to by mouse pointer (and possibly an area around it).
 */
class zeiger_t : public obj_no_info_t
{
private:
	footprint_t area;
	koord offset; ///< of the tile of area under the cursor
	/// if >= 0, additionally mark the hex disc of this radius around the
	/// cursor (station coverage preview)
	sint16 hex_radius;
	/// shifts the images within the tile, in object offset units
	koord image_offset;
	/// images
	image_id image, foreground_image;

	/// (un)marks the cursor footprint at @p pos: the area
	/// and, if set, the coverage hex disc
	void mark_at( koord3d pos, bool marking ) const;

	/// marks @p img dirty where it is drawn:
	/// obj_t::mark_image_dirty leaves out image_offset
	void mark_dirty( image_id img ) const;

public:
	zeiger_t(loadsave_t *file);
	zeiger_t(koord3d pos, player_t *player);

	/// moves the cursor to @p k, its images shifted by @p image_offset
	void change_pos(koord3d k, koord image_offset = koord(0,0));

	/// where main_view_t::display hands the images to display()
	scr_coord get_screen_pos() const;

	const char *get_name() const OVERRIDE {return "Zeiger";}
	typ get_typ() const OVERRIDE { return zeiger; }

	/**
	 * Set area to be marked around cursor
	 * @param area the footprint of the marked area
	 * @param center true if cursor is centered within marked area
	 * @param offset if center==false then cursor is at @p offset from the origin of the area
	 * @param hex_radius if >= 0 the hex disc of this radius is marked as well
	 */
	void set_area( const footprint_t &area, bool center, koord offset = koord(0,0), sint16 hex_radius = -1 );

	/// set back image
	void set_image( image_id b );
	/// get back image
	image_id get_image() const OVERRIDE {return image;}

	/// set front image
	void set_foreground_image( image_id b );
	/// get front image
	image_id get_front_image() const OVERRIDE {return foreground_image;}

	bool has_managed_lifecycle() const OVERRIDE;
};

#endif
