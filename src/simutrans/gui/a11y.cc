/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#include "a11y.h"

#include "simwin.h"
#include "../simevent.h"
#include "../simintr.h"
#include "../simloadingscreen.h"
#include "../pathes.h"
#include "../sys/simsys.h"
#include "../display/simgraph.h"
#include "../display/viewport.h"
#include "../world/simworld.h"
#include "../ground/grund.h"
#include "../obj/gebaeude.h"
#include "../obj/baum.h"
#include "../obj/bruecke.h"
#include "../obj/way/weg.h"
#include "../obj/depot.h"
#include "../simhalt.h"
#include "../simfab.h"
#include "../world/simcity.h"
#include "../dataobj/translator.h"
#include "../obj/zeiger.h"
#include "../player/simplay.h"
#include "../player/finance.h"
#include "../tool/simmenu.h"
#include "../dataobj/environment.h"
#include "../utils/simstring.h"
#include "../tpl/slist_tpl.h"

#include <ctype.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include <set>
#include <string>
#include <vector>


a11y_tree_t::a11y_tree_t() :
	depth(0), clip(scr_coord(0, 0), gfx->get_screen_size())
{
}


void a11y_tree_t::add(const char *role, const char *text, scr_rect r, const char *state)
{
	a11y_node_t n;
	n.role = role;
	while(  text  &&  *text == '\n'  ) {
		text++;
	}
	n.text = text ? text : "";
	n.state = state ? state : "";
	n.r = r;
	n.depth = depth;
	// clicks land in the middle of a node
	const scr_coord mid( r.x + r.w / 2, r.y + r.h / 2 );
	n.hidden = r.w <= 0  ||  r.h <= 0 ? "empty" : !clip.contains( mid ) ? "scrolled out" : NULL;
	for(  scr_rect const &c : covers  ) {
		if(  !n.hidden  &&  c.contains( mid )  ) {
			n.hidden = "covered";
		}
	}
	nodes.push_back( n );
}


void a11y_tree_t::print(cbuffer_t &buf) const
{
	for(  size_t i = 0;  i < nodes.size();  i++  ) {
		a11y_node_t const &n = nodes[i];
		const std::string &t = n.text;
		const size_t nl = t.find( '\n' );
		buf.printf( "%*s%u %s", n.depth * 2 + 2, "", (unsigned)i, n.role );
		if(  !t.empty()  ) {
			buf.printf( " \"%s\"", t.substr( 0, nl ).c_str() );
		}
		if(  !n.state.empty()  ) {
			buf.printf( " [%s]", n.state.c_str() );
		}
		if(  n.hidden  ) {
			buf.printf( " [%s]", n.hidden );
		}
		buf.append( "\n" );
		for(  size_t from = nl;  from != std::string::npos;  ) {
			const size_t to = t.find( '\n', from + 1 );
			const std::string line = t.substr( from + 1, to == std::string::npos ? std::string::npos : to - from - 1 );
			if(  !line.empty()  ) {
				buf.printf( "%*s| %s\n", n.depth * 2 + 4, "", line.c_str() );
			}
			from = to;
		}
	}
}


/// whether @p text contains @p part, case ignored
static bool contains_nocase(const char *text, const char *part)
{
	const size_t n = strlen( part );
	for(  ;  *text;  text++  ) {
		if(  !STRNICMP( text, part, n )  ) {
			return true;
		}
	}
	return false;
}


int a11y_tree_t::find(const char *text, uint32 &ties) const
{
	static const char *const shows_only[] = { "label", "image", "text", "chart", "colour", "view", "pane", "title" };
	int best = -1, best_rank = 0;
	ties = 0;
	for(  size_t i = 0;  i < nodes.size();  i++  ) {
		a11y_node_t const &n = nodes[i];
		bool control = true;
		for(  const char *passive : shows_only  ) {
			control &= strcmp( n.role, passive ) != 0;
		}
		// part of a passive node, of a control, the whole of a passive one, of a control
		const int rank = !STRICMP( n.text.c_str(), text ) ? 3 + control : contains_nocase( n.text.c_str(), text ) ? 1 + control : 0;
		if(  rank > best_rank  ) {
			best = (int)i;
			best_rank = rank;
			ties = 0;
		}
		ties += rank > 0  &&  rank == best_rank;
	}
	return best;
}


