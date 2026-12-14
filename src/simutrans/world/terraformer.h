/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef WORLD_TERRAFORMER_H
#define WORLD_TERRAFORMER_H


#include "../dataobj/koord.h"
#include "../simtypes.h"
#include "../tpl/vector_tpl.h"


class karte_t;
class player_t;


/**
 * Class to manage terraform operations.
 * Can be used for raise only or lower only operations, but not mixed.
 *
 * Usual order of calls:
 * 1. add_node()                        (can be repeated)
 * 2. generate_affected_tile_list()
 * 3. can_raise_all() / can_lower_all()
 * 4. apply()                           (to actually apply the changes to the terrain; optional)
 *
 * HEX-PORT: node stores 6 corner heights indexed by `hex_corner_t` (E,
 * SE, SW, W, NW, NE).  Propagation walks the 3-neighbour vertex graph:
 * changing one world vertex queues only that vertex's owner tiles and
 * its adjacent support vertices, instead of filling whole neighbouring
 * tiles.
 */
class terraformer_t
{
public:
	enum operation_t
	{
		lower = 0,
		raise = 1
	};

private:
	/// Structure to save terraforming operations
	struct node_t
	{
	public:
		node_t();
		node_t(sint16 x, sint16 y, const sint8 h[hex_corner_t::count], uint8 c);

	public:
		/// compares position
		bool operator==(const node_t &a) const;

		/// compares position
		static bool comp(const node_t &a, const node_t &b);

	public:
		sint16 x;    ///< x-coordinate
		sint16 y;    ///< y-coordinate

		/// Target corner heights, indexed by hex_corner_t.
		sint8 h[hex_corner_t::count];

		uint8 changed;
	};

public:
	terraformer_t(terraformer_t::operation_t op, karte_t *welt);

public:
	/// Add tile to be raised/lowered.  Target corner heights given in
	/// hex_corner_t order (E, SE, SW, W, NW, NE).
	void add_node(sint16 x, sint16 y, sint8 hE, sint8 hSE, sint8 hSW, sint8 hW, sint8 hNW, sint8 hNE);

	/// Add tile to be raised/lowered to a flat height (all 6 corners at hgt).
	void add_node(sint16 x, sint16 y, sint8 hgt);

	/// Generate list of all tiles that will be affected.
	void generate_affected_tile_list();

	/// Check whether raise operation would succeed
	const char *can_raise_all(const player_t *player, bool keep_water = false) const;

	/// Check whether lower operation would succeed
	const char *can_lower_all(const player_t *player) const;

	/// Do the raise/lower operations
	int apply();

private:
	/// Add a node from the propagation algorithm (raw 6-corner array).
	void add_node_internal(sint16 x, sint16 y, const sint8 h[hex_corner_t::count]);

	/// Add a target for one world vertex, mirrored to all in-map owner tiles.
	void add_vertex_node(koord tile, hex_corner_t::type corner, sint8 h);

	/// The corners of @p node's tile now (@p h0) and once the node is
	/// applied (@p hn).  @returns whether any corner moves.
	bool node_corners(const node_t &node, sint8 h0[hex_corner_t::count], sint8 hn[hex_corner_t::count]) const;

	/// Propagate the corners this node moves along the hex vertex graph.
	void prepare_node(const node_t node);

	/**
	 * Checks whether the heights of the corners of the tile at (@p x, @p y) can be raised.
	 * If the desired height of a corner is lower than its current height, this corner is ignored.
	 *
	 * @param node
	 * @param player player who wants to lower
	 * @param keep_water returns false if water tiles would be raised above water
	 * @returns NULL if raise_to operation can be performed, an error message otherwise
	 */
	const char *can_raise_tile_to(const node_t &node, const player_t *player, bool keep_water) const;

	/**
	 * Checks whether the heights of the corners of the tile at (@p x, @p y) can be lowered.
	 * If the desired height of a corner is higher than its current height, this corner is ignored.
	 *
	 * @param node
	 * @param player player who wants to lower
	 * @returns NULL if lower_to operation can be performed, an error message otherwise
	 */
	const char *can_lower_tile_to(const node_t &node, const player_t *player) const;

	/**
	 * Raises heights of the corners of the tile at (@p x, @p y).
	 * New heights for each corner given.
	 *
	 * @pre can_raise_to should be called before this method.
	 * @see can_raise_to
	 * @returns sum of per-corner height deltas across the 6 hex corners
	 *          (one raise of one corner by one unit contributes 1).
	 * @note Clear tile, reset water/land type, calc minimap pixel.
	 */
	int raise_to(const node_t &node);

	/**
	 * Lowers heights of the corners of the tile at (@p x, @p y).
	 * New heights for each corner given.
	 * @pre can_lower_to should be called before this method.
	 * @see can_lower_to
	 * @returns sum of per-corner height deltas across the 6 hex corners.
	 * @note Clear tile, reset water/land type, calc minimap pixel.
	 */
	int lower_to(const node_t &node);

	/**
	 * Checks if the planquadrat (tile) at coordinate (x,y)
	 * can be lowered at the specified height.
	 */
	const char *can_lower_plan_to(const player_t *player, sint16 x, sint16 y, sint8 h) const;

	/**
	 * Checks if the planquadrat (tile) at coordinate (x,y)
	 * can be raised at the specified height.
	 */
	const char *can_raise_plan_to(const player_t *player, sint16 x, sint16 y, sint8 h) const;

private:
	vector_tpl<node_t> list; ///< list of affected tiles
	uint8 actual_flag;       ///< internal flag to iterate through list
	bool ready;              ///< internal flag to signal that the affected tile list is updated
	operation_t op;          ///< Raise or lower?
	karte_t *welt;
};


#endif
