/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef GROUND_FUNDAMENT_H
#define GROUND_FUNDAMENT_H


#include "grund.h"


/**
 * The foundation serves as base ground for all buildings in Simutrans.
 */
class fundament_t : public grund_t
{
protected:
	void calc_image_internal(const bool calc_only_snowline_change) OVERRIDE;

public:
	fundament_t(loadsave_t *file, koord pos);
	fundament_t(koord3d pos, slope_t::type hang);

public:
	/// @copydoc grund_t::get_name
	const char *get_name() const OVERRIDE { return "Fundament"; }

	/// @copydoc grund_t::get_typ
	typ get_typ() const OVERRIDE { return fundament; }

	/// The floor where the building covers it, the ground where it leaves it free
	/// (documentation/hex-vertex-storage.md, "Under a foundation").
	sint8 get_shown_height() const OVERRIDE;
	slope_t::type get_shown_slope() const OVERRIDE;
};

#endif
