/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DATAOBJ_MARKER_H
#define DATAOBJ_MARKER_H


#include "ribi.h"
#include "../tpl/ptrhashtable_tpl.h"

class grund_t;

/**
 * Class to mark tiles as visited during route search.
 * Singleton.
 */
class marker_t {
	// added bit mask, because it allows a more efficient
	// implementation (use & instead of %)
	enum {
		bit_unit = (8 * sizeof(unsigned char)),
		bit_mask = (8 * sizeof(unsigned char))-1
	};

	/// bit-field to mark ground tiles
	unsigned char *bits;

	/// length of field
	int bits_length;

	/// bit-field is made for this x-size
	int cached_size_x;

	/// hashtable to mark non-ground tiles (bridges, tunnels)
	ptrhashtable_tpl <const grund_t *, bool> more;

	marker_t() : bits(NULL) { init(0, 0); }
	~marker_t();

	/**
	 * Initializes marker. Set all tiles to not marked.
	 * @param world_size_x x-size of map
	 * @param world_size_y y-size of map
	 */
	void init(int world_size_x, int world_size_y);

	/// the instance
	static marker_t the_instance;
	static marker_t second_instance;
public:
	/**
	 * Return handle to marker instance.
	 * @param world_size_x x-size of map
	 * @param world_size_y y-size of map
	 * @returns handle to the singleton instance
	 */
	static marker_t& instance(int world_size_x, int world_size_y);

	/**
	 * Return handle to marker instance.
	 * @param world_size_x x-size of map
	 * @param world_size_y y-size of map
	 * @returns handle to the singleton instance
	 */
	static marker_t& instance_second(int world_size_x, int world_size_y);

	/**
	 * Marks tile as visited.
	 */
	void mark(const grund_t *gr);

	/**
	 * Unmarks tile as visited.
	 */
	void unmark(const grund_t *gr);

	/**
	 * Checks if tile is visited.
	 * @returns true if tile was already visited
	 */
	bool is_marked(const grund_t *gr) const;

	/**
	 * Checks if tile is visited. Marks tile as visited if not visited before.
	 * @returns true if tile was already visited
	 */
	bool test_and_mark(const grund_t *gr);

	/**
	 * Marks all fields as not visited.
	 */
	void unmark_all();
};


/**
 * Marks tiles as visited per direction they were entered by,
 * for a route search whose step costs depend on the step before.
 * Singleton, like marker_t.
 */
class dir_marker_t {
	/// the marked directions of each ground tile
	ribi_t::ribi *dirs;

	int dirs_length;

	/// field is made for this x-size
	int cached_size_x;

	/// marked directions of non-ground tiles (bridges, tunnels)
	ptrhashtable_tpl <const grund_t *, ribi_t::ribi> more;

	dir_marker_t() : dirs(NULL), dirs_length(0) { init(0, 0); }
	~dir_marker_t();

	void init(int world_size_x, int world_size_y);

	static dir_marker_t the_instance;
	static dir_marker_t second_instance;
public:
	/// @returns the instance, every tile unmarked
	static dir_marker_t& instance(int world_size_x, int world_size_y);
	static dir_marker_t& instance_second(int world_size_x, int world_size_y);

	/// @returns true if @p gr is marked for any of @p d
	bool is_marked(const grund_t *gr, ribi_t::ribi d) const;

	/// Marks @p gr for @p d.
	/// @returns whether it was marked for any of @p d before
	bool test_and_mark(const grund_t *gr, ribi_t::ribi d);
};

#endif