void a11y_state(cbuffer_t &state, const char *fmt, ...)
{
	if(  state.len()  ) {
		state.append( ", " );
	}
	va_list args;
	va_start( args, fmt );
	state.vprintf( fmt, args );
	va_end( args );
}


const char *a11y_colour_name(PIXVAL c)
{
	// shades as well as hues: a chart's curves differ in either
	static const struct { const char *name; int r, g, b; } names[] = {
		{ "black", 0, 0, 0 }, { "dark grey", 80, 80, 80 }, { "grey", 140, 140, 140 },
		{ "light grey", 200, 200, 200 }, { "white", 255, 255, 255 },
		{ "dark red", 130, 20, 20 }, { "red", 220, 30, 30 }, { "pink", 255, 140, 180 },
		{ "brown", 130, 80, 30 }, { "orange", 255, 140, 0 }, { "light orange", 255, 190, 110 },
		{ "dark yellow", 180, 160, 20 }, { "yellow", 240, 220, 30 }, { "light yellow", 255, 250, 150 },
		{ "dark green", 20, 100, 20 }, { "green", 40, 180, 40 }, { "light green", 150, 230, 130 },
		{ "dark blue", 20, 30, 140 }, { "blue", 40, 90, 230 }, { "light blue", 120, 170, 255 },
		{ "cyan", 30, 200, 220 }, { "purple", 120, 40, 170 }, { "magenta", 220, 40, 220 },
	};
	const rgb888_t rgb = gfx->get_pixval_rgb( c );
	const char *best = names[0].name;
	int best_d = 0x7FFFFFFF;
	for(  auto const &n : names  ) {
		const int d = (rgb.r - n.r) * (rgb.r - n.r) + (rgb.g - n.g) * (rgb.g - n.g) + (rgb.b - n.b) * (rgb.b - n.b);
		if(  d < best_d  ) {
			best_d = d;
			best = n.name;
		}
	}
	// and the exact shade, for two that are near the same name
	static char buf[40];
	sprintf( buf, "%s #%02x%02x%02x", best, rgb.r, rgb.g, rgb.b );
	return buf;
}


scr_rect a11y_tree_t::push_clip(scr_rect r)
{
	const scr_rect old = clip;
	clip.clip( r );
	return old;
}


// ---------------------------------------------------------------- input

