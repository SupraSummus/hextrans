/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef SIMUNITS_H
#define SIMUNITS_H

#include "simtypes.h"


/*
 * This file is designed to contain the unit conversion routines
 * which were previously scattered all over the Simutrans code.
 *
 * Some are still scattered all over the code.  So this file also documents
 * where the other conversion routines are.
 *
 * I have tried to leave out stuff which should be internal to the display
 * and have no gameplay consequences.
 *
 * DISTANCE units:
 * 1 -- tiles
 * 2 -- "internal pixels" -- 16 per tile.  Old steps per tile.
 *      -- OBJECT_OFFSET_STEPS, located in simconst.h
 *      -- important to the internal rendering engine
 *      -- used for locating images such as trees within a tile
 * 3 -- "carunits" or vehicle length units -- 16 per tile edge
 *      -- Length of trains & other vehicles (as specified in paks)
 *      -- is measured in this unit.
 * 4 -- vehicle steps
 *      -- trains can be on one of 2^8 = 256 locations along a tile horizontally (not
 *         diagonally).
 * 5 -- "yards" -- tiny distance units used internally
 *      -- 2^12 per vehicle steps, by definition
 *      -- 2^16 per vehicle steps in older code
 *      -- chosen to maximize precision of certain interfaces
 * 6 -- km -- 1/tile in standard
 *
 * TIME units:
 * 1 -- ticks -- referred to as ms or milliseconds in old code
 * 2 -- months -- determined by karte_t::ticks_per_world_month
 *      -- you may also use karte_t::ticks_per_world_month_shift
 * 3 -- days -- derived from months
 * 4 -- years -- derived from months
 * 5 -- hours & minutes -- NOT derived from months, implied by vehicle speed
 * 6 -- actual real-time milliseconds -- only for game speed setting
 *      -- no meaning in-game
 *
 * SPEED units:
 * 1 -- "internal" speed -- yards per tick, times the scale of speed_to_yards(),
 *      -- which gives the distance travelled in yards (passed to do_drive)
 * 2 -- km/h -- core setting here is VEHICLE_SPEED_FACTOR
 * 3 -- tiles per tick
 * 4 -- steps per tick
 *
 * ELECTRICITY units:
 * 1 -- "internal" units
 * 2 -- megawatts
 * This conversion still lives in dings/leitung2.h, not here
 */

/**
 * Distance units: conversion between "vehicle steps" and "yards"
 * In bitshift form
 */
#define YARDS_PER_VEHICLE_STEP_SHIFT (12)

/**
 * Mask, applied to yards, to eliminate anything smaller than a vehicle step
 * Assumes yards are in uint32 variables.... derivative of YARDS_PER_VEHICLE_STEP_SHIFT
 * \def YARDS_VEHICLE_STEP_MASK (0xFFFFF000)
 */
#define YARDS_VEHICLE_STEP_MASK ~((1<<YARDS_PER_VEHICLE_STEP_SHIFT)-1)

/**
 * Distance units: vehicle steps per tile
 * A vehicle travelling across a tile horizontally can be in this many
 * distinct locations along the tile
 * This is 256, and making it larger would require changing datatypes within
 * vehikel_t.
 */
#define VEHICLE_STEPS_PER_TILE (256)
#define VEHICLE_STEPS_PER_TILE_SHIFT 8

/**
 * Shift from yards to tiles, derived quantity
 */
#define YARDS_PER_TILE_SHIFT (VEHICLE_STEPS_PER_TILE_SHIFT + YARDS_PER_VEHICLE_STEP_SHIFT)

/**
 * Distance units: vehicle steps along a tile edge.
 * A tile is sqrt(3) edges from the middle of one side to that of the
 * opposite one: VEHICLE_STEPS_PER_TILE / sqrt(3).
 */
#define STEPS_PER_TILE_EDGE (148)

/**
 * Distance units: "carunits", in which vehicles give their length.
 * Sixteen make a tile edge, the unit all art is drawn to, so a vehicle keeps
 * its proportions; a tile is no whole number of them.
 * Compare lengths and tiles through the functions below only.
 */
#define CARUNITS_PER_TILE_EDGE (16)

/// Length of a vehicle which gives none.
#define DEFAULT_CARUNITS (8)

/// The front of a vehicle is drawn this far ahead of its position.
#define VEHICLE_FRONT_CARUNITS (4)

/// @returns @p carunits in vehicle steps, to the nearest.  Convert the length
/// of a whole row of vehicles, not each of them, or the errors add up.
constexpr unsigned int carunits_to_steps(unsigned int carunits)
{
	return (carunits*STEPS_PER_TILE_EDGE + CARUNITS_PER_TILE_EDGE/2) / CARUNITS_PER_TILE_EDGE;
}

/// @returns the length that fits on @p tiles tiles in a row
constexpr unsigned int tiles_to_carunits(unsigned int tiles)
{
	return tiles*VEHICLE_STEPS_PER_TILE*CARUNITS_PER_TILE_EDGE / STEPS_PER_TILE_EDGE;
}

/// @returns the least number of tiles in a row on which @p carunits fit
constexpr unsigned int carunits_to_tiles(unsigned int carunits)
{
	return (carunits*STEPS_PER_TILE_EDGE + VEHICLE_STEPS_PER_TILE*CARUNITS_PER_TILE_EDGE - 1) / (VEHICLE_STEPS_PER_TILE*CARUNITS_PER_TILE_EDGE);
}

/**
 * "Unlimited" speed depends on size of "speed" unit (sint32)
 */
#define SPEED_UNLIMITED (2147483647)    // == SINT32_MAX

/**
 * Global vehicle speed conversion factor between Simutrans speed
 * and km/h
 */
#define VEHICLE_SPEED_FACTOR  (5)

/**
 * Converts speed value to km/h
 * this is speed * 80 / 1024 rounded to nearest
 */
#define speed_to_kmh(speed) (((speed)*VEHICLE_SPEED_FACTOR+31) >> 6)

/**
 * Converts km/h value to speed
 * this is speed * 1024 / 80 = speed * 64 / 5
 */
#define kmh_to_speed(speed) (((speed) << 6) / VEHICLE_SPEED_FACTOR)

/**
 * Distance that anything moving at @p speed covers in @p ticks.
 * It is 287/256 of upstream's: a hex route is paid that much less for its
 * length, and so earns the same per month (documentation/balance.md).
 */
constexpr sint64 speed_to_yards(sint32 speed, uint32 ticks)
{
	return ((sint64)speed * ticks * 287) >> 8;
}

/// Inverse of speed_to_yards() for a whole number of tiles.
constexpr uint32 tiles_to_ticks(uint32 tiles, sint32 speed)
{
	return (uint32)(((sint64)tiles << YARDS_PER_TILE_SHIFT) / speed_to_yards(speed, 1));
}

/*
 * Converts speed into tiles per month
 */
// Done in world/simworld.h: speed_to_tiles_per_month

#endif
