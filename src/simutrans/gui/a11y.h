/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef GUI_A11Y_H
#define GUI_A11Y_H


#include "../display/scr_coord.h"
#include "../utils/cbuffer.h"
#include "../tpl/vector_tpl.h"
#include "../simcolor.h"

#include <string>
#include <vector>

struct sys_event_t;


/// one thing a window shows (a11y_tree_t)
struct a11y_node_t
{
	const char *role;   ///< a fixed word: "button", "label", ...
	std::string text;   ///< what it says
	std::string state;  ///< extra words: "pressed", "disabled", ...
	scr_rect r;         ///< where it is on screen; a click lands in its middle
	const char *hidden; ///< why a click cannot reach it, or NULL
	int depth;          ///< how many nodes it is listed under
};


/**
 * Accessibility: the screen as text, for a program that cannot look at it
 * (documentation/a11y.md).  A window is read as a tree of nodes, each a role,
 * a text and the rectangle it covers on screen; acting on a node means
 * clicking that rectangle, so input takes the path a person's takes.
 *
 * A walk of the window's components collects its nodes in order; listing
 * and finding one are reads of that list, so the numbers a listing shows
 * are the ones a later click finds as long as the window has not changed.
 */
class a11y_tree_t
{
	int depth;
	scr_rect clip;       ///< what of the window is on screen; a node outside is listed but cannot be clicked
	vector_tpl<scr_rect> covers; ///< the windows above this one; a node whose middle they hide cannot be clicked either

public:
	std::vector<a11y_node_t> nodes;

	a11y_tree_t();

	/// one node: @p text may be NULL
	void add(const char *role, const char *text, scr_rect r, const char *state = NULL);

	/// nodes added between enter() and leave() are listed indented, as children of the last one
	void enter() { depth++; }
	void leave() { depth--; }

	/// narrows the visible area for the nodes of a scrolled pane, returns the old one
	scr_rect push_clip(scr_rect r);
	void pop_clip(scr_rect old) { clip = old; }

	/// a window drawn over the one walked
	void cover(scr_rect r) { covers.append( r ); }

	/// a numbered line per node, its text's further lines below it
	void print(cbuffer_t &buf) const;

	/**
	 * The node that says @p text: its whole text before part of it (case
	 * ignored), and a control before a picture or text that only shows
	 * something.  @return its number, or -1; @p ties counts the nodes as
	 * good as it, itself included
	 */
	int find(const char *text, uint32 &ties) const;
};


/// appends @p fmt to the words of a node's state, after a comma if there are any
void a11y_state(cbuffer_t &state, const char *fmt, ...);

/// what a person would call colour @p c, then its hex value; valid until the next call
const char *a11y_colour_name(PIXVAL c);


/**
 * The mailbox: -a11y DIR makes the game read a request from DIR/request and
 * answer in DIR/reply (tools/a11y.py).  Called from display_poll_event; when a
 * request queued input, the next calls hand it out in place of the system's.
 * @return true if @p ev was filled with injected input
 */
bool a11y_poll(sys_event_t &ev);

/**
 * Turns accessibility on, with the mailbox in @p dir.  The screen is read as
 * a person sees it; with @p oracle the map also marks the tiles where the
 * world has something the screen does not show, which a tester wants and a
 * player should not get.
 */
void a11y_init(const char *dir, bool oracle);

#endif