namespace {

/// injected input, handed out one event per poll once its time has come
struct pending_event_t {
	sys_event_t ev;
	uint32 at; ///< dr_time() before which it waits
};

const char *mailbox = NULL;
bool oracle = false; // -a11y_oracle
slist_tpl<pending_event_t> pending;
uint32 next_check = 0;
// the reply of a request that queued input, written once the input has been handled
bool reply_pending = false;
uint32 first_new_window = 0; // windows from this id on opened since the request
int acted_on = -1; // the window pointed at, whose tree the reply shows too
uint32 reply_at = 0;
cbuffer_t reply;
std::string typed; // the text of an injected SIM_STRING, which it points to
scr_coord mouse; // where the injected pointer is

// a person's click is a press and a release some frames apart
const uint32 STEP_MS = 40;
// how long the game gets to react to the last event before the reply is read
const uint32 SETTLE_MS = 250;


void queue(sim_event_type_t type, unsigned long code, scr_coord at, uint16 buttons, uint32 delay)
{
	pending_event_t p;
	p.ev = sys_event_t();
	p.ev.type = type;
	p.ev.code = code;
	p.ev.mx = at.x;
	p.ev.my = at.y;
	p.ev.mb = buttons;
	p.ev.key_mod = 0;
	const uint32 last = pending.empty() ? dr_time() : pending.back().at;
	p.at = last + delay;
	pending.append( p );
	mouse = at;
}


// fill_event() takes two clicks this close for a double click, wherever they are
const uint32 DOUBLE_CLICK_MS = 450;
uint32 last_release = 0;


/// moves to @p at and presses a button there, no sooner than a person could after the last click
void queue_press(scr_coord at, bool right)
{
	const uint32 last = pending.empty() ? dr_time() : pending.back().at;
	const uint32 earliest = last_release + DOUBLE_CLICK_MS;
	queue( SIM_MOUSE_MOVE, SIM_MOUSE_MOVED, at, 0, (sint32)(earliest - last) > 0 ? earliest - last : 0 );
	queue( SIM_MOUSE_BUTTONS, right ? SIM_MOUSE_RIGHTBUTTON : SIM_MOUSE_LEFTBUTTON, at, right ? MOUSE_RIGHTBUTTON : MOUSE_LEFTBUTTON, STEP_MS );
}


void queue_release(scr_coord at, bool right)
{
	queue( SIM_MOUSE_BUTTONS, right ? SIM_MOUSE_RIGHTUP : SIM_MOUSE_LEFTUP, at, 0, STEP_MS );
	last_release = pending.back().at;
}


void queue_click(scr_coord at, bool right)
{
	queue_press( at, right );
	queue_release( at, right );
}


void queue_key(unsigned long code, uint16 mod)
{
	queue( SIM_KEYBOARD, code, mouse, 0, STEP_MS );
	pending.back().ev.key_mod = mod;
}


// ---------------------------------------------------------------- reading

/**
 * What a person sees: the loading screen, or the bars along the edges, then
 * a line per window with the trees of those from @p tree_from on and of
 * @p tree_also.  The windows wait for a loading screen to go, as the world
 * behind it is half built.
 */
void listing(cbuffer_t &buf, uint32 tree_from, int tree_also)
{
	if(  loadingscreen_t::describe( buf )  ) {
		return;
	}
	win_a11y_bars( buf );
	win_a11y_list( buf, tree_from, tree_also );
}


/// the tile a click at @p p lands on, or koord::invalid if it lands on a window or bar
koord pick(scr_coord p)
{
	const scr_size screen = gfx->get_screen_size();
	if(  p.x < 0  ||  p.y < 0  ||  p.x >= screen.w  ||  p.y >= screen.h  ||  win_a11y_covers_map( p )  ) {
		return koord::invalid;
	}
	const koord k = world()->get_viewport()->get_new_cursor_position( p, false ).get_2d();
	return world()->lookup_kartenboden( k ) ? k : koord::invalid;
}


/// where on screen a click lands on tile @p k: of the points that pick it,
/// the one nearest their middle, which a concave patch may not hold itself
bool tile_on_screen(koord k, scr_coord &at)
{
	const grund_t *gr = world()->lookup_kartenboden( k );
	if(  !gr  ) {
		return false;
	}
	const scr_coord_val raster = gfx->get_base_tile_raster_width();
	const scr_coord base = world()->get_viewport()->get_screen_coord( gr->get_pos() );
	const scr_coord_val step = max( 1, raster / 16 );
	std::vector<scr_coord> hits;
	sint32 sx = 0, sy = 0;
	for(  scr_coord_val y = -raster;  y < 2 * raster;  y += step  ) {
		for(  scr_coord_val x = 0;  x < raster;  x += step  ) {
			const scr_coord p = base + scr_coord( x, y );
			if(  pick( p ) == k  ) {
				hits.push_back( p );
				sx += p.x;
				sy += p.y;
			}
		}
	}
	if(  hits.empty()  ) {
		return false;
	}
	const scr_coord mid( sx / (sint32)hits.size(), sy / (sint32)hits.size() );
	sint32 best = 0x7FFFFFFF;
	for(  scr_coord const &p : hits  ) {
		const sint32 d = (p.x - mid.x) * (p.x - mid.x) + (p.y - mid.y) * (p.y - mid.y);
		if(  d < best  ) {
			best = d;
			at = p;
		}
	}
	return true;
}


/// whether @p img puts any pixel on screen
bool shows(image_id img)
{
	return img != IMG_EMPTY  &&  gfx->get_base_image_offset( img ).w > 0;
}


bool shows(const obj_t *obj)
{
	return obj  &&  (shows( obj->get_image() )  ||  shows( obj->get_front_image() )  ||  shows( obj->get_outline_image() ));
}


const char *const glyph_legend =
	". flat  ^ slope  ~ water  T trees  # road  = rail  + both  B bridge  w other way\n"
	"h house  A attraction  M town hall  F factory  S stop  D depot  ? nothing drawn\n"
	"after a tile with a way: | / \\ the axis of a straight piece or dead end\n";


/**
 * What a tile shows, in one character.  @p drawn counts only the objects
 * with an image to draw, which is what a player sees; without it, the
 * character says what the world has there.
 */
char glyph(grund_t *gr, bool drawn)
{
	auto seen = [drawn]( const obj_t *obj ) { return obj  &&  (!drawn  ||  shows( obj )); };
	if(  seen( gr->get_depot() )  ) {
		return 'D';
	}
	gebaeude_t *gb = gr->find<gebaeude_t>();
	if(  seen( gb )  ) {
		if(  gr->is_halt()  ) {
			return 'S';
		}
		if(  gb->get_fabrik()  ) {
			return 'F';
		}
		if(  gb->is_townhall()  ) {
			return 'M';
		}
		if(  gb->is_monument()  ||  gb->get_tile()->get_desc()->is_attraction()  ) {
			return 'A';
		}
		return 'h';
	}
	if(  seen( gr->find<bruecke_t>() )  ) {
		return 'B';
	}
	const bool road = seen( gr->get_weg( road_wt ) ), rail = seen( gr->get_weg( track_wt ) );
	if(  road  &&  rail  ) {
		return '+';
	}
	if(  road  ) {
		return '#';
	}
	if(  rail  ) {
		return '=';
	}
	if(  seen( gr->get_weg_nr( 0 ) )  ||  seen( gr->get_weg_nr( 1 ) )  ) {
		return 'w';
	}
	if(  seen( gr->find<baum_t>() )  ) {
		return 'T';
	}
	if(  drawn  &&  !shows( gr->get_image() )  ) {
		return '?';
	}
	if(  gr->is_water()  ) {
		return '~';
	}
	return gr->get_grund_hang() == slope_t::flat ? '.' : '^';
}


/**
 * The tiles the map shows: each one some point of the screen picks.
 * Sampled, so a sliver of a tile at the screen edge may be missed.
 */
struct screen_tiles_t
{
	std::set<std::pair<sint16, sint16>> tiles;
	koord lo, hi; ///< the axial bounding box

