/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef UTILS_TERRAIN_NOISE_H
#define UTILS_TERRAIN_NOISE_H


#include "../simtypes.h"

#include <math.h>


/**
 * @file
 * The noise behind generated terrain, with no direction of its own.
 *
 * Random values sit on the nodes of a triangular lattice, and each spreads
 * over the plane with a weight that depends on the distance alone.
 * Rejected: interpolation between the nodes, which creases the terrain along
 * the axes of the lattice, and Perlin noise, which is zero on every node.
 */


/// Mixes every bit of @p key into the hash @p n.  A hash of a sum of keys,
/// such as i + 101*j, repeats the terrain at (101, -1).
inline uint32 terrain_noise_hash(uint32 n, uint32 key)
{
	// the finalizer of MurmurHash3; the constant because it maps 0 to 0
	n = (n ^ key) + 0x9E3779B9U;
	n = (n ^ (n >> 16)) * 0x85EBCA6BU;
	n = (n ^ (n >> 13)) * 0xC2B2AE35U;
	return n ^ (n >> 16);
}


/// Random value in [-1, 1) of node (@p i, @p j) of @p lattice.
inline double terrain_noise_node(uint32 lattice, sint32 i, sint32 j)
{
	return terrain_noise_hash(terrain_noise_hash(lattice, i), j) / 2147483648.0 - 1.0;
}


/// The noise of one @p lattice at (@p x, @p y), in units of the distance
/// between its nodes.
inline double terrain_noise_octave(uint32 lattice, double x, double y)
{
	const double reach = 2.0; // of a node
	const double row_height = 0.86602540378443865; // sqrt(3)/2

	double total = 0.0;
	for(  sint32 j = (sint32)ceil((y - reach) / row_height);  j * row_height < y + reach;  j++  ) {
		const double dy = y - j * row_height;
		const double row_x = x - 0.5 * j;
		for(  sint32 i = (sint32)ceil(row_x - reach);  i < row_x + reach;  i++  ) {
			const double dx = row_x - i;
			const double w = 1.0 - (dx * dx + dy * dy) / (reach * reach);
			if(  w > 0.0  ) {
				total += w * w * w * terrain_noise_node(lattice, i, j);
			}
		}
	}
	return total;
}


/**
 * Six octaves, each half as wide as the one before and @p persistence
 * times as high.  @p x and @p y are in units of the hex side length,
 * of which a tile is sqrt(3) wide.
 */
inline double terrain_noise(uint32 map_number, double x, double y, double persistence)
{
	// Fitted to the width and variance (1/27) of an octave of upstream's
	// noise, in tiles, so mountain height and roughness mean the same.
	double scale = 1.0 / (82.6 * 1.7320508075688772);
	double amplitude = 0.2315;

	double total = 0.0;
	for(  uint32 octave = 0;  octave < 6;  octave++  ) {
		const uint32 lattice = terrain_noise_hash(terrain_noise_hash(0, map_number), octave);
		total += amplitude * terrain_noise_octave(lattice, x * scale, y * scale);
		amplitude *= persistence;
		scale *= 2.0;
	}
	return total;
}

#endif
