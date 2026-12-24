/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "api.h"

/** @file api_control.cc script control and debug functions. */

#include "../api_function.h"
#include "../api_class.h"
#include "../script.h"
#include "../../../squirrel/sq_extensions.h"
#include "../../builder/fabrikbauer.h"
#include "../../tool/simtool.h"
#include "../../tool/simtool-dialogs.h"
#include "../../world/simworld.h"
#include "../../world/save_check.h"
#include "../../ground/grund.h"
#include "../../dataobj/environment.h"
#include "../../dataobj/settings.h"
#include "../../vehicle/vehicle_base.h"
#include "../api_param.h"

namespace script_api {

	bool pause_game()
	{
		tool_pause_t t;
		if (!t.is_selected()) {
			t.init(NULL);
		}
		return t.is_selected();
	}

	bool is_game_paused()
	{
		tool_pause_t t;
		return t.is_selected();
	}

	bool enlarge_dialog(bool open)
	{
		if (env_t::networkmode) {
			return false;
		}
		dialog_enlarge_map_t t;
		if (open) {
			t.init(NULL);
		}
		else {
			t.exit(NULL);
		}
		return t.is_selected();
	}

	bool set_way_height_clearance(sint32 clearance)
	{
		if (env_t::networkmode  ||  clearance < 1  ||  clearance > 2) {
			return false;
		}
		welt->get_settings().set_way_height_clearance(clearance);
		return true;
	}

	sint32 set_min_factory_spacing(sint32 spacing)
	{
		if (env_t::networkmode  ||  spacing < 0  ||  spacing > 0x7FFF) {
			return -1;
		}
		const sint32 previous = welt->get_settings().get_min_factory_spacing();
		welt->get_settings().set_min_factory_spacing(spacing);
		factory_builder_t::new_world(); // marks the spacing round each factory
		return previous;
	}

	bool set_sliced_view(bool on, sint8 level)
	{
		if (env_t::networkmode) {
			return false;
		}
		grund_t::set_underground_mode(on ? grund_t::ugm_level : grund_t::ugm_none, level);
		welt->update_map();
		return true;
	}

	bool set_drive_on_left(bool left)
	{
		if (env_t::networkmode) {
			return false;
		}
		welt->get_settings().set_drive_left(left);
		welt->get_settings().set_signals_left(left);
		return true;
	}

	bool rotate_map(sint32 steps)
	{
		if (env_t::networkmode  ||  steps < 1  ||  steps > 5) {
			return false;
		}
		welt->rotate((uint8)steps);
		welt->update_map();
		return true;
	}

	sint32 get_map_rotation()
	{
		return script_api::coordinate_transform_t::get_rotation();
	}

	sint32 run_save_check(bool repair)
	{
		if (env_t::networkmode) {
			return -1;
		}
		return (sint32)save_check(welt, repair);
	}
};

using namespace script_api;

/**
 * Grows the map, as the script sees it, to W x H with the same D,
 * as the enlarge-map dialog does, and adds up to @p cities new cities in
 * the new part.  The new part has mountains up to @p mountains (as the
 * setting max_mountain_height, 0 to 160, which scenario maps made by
 * -flatmap have 0 of) at the roughest noise,
 * or the map's own if that is negative.
 * Returns the shift of the script's coordinates: the new part lies beyond
 * the far sides of the map as it is, so the old tiles keep their world
 * coordinates, but on a turned map the script's frame has new parts on
 * other sides as well.  Null when the map cannot grow to that size, when
 * the world's D would change (the map is turned by a step to the side and
 * W or H grows), or the game is a network game.
 */
SQInteger debug_enlarge_map(HSQUIRRELVM vm)
{
	const sint32 w = param<sint32>::get(vm, 2);
	const sint32 h = param<sint32>::get(vm, 3);
	const sint32 cities = param<sint32>::get(vm, 4);
	const sint32 mountains = param<sint32>::get(vm, 5);

	const map_shape_t old_shape = welt->get_map_shape();
	const map_shape_t script_shape = coordinate_transform_t::map_shape();
	const map_shape_t new_shape = map_shape_t(w, h, script_shape.d).rotated(coordinate_transform_t::get_rotation());
	if (env_t::networkmode  ||  w < script_shape.w  ||  h < script_shape.h  ||  new_shape.d != old_shape.d  ||  cities < 0
		||  new_shape.get_size_q() > 32766  ||  new_shape.get_size_r() > 32766) {
		sq_pushnull(vm);
		return 1;
	}

	// the noise of the new part is the world's settings'
	const double old_mountains = welt->get_settings().get_max_mountain_height();
	const double old_roughness = welt->get_settings().get_map_roughness();
	if (mountains >= 0) {
		welt->get_settings().set_max_mountain_height(mountains);
		welt->get_settings().set_map_roughness(1.0);
	}
	settings_t sets(welt->get_settings());
	sets.set_size(new_shape.w, new_shape.h);
	sets.set_city_count(cities);
	welt->enlarge_map(&sets, NULL);
	welt->get_settings().set_max_mountain_height(old_mountains);
	welt->get_settings().set_map_roughness(old_roughness);

	// any old tile, as coordinate_transform_t::koord_w2sq turns it back
	const int back = -(int)coordinate_transform_t::get_rotation();
	const koord shift = new_shape.rotate_tile(koord(0, 0), back) - old_shape.rotate_tile(koord(0, 0), back);
	return push_instance(vm, "coord", shift.x, shift.y);
}

SQInteger sleep(HSQUIRRELVM vm)
{
	if (const char* blocker = sq_get_suspend_blocker(vm)) {
		return sq_raise_error(vm, "Cannot call sleep from within `%s'.", blocker);
	}
	return sq_suspendvm(vm);
}