	screen_tiles_t() : lo( 0x7FFF, 0x7FFF ), hi( -0x7FFF, -0x7FFF )
	{
		const scr_size screen = gfx->get_screen_size();
		const scr_coord_val step = max( 4, gfx->get_tile_raster_width() / 12 );
		for(  scr_coord_val y = step / 2;  y < screen.h;  y += step  ) {
			for(  scr_coord_val x = step / 2;  x < screen.w;  x += step  ) {
				const koord k = pick( scr_coord( x, y ) );
				if(  k != koord::invalid  &&  tiles.insert( std::make_pair( k.x, k.y ) ).second  ) {
					lo = koord( min( lo.x, k.x ), min( lo.y, k.y ) );
					hi = koord( max( hi.x, k.x ), max( hi.y, k.y ) );
				}
			}
		}
	}
};


/**
 * The character for tile @p k and the mark after it: the axis of a
 * straight way, or '!' when the oracle is on and the world has something
 * the screen leaves out.  The labels the map draws over a tile, and the
 * oracle's findings, go to @p notes.
 */
void glyph_at(koord k, char &c, char &mark, cbuffer_t &notes)
{
	grund_t *gr = world()->lookup_kartenboden( k );
	c = glyph( gr, true );
	mark = ' ';
	// the shape of a way, which tells where a stop or a signal fits
	const weg_t *way = gr->get_weg_nr( 0 );
	if(  way  &&  shows( way )  ) {
		switch(  ribi_t::straight_axis( way->get_ribi_unmasked() )  ) {
			case ribi_t::north:     mark = '|';  break;
			case ribi_t::northeast: mark = '/';  break;
			case ribi_t::northwest: mark = '\\'; break;
			default: break;
		}
	}
	if(  (env_t::show_names & 1)  &&  gr->get_flag( grund_t::has_text )  &&  gr->get_text()  ) {
		notes.printf( "  %d,%d \"%s\"\n", k.x, k.y, gr->get_text() );
	}
	if(  oracle  ) {
		const char has = glyph( gr, false );
		if(  has != c  ) {
			mark = '!';
			notes.printf( "  %d,%d! shows %c, the world has %c\n", k.x, k.y, c, has );
		}
	}
}


/**
 * The tiles on screen as text, a column of two characters per x, after a
 * ruler of x.  @p shaped lays them out as the screen does, two lines per y
 * and each tile half a line below the one NW of it, so that it sits between
 * its six neighbours; otherwise a line per y, to read coordinates off.
 */
void draw_map(cbuffer_t &buf, bool shaped)
{
	const screen_tiles_t on;
	if(  on.tiles.empty()  ) {
		buf.append( "the screen shows no map\n" );
		return;
	}
	auto line = [shaped]( koord k ) { return shaped ? 2 * k.y + k.x : (int)k.y; };
	const int line0 = line( on.lo );
	std::vector<std::string> rows( line( on.hi ) - line0 + 1, std::string( 2 * (on.hi.x - on.lo.x + 1), ' ' ) );
	cbuffer_t notes;
	for(  auto const &t : on.tiles  ) {
		const koord k( t.first, t.second );
		std::string &row = rows[line( k ) - line0];
		const size_t col = 2 * (k.x - on.lo.x);
		glyph_at( k, row[col], row[col + 1], notes );
	}
	const scr_size screen = gfx->get_screen_size();
	const koord mid = world()->get_viewport()->get_new_cursor_position( scr_coord( screen.w / 2, screen.h / 2 ), false ).get_2d();
	buf.printf( "the map on screen, x %d..%d, y %d..%d, %d,%d in the middle; %s\n", on.lo.x, on.hi.x, on.lo.y, on.hi.y, mid.x, mid.y,
		shaped ? "N up, S down, NE and SE to the right half a line up and down"
		       : "the neighbours of x,y are x+-1,y  x,y+-1  x+1,y-1  x-1,y+1" );
	buf.append( "      " );
	for(  sint16 x = on.lo.x;  x <= on.hi.x;  x++  ) {
		const bool tens = x % 10 == 0  ||  x == on.lo.x;
		buf.printf( "%c ", !tens ? ' ' : x < 0 ? '-' : '0' + (x / 10) % 10 );
	}
	buf.append( "\n  x = " );
	for(  sint16 x = on.lo.x;  x <= on.hi.x;  x++  ) {
		buf.printf( "%d ", abs( x ) % 10 );
	}
	buf.append( "\n" );
	for(  std::string &row : rows  ) {
		row.erase( row.find_last_not_of( ' ' ) + 1 );
	}
	// a sheared bounding box holds lines no tile reaches
	size_t first = 0, last = rows.size();
	while(  first < last  &&  rows[first].empty()  ) {
		first++;
	}
	while(  last > first  &&  rows[last - 1].empty()  ) {
		last--;
	}
	for(  size_t i = first;  i < last;  i++  ) {
		if(  shaped  ) {
			buf.printf( "      %s\n", rows[i].c_str() );
		}
		else {
			buf.printf( "y=%3d %s\n", (int)(line0 + i), rows[i].c_str() );
		}
	}
	buf.append( glyph_legend );
	buf.append( notes );
}

// ---------------------------------------------------------------- commands

struct key_name_t { const char *name; unsigned long code; };
const key_name_t key_names[] = {
	{ "enter", SIM_KEYCODE_ENTER }, { "esc", SIM_KEYCODE_ESCAPE }, { "tab", SIM_KEYCODE_TAB },
	{ "backspace", SIM_KEYCODE_BACKSPACE }, { "delete", SIM_KEYCODE_DELETE }, { "space", SIM_KEYCODE_SPACE },
	{ "home", SIM_KEYCODE_HOME }, { "end", SIM_KEYCODE_END }, { "pgup", SIM_KEYCODE_PGUP }, { "pgdn", SIM_KEYCODE_PGDN },
	{ "up", SIM_KEYCODE_UP }, { "down", SIM_KEYCODE_DOWN }, { "left", SIM_KEYCODE_LEFT }, { "right", SIM_KEYCODE_RIGHT },
	{ "f1", SIM_KEYCODE_F1 }, { "f2", SIM_KEYCODE_F2 }, { "f3", SIM_KEYCODE_F3 }, { "f4", SIM_KEYCODE_F4 },
	{ "f5", SIM_KEYCODE_F5 }, { "f6", SIM_KEYCODE_F6 }, { "f7", SIM_KEYCODE_F7 }, { "f8", SIM_KEYCODE_F8 },
	{ "f9", SIM_KEYCODE_F9 }, { "f10", SIM_KEYCODE_F10 }, { "f11", SIM_KEYCODE_F11 }, { "f12", SIM_KEYCODE_F12 },
};


const char *help_text =
	"look                    the bars, then every window as a tree of numbered nodes\n"
	"windows                 the bars, then one line per window\n"
	"win ID                  the same, with the tree of window ID\n"
	"click TARGET [right]    click TARGET\n"
	"hover TARGET            move the pointer over TARGET, which some windows and tools describe\n"
	"wheel TARGET up|down [K] turn the mouse wheel K times (default 3) over TARGET, a pane to scroll it\n"
	"drag TARGET TARGET      press on the first, move to the second, release\n"
	"                        (node 0 of a window is its title bar: drag it to move the window)\n"
	"  a TARGET is one of\n"
	"  ID.N                  node N of window ID\n"
	"  ID \"TEXT\"             the node of window ID that says TEXT (or, if none does, the one that contains it)\n"
	"  X,Y                   the map on tile X,Y (it must be on screen and not under a window)\n"
	"  @X,Y                  point X,Y of the screen\n"
	"key [ctrl+][shift+]K    press K: a character or enter esc tab backspace delete space\n"
	"                        home end pgup pgdn up down left right f1..f12\n"
	"                        (the arrow keys scroll the map)\n"
	"type TEXT               type TEXT into the focused field\n"
	"wait MS                 let MS milliseconds of real time pass\n"
	"shot                    a screenshot, answers its path\n"
	"map                     the tiles on screen as text, shaped as on screen\n"
	"grid                    the same tiles a line per y, to read coordinates off\n";


/**
 * Reads the TARGET at @p s (help_text): where a click on it lands, and the
 * window it is in, -1 for the map or a bare point.
 * @return the rest of @p s, or NULL with the reason in @p err
 */
const char *aim(const char *s, scr_coord &at, int &window, cbuffer_t &err)
{
	int a, b, used = 0;
	window = -1;
	while(  *s == ' '  ) {
		s++;
	}
	if(  sscanf( s, "@%d,%d%n", &a, &b, &used ) == 2  ) {
		const scr_size screen = gfx->get_screen_size();
		if(  a < 0  ||  b < 0  ||  a >= screen.w  ||  b >= screen.h  ) {
			err.printf( "error: @%d,%d is off the screen\n", a, b );
			return NULL;
		}
		at = scr_coord( a, b );
		return s + used;
	}
	if(  sscanf( s, "%d,%d%n", &a, &b, &used ) == 2  ) {
		const koord k( a, b );
		if(  !world()->is_within_limits( k )  ) {
			err.printf( "error: %s is off the map\n", k.get_str() );
			return NULL;
		}
		if(  !tile_on_screen( k, at )  ) {
			err.printf( "error: %s is not on screen or under a window; scroll to it first\n", k.get_str() );
			return NULL;
		}
		return s + used;
	}
	int n = -1;
	const char *rest = NULL;
	std::string text;
	const bool by_text = sscanf( s, "%d.%d%n", &a, &n, &used ) != 2;
	if(  !by_text  ) {
		rest = s + used;
	}
	else {
		used = 0;
		sscanf( s, "%d \"%n", &a, &used );
		const char *close = used ? strchr( s + used, '"' ) : NULL;
		if(  !close  ) {
			err.append( "error: a target is ID.N, ID \"TEXT\", X,Y or @X,Y\n" );
			return NULL;
		}
		text.assign( s + used, close - (s + used) );
		rest = close + 1;
	}
	a11y_tree_t tree;
	if(  !win_a11y_walk( a, tree )  ) {
		err.printf( "error: no window %d\n", a );
		return NULL;
	}
	if(  by_text  ) {
		uint32 ties;
		n = tree.find( text.c_str(), ties );
		if(  n < 0  ) {
			err.printf( "error: no node of window %d says \"%s\"\n", a, text.c_str() );
			return NULL;
		}
		if(  ties > 1  ) {
			err.printf( "error: %u nodes of window %d say \"%s\"; give one by number\n", ties, a, text.c_str() );
			return NULL;
		}
	}
	if(  n < 0  ||  (size_t)n >= tree.nodes.size()  ) {
		err.printf( "error: window %d has no node %d\n", a, n );
		return NULL;
	}
	a11y_node_t const &node = tree.nodes[n];
	if(  node.hidden  ) {
		err.printf( "error: node %d.%d is %s\n", a, n, node.hidden );
		return NULL;
	}
	at = node.r.get_pos() + scr_coord( node.r.w / 2, node.r.h / 2 );
	window = a;
	return rest;
}


/// handles one request; false if it queued input and answers later
bool run(const char *line, cbuffer_t &buf)
{
	char cmd[32] = "";
	int used = 0;
	sscanf( line, "%31s %n", cmd, &used );
	const char *arg = line + used;
	const bool pointing = !strcmp( cmd, "click" )  ||  !strcmp( cmd, "hover" )  ||  !strcmp( cmd, "wheel" )  ||  !strcmp( cmd, "drag" );
	scr_coord at;
	if(  pointing  ) {
		arg = aim( arg, at, acted_on, buf );
		if(  !arg  ) {
			return true;
		}
		while(  *arg == ' '  ) {
			arg++;
		}
	}

	if(  !strcmp( cmd, "help" )  ||  !*cmd  ) {
		buf.append( help_text );
	}
	else if(  !strcmp( cmd, "look" )  ) {
		listing( buf, 0, -1 );
	}
	else if(  !strcmp( cmd, "windows" )  ) {
		listing( buf, UINT32_MAX, -1 );
	}
	else if(  !strcmp( cmd, "win" )  ) {
		a11y_tree_t tree;
		if(  !win_a11y_walk( atoi( arg ), tree )  ) {
			buf.printf( "error: no window %d\n", atoi( arg ) );
		}
		else {
			listing( buf, UINT32_MAX, atoi( arg ) );
		}
	}
	else if(  !strcmp( cmd, "click" )  ) {
		if(  *arg  &&  strcmp( arg, "right" )  ) {
			buf.append( "error: click TARGET [right]\n" );
			return true;
		}
		queue_click( at, *arg != 0 );
		return false;
	}
	else if(  !strcmp( cmd, "hover" )  ) {
		queue( SIM_MOUSE_MOVE, SIM_MOUSE_MOVED, at, 0, STEP_MS );
		return false;
	}
	else if(  !strcmp( cmd, "wheel" )  ) {
		char dir[16] = "";
		int k = 3;
		if(  sscanf( arg, "%15s %d", dir, &k ) < 1  ||  (strcmp( dir, "up" )  &&  strcmp( dir, "down" ))  ) {
			buf.append( "error: wheel TARGET up|down [K]\n" );
			return true;
		}
		queue( SIM_MOUSE_MOVE, SIM_MOUSE_MOVED, at, 0, STEP_MS );
		for(  int i = 0;  i < clamp( k, 1, 50 );  i++  ) {
			queue( SIM_MOUSE_BUTTONS, !strcmp( dir, "up" ) ? SIM_MOUSE_WHEELUP : SIM_MOUSE_WHEELDOWN, at, 0, STEP_MS );
		}
		return false;
	}
	else if(  !strcmp( cmd, "drag" )  ) {
		scr_coord to;
		int to_window;
		if(  !aim( arg, to, to_window, buf )  ) {
			return true;
		}
		// press, move in steps as a hand would, release
		queue_press( at, false );
		for(  int i = 1;  i <= 8;  i++  ) {
			const scr_coord p( at.x + (to.x - at.x) * i / 8, at.y + (to.y - at.y) * i / 8 );
			queue( SIM_MOUSE_MOVE, SIM_MOUSE_MOVED, p, MOUSE_LEFTBUTTON, STEP_MS );
		}
		queue_release( to, false );
		return false;
	}
	else if(  !strcmp( cmd, "key" )  ) {
		uint16 mod = 0;
		const char *k = arg;
		for(  bool more = true;  more;  ) {
			more = false;
			if(  !STRNICMP( k, "ctrl+", 5 )  ) { mod |= SIM_KEYMOD_CTRL; k += 5; more = true; }
			if(  !STRNICMP( k, "shift+", 6 )  ) { mod |= SIM_KEYMOD_SHIFT; k += 6; more = true; }
		}
		unsigned long code = 0;
		for(  const key_name_t &kn : key_names  ) {
			if(  !STRICMP( k, kn.name )  ) {
				code = kn.code;
			}
		}
		if(  !code  &&  k[0]  &&  !k[1]  ) {
			code = (unsigned char)k[0];
			// a control key arrives as its control character, as the backends send it
			if(  (mod & SIM_KEYMOD_CTRL)  &&  isalpha( (int)code )  ) {
				code &= 31;
			}
		}
		if(  !code  ) {
			buf.printf( "error: unknown key %s\n", k );
		}
		else {
			queue_key( code, mod );
			return false;
		}
	}
	else if(  !strcmp( cmd, "type" )  ) {
		typed = arg;
		queue( SIM_STRING, 0, mouse, 0, STEP_MS );
		pending.back().ev.ptr = &typed[0];
		return false;
	}
	else if(  !strcmp( cmd, "wait" )  ) {
		queue( SIM_NOEVENT, 0, mouse, 0, max( 0, atoi( arg ) ) );
		return false;
	}
	else if(  !strcmp( cmd, "map" )  ||  !strcmp( cmd, "grid" )  ) {
		draw_map( buf, !strcmp( cmd, "map" ) );
	}
	else if(  !strcmp( cmd, "shot" )  ) {
		static int shots = 0;
		dr_chdir( env_t::user_dir );
		dr_mkdir( SCREENSHOT_PATH );
		char name[64];
		sprintf( name, SCREENSHOT_PATH_X "a11y-%03d.png", shots++ );
		if(  gfx->take_screenshot( scr_rect( scr_coord( 0, 0 ), gfx->get_screen_size() ), name )  ) {
			buf.printf( "%s%s\n", env_t::user_dir, name );
		}
		else {
			buf.append( "error: screenshot failed\n" );
		}
	}
	else {
		buf.printf( "error: unknown command %s (try help)\n", cmd );
	}
	return true;
}


std::string path(const char *name)
{
	return std::string( mailbox ) + PATH_SEPARATOR + name;
}


void write_reply(const cbuffer_t &buf)
{
	const std::string tmp = path( "reply.tmp" );
	if(  FILE *f = dr_fopen( tmp.c_str(), "wb" )  ) {
		fwrite( buf.get_str(), 1, buf.len(), f );
		fclose( f );
		dr_rename( tmp.c_str(), path( "reply" ).c_str() );
	}
}


/// reads a request, if there is one
void check_mailbox()
{
	const std::string req = path( "request" );
	FILE *f = dr_fopen( req.c_str(), "rb" );
	if(  !f  ) {
		return;
	}
	std::string line;
	char chunk[512];
	size_t n;
	while(  (n = fread( chunk, 1, sizeof(chunk), f )) > 0  ) {
		line.append( chunk, n );
	}
	fclose( f );
	dr_remove( req.c_str() );
	while(  !line.empty()  &&  (line.back() == '\n'  ||  line.back() == '\r')  ) {
		line.pop_back();
	}

	reply.clear();
	acted_on = -1;
	if(  run( line.c_str(), reply )  ) {
		write_reply( reply );
	}
	else {
		reply_pending = true;
		first_new_window = win_a11y_last_id() + 1;
	}
}

} // namespace


void a11y_init(const char *dir, bool oracle_)
{
	mailbox = dir;
	oracle = oracle_;
	dr_mkdir( dir );
}


bool a11y_poll(sys_event_t &ev)
{
	if(  !mailbox  ) {
		return false;
	}
	const uint32 now = dr_time();
	if(  !pending.empty()  ) {
		if(  (sint32)(now - pending.front().at) < 0  ) {
			return false;
		}
		const pending_event_t p = pending.remove_first();
		if(  pending.empty()  ) {
			reply_at = now + SETTLE_MS;
		}
		if(  p.ev.type == SIM_NOEVENT  ) {
			return false;
		}
		ev = p.ev;
		return true;
	}
	if(  reply_pending  ) {
		// what the input did shows once a loading screen it brought up is gone
		cbuffer_t loading;
		if(  loadingscreen_t::describe( loading )  ) {
			reply_at = now + SETTLE_MS;
		}
		else if(  (sint32)(now - reply_at) >= 0  ) {
			reply_pending = false;
			reply.clear();
			// the windows the input opened, or else the one it acted on
			listing( reply, first_new_window, win_a11y_last_id() < first_new_window ? acted_on : -1 );
			write_reply( reply );
		}
		return false;
	}
	if(  (sint32)(now - next_check) >= 0  ) {
		next_check = now + 20;
		check_mailbox();
	}
	return false;
}