SQInteger set_pause_on_error(HSQUIRRELVM vm)
{
	if (script_vm_t *script = (script_vm_t*)sq_getforeignptr(vm)) {
		bool poe = param<bool>::get(vm, 2);
		script->pause_on_error = poe;
	}
	return SQ_OK;
}



void export_control(HSQUIRRELVM vm)
{
	// in global scope

	/**
	 * Suspends execution of the script. Upon resume, the script
	 * will have full count of opcodes to spent for fragile code,
	 * i.e. writing into @ref persistent.
	 * @typemask void()
	 */
	register_function(vm, sleep, "sleep", 1, ".");

	/**
	 * @returns total amount of opcodes executed by vm
	 */
	register_function<int(*)()>(vm, sq_get_ops_total, "get_ops_total");

	/**
	 * @returns amount of remaining opcodes until vm will be suspended
	 */
	register_function<int(*)()>(vm, sq_get_ops_remaing, "get_ops_remaining");


	/**
	 * Table with methods to pause the game from a script.
	 * @note None of these work in network games.
	 */
	begin_class(vm, "debug");
	/**
	 * Pauses game. Does not work in network games. Use with care.
	 * @returns true when successful.
	 */
	STATIC register_method(vm, &pause_game, "pause", false, true);
	/**
	 * Checks whether game is paused.
	 * Note that scripts only run for unpaused games.
	 * This can only be used in functions that are called by user actions (e.g., is_*_allowed).
	 * @returns true when successful.
	 */
	STATIC register_method(vm, &is_game_paused, "is_paused", false, true);

	/**
	 * Rotates the map by @p steps steps of 60 degrees (1 to 5), clockwise
	 * on screen; the rotate-map tool turns 1 step.
	 * The script keeps seeing the map as before: coordinates, directions
	 * and slopes are translated (see coord).
	 * Does not work in network games.
	 * @returns true when the map was rotated.
	 */
	STATIC register_method(vm, &rotate_map, "rotate_map", false, true);

	/**
	 * Steps of 60 degrees the map has turned since it was made, 0 to 5.
	 * The script sees the map as at 0, the renderer the world as it is now.
	 * @returns rotation
	 */
	STATIC register_method(vm, &get_map_rotation, "get_map_rotation", false, true);

	/**
	 * Sets way_height_clearance, the levels a way needs above it,
	 * which a game otherwise takes from the pakset.
	 * What is already built is not checked again.
	 * Does not work in network games.
	 * @param clearance 1 or 2
	 * @returns true when the clearance was set.
	 */
	STATIC register_method(vm, &set_way_height_clearance, "set_way_height_clearance", false, true);

	/**
	 * Sets min_factory_spacing, the tiles the game leaves free between factories
	 * it finds a place for, which a game otherwise takes from the pakset.
	 * Does not work in network games.
	 * @param spacing 0 or more
	 * @returns the spacing before, -1 if it was not set.
	 */
	STATIC register_method(vm, &set_min_factory_spacing, "set_min_factory_spacing", false, true);

	/**
	 * Checks the world against the pakset, as the command line option -savecheck
	 * does a savegame, and with @p repair makes it agree with the pakset.
	 * Does not work in network games.
	 * @returns the number of faults found, -1 in a network game.
	 */
	STATIC register_method(vm, &run_save_check, "save_check", false, true);

	/**
	 * Switches drive-on-left and signals on the left on or off.
	 * Signs and vehicles built afterwards take the new side;
	 * those already there keep theirs.
	 * Does not work in network games.
	 * @returns true when the side was set.
	 */
	STATIC register_method(vm, &set_drive_on_left, "set_drive_on_left", false, true);

	/**
	 * Switches the sliced view, which shows the map cut at @p level,
	 * on or off, and recomputes the images of all tiles for it.
	 * Does not work in network games.
	 * @returns true when the view was set.
	 */
	STATIC register_method(vm, &set_sliced_view, "set_sliced_view", false, true);

	/**
	 * Opens (@p open true) or closes the enlarge-map dialog, which shows the
	 * preview of the map after the enlargement.
	 * Does not work in network games.
	 * @returns true while the dialog is open.
	 */
	STATIC register_method(vm, &enlarge_dialog, "enlarge_dialog", false, true);

	/**
	 * Enlarges the map to @p w x @p h with the same depth D, as the
	 * enlarge-map dialog does, and adds up to @p cities cities in the new
	 * part.  The old hexagon keeps its tiles; see karte_t::enlarge_map.
	 * Does not work in network games, nor where the world's D would change:
	 * on a map turned by a step to the side, the script's W and H are
	 * the world's H and D, or D and W.
	 * @param w new side W, at least the current one
	 * @param h new side H, at least the current one
	 * @param cities number of cities to add
	 * @param mountains the height of the new part's mountains, 0 to 160 as
	 *        the setting max_mountain_height, with the roughest noise, or
	 *        negative for the map's own settings
	 * @returns the coord by which the script's coordinates of the old tiles
	 *          moved, or null when the map was not enlarged.
	 * @typemask coord(integer,integer,integer,integer)
	 */
	STATIC register_function(vm, debug_enlarge_map, "enlarge_map", 5, ".iiii");

	/**
	 * Scripts can pause the game in case of error. Toggle this behavior by parameter @p p.
	 * Does not work in network games. Use with care.
	 * @param p true if script should make the game pause in case of error
	 */
	STATIC register_function<void(*)(bool)>(vm, set_pause_on_error, "set_pause_on_error", true);

	end_class(vm);
}
