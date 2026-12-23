
/* This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#if defined(_MSC_VER)  &&  defined(DEBUG)
// Console window on MSVC debug builds
#pragma comment(linker, "/SUBSYSTEM:CONSOLE")
#endif

#include <signal.h>
#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <new>

#include "pathes.h"

#include "simmain.h"
#include "world/simworld.h"
#include "simware.h"
#include "display/simview.h"
#include "display/viewport.h"
#include "gui/simwin.h"
#include "gui/a11y.h"
#include "gui/gui_theme.h"
#include "gui/messagebox.h"
#include "simhalt.h"
#include "simconvoi.h"
#include "simfab.h"
#include "display/simimg.h"
#include "simcolor.h"
#include "simskin.h"
#include "simconst.h"
#include "ground/boden.h"
#include "ground/wasser.h"
#include "world/rotation_check.h"
#include "world/save_check.h"
#include "world/simcity.h"
#include "player/simplay.h"
#include "player/ai_scripted.h"
#include "player/finance.h"
#include "player/ai_policy.h"
#include "simsound.h"
#include "simintr.h"
#include "simloadingscreen.h"
#include "simticker.h"
#include "simmesg.h"
#include "tool/simmenu.h"
#include "siminteraction.h"
#include "simtypes.h"
#include "simachievements.h"

#include "sys/simsys.h"
#include "display/simgraph.h"
#include "simevent.h"

#include "simversion.h"

#include "gui/banner.h"
#include "gui/pakselector.h"
#include "gui/pakinstaller.h"
#include "gui/welt.h"
#include "gui/help_frame.h"
#include "gui/sprachen.h"
#include "gui/climates.h"
#include "gui/messagebox.h"
#include "gui/loadsave_frame.h"
#include "gui/loadfont_frame.h"
#include "gui/load_relief_frame.h"
#include "gui/scenario_frame.h"

#include "obj/baum.h"
#include "obj/wolke.h"

#include "utils/simstring.h"
#include "utils/searchfolder.h"
#include "io/rdwr/compare_file_rd_stream.h"

#include "network/network.h" // must be before any "windows.h" is included via bzlib2.h ...
#include "dataobj/loadsave.h"
#include "tool/simtool.h"
#include "dataobj/environment.h"
#include "dataobj/pakset_manager.h"
#include "dataobj/tabfile.h"
#include "dataobj/scenario.h"
#include "dataobj/settings.h"
#include "dataobj/translator.h"
#include "network/pakset_info.h"

#include "descriptor/reader/obj_reader.h"
#include "descriptor/sound_desc.h"
#include "descriptor/ground_desc.h"

#include "music/music.h"
#include "sound/sound.h"

#include "utils/cbuffer.h"
#include "utils/simrandom.h"
#include "utils/unicode.h"

#include "builder/vehikelbauer.h"
#include "script/script.h"
#include "script/script_tool_manager.h"

#include "vehicle/vehicle.h"
#include "vehicle/simroadtraffic.h"

#include "simsocial.h"

#ifdef STEAM_BUILT
#include "../steam/steam_iface.h"
#endif

using std::string;


#ifdef DEBUG
/* diagnostic routine:
 * show the size of several internal structures
 */
static void show_sizes()
{
	log_t::level_t old_level = env_t::verbose_debug;
	env_t::verbose_debug = log_t::LEVEL_MSG;

	DBG_MESSAGE("Debug", "size of structures");
	DBG_MESSAGE("sizes", "size of pointer %i", sizeof(void*));

	DBG_MESSAGE("sizes", "koord: %d", sizeof(koord));
	DBG_MESSAGE("sizes", "koord3d: %d", sizeof(koord3d));
	DBG_MESSAGE("sizes", "ribi_t::ribi: %d", sizeof(ribi_t::ribi));
	DBG_MESSAGE("sizes", "halthandle_t: %d\n", sizeof(halthandle_t));

	DBG_MESSAGE("sizes", "obj_t: %d", sizeof(obj_t));
	DBG_MESSAGE("sizes", "gebaeude_t: %d", sizeof(gebaeude_t));
	DBG_MESSAGE("sizes", "baum_t: %d", sizeof(baum_t));
	DBG_MESSAGE("sizes", "wolke_t: %d", sizeof(wolke_t));
	DBG_MESSAGE("sizes", "weg_t: %d", sizeof(weg_t));
	DBG_MESSAGE("sizes", "private_car_t: %d\n", sizeof(private_car_t));

	DBG_MESSAGE("sizes", "objlist_t: %d", sizeof(objlist_t));
	DBG_MESSAGE("sizes", "grund_t: %d", sizeof(grund_t));
	DBG_MESSAGE("sizes", "boden_t: %d", sizeof(boden_t));
	DBG_MESSAGE("sizes", "wasser_t: %d", sizeof(wasser_t));
	DBG_MESSAGE("sizes", "planquadrat_t: %d\n", sizeof(planquadrat_t));
	DBG_MESSAGE("sizes", "planquadrat_t[100]: %d\n", sizeof(planquadrat_t[100]));

	DBG_MESSAGE("sizes", "ware_t: %d", sizeof(ware_t));
	DBG_MESSAGE("sizes", "vehicle_t: %d", sizeof(vehicle_t));
	DBG_MESSAGE("sizes", "haltestelle_t: %d\n", sizeof(haltestelle_t));

	DBG_MESSAGE("sizes", "karte_t: %d", sizeof(karte_t));
	DBG_MESSAGE("sizes", "player_t: %d\n", sizeof(player_t));
	env_t::verbose_debug = old_level;
}
#endif


#if defined DEBUG || defined PROFILE
// render tests ...
static void show_times(karte_t *welt, main_view_t *view)
{
	intr_set_view(view);
	welt->set_fast_forward(true);
	intr_disable();

	dbg->message( "show_times()", "simple profiling of drawing routines" );
	int i;

	image_id img = ground_desc_t::outside->get_image(0,0);

	gfx->draw_color_img(img, 120, 100, 1, 0, 1 CLIP_NUM_DEFAULT);
	uint32 ms = dr_time();
	for (i = 0;  i < 6000000;  i++) {
		gfx->draw_img_aux( img, 50, 50, 0, 0, true  CLIP_NUM_DEFAULT);
	}
	dbg->message("show_times()", "draw_img_aux() %i iterations took %li ms", i, dr_time() - ms );

	image_id player_img = skinverwaltung_t::color_options->get_image_id(0);
	ms = dr_time();
	for (i = 0;  i < 1000000;  i++) {
		gfx->draw_color_img( player_img, 120, 100, i%15, 0, 1 CLIP_NUM_DEFAULT);
	}
	dbg->message("show_times()", "draw_color_img() with recolor %i iterations took %li ms", i, dr_time() - ms );

	ms = dr_time();
	for (i = 0;  i < 100000;  i++) {
		gfx->draw_color_img( img,        120, 100,  0, 1, 1 CLIP_NUM_DEFAULT);
		gfx->draw_color_img( player_img, 160, 150, 16, 1, 1 CLIP_NUM_DEFAULT);
	}
	dbg->message("show_times()", "draw_color_img() 3x %i iterations took %li ms", i, dr_time() - ms );

#if !defined(MULTI_THREAD)
	// will crash on GDI with threads ...
	ms = dr_time();
	for (i = 0;  i < 6000;  i++) {
		dr_prepare_flush();
		dr_flush();
	}
	dbg->message("show_times()", "dr_prepare_flush()/dr_flush() %i iterations took %li ms", i, dr_time() - ms );
#endif

	ms = dr_time();
	for (i = 0;  i < 300000;  i++) {
		gfx->draw_text_clipped_n(100, 120, "Dies ist ein kurzer Textetxt ...", 0, 0, false, -1 CLIP_NUM_DEFAULT);
	}
	dbg->message("show_times()", "draw_text_clipped_n() %i iterations took %li ms", i, dr_time() - ms );

	ms = dr_time();
	for (i = 0;  i < 300000;  i++) {
		gfx->draw_rect(100, 120, 300, 50, 0, false);
	}
	dbg->message("show_times()", "draw_rect() %i iterations took %li ms", i, dr_time() - ms );

	ms = dr_time();
	for (i = 0; i < 2000; i++) {
		view->display(true);
	}
	dbg->message("show_times()", "view->display(true) %i iterations took %li ms", i, dr_time() - ms );

	ms = dr_time();
	for (i = 0; i < 2000; i++) {
		view->display(true);
		win_display_flush(0.0);
	}
	dbg->message("show_times()", "view->display(true) and flush %i iterations took %li ms", i, dr_time() - ms );

	ms = dr_time();
	for (i = 0; i < 40000000/(int)weg_t::get_alle_wege().get_count(); i++) {
		for(weg_t * const w : weg_t::get_alle_wege() ) {
			grund_t *dummy;
			welt->lookup( w->get_pos() )->get_neighbour( dummy, invalid_wt, ribi_t::north );
		}
	}
	dbg->message("show_times()", "grund_t::get_neighbour() %i iterations took %li ms", i*weg_t::get_alle_wege().get_count(), dr_time() - ms );

	ms = dr_time();
	for (i = 0; i < 1000; i++) {
		welt->sync_step(100);
		welt->sync_step(100);
		welt->sync_step(100);
		welt->sync_step(100);
		welt->sync_step(100);
		welt->sync_step(100);
		welt->sync_step(100);
		welt->sync_step(100);
		welt->sync_step(100);
		welt->sync_step(100);
		welt->display(1000);
		welt->step();
	}
	dbg->message("show_times()", "welt->sync_step(200)*10/display(1000)/step %i iterations took %li ms", i, dr_time() - ms);

	ms = dr_time();
	for (i = 0; i < 2000; i++) {
		welt->sync_step(200);
		welt->display(200);
		welt->step();
	}
	dbg->message("show_times()", "welt->sync_step(200)/display(200)/step %i iterations took %li ms", i, dr_time() - ms );
}
#endif


// some routines for the modal display
static bool never_quit() { return false; }
static bool no_language() { return translator::get_language()!=-1; }
static utf16 testfor_this_character = 0;
static bool no_font() { return gfx->font_has_character(testfor_this_character); }
#if COLOUR_DEPTH != 0
static bool empty_objfilename() { return !env_t::pak_name.empty() ||  pakinstaller_t::finish_install; }
static bool finish_install() { return pakinstaller_t::finish_install; }
#endif


#if COLOUR_DEPTH != 0
/**
 * Show pak installer
 */
static void install_objfilename()
{
	DBG_DEBUG("", "env_t::reload_and_save_on_quit=%d", env_t::reload_and_save_on_quit);
#if !defined(USE_OWN_PAKINSTALL)  &&  defined(_WIN32)
	dr_download_pakset( env_t::base_dir, strcmp( env_t::base_dir, env_t::user_dir)==0 );  // windows
#else
	pakinstaller_t* sel = new pakinstaller_t();
	// notify gui to load list of paksets
	event_t ev;
	ev.ev_class = INFOWIN;
	ev.ev_code = WIN_OPEN;
	sel->infowin_event(&ev);

	destroy_all_win(true); // since eventually the successful load message is still there ....
	modal_dialogue(sel, magic_none, NULL, finish_install);
#endif
}


/**
* Show pak selector
*/
static sint16 ask_objfilename()
{
	pakselector_t* sel = new pakselector_t();
	// notify gui to load list of paksets
	event_t ev;
	ev.ev_class = INFOWIN;
	ev.ev_code  = WIN_OPEN;
	sel->infowin_event(&ev);
	sint16 entries = sel->get_entries_count();

	if(sel->has_pak()) {
		destroy_all_win(true); // since eventually the successful load message is still there ....
		modal_dialogue( sel, magic_none, NULL, empty_objfilename );
	}
	else {
		delete sel;
	}

	return entries;
}
#endif


/**
 * Show language selector
 */
static void ask_language()
{
	if(  gfx->get_screen_size().w==0  ) {
		// only console available ... => choose english for the moment
		dbg->warning( "ask_language", "No language selected, will use english!" );
		translator::set_language( "en" );
	}
	else {
		sprachengui_t* sel = new sprachengui_t();
		destroy_all_win(true); // since eventually the successful load message is still there ....
		modal_dialogue( sel, magic_none, NULL, no_language );
		destroy_win( sel );
	}
}


/**
 * This function will be set in the main function as the handler the runtime environment will
 * call in the case it lacks memory for new()
 */
NORETURN static void sim_new_handler()
{
	dbg->fatal("sim_new_handler()", "OUT OF MEMORY");
}


/// Helper class for retrieving command line arguments
struct args_t
{
public:
	args_t(int argc, char **argv) : argc(argc), argv(argv) {}

public:
	const char *gimme_arg(const char *arg, int off) const
	{
		for(  int i = 1;  i < argc;  i++  ) {
			if(strcmp(argv[i], arg) == 0  &&  i < argc - off  ) {
				return argv[i + off];
			}
		}
		return NULL;
	}

	bool has_arg(const char *arg) const { return gimme_arg(arg, 0) != NULL; }

private:
	int argc;
	char **argv;
};


void print_help()
{
	printf(
		"\n"
		"---------------------------------------\n"
		"  Simutrans " VERSION_NUMBER "\n"
		"  released " VERSION_DATE "\n"
		"  developed\n"
		"  by the Simutrans team.\n"
		"\n"
		"  Send feedback and questions to:\n"
		"  <markus@pristovsek.de>\n"
		"\n"
		"  Based on Simutrans 0.84.21.2\n"
		"  by Hansjörg Malthaner et. al.\n"
		"---------------------------------------\n"
		"command line parameters available: \n"
		" -a11y DIR          reads the screen out and takes input through files in DIR (absolute)\n"
		" -a11y_oracle       with -a11y, marks where the screen leaves out what the world has\n"
		" -addons             loads also addons (with -objects)\n"
		" -async              asynchronous images, only for SDL\n"
		" -borderless         emulate fullscreen as borderless window\n"
		" -use_hw             hardware double buffering, only for SDL\n"
		" -debug NUM          enables debugging (1..5) Append p to show pak details\n"
		" -easyserver         set up every for server (query own IP, port forwarding)\n"
		" -freeplay           play with endless money\n"
		" -fullscreen         starts simutrans in fullscreen mode\n"
		" -fps COUNT          framerate (from 5 to 100)\n"
		" -fast               run flat out: fast-forward with no inter-tick delay\n"
		" -h | -help | --help displays this help\n"
		" -lang CODE          starts with specified language\n"
		" -load NAME          loads savegame with name 'NAME' from Simutrans 'save' directory\n"
		" -log                enables logging to file 'simu.log'\n"
		" -savecheck [NAME]   with -load, checks the savegame against the pakset, like fsck\n"
		"                     a file system, and quits; with NAME, repairs it and saves\n"
		"                     it as 'NAME'\n"
#ifdef SYSLOG
		" -syslog             enable logging to syslog\n"
		"                     mutually exclusive with -log\n"
		" -tag TAG            sets syslog tag (default 'simutrans')\n"
#endif
		" -mute               mute all sounds\n"
		" -noaddons           does not load any addon (default)\n"
		" -nomidi             turns off background music\n"
		" -nosound            turns off ambient sounds\n"
		" -objects DIR/       loads the pakset in specified directory\n"
		" -set_pakdir DIR     loads the pakset in specified directory\n"
		" -pause              starts game with paused after loading\n"
		"                     a server will pause if there are no clients\n"
		" -res N              starts in specified resolution: \n"
		"                      1=640x480, 2=800x600, 3=1024x768, 4=1280x1024\n"
		" -scenario NAME      Load scenario NAME\n"
		" -screensize WxH     set screensize to width W and height H\n"
		" -server [PORT]      starts program as server (for network game)\n"
		"                     without port specified uses 13353\n"
		" -announce           Enable server announcements\n"
		" -autodpi            Automatic screen scaling for high DPI screens\n"
		" -screen_scale N     Manual screen scaling to N percent (0=off)\n"
		"                     Ignored when -autodpi is specified\n"
		" -server_dns FQDN/IP FQDN or IP address of server for announcements\n"
		" -server_name NAME   Name of server for announcements\n"
		" -server_admin_pw PW password for server administration\n"
		" -listserver HOST    Override the listserver address used for announce/server-list\n"
		"                     (host[:port]; default uses ANNOUNCE_SERVER1 with fallback chain)\n"
		" -ip_query_host HOST Override the external-IP query host used in easy_server mode\n"
		" -heavy NUM          enables heavy-mode debugging for network games. VERY SLOW!\n"
		" -set_basedir WD     Use WD as directory containing all constant data.\n"
		" -set_installdir WD  Use WD as directory for pakset download.\n"
		" -set_userdir WD     Use WD as directory for local user data.\n"
		" -singleuser         Save everything in data directory (portable version)\n"
#ifdef DEBUG
		" -sizes              Show current size of some structures\n"
#endif
		" -startyear N        start in year N\n"
		" -theme N            user directory containing theme files\n"
#ifdef MULTI_THREAD
		" -threads N          use N threads if possible\n"
#endif
		" -timeline           enables timeline\n"
#if defined DEBUG || defined PROFILE
		" -times              does some simple profiling\n"
#endif
		" -until YEAR.MONTH   quits when MONTH of YEAR starts\n"
	);
}


void setup_logging(const args_t &args)
{
	const char *version = "Simutrans version " VERSION_NUMBER " from " VERSION_DATE
#ifdef REVISION
		" r" QUOTEME(REVISION)
#endif
#ifdef GIT_HASH
		" hash " QUOTEME(GIT_HASH)
#endif
		"\n";

#ifdef SYSLOG
	bool cli_syslog_enabled = args.has_arg("-syslog");
	const char* cli_syslog_tag = args.gimme_arg("-tag", 1);
#else
	bool cli_syslog_enabled = false;
	const char* cli_syslog_tag = NULL;
#endif

	env_t::verbose_debug = log_t::LEVEL_FATAL;

	if(  args.has_arg("-debug")  ) {
		const char *s = args.gimme_arg("-debug", 1);
		log_t::level_t level = log_t::LEVEL_DEBUG;
		if(s!=NULL  &&  s[0]>='0'  &&  s[0]<='9'  ) {
			env_t::pakset_debug = (s[1] == 'p');
			level = (log_t::level_t)clamp(atoi(s), (int)log_t::LEVEL_FATAL, (int)log_t::LEVEL_DEBUG);
		}
		env_t::verbose_debug = level;
	}

	if (  cli_syslog_enabled  ) {
		printf("syslog enabled\n");
		if (  cli_syslog_tag  ) {
			printf("Init logging with syslog tag: %s\n", cli_syslog_tag);
			init_logging( "syslog", true, true, version, cli_syslog_tag );
		}
		else {
			printf("Init logging with default syslog tag\n");
			init_logging( "syslog", true, true, version, "simutrans" );
		}
	}
	else if (args.has_arg("-log")) {
		dr_chdir( env_t::user_dir );
		char temp_log_name[256];
		const char *logname = "simu.log";
		if(  args.has_arg("-server")  ) {
			const char *p = args.gimme_arg("-server", 1);
			int portadress = p ? atoi( p ) : 13353;
			sprintf( temp_log_name, "simu-server%d.log", portadress==0 ? 13353 : portadress );
			logname = temp_log_name;
		}
		init_logging( logname, true, true, version, NULL );
	}
	else if (args.has_arg("-debug")) {
		init_logging( "stderr", true, true, version, NULL );
	}
	else {
		init_logging(NULL, false, false, version, NULL);
	}
}

// search for this in all possible pakset locations for the directory chkdir and take the first match
bool set_pakdir( const char *chkdir )
{
	if(  !chkdir  ||  !*chkdir  ) {
		return false;
	}

	char tmp[PATH_MAX];
	dr_chdir( env_t::base_dir );
	if( !dr_chdir( chkdir ) ) {
		dr_getcwd(tmp, lengthof(tmp));
		env_t::pak_dir = tmp;
		env_t::pak_dir += PATH_SEPARATOR;
		const char* new_name = strrchr(tmp, *PATH_SEPARATOR);
		env_t::pak_name = new_name+1;
		env_t::pak_name += PATH_SEPARATOR;
		return true;
	}
	dr_chdir( env_t::install_dir );
	if( !dr_chdir( chkdir ) ) {
		dr_getcwd(tmp, lengthof(tmp));
		env_t::pak_dir = tmp;
		env_t::pak_dir += PATH_SEPARATOR;
		const char* new_name = strrchr(tmp, *PATH_SEPARATOR);
		env_t::pak_name = new_name+1;
		env_t::pak_name += PATH_SEPARATOR;
		return true;
	}
	dr_chdir( env_t::user_dir );
	if(!dr_chdir( USER_PAK_PATH ) ) {
		if( !dr_chdir( chkdir ) ) {
			dr_getcwd(tmp, lengthof(tmp));
			env_t::pak_dir = tmp;
			env_t::pak_dir += PATH_SEPARATOR;
			const char* new_name = strrchr(tmp, *PATH_SEPARATOR);
			env_t::pak_name = new_name+1;
			env_t::pak_name += PATH_SEPARATOR;
			return true;
		}
	}
	return false;
}



// -ai_soak runs unattended, so a fatal error has to end the process.
// With a display, log_t::custom_fatal would wait for a key on its dialog.
// SIGABRT gives a non-zero exit status and a backtrace under gdb,
// as a failed assert does.
static void ai_soak_fatal(const char *message)
{
	fputs( message, stderr );
	fflush( stderr );
	abort();
}


// -ai_soak: one line per game month, so a log shows how far a run got.
// It goes to stderr whatever -debug says (dbg->message needs -debug 3).
// rng is the state of the game's random number generator: two runs with the
// same SIZE and SEED must print the same value on every line.
static void ai_soak_status(const karte_t *welt)
{
	int ais = 0; // computer players still alive; slots 0 and 1 are not AIs
	for(  int i = 2;  i < PLAYER_UNOWNED;  i++  ) {
		ais += welt->get_player(i) != NULL;
	}
	const uint32 month = welt->get_current_month();
	fprintf( stderr, "ai_soak: %04u.%02u convoys=%u halts=%u cities=%u ais=%d rng=%08x\n",
		month / 12, month % 12 + 1, welt->convoys().get_count(),
		haltestelle_t::get_alle_haltestellen().get_count(), welt->get_cities().get_count(),
		ais, get_random_seed() );
}


// -ai_soak: one line per AI with what it owns and its cash, to tell a script
// that builds from one that stalls.  The AIs are the players in slots 2 up.
static void ai_soak_players(const karte_t *welt)
{
	for(  int i = 2;  i < PLAYER_UNOWNED;  i++  ) {
		player_t *player = welt->get_player(i);
		if(  player == NULL  ) {
			continue;
		}
		uint32 halts = 0;
		for(  const halthandle_t &h : haltestelle_t::get_alle_haltestellen()  ) {
			halts += h->is_owner(player);
		}
		uint32 convoys = 0;
		for(  const convoihandle_t &cnv : welt->convoys()  ) {
			convoys += cnv->get_owner() == player;
		}
		const uint32 month = welt->get_current_month();
		// the year that just ended, in whole currency units
		const finance_t *f = player->get_finance();
		const double revenue  = f->get_history_veh_year( TT_ALL, 1, ATV_REVENUE ) / 100.0;
		const double running  = f->get_history_veh_year( TT_ALL, 1, ATV_RUNNING_COST ) / 100.0;
		const double upkeep   = f->get_history_veh_year( TT_ALL, 1, ATV_INFRASTRUCTURE_MAINTENANCE ) / 100.0;
		const double building = f->get_history_veh_year( TT_ALL, 1, ATV_CONSTRUCTION_COST ) / 100.0;
		const double vehicles = f->get_history_veh_year( TT_ALL, 1, ATV_NEW_VEHICLE ) / 100.0;
		fprintf( stderr, "ai_soak: %04u.%02u player %d (type %d) halts=%u convoys=%u cash=%.0f wealth=%.0f"
			" revenue=%.0f running=%.0f upkeep=%.0f building=%.0f vehicles=%.0f\n",
			month / 12, month % 12 + 1, i, player->get_ai_id(), halts, convoys,
			player->get_account_balance_as_double(), f->get_netwealth() / 100.0,
			revenue, running, upkeep, building, vehicles );
	}
}


// -ai_snapshot: screenshot the view centred on the newest halt of any AI
// (or leave the view where it is if there is none yet).  The files are
// screenshot/aisoak-YYYY.MM-map.png under the user directory.  If a window is
// open (a script error opens one) it is shot as it stands first, as
// ...-windows.png, then every window is closed and the map shot again.
static void ai_soak_screenshot(const karte_t *welt, const char *what, const char *where)
{
	const uint32 month = welt->get_current_month();
	char name[64];
	sprintf( name, SCREENSHOT_PATH_X "aisoak-%04u.%02u-%s.png", month / 12, month % 12 + 1, what );
	const bool ok = gfx->take_screenshot( scr_rect( scr_coord(0, 0), gfx->get_screen_size() ), name );
	fprintf( stderr, "ai_soak: %04u.%02u snapshot %s %s at %s\n", month / 12, month % 12 + 1,
		ok ? "saved" : "FAILED", name, where );
}


// -ai_snapshot: the info windows that embed a small world view (halt, convoy,
// factory), each shot on its own as screenshot/aisoak-YYYY.MM-view-NAME.png,
// to see how world_view_t lays out the tiles around its target.
static void ai_soak_view_window(const karte_t *welt, const char *name, const char *where)
{
	gui_frame_t *const win = win_get_top();
	if(  win  ) {
		win_set_pos( win, scr_coord( 8, 40 ) );
		intr_refresh_display( true );
		const uint32 month = welt->get_current_month();
		char file[64];
		sprintf( file, SCREENSHOT_PATH_X "aisoak-%04u.%02u-view-%s.png", month / 12, month % 12 + 1, name );
		const bool ok = gfx->take_screenshot( scr_rect( scr_coord( 8, 40 ), win->get_windowsize() ), file );
		fprintf( stderr, "ai_soak: %04u.%02u snapshot %s %s at %s\n", month / 12, month % 12 + 1,
			ok ? "saved" : "FAILED", file, where );
	}
	destroy_all_win( true );
}


// -ai_snapshot: the main view's picture of the same area as the small view of
// a static target, shot as ...-view-NAME-main.png, to compare the two.  The
// target tile goes where world_view_t puts it, so the area is the one the
// small view shows.
static void ai_soak_view_main(karte_t *welt, const koord3d &pos, const char *name)
{
	const sint16 raster = gfx->get_base_tile_raster_width();
	// the view is drawn inside a one pixel frame
	const scr_size size( max( 64, raster ) - 2, max( 56, raster * 7 / 8 ) - 2 );
	welt->get_viewport()->change_world_position( pos );
	// the main view only repaints what a tile covers, so the pixels between
	// the diamonds of a pakset without hex tiles are those of the last frame;
	// the small view paints the background there
	gfx->draw_rect( 0, 0, gfx->get_screen_size().w, gfx->get_screen_size().h, env_t::background_color, true );
	intr_refresh_display( true );
	const scr_coord canvas = welt->get_viewport()->get_screen_coord( pos, koord( 0, 0 ) );
	const uint32 month = welt->get_current_month();
	char file[64];
	sprintf( file, SCREENSHOT_PATH_X "aisoak-%04u.%02u-view-%s-main.png", month / 12, month % 12 + 1, name );
	const bool ok = gfx->take_screenshot( scr_rect( canvas + scr_coord( -(size.w - raster) / 2, raster - size.h ), size ), file );
	fprintf( stderr, "ai_soak: %04u.%02u snapshot %s %s at %s\n", month / 12, month % 12 + 1,
		ok ? "saved" : "FAILED", file, pos.get_str() );
}


static void ai_soak_view_snapshots(karte_t *welt, const halthandle_t *newest)
{
	if(  newest  ) {
		ai_soak_view_main( welt, (*newest)->get_basis_pos3d(), "halt" );
		(*newest)->open_info_window();
		ai_soak_view_window( welt, "halt", (*newest)->get_basis_pos3d().get_str() );
	}
	for(  const convoihandle_t &cnv : welt->convoys()  ) {
		if(  cnv->get_owner()->get_player_nr() < 2  ||  cnv->in_depot()  ) {
			continue;
		}
		cnv->open_info_window();
		ai_soak_view_window( welt, "convoy", cnv->front()->get_pos().get_str() );
		break;
	}
	if(  !welt->get_fab_list().empty()  ) {
		fabrik_t *const fab = welt->get_fab_list()[0];
		ai_soak_view_main( welt, fab->get_pos(), "factory" );
		fab->open_info_window();
		ai_soak_view_window( welt, "factory", fab->get_pos().get_str() );
	}
}


// -ai_snapshot: the main view centred on @p pos, as ...-WHAT.png.
static void ai_soak_shoot_at(karte_t *welt, const koord3d &pos, const char *what)
{
	welt->get_viewport()->change_world_position( pos );
	intr_refresh_display( true );
	ai_soak_screenshot( welt, what, pos.get_str() );
}


// -ai_snapshot: the busiest part of the AIs' network, zoomed out round the
// AI halt with the most AI halts near it, as ...-overview.png.  The middle
// of the box the halts span would often be sea or empty land between towns.
static void ai_soak_overview(karte_t *welt)
{
	const uint32 near = 16; // about half the zoomed-out view
	vector_tpl<koord3d> halts;
	for(  const halthandle_t &h : haltestelle_t::get_alle_haltestellen()  ) {
		if(  h->get_owners() & ~3  ) { // an AI owns it
			halts.append( h->get_basis_pos3d() );
		}
	}
	const koord3d *busiest = NULL;
	uint32 most = 0;
	for(  const koord3d &k : halts  ) {
		uint32 count = 0;
		for(  const koord3d &n : halts  ) {
			count += koord_distance( k, n ) <= near;
		}
		if(  count > most  ) {
			busiest = &k;
			most = count;
		}
	}
	if(  busiest  ) {
		int steps = 0;
		while(  steps < 2  &&  win_change_zoom_factor( false )  ) {
			steps++;
		}
		ai_soak_shoot_at( welt, *busiest, "overview" );
		while(  steps-- > 0  ) {
			win_change_zoom_factor( true );
		}
	}
}


// -ai_snapshot: the main view centred on the first AI convoy that has stood
// blocked for two months, as ...-stuck.png, to see what blocks it.
static void ai_soak_stuck(karte_t *welt)
{
	for(  const convoihandle_t &cnv : welt->convoys()  ) {
		const convoi_t::states state = (convoi_t::states)cnv->get_state();
		if(  cnv->get_owner()->get_player_nr() >= 2  &&  !cnv->in_depot()
			&&  (state == convoi_t::WAITING_FOR_CLEARANCE_TWO_MONTHS  ||  state == convoi_t::CAN_START_TWO_MONTHS)  ) {
			ai_soak_shoot_at( welt, cnv->front()->get_pos(), "stuck" );
			return;
		}
	}
}


static void ai_soak_snapshot(karte_t *welt)
{
	const halthandle_t *newest = NULL;
	for(  const halthandle_t &h : haltestelle_t::get_alle_haltestellen()  ) {
		if(  h->get_owners() & ~3  ) { // an AI owns it
			newest = &h;
		}
	}
	if(  newest  ) {
		welt->get_viewport()->change_world_position( (*newest)->get_basis_pos3d() );
	}
	const char *where = newest ? (*newest)->get_basis_pos3d().get_str() : "(no AI halt)";
	intr_refresh_display( true );
	if(  win_get_open_count() > 0  ) {
		ai_soak_screenshot( welt, "windows", where );
		destroy_all_win( true );
		intr_refresh_display( true );
	}
	ai_soak_screenshot( welt, "map", where );
	ai_soak_overview( welt );
	ai_soak_stuck( welt );
	ai_soak_view_snapshots( welt, newest );
}


// -ai_soak: one line in the month an AI goes bankrupt, i.e. its slot empties.
static void ai_soak_bankruptcies(const karte_t *welt, bool alive[PLAYER_UNOWNED])
{
	for(  int i = 2;  i < PLAYER_UNOWNED;  i++  ) {
		const bool now = welt->get_player(i) != NULL;
		if(  alive[i]  &&  !now  ) {
			const uint32 month = welt->get_current_month();
			fprintf( stderr, "ai_soak: %04u.%02u player %d bankrupt\n", month / 12, month % 12 + 1, i );
		}
		alive[i] = now;
	}
}


// -ai_soak: what each AI convoy earned in the month that just ended and what
// it is worth, one ai_convoy line each; tools/ai_learn.py adds them up per
// link from the convoy ids of the ai_line lines.
static void ai_soak_convoys(const karte_t *welt)
{
	const uint32 month = welt->get_current_month() - 1;
	for(  const convoihandle_t &cnv : welt->convoys()  ) {
		const player_t *owner = cnv->get_owner();
		if(  owner  &&  owner->get_player_nr() >= 2  &&  owner->get_player_nr() < PLAYER_UNOWNED  ) {
			fprintf( stderr, "ai_convoy: %04u.%02u player %d id=%u profit=%.0f value=%.0f\n",
				month / 12, month % 12 + 1, owner->get_player_nr(), cnv.get_id(),
				cnv->get_finance_history( 1, convoi_t::CONVOI_PROFIT ) / 100.0, cnv->calc_restwert() / 100.0 );
		}
	}
}


static volatile sig_atomic_t ai_soak_stop = 0;

static void ai_soak_signal(int)
{
	ai_soak_stop = 1;
}


// -ai_soak: run the world one game month at a time, with a status line after
// each.  interactive() sets quit_simutrans whenever it reaches the month it
// was given, so that flag only stands once the last one is done.
// Without snapshots nothing is drawn, so the months are stepped directly:
// the same steps as interactive() in fast forward, without its clock.
// That loop reads no events, so it takes SIGTERM and SIGINT itself.
// The world it ends with goes to ai_soak.sve in the user dir.
// -ai_snapshot takes screenshots every @p snapshot_months months (0: never)
// and in the last month.
static void ai_soak_run(karte_t *welt, uint32 quit_month, uint32 snapshot_months)
{
	if(  snapshot_months  ) {
		// no night and no cost labels in the pictures
		env_t::night_shift = false;
		env_t::daynight_level = 0;
		env_t::show_money_message = 2;
	}
	else {
		signal( SIGTERM, ai_soak_signal );
		signal( SIGINT, ai_soak_signal );
	}
	bool alive[PLAYER_UNOWNED] = {};
	ai_soak_bankruptcies( welt, alive );
	ai_soak_status( welt );
	while(  !env_t::quit_simutrans  &&  welt->get_current_month() < quit_month  ) {
		const uint32 next_month = welt->get_current_month() + 1;
		if(  snapshot_months  ) {
			if(  welt->interactive( next_month )  ) {
				break; // stopped from outside, e.g. by SIGTERM
			}
		}
		else {
			while(  welt->get_current_month() < next_month  &&  !ai_soak_stop  ) {
				welt->step_unattended();
			}
			if(  ai_soak_stop  ) {
				break;
			}
		}
		ai_soak_convoys( welt );
		ai_soak_bankruptcies( welt, alive );
		ai_soak_status( welt );
		const uint32 month = welt->get_current_month();
		const bool last = month >= quit_month;
		if(  month % 12 == 0  ||  last  ) {
			ai_soak_players( welt );
		}
		if(  snapshot_months  &&  (month % snapshot_months == 0  ||  last)  ) {
			ai_soak_snapshot( welt );
		}
		env_t::quit_simutrans = false;
	}
	dr_chdir( env_t::user_dir );
	welt->save( "ai_soak.sve", true, true );
	env_t::quit_simutrans = true;
}


// -heightfield: the base height of every tile, "W" for a water tile, "-"
// off the map, one "heightfield: ROW z,z,..." line per row, for
// tools/heightfield_import_test.py.
static void heightfield_dump(const karte_t *welt)
{
	for(  sint16 y = 0;  y < welt->get_size().y;  y++  ) {
		std::string row;
		for(  sint16 x = 0;  x < welt->get_size().x;  x++  ) {
			const grund_t *gr = welt->lookup_kartenboden( x, y );
			row += x > 0 ? "," : "";
			row += !gr ? std::string( "-" ) : gr->is_water() ? std::string( "W" ) : std::to_string( (int)gr->get_hoehe() );
		}
		fprintf( stderr, "heightfield: %d %s\n", (int)y, row.c_str() );
	}
}


// -mapstats: how many tiles of each climate the generated map has, one
// "mapstats: climate NAME COUNT" line per climate, for tools/mapgen_metrics.py.
static void mapstats_dump(const karte_t *welt)
{
	static const char *const names[MAX_CLIMATES] = {
		"water", "desert", "tropic", "mediterran", "temperate", "tundra", "rocky", "arctic"
	};
	uint32 count[MAX_CLIMATES] = { 0 };
	for(  sint16 y = 0;  y < welt->get_size().y;  y++  ) {
		for(  sint16 x = 0;  x < welt->get_size().x;  x++  ) {
			if(  welt->is_within_limits( x, y )  ) {
				count[welt->get_climate( koord( x, y ) )]++;
			}
		}
	}
	fprintf( stderr, "mapstats: size %d %d\n", (int)welt->get_size().x, (int)welt->get_size().y );
	for(  int cl = 0;  cl < MAX_CLIMATES;  cl++  ) {
		fprintf( stderr, "mapstats: climate %s %u\n", names[cl], (unsigned)count[cl] );
	}
}


// -saveroundtrip: the terrain of the world as "x,y field value" lines,
// one per corner height (visible and natural), water height and ground field.
static std::vector<std::string> terrain_lines(const karte_t *welt)
{
	static const char *const corner_names[] = { "E", "SE", "SW", "W", "NW", "NE" };
	std::vector<std::string> lines;
	for(  sint16 y = 0;  y < welt->get_size().y;  y++  ) {
		for(  sint16 x = 0;  x < welt->get_size().x;  x++  ) {
			const koord k( x, y );
			const grund_t *gr = welt->lookup_kartenboden( k );
			if(  !gr  ) {
				continue;
			}
			const std::string at = std::to_string( x ) + "," + std::to_string( y ) + " ";
			for(  int c = 0;  c < 6;  c++  ) {
				const hex_corner_t::type corner = (hex_corner_t::type)c;
				lines.push_back( at + corner_names[c] + " " + std::to_string( welt->lookup_hgt_nocheck( k, corner ) ) );
				lines.push_back( at + corner_names[c] + "-natural " + std::to_string( welt->lookup_natural_hgt_nocheck( k, corner ) ) );
			}
			lines.push_back( at + "water " + std::to_string( welt->get_water_hgt_nocheck( x, y ) ) );
			lines.push_back( at + "z " + std::to_string( gr->get_hoehe() ) );
			lines.push_back( at + "slope " + std::to_string( gr->get_grund_hang() ) );
			lines.push_back( at + "type " + std::to_string( gr->get_typ() ) );
			lines.push_back( at + "climate " + std::to_string( welt->get_climate( k ) ) );
			lines.push_back( at + "climate-corners " + std::to_string( welt->access( k )->get_climate_corners() ) );
		}
	}
	return lines;
}


// -saveroundtrip: every height slot of the vertex grid, visible and natural,
// those of vertices no tile has included.
static std::vector<sint8> vertex_slots(const karte_t *welt)
{
	std::vector<sint8> slots;
	for(  sint16 r = -1;  r <= welt->get_size().y;  r++  ) {
		for(  sint16 q = -1;  q < welt->get_size().x;  q++  ) {
			for(  hex_corner_t::type c : { hex_corner_t::E, hex_corner_t::SE }  ) {
				slots.push_back( welt->lookup_hgt_nocheck( koord( q, r ), c ) );
				slots.push_back( welt->lookup_natural_hgt_nocheck( koord( q, r ), c ) );
			}
		}
	}
	return slots;
}


// -saveroundtrip: raises one corner of some land tiles with the set-slope
// tool, so the natural heights differ from the visible ones there, saves
// the world to roundtrip.sve, loads it back and compares its terrain.
// One "roundtrip: mismatch" line per field that changed (the first 20),
// then a summary line, for tools/save_roundtrip_test.py.
// Last, turns the map all the way round and counts the height slots that changed.
static void save_roundtrip(karte_t *welt)
{
	int overlays = 0;
	for(  sint16 y = 0;  y < welt->get_size().y  &&  overlays < 16;  y += 3  ) {
		for(  sint16 x = 0;  x < welt->get_size().x  &&  overlays < 16;  x += 3  ) {
			const grund_t *gr = welt->lookup_kartenboden( x, y );
			if(  gr  &&  gr->get_typ() == grund_t::boden  &&  gr->get_grund_hang() == slope_t::flat
			     &&  tool_setslope_t::tool_set_slope_work( welt->get_public_player(), gr->get_pos(), encode_corners_hex(1, 0, 0, 0, 0, 0) ) == NULL  ) {
				overlays++;
			}
		}
	}

	// the corners the check of the natural heights rests on
	int off_natural = 0;
	for(  sint16 y = 0;  y < welt->get_size().y;  y++  ) {
		for(  sint16 x = 0;  x < welt->get_size().x;  x++  ) {
			if(  !welt->lookup_kartenboden( x, y )  ) {
				continue;
			}
			for(  int c = 0;  c < 6;  c++  ) {
				const hex_corner_t::type corner = (hex_corner_t::type)c;
				off_natural += welt->lookup_hgt_nocheck( koord( x, y ), corner ) != welt->lookup_natural_hgt_nocheck( koord( x, y ), corner );
			}
		}
	}

	const std::vector<std::string> before = terrain_lines( welt );
	welt->save( "roundtrip.sve", false, true );
	loadsave_t file;
	if(  file.rd_open( "roundtrip.sve" ) != loadsave_t::FILE_STATUS_OK  ) {
		dbg->fatal( "save_roundtrip()", "cannot read back roundtrip.sve" );
	}
	file.set_buffered( true );
	welt->load( &file );
	file.close();
	const std::vector<std::string> after = terrain_lines( welt );

	size_t mismatches = 0;
	for(  size_t i = 0;  i < before.size()  ||  i < after.size();  i++  ) {
		const std::string none( "(none)" );
		const std::string &b = i < before.size() ? before[i] : none;
		const std::string &a = i < after.size() ? after[i] : none;
		if(  a != b  ) {
			if(  mismatches++ < 20  ) {
				fprintf( stderr, "roundtrip: mismatch saved %s loaded %s\n", b.c_str(), a.c_str() );
			}
		}
	}
	fprintf( stderr, "roundtrip: %d corners off their natural height, %u fields, %u mismatches\n",
		off_natural, (unsigned)before.size(), (unsigned)mismatches );

	const std::vector<sint8> unturned = vertex_slots( welt );
	welt->rotate( 6 );
	const std::vector<sint8> turned = vertex_slots( welt );
	unsigned changed = 0;
	for(  size_t i = 0;  i < unturned.size();  i++  ) {
		changed += unturned[i] != turned[i];
	}
	fprintf( stderr, "roundtrip: %u height slots changed by a full turn\n", changed );
}


int simu_main(int argc, char** argv)
{
	std::set_new_handler(sim_new_handler);

	args_t args(argc, argv);

	// -a11y DIR: the screen as text and input from a program, through files
	// in DIR (gui/a11y.h, tools/a11y.py)
	if(  const char *dir = args.gimme_arg("-a11y", 1)  ) {
		a11y_init( dir, args.has_arg("-a11y_oracle") );
	}

	const bool ai_soak = args.has_arg("-ai_soak");
	if(  ai_soak  ) {
		log_t::set_fatal_hook( ai_soak_fatal );
		script_vm_t::ignore_pause_on_error = true;
	}
#ifdef DEBUG
	if (args.has_arg("-debug")) {
		// debug init messages
		env_t::verbose_debug = log_t::LEVEL_DEBUG;
		init_logging("stderr", true, true, "Preinit", NULL);
	}
#endif
	env_t::init();

	// you really want help with this?
	if (args.has_arg("-h") ||
			args.has_arg("-?") ||
			args.has_arg("-help") ||
			args.has_arg("--help")) {
		print_help();
		return EXIT_SUCCESS;
	}

	// only the specified pak conf should override this!
	sint8 pak_tile_height = TILE_HEIGHT_STEP;
	sint8 pak_height_conversion_factor = env_t::pak_height_conversion_factor;

	if( !dr_set_basedir(args.gimme_arg( "-set_basedir", 1 ), argv[0]) ) {
		dr_fatal_notify("Absolutely no base installation found.\nPlease download/install the complete base set!");
		return EXIT_FAILURE;
	}
	dr_chdir( env_t::base_dir );

	// parsing config/simuconf.tab to find out single user install
	bool found_settings = false;
	bool found_simuconf = false;
	bool not_portable = !args.has_arg("-singleuser");

	// only parse global config, if not force to portable by switch
	tabfile_t simuconf;
	char path_to_simuconf[24];
	// was  config/simuconf.tab
	sprintf( path_to_simuconf, "config%ssimuconf.tab", PATH_SEPARATOR );
	if(  simuconf.open( path_to_simuconf )  ) {
		tabfileobj_t contents;
		simuconf.read( contents );
		// use different save directories
		not_portable = !(contents.get_int( "singleuser_install", !not_portable )==1  ||  !not_portable);
		found_simuconf = true;
		simuconf.close();
	}

	if( !check_and_set_dir( args.gimme_arg( "-set_installdir", 1 ), "-set_installdir", env_t::install_dir ) ) {
		if( !check_and_set_dir( getenv( "SIMUTRANS_INSTALLDIR" ), "SIMUTRANS_INSTALLDIR", env_t::install_dir ) ) {
			if( !not_portable ) {
				// portable installation
				strcpy( env_t::install_dir, env_t::base_dir );
			}
			else {
				strcpy( env_t::install_dir, dr_query_installdir() );
			}
		}
	}

	if( !check_and_set_dir( args.gimme_arg( "-set_userdir", 1 ), "-set_userdir", env_t::user_dir ) ) {
		if( !check_and_set_dir( getenv( "SIMUTRANS_USERDIR" ), "SIMUTRANS_USERDIR", env_t::user_dir ) ) {
			if( !not_portable ) {
				strcpy( env_t::user_dir, env_t::base_dir );
			}
			else {
				strcpy( env_t::user_dir, dr_query_homedir() );
			}
		}
	}

	// create directory and subdirectories
	dr_mkdir(env_t::install_dir);
	dr_mkdir(env_t::user_dir);

	// set portable, if base dir and user dir were same
	not_portable &= strcmp( env_t::user_dir, env_t::base_dir )!=0;

	dr_chdir( env_t::user_dir );
	dr_mkdir("maps");
	dr_mkdir(SAVE_PATH);
	dr_mkdir(SCREENSHOT_PATH);

	setup_logging(args);

	// now read last setting (might be overwritten by the tab-files)
	{
		loadsave_t settings_file;
		if(  settings_file.rd_open("settings.xml") == loadsave_t::FILE_STATUS_OK  )  {
			found_settings = true;
			env_t::rdwr(&settings_file);
			env_t::default_settings.rdwr(&settings_file);
			settings_file.close();
			// reset to false (otherwise these settings will persist)
			env_t::default_settings.reset_after_global_settings_reload();
			env_t::server_announce = 0;
		}
	}

	sint16 disp_width = 0;
	sint16 disp_height = 0;
	sint16 fullscreen = WINDOWED;

	// continue parsing
	dr_chdir( env_t::base_dir );
	if(  found_simuconf  ) {
		if(simuconf.open(path_to_simuconf)) {
			// we do not allow to change the global font name
			std::string old_fontname = env_t::fontname;
			std::string old_soundfont_filename = env_t::soundfont_filename;
			std::string old_music_folder = env_t::music_folder;

			dbg->message("simu_main()", "Parsing %s%s", env_t::base_dir, path_to_simuconf);
			env_t::default_settings.parse_simuconf( simuconf, disp_width, disp_height, fullscreen, true );
			simuconf.close();
			// once more for the shipped settings: it writes env_t as the parse above did
			if(  simuconf.open(path_to_simuconf)  ) {
				env_t::shipped_settings.parse_simuconf( simuconf );
				simuconf.close();
			}

			if(  (old_soundfont_filename.length() > 0)  &&  (strcmp( old_soundfont_filename.c_str(), "Error" ) != 0)  ) {
				// We had a valid soundfont saved by the user, let's restore it
				env_t::soundfont_filename = old_soundfont_filename;
			}
			if(  !old_music_folder.empty()  ) {
				// same for the music folder chosen by the user
				env_t::music_folder = old_music_folder;
			}
			env_t::fontname = old_fontname;
		}
	}

	// a portable installation could have a personal simuconf.tab in the main dir of simutrans
	// otherwise it is in ~/simutrans/simuconf.tab
	env_t::pak_dir.clear();
	env_t::pak_name.clear();
	string obj_conf = string(env_t::user_dir) + "simuconf.tab";
	if (simuconf.open(obj_conf.c_str())) {
		dbg->message("simu_main()", "Parsing %s", obj_conf.c_str());
		env_t::default_settings.parse_simuconf( simuconf, disp_width, disp_height, fullscreen, true );
		simuconf.close();
	}

	// env: override previous settings
	if(  args.has_arg("-freeplay")  ) {
		env_t::default_settings.set_freeplay( true );
	}

#ifdef __ANDROID__
	// always save and reload on Android
	env_t::reload_and_save_on_quit = true;
#elif defined(STEAM_BUILT) && STEAM_BUILT != 0
	steam_install_workshop_items();
#endif

	// now set the desired objectfilename (override all previous settings)
	if(  const char *fn = args.gimme_arg("-set_pakdir", 1)  ) {
		if(!set_pakdir(fn)) {
			// try as absolute path
			char tmp[PATH_MAX];
			if( check_and_set_dir( fn, "-set_pakdir", tmp, "config/menuconf.tab" ) ) {
				env_t::pak_dir = tmp;
				// to be done => extrat pak name!!!
				const char *last_pathsep=0;
				for( char *c=tmp; c[0]>0; c++ ) {
					if( *c==*PATH_SEPARATOR ) {
						if( c[1]==0 ) {
							c[0] = 0;
							break;
						}
						last_pathsep = c+1;
					}
				}
				set_pakdir(last_pathsep);
			}
		}
		else {
			set_pakdir(fn);
		}
	}

	if(  env_t::pak_dir.empty()  ) {
		// old style (deprecated)
		if( const char* pak = args.gimme_arg( "-objects", 1 ) ) {
			set_pakdir(pak);
		}
	}

	if(  env_t::pak_name.empty()  ) {
		if(  const char *filename = args.gimme_arg("-load", 1)  ) {
			// try to get a pak file path from a savegame file
			// read pak_extension from file
			loadsave_t test;
			std::string fn = env_t::user_dir;
			fn += "save/";
			fn += filename;
			if(  test.rd_open(fn.c_str()) == loadsave_t::FILE_STATUS_OK  ) {
				// add pak extension
				const char *pak = test.get_pak_extension();
				if(  strcmp(pak,"(unknown)")!=0  ) {
					set_pakdir(pak);
				}
			}
		}
	}

	dr_chdir( env_t::base_dir );

	// Listserver/IP-query overrides must be applied before -easyserver,
	// which calls get_external_IP() during prepare_for_server.
	if(  const char *ref_str = args.gimme_arg("-listserver", 1)  ) {
		env_t::listserver = ref_str;
	}
	if(  const char *ref_str = args.gimme_arg("-ip_query_host", 1)  ) {
		env_t::ip_query_host = ref_str;
	}

	// starting a server?
	if(  args.has_arg("-easyserver")  ) {
		const char *p = args.gimme_arg("-easyserver", 1);
		int portadress = p ? atoi( p ) : 13353;
		if(  portadress!=0  ) {
			env_t::server_port = portadress;
		}
		// will fail fatal on the opening routine ...
		dbg->message( "simu_main()", "Server started on port %i", env_t::server_port );
		env_t::networkmode = network_init_server( env_t::server_port, env_t::listen );
		// query IP and try to open ports on router
		char IP[256], altIP[256];
		altIP[0] = 0;
		if(  prepare_for_server( IP, altIP, env_t::server_port )  ) {
			// we have forwarded a port in router, so we can continue
			env_t::server_dns = IP;
			if(  env_t::server_name.empty()  ) {
				env_t::server_name = std::string("Server at ")+IP;
			}
			env_t::server_announce = 1;
			env_t::easy_server = 1;
			env_t::server_dns = IP;
			env_t::server_alt_dns = altIP;
		}
	}

	// starting a server?
	if(  !env_t::server  ) {
		if(  args.has_arg("-server")  ) {
			const char *p = args.gimme_arg("-server", 1);
			int portadress = p ? atoi( p ) : 13353;
			if(  portadress!=0  ) {
				env_t::server_port = portadress;
			}
			// will fail fatal on the opening routine ...
			dbg->message( "simu_main()", "Server started on port %i", env_t::server_port );
			env_t::networkmode = network_init_server( env_t::server_port, env_t::listen );
		}
		else {
			// no announce for clients ...
			env_t::server_announce = 0;
		}
	}
	// enabling heavy-mode for debugging network games
	env_t::network_heavy_mode = 0;
	if(  args.has_arg("-heavy")  ) {
		int heavy = atoi(args.gimme_arg("-heavy", 1));
		env_t::network_heavy_mode = clamp(heavy, 0, 2);
	}

	DBG_MESSAGE("simu_main()", "Version:     " VERSION_NUMBER "  Date: " VERSION_DATE);
	DBG_MESSAGE("simu_main()", "Debuglevel:  %i", env_t::verbose_debug);
	DBG_MESSAGE("simu_main()", "base_dir:    %s", env_t::base_dir);
	DBG_MESSAGE("simu_main()", "install_dir: %s", env_t::install_dir);
	DBG_MESSAGE("simu_main()", "user_dir:    %s", env_t::user_dir);
	DBG_MESSAGE("simu_main()", "locale:      %s", dr_get_locale_string());

#ifdef DEBUG
	if (args.has_arg("-sizes")) {
		// show the size of some structures ...
		show_sizes();
	}
#endif

	static const sint16 resolutions[][2] = {
		{  640,  480 },
		{  800,  600 },
		{ 1024,  768 },
		{ 1280, 1024 },
		{  704,  560 } // try to force window mode with allegro
	};

	// likely only the program without graphics was downloaded
	if (args.has_arg("-res")) {
		const char* res_str = args.gimme_arg("-res", 1);
		const int res = *res_str - '1';

		switch (res) {
			case 0:
			case 1:
			case 2:
			case 3:
			case 4:
			case 5:
				fullscreen = (res<=4);
				disp_width  = resolutions[res][0];
				disp_height = resolutions[res][1];
				break;

			default:
				fprintf(stderr,
					"Invalid resolution, argument must be in 1..5\n"
					"1=640x480, 2=800x600, 3=1024x768, 4=1280x1024, 5=windowed\n"
				);
				return EXIT_FAILURE;
		}
	}

	if ( !fullscreen ) {
		fullscreen = args.has_arg("-fullscreen") ? FULLSCREEN : WINDOWED;
	}
	if ( !fullscreen ) {
		fullscreen = args.has_arg("-borderless") ? BORDERLESS : WINDOWED;
	}
	if ( !fullscreen ) {
		fullscreen = env_t::fullscreen;
	}

	if(args.has_arg("-screensize")) {
		const char* res_str = args.gimme_arg("-screensize", 1);
		int n = 0;

		if (res_str != NULL) {
			n = sscanf(res_str, "%hdx%hd", &disp_width, &disp_height);
		}

		if (n != 2) {
			fprintf(stderr,
				"Invalid argument for -screensize option\n"
				"Argument must be of format like 800x600\n"
			);
			return EXIT_FAILURE;
		}
	}

	int parameter[2];
	parameter[0] = args.has_arg("-async");
	parameter[1] = args.has_arg("-use_hw");

	if (!dr_os_init(parameter)) {
		dr_fatal_notify("Failed to initialize backend.\n");
		return EXIT_FAILURE;
	}

	if (args.has_arg("-autodpi")) {
		dr_set_screen_scale(-1);
	}
	else if (const char* scaling = args.gimme_arg("-screen_scale", 1)) {
		if (scaling[0] >= '0' && scaling[0] <= '9') {
			dr_set_screen_scale(atoi(scaling));
		}
	}

	// Get optimal resolution.
	if (disp_width == 0 || disp_height == 0) {
		resolution const res = dr_query_screen_resolution();
		if (fullscreen != WINDOWED) {
			disp_width  = res.w;
			disp_height = res.h;
		}
		else {
			disp_width  = min(704, res.w);
			disp_height = min(560, res.h);
		}
	}

	simgraph_type_t preferred_renderer_type =
#if COLOUR_DEPTH == 0
		SIMGRAPH_TYPE_NULL;
#else
		SIMGRAPH_TYPE_SOFTWARE;
#endif

	gfx = simgraph_select(preferred_renderer_type);

	DBG_MESSAGE("simu_main()", "simgraph_init disp_width=%d, disp_height=%d, fullscreen=%d", disp_width, disp_height, fullscreen);
	if (!gfx || !gfx->init(scr_size(disp_width, disp_height), fullscreen)) {
		dbg->error("simu_main()", "Failed to initialize graphics system.");
		return EXIT_FAILURE;
	}

	const scr_size screen = gfx->get_screen_size();
	DBG_MESSAGE("simu_main()", ".. results in disp_width=%d, disp_height=%d", screen.w, screen.h);

	// now that the graphics system has already started
	// the saved colours can be converted to the system format
	gfx->env_t_rgb_to_system_colors();

	// parse colours now that the graphics system has started
	// default simuconf.tab
	if(  found_simuconf  ) {
		if(simuconf.open(path_to_simuconf)) {
			dbg->message("simu_main()", "Loading colours from %sconfig/simuconf.tab", env_t::base_dir);

			// we do not allow to change the global font name also from the pakset ...
			std::string old_fontname = env_t::fontname;

			env_t::default_settings.parse_colours( simuconf );
			simuconf.close();

			env_t::fontname = old_fontname;
		}
	}

	// a portable installation could have a personal simuconf.tab in the main dir of simutrans
	// otherwise it is in ~/simutrans/simuconf.tab
	obj_conf = string(env_t::user_dir) + "simuconf.tab";
	if (simuconf.open(obj_conf.c_str())) {
		dbg->message("simu_main()", "Parsing %s", obj_conf.c_str() );
		env_t::default_settings.parse_colours( simuconf );
		simuconf.close();
	}

	// prepare skins first
	bool themes_ok = false;
	if (const char* themestr = args.gimme_arg("-theme", 1)) {
		dr_chdir(env_t::user_dir);
		dr_chdir("themes");
		themes_ok = gui_theme_t::themes_init(themestr, true, false);
		if (!themes_ok) {
			dr_chdir(env_t::base_dir);
			dr_chdir("themes");
			themes_ok = gui_theme_t::themes_init(themestr, true, false);
		}
	}
	// next try the last used theme
	skinverwaltung_t::save_all_skins(); // save empty to have the pakset default
	if(  !themes_ok  &&  env_t::default_theme.c_str()!=NULL  ) {
		dr_chdir( env_t::user_dir );
		dr_remove("settings_old.xml");
		dr_rename("settings.xml", "settings_old.xml"); // or we are stuck on a broken theme forever
		dr_chdir( "themes" );
		themes_ok = gui_theme_t::themes_init( env_t::default_theme, true, false );
		if(  !themes_ok  ) {
			dr_chdir( env_t::base_dir );
			dr_chdir( "themes" );
			themes_ok = gui_theme_t::themes_init( env_t::default_theme, true, false );
		}
		dr_rename("settings_old.xml", "settings.xml"); // or we are stuck on a broken theme forever
	}
	// specified themes not found => try default themes
#if COLOUR_DEPTH != 0
	if(  !themes_ok  ) {
		dr_chdir( env_t::base_dir );
		dr_chdir( "themes" );
#ifndef __ANDROID__
		themes_ok = gui_theme_t::themes_init("themes.tab",true,false);
#else
		themes_ok = gui_theme_t::themes_init("theme-large.tab", true, false);
#endif
	}
	if(  !themes_ok  ) {
		dbg->fatal( "simu_main()", "No GUI themes found! Please re-install!" );
	}
	dr_chdir( env_t::base_dir );

	// The loading screen needs to be initialized
	gfx->set_cursor_visible(true);

	// if no object files given, we ask the user
	int retries=0;
	while(   env_t::pak_name.empty()  &&  retries < 2  ) {
		if(  ask_objfilename() == 0  ) {
			retries++;
		}
		if(  env_t::quit_simutrans  ) {
			gfx->exit();
			return EXIT_SUCCESS;
		}
		else if (env_t::pak_name.empty()) {
			// try to download missing paks
			install_objfilename(); // all other
		}
	}

#else
	// headless server
	dr_chdir( env_t::base_dir );
	if(  env_t::pak_name.empty()  ) {
		dr_fatal_notify(
			"*** No pak set found ***\n"
			"\n"
			"Please install a pak set and select it using the '-objects'\n"
			"command line parameter or the 'pak_file_path' simuconf.tab entry.");
		gfx->exit();
		return EXIT_FAILURE;
	}
#endif

	// check for valid pak path
	{
		FILE* const f = dr_fopen((env_t::pak_dir+"ground.Outside.pak").c_str(), "r");
		if(  !f  ) {
			cbuffer_t errmsg;
			errmsg.printf(
				"The file 'ground.Outside.pak' was not found in\n"
				"'%s'.\n"
				"This file is required for a valid pak set (graphics).\n"
				"Please install and select a valid pak set.",
				env_t::pak_dir.c_str());

			dr_fatal_notify(errmsg);
			gfx->exit();
			return EXIT_FAILURE;
		}
		fclose(f);
	}

	// now find the pak specific tab file ...
	obj_conf = env_t::pak_dir + "config" + PATH_SEPARATOR + "simuconf.tab";
	if (simuconf.open(obj_conf.c_str())) {
		env_t::default_settings.set_way_height_clearance( 0 );
		uint8 show_month = env_t::env_t::show_month;

		dbg->message("simu_main()", "Parsing %s", obj_conf.c_str());
		env_t::default_settings.parse_simuconf( simuconf );
		env_t::default_settings.parse_colours( simuconf );
		simuconf.close();
		// once more for the shipped settings: it writes env_t as the parse above did
		if(  simuconf.open(obj_conf.c_str())  ) {
			env_t::shipped_settings.set_way_height_clearance( 0 );
			env_t::shipped_settings.parse_simuconf( simuconf );
		}

		if (show_month != env_t::show_month) {
			dbg->warning("Parsing simuconf.tab", "Pakset %s defines show_month will be ignored!", env_t::pak_name.c_str());
		}
		env_t::show_month = show_month;

		pak_height_conversion_factor = env_t::pak_height_conversion_factor;
		pak_tile_height = TILE_HEIGHT_STEP;

		if(  env_t::default_settings.get_way_height_clearance() == 0  ) {
			// ok, set default as conversion factor
			env_t::default_settings.set_way_height_clearance( pak_height_conversion_factor );
		}
		if(  env_t::shipped_settings.get_way_height_clearance() == 0  ) {
			env_t::shipped_settings.set_way_height_clearance( pak_height_conversion_factor );
		}
		simuconf.close();
	}

	// and parse again the user settings
	obj_conf = string(env_t::user_dir) + "simuconf.tab";
	if (simuconf.open(obj_conf.c_str())) {

		dbg->message("simu_main()", "Parsing %s", obj_conf.c_str());
		env_t::default_settings.parse_simuconf( simuconf );
		env_t::default_settings.parse_colours( simuconf );

		simuconf.close();
	}

	// load with private addons (now in addons/pak-name either in simutrans main dir or in userdir)
	if(  args.gimme_arg("-objects", 1)  ||  args.gimme_arg("-set_pakdir", 1)  ) {
		if(args.has_arg("-addons")) {
			env_t::default_settings.set_with_private_paks( true );
		}
		if(args.has_arg("-noaddons")) {
			env_t::default_settings.set_with_private_paks( false );
		}
	}

	// parse ~/simutrans/pakxyz/config.tab"
	if(  env_t::default_settings.get_with_private_paks()  ) {
		obj_conf = string(env_t::user_dir) + "addons/" + env_t::pak_name + "config/simuconf.tab";

		if (simuconf.open(obj_conf.c_str())) {
			dbg->message("simu_main()", "Parsing %s", obj_conf.c_str());
			env_t::default_settings.parse_simuconf( simuconf );
			env_t::default_settings.parse_colours( simuconf );
			simuconf.close();
		}

		// and parse user settings again ...
		obj_conf = string(env_t::user_dir) + "simuconf.tab";
		if (simuconf.open(obj_conf.c_str())) {
			dbg->message("simu_main()", "Parsing %s", obj_conf.c_str());
			env_t::default_settings.parse_simuconf( simuconf );
			env_t::default_settings.parse_colours( simuconf );
			simuconf.close();
		}
	}

	// now (re)set the correct length and other pak set only settings
	env_t::pak_height_conversion_factor = pak_height_conversion_factor;
	TILE_HEIGHT_STEP = pak_tile_height;

	convoihandle_t::init( 1024 );
	linehandle_t::init( 1024 );
	halthandle_t::init( 1024 );

#ifdef MULTI_THREAD
	// set number of threads
	if(  const char *ref_str = args.gimme_arg("-threads", 1)  ) {
		uint8 want_threads = atoi(ref_str);
		env_t::num_threads = clamp<uint8>( want_threads, (uint8)1u, min(dr_get_max_threads(), MAX_THREADS) );
		env_t::num_threads = min( env_t::num_threads, MAX_THREADS );
		dbg->message("simu_main()","Requested %d threads.", env_t::num_threads );
	}
#else
	if(  env_t::num_threads > 1  ) {
		env_t::num_threads = 1;
		dbg->message("simu_main()","Multithreading not enabled: threads = %d ignored.", env_t::num_threads );
	}
#endif

	// just check before loading objects
	if(  !args.has_arg("-nosound")  &&  dr_init_sound()  ) {
		dbg->message("simu_main()","Reading sound data ...");
		sound_desc_t::init(env_t::pak_dir, std::string("addons") + PATH_SEPARATOR + env_t::pak_name);
	}
	else {
		sound_set_mute(true);
	}

	// Adam - Moved away loading from simu_main() and placed into translator for better modularization
	if(  !translator::load()  ) {
		// installation error: likely only program started
		dbg->fatal("simu_main()",
			"Unable to load any language files\n"
			"*** PLEASE INSTALL PROPER BASE FILES ***\n"
			"\n"
			"either run ./get_lang_files.sh\n"
			"\n"
			"or\n"
			"\n"
			"download a complete simutrans archive and put the text/ folder here."
		);
	}

	// use requested language (if available)
	if(  args.gimme_arg("-lang", 1)  ) {
		const char *iso = args.gimme_arg("-lang", 1);
		if(  strlen(iso)>=2  ) {
			translator::set_language( iso );
		}
		if(  translator::get_language()==-1  ) {
			dbg->fatal("simu_main()", "Illegal language definition \"%s\"", iso );
		}
		env_t::language_iso = translator::get_lang()->iso_base;
	}
	else if(  found_settings  ) {
		translator::set_language( env_t::language_iso );
	}

	// simgraph_init loads default fonts, now we need to load (if not set otherwise)
//	sprachengui_t::init_font_from_lang( strcmp(env_t::fontname.c_str(), FONT_PATH_X "prop.fnt")==0 );
	dr_chdir(env_t::base_dir);

	dbg->message("simu_main()","Reading city configuration ...");
	stadt_t::cityrules_init();

	dbg->message("simu_main()","Reading speedbonus configuration ...");
	vehicle_builder_t::speedbonus_init();

	dbg->message("simu_main()","Reading menu configuration ...");
	tool_t::init_menu();

	// loading all objects in the pak
	skinverwaltung_t::restore_all_skins(); // restore empty skins to have the pakset default
#ifdef DEBUG
	uint32 pakload_time = dr_time();
#endif
	pakset_manager_t::load_pakset(env_t::default_settings.get_with_private_paks());
#ifdef DEBUG
	pakload_time = dr_time() - pakload_time;
	DBG_DEBUG("simmain", "Loading paksets took %u ms", pakload_time);
#endif
	skinverwaltung_t::save_all_skins(); // save pakset default

	// load tool scripts
	dbg->message("simu_main()","Reading tool scripts ...");
	dr_chdir( env_t::base_dir );
	script_tool_manager_t::load_scripts((env_t::pak_dir + "tool/").c_str());
	if(  env_t::default_settings.get_with_private_paks()  ) {
		dr_chdir( env_t::user_dir );
		script_tool_manager_t::load_scripts(("addons/" + env_t::pak_name + "tool/").c_str());
	}

	dbg->message("simu_main()","Reading menu configuration ...");
	dr_chdir( env_t::base_dir );
	if (!tool_t::read_menu(env_t::pak_dir + "config/menuconf.tab")) {
		// Fatal error while reading menuconf.tab, we cannot continue!
		dbg->fatal(
			"Could not read %sconfig/menuconf.tab.\n"
			"This file is required for a valid pak set (graphics).\n"
			"Please install and select a valid pak set.",
			env_t::pak_dir.c_str());
	}

#if COLOUR_DEPTH != 0
	// reread theme
	dr_chdir( env_t::user_dir );
	dr_chdir( "themes" );

	themes_ok = gui_theme_t::themes_init( env_t::default_theme, true, false );
	if(  !themes_ok  ) {
		dr_chdir( env_t::base_dir );
		dr_chdir( "themes" );
		themes_ok = gui_theme_t::themes_init( env_t::default_theme, true, false );
	}
#endif
	dr_chdir( env_t::base_dir );

	if(  translator::get_language()==-1  ) {
		// try current language
		const char* loc = dr_get_locale();
		if(  loc==NULL  ||  !translator::set_language( loc )  ) {
			loc = dr_get_locale_string();
			if(  loc==NULL  ||  !translator::set_language( loc )  ) {
				ask_language();
			}
			else {
				sprachengui_t::init_font_from_lang();
			}
		}
		else {
			sprachengui_t::init_font_from_lang();
		}
	}

#if COLOUR_DEPTH != 0
	// now find out if there is a valid font
	{
		const utf8 *new_world = (const utf8 *)translator::translate("Beenden");
		size_t len;
		testfor_this_character = utf8_decoder_t::decode(new_world,len);
		if (!gfx->font_has_character(testfor_this_character)) {
			// not valid => show font selector
			loadfont_frame_t* sel = new loadfont_frame_t();
			destroy_all_win(true); // since eventually the successful load message is still there ....
			modal_dialogue(sel, magic_none, NULL, no_font);
			destroy_win(sel);
		}
	}
#endif

	bool new_world = true;
	std::string loadgame;

	bool pause_after_load = false;
	if(  args.has_arg("-pause")  ) {
		if( env_t::server ) {
			env_t::pause_server_no_clients = true;
		}
		else {
			pause_after_load = true;
		}
	}

	if(  args.has_arg("-load")  ) {
		cbuffer_t buf;
		dr_chdir( env_t::user_dir );
		/**
		 * Added automatic adding of extension
		 */
		const char *name = args.gimme_arg("-load", 1);
		if (strstart(name, "net:")) {
			buf.append( name );
		}
		else {
			buf.printf( SAVE_PATH_X "%s", searchfolder_t::complete(name, "sve").c_str() );
		}
		dbg->message("simu_main()", "Loading savegame \"%s\"", name );
		loadgame = buf;
		new_world = false;
	}

	// compare two savegames
	if (!new_world  &&  strstart(loadgame.c_str(), "net:")==NULL  &&  args.has_arg("-compare")) {
		cbuffer_t buf;
		dr_chdir( env_t::user_dir );

		const char *name = args.gimme_arg("-compare", 1);
		buf.printf( SAVE_PATH_X "%s", searchfolder_t::complete(name, "sve").c_str() );
		// open both files
		loadsave_t file1, file2;
		if (file1.rd_open(loadgame.c_str()) == loadsave_t::FILE_STATUS_OK  &&  file2.rd_open(buf) == loadsave_t::FILE_STATUS_OK) {
			karte_t *welt = new karte_t();

			compare_loadsave_t compare(&file1, &file2);
			welt->load(&compare);

			delete welt;
			file1.close();
			file2.close();
		}
	}

	// check a savegame against the pakset and quit;
	// placed before the code below renames the autosave to start from it
	if(  args.has_arg("-savecheck")  ) {
		dr_chdir( env_t::user_dir );
		const char *name = args.gimme_arg("-savecheck", 1);
		const bool repair = name  &&  *name != '-';

		karte_t *welt = new karte_t();
		bool ok = welt->load( loadgame.c_str() );
		if(  ok  ) {
			save_check( welt, repair );
			if(  repair  ) {
				ok = welt->save( (SAVE_PATH_X + searchfolder_t::complete(name, "sve")).c_str(), false, true );
			}
		}
		delete welt;
		gfx->exit();
		return ok ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	// recover last server game
	if(  new_world  &&  env_t::server  ) {
		dr_chdir( env_t::user_dir );
		loadsave_t file;
		static char servername[128];
		sprintf( servername, "server%d-network.sve", env_t::server );
		// try recover with the latest savegame
		if(  file.rd_open(servername) == loadsave_t::FILE_STATUS_OK  ) {
			// compare pakset (objfilename has trailing path separator, pak_extension not)
			if (strstart(env_t::pak_name.c_str(), file.get_pak_extension())) {
				// same pak directory - load this
				loadgame = servername;
				new_world = false;
			}
			file.close();
		}
	}

	bool old_restore_UI = env_t::restore_UI;
	if(  new_world  &&  env_t::reload_and_save_on_quit  ) {
		// construct from pak name an autosave if requested
		std::string pak_name( "autosave-" );
		pak_name.append( env_t::pak_name );
		pak_name.erase( pak_name.length()-1 );
		pak_name.append( ".sve" );
		dr_chdir( env_t::user_dir );
		unlink( "temp-load.sve" );
		if( dr_rename(pak_name.c_str(), "temp-load.sve") == 0 ) {
			loadgame = "temp-load.sve";
			new_world = false;
		}
		else {
			// test if rejoin server game
			pak_name.erase(pak_name.length() - 3);
			pak_name.append("net");
			if (dr_rename(pak_name.c_str(), "temp-load.sve") == 0) {
				if (FILE *f = dr_fopen("temp-load.sve", "r")) {
					char servername[2048];
					fgets(servername, 2048, f);
					fclose(f);
					loadgame = servername;
					new_world = false;
				}
			}
		}
		env_t::restore_UI = true;
	}

	// still nothing to be loaded => search for demo games
	if(  new_world  ) {
		dr_chdir( env_t::base_dir );

		const std::string path = env_t::pak_dir + "demo.sve";

		// access did not work!
		if(  FILE *const f = dr_fopen(path.c_str(), "rb")  ) {
			// there is a demo game to load
			loadgame = path;
			fclose(f);
			DBG_MESSAGE("simu_main()","loadgame file found at %s",path.c_str());
		}
	}

	if(  args.has_arg("-timeline")  ) {
		const char* ref_str = args.gimme_arg("-timeline", 1);
		if(  ref_str != NULL  ) {
			env_t::default_settings.set_use_timeline( atoi(ref_str) );
		}
	}

	if(  args.has_arg("-startyear")  ) {
		const char * ref_str = args.gimme_arg("-startyear", 1); //1930
		if(  ref_str != NULL  ) {
			env_t::default_settings.set_starting_year( clamp(atoi(ref_str),1,2999) );
		}
	}

	// now always writing in user dir (which points to the data dir in multiuser mode)
	dr_chdir( env_t::user_dir );

	// init midi before loading sounds
	if(  dr_init_midi()  ) {
		dbg->message("simu_main()","Reading midi data ...");
		if(  !midi_load_list()  ) {
			midi_set_mute(true);
			dbg->message("simu_main()","Midi disabled ...");
		}
		if(args.has_arg("-nomidi")) {
			midi_set_mute(true);
		}
#ifdef USE_FLUIDSYNTH_MIDI
		// Audio is ok, but we failed to find a soundfont
		if(  strcmp( env_t::soundfont_filename.c_str(), "Error" ) == 0  ) {
			midi_set_mute(true);
		}
#endif
	}
	else {
		dbg->message("simu_main()","Midi disabled ...");
		midi_set_mute(true);
	}

	if(  args.has_arg("-mute")  ) {
		sound_set_mute(true);
		midi_set_mute(true);
	}

	// restore previous sound settings ...
	sound_set_mute(  env_t::global_mute_sound  ||  sound_get_mute() );
	midi_set_mute(  env_t::mute_midi  ||  midi_get_mute() );
	sound_set_shuffle_midi( env_t::shuffle_midi!=0 );
	sound_set_global_volume( env_t::global_volume );
	sound_set_midi_volume( env_t::midi_volume );
	if(  !midi_get_mute()  ) {
		// not muted => play random song
		midi_play( env_t::shuffle_midi ? -1 : 0 );
		// reset volume after first play call else no/low sound or music with win32 and sdl
		sound_set_midi_volume( env_t::midi_volume );
	}

	karte_t *welt = new karte_t();
	main_view_t *view = new main_view_t(welt);
	welt->set_view( view );

	interaction_t *eventmanager = new interaction_t(welt->get_viewport());
	welt->set_eventmanager( eventmanager );

	// some messages about old vehicle may appear ...
	welt->get_message()->set_message_flags(0, 0, 0, 0);

	// set the frame per second
	if(  const char *ref_str = args.gimme_arg("-fps", 1)  ) {
		const int want_refresh = atoi(ref_str);
		env_t::fps = clamp(want_refresh, (int)env_t::min_fps, (int)env_t::max_fps);
	}

	// query server stuff
	// Enable server announcements
	if(  args.has_arg("-announce")  ) {
		env_t::server_announce = 1;
		DBG_DEBUG( "simu_main()", "Server will be announced." );
	}

	if(  const char *ref_str = args.gimme_arg("-server_dns", 1)  ) {
		env_t::server_dns = ref_str;
		DBG_DEBUG( "simu_main()", "Server IP set to '%s'.", ref_str );
	}

	if(  const char *ref_str = args.gimme_arg("-server_altdns", 1)  ) {
		env_t::server_alt_dns = ref_str;
		DBG_DEBUG( "simu_main()", "Server IP set to '%s'.", ref_str );
	}

	if(  const char *ref_str = args.gimme_arg("-server_name", 1)  ) {
		env_t::server_name = ref_str;
		DBG_DEBUG( "simu_main()", "Server name set to '%s'.", ref_str );
	}

	if(  const char *ref_str = args.gimme_arg("-server_admin_pw", 1)  ) {
		env_t::server_admin_pw = ref_str;
	}

	if(  env_t::server_dns.empty()  &&  !env_t::server_alt_dns.empty()  ) {
		dbg->warning( "simu_main()", "server_altdns but not server_dns set. Please use server_dns first!" );
		env_t::server_dns = env_t::server_alt_dns;
		env_t::server_alt_dns.clear();
	}

	dr_chdir(env_t::user_dir);

	// reset random counter to true randomness
	setsimrand(dr_time(), dr_time());
	clear_random_mode( 7 ); // allow all

	scenario_t *scen = NULL;
	if(  const char *scen_name = args.gimme_arg("-scenario", 1)  ) {
		scen = new scenario_t(welt);

		intr_set_view(view);
		win_set_world(welt);

		// With -load net:HOST the scenario plays as a client:
		// the map is the server's, so its map.file has to be "<attach>".
		if (strstart(loadgame.c_str(), "net:")  &&  !welt->load(loadgame.c_str())) {
			dbg->fatal("simu_main()", "Could not join %s", loadgame.c_str());
		}

		const char *err = "";
		if (env_t::default_settings.get_with_private_paks()) {
			// try addon directory first
			err = scen->init(("addons/" + env_t::pak_name + "scenario/").c_str(), scen_name, welt);
		}
		if (err) {
			// no addon scenario, look in pakset
			err = scen->init((env_t::pak_dir + "scenario/").c_str(), scen_name, welt);
		}
		if(  err  ) {
			dbg->error("simu_main()", "Could not load scenario %s%s: %s", env_t::pak_name.c_str(), scen_name, err);
			delete scen;
			scen = NULL;
		}
		else {
			new_world = false;
		}
	}

	if(  scen == NULL  &&  (loadgame==""  ||  !welt->load(loadgame.c_str()))  ) {
		// create a default map
		DBG_MESSAGE("simu_main()", "Init with default map (failing will be a pak error!)");

		// no autosave on initial map during the first six months
		loadgame = "";
		new_world = true;

		sint32 old_autosave = env_t::autosave;
		env_t::autosave = false;

		settings_t sets;
		sets.copy_city_road( env_t::default_settings );
		sets.set_default_climates();
		sets.set_use_timeline( 1 );
		sets.set_size(64,64);
		sets.set_size_d(1);
		sets.set_city_count(1);
		sets.set_factory_count(3);
		sets.set_tourist_attractions(1);
		sets.set_traffic_level(7);
		sets.set_river_number(1);
		// Test hook: -flatmap N generates an empty, perfectly flat NxN
		// map (no mountains, rivers, cities or industry) for measurement
		// harnesses such as tools/city_anisotropy.py; -flatmap W,H,D
		// generates the flat W x H x D hexagon of documentation/map-shape.md
		// (the test fixture tests/empty-hex-9x7x5.sve).  An empty flat map
		// needs no simulation, so we save it directly below and quit
		// rather than running the interactive loop to -until: that crawls
		// through the quit month in NORMAL mode (set_fast_forward does not
		// stick across set_pause here) and the headless quit path then
		// hangs in teardown.
		bool is_flatmap = false;
		if(  const char *fm = args.gimme_arg("-flatmap", 1)  ) {
			is_flatmap = true;
			int w = 0, h = 0, d = 1;
			if(  sscanf(fm, "%d,%d,%d", &w, &h, &d) != 3  ) {
				w = h = atoi(fm);
				d = 1;
				if(  w < 8  ) { w = h = 64; }
			}
			if(  w < 1  ||  h < 1  ||  d < 1  ) {
				dbg->fatal("simu_main()", "-flatmap W,H,D needs W, H, D >= 1 (got %s)", fm);
			}
			sets.set_size(w, h);
			sets.set_size_d(d);
			sets.set_city_count(0);
			sets.set_factory_count(0);
			sets.set_tourist_attractions(0);
			sets.set_max_mountain_height(0.0);
			sets.set_river_number(0);
		}
		// Test hook: -heightfield FILE [D] builds the map from the relief
		// image FILE (bmp or ppm), as the new-world dialog's "Load
		// relief" does, without cities, industry, rivers or lakes.  The
		// image is in the frame of documentation/map-shape.md: its
		// columns and rows give W and H for the depth D (default 1).  It
		// prints the tile heights (heightfield_dump) and saves and quits
		// like -flatmap.
		const char *heightfield = args.gimme_arg("-heightfield", 1);
		if(  heightfield  ) {
			is_flatmap = true;
			sets.heightfield = heightfield;
			// the image fixes W and H; D is the optional argument
			const char *depth = args.gimme_arg("-heightfield", 2);
			sets.set_size_d( depth  &&  *depth >= '0'  &&  *depth <= '9' ? atoi(depth) : 1 );
			sets.set_city_count(0);
			sets.set_factory_count(0);
			sets.set_tourist_attractions(0);
			sets.set_river_number(0);
			sets.set_lakeheight(sets.get_groundwater());
		}
		// Test hook: -ai_soak SIZE [SEED] runs the computer players
		// unattended.  It generates a SIZE x SIZE map, or with SIZE
		// = W,H,D the W x H x D hexagon of documentation/map-shape.md,
		// with cities and industry from SEED (default: the map number
		// of settings_t),
		// adds one goods and one passenger AI (or, with -ai_script NAME,
		// the scripted AI ai/NAME instead), and runs flat out to
		// -until without the start-up banner (its modal loop runs the
		// world at normal speed).  A fatal error aborts instead of
		// waiting for a key, and every game month logs a status line
		// to stderr.  Every January each AI logs what it owns, and
		// -ai_snapshot [MONTHS] also takes screenshots then, or every
		// MONTHS months.
		if(  ai_soak  ) {
			const char *size = args.gimme_arg("-ai_soak", 1);
			int w = 0, h = 0, d = 1;
			if(  !size  ||  sscanf(size, "%d,%d,%d", &w, &h, &d) != 3  ) {
				w = h = size ? atoi(size) : 0;
				d = 1;
				if(  w < 16  ) { w = h = 128; }
			}
			if(  w < 1  ||  h < 1  ||  d < 1  ) {
				dbg->fatal("simu_main()", "-ai_soak W,H,D needs W, H, D >= 1 (got %s)", size);
			}
			sets.set_size(w, h);
			sets.set_size_d(d);
			// the densities of an n x n map, n = sqrt(tiles)
			const sint32 n = (sint32)sets.get_map_shape().get_side_equivalent();
			sets.set_city_count(n/16);
			sets.set_factory_count(n/8);
			sets.set_tourist_attractions(n/32);
			// -startyear and -freeplay, as a new game from the menu takes them
			sets.set_starting_year( env_t::default_settings.get_starting_year() );
			sets.set_freeplay( env_t::default_settings.is_freeplay() );
			const char *seed = args.gimme_arg("-ai_soak", 2);
			if(  seed  &&  *seed >= '0'  &&  *seed <= '9'  ) {
				sets.set_map_number(atoi(seed));
			}
			// the map number seeds the terrain noise only; the generator
			// behind city and industry placement and the game itself is
			// seeded from the clock above, so pin it too
			setsimrand(sets.get_map_number(), sets.get_map_number());
		}
		// Test hook: -mapstats SIZE [SEED [GEN]] generates a SIZE x SIZE
		// map with the normal terrain, lakes and rivers but no cities,
		// industry or attractions, from SEED (default: the map number of
		// settings_t) and with the climate generator GEN ("height", the
		// default, or "humidity").  It prints the climate shares
		// (mapstats_dump) and saves and quits like -flatmap.
		const bool is_mapstats = args.has_arg("-mapstats");
		if(  is_mapstats  ) {
			is_flatmap = true;
			const char *size = args.gimme_arg("-mapstats", 1);
			sint32 n = size ? atoi(size) : 0;
			if(  n < 16  ) { n = 128; }
			sets.set_size(n, n);
			sets.set_size_d(1);
			sets.set_city_count(0);
			sets.set_factory_count(0);
			sets.set_tourist_attractions(0);
			const char *seed = args.gimme_arg("-mapstats", 2);
			if(  seed  &&  *seed >= '0'  &&  *seed <= '9'  ) {
				sets.set_map_number(atoi(seed));
			}
			const char *gen = args.gimme_arg("-mapstats", 3);
			if(  gen  &&  strcmp(gen, "humidity") == 0  ) {
				sets.set_climate_generator(settings_t::HUMIDITY_BASED);
			}
			// the map number seeds the terrain noise only; pin the
			// generator behind rivers, climates and trees too
			setsimrand(sets.get_map_number(), sets.get_map_number());
		}
		if(  heightfield  ) {
			welt->load_heightfield(&sets);
			heightfield_dump( welt );
		}
		else {
			welt->init(&sets,0);
			if(  is_mapstats  ) {
				mapstats_dump( welt );
			}
		}

		//  start in June ...
		intr_set_view(view);
		win_set_world(welt);

		tool_t::toolbar_tool[0]->init(welt->get_active_player());

		welt->set_fast_forward(true);
		welt->sync_step(5000);
		welt->step_month(5);
		welt->step();
		welt->step();

		if(  ai_soak  ) {
			ai_policy_t::trace = true;
			if(  const char *script = args.gimme_arg("-ai_script", 1)  ) {
				// one scripted AI in place of the C++ ones; NAME is a
				// directory under ai/ in the base directory
				welt->change_player_tool(karte_t::new_player, 2, player_t::AI_SCRIPTED, true, true);
				cbuffer_t ai_base;
				ai_base.printf("%sai/", env_t::base_dir);
				ai_scripted_t *ai = dynamic_cast<ai_scripted_t*>(welt->get_player(2));
				const char *err = ai ? ai->init(ai_base, script) : "no scripted AI";
				if(  err  ) {
					dbg->fatal("ai_soak", "cannot start script AI %s: %s", script, err);
				}
			}
			else {
				// the AIs' choices from files (tools/ai_learn.py)
				if(  const char *policy = args.gimme_arg("-ai_policy", 1)  ) {
					ai_policy_t::goods = ai_policy_t::load( policy, ai_policy_t::feature_names, ai_policy_t::FEATURES );
				}
				if(  const char *policy = args.gimme_arg("-ai_policy_passenger", 1)  ) {
					ai_policy_t::passengers = ai_policy_t::load( policy, ai_policy_t::passenger_feature_names, ai_policy_t::PASSENGER_FEATURES );
				}
				welt->change_player_tool(karte_t::new_player, 2, player_t::AI_GOODS, true, true);
				welt->change_player_tool(karte_t::new_player, 3, player_t::AI_PASSENGER, true, true);
			}
			fprintf( stderr, "ai_soak: starting_money=%.0f\n", welt->get_settings().get_starting_money( welt->get_current_month()/12 ) / 100.0 );
		}

		env_t::autosave = old_autosave;

		if(  is_flatmap  ) {
			// save under the name the reload-on-quit path reads on next start
			std::string pak_save( "autosave-" );
			pak_save.append( env_t::pak_name );
			pak_save.erase( pak_save.length()-1 );
			pak_save.append( ".sve" );
			dr_chdir( env_t::user_dir );
			welt->save( pak_save.c_str(), true, false );
			if(  args.has_arg("-saveroundtrip")  ) {
				save_roundtrip( welt );
			}
			if(  args.has_arg("-rotationcheck")  ) {
				rotation_check( welt, rotation_check_scenes( welt ), true );
			}
			env_t::quit_simutrans = true;  // skip the interactive loop below
		}
	}
	else {
		// override freeplay setting when provided on command line
		if(  (args.has_arg("-freeplay"))  ) {
			welt->get_settings().set_freeplay( true );
		}

		if (scen == NULL) {
			// just init view (world was loaded from file)
			intr_set_view(view);
			win_set_world(welt);
			welt->type_of_generation = karte_t::RESTORED_WORLD;
		}

		tool_t::toolbar_tool[0]->init(welt->get_active_player());

		if (env_t::networkmode) {
			// try to restore windows
			loadsave_t file;
			std::string name("autosave-");
			name.append(env_t::pak_name);
			name.erase(name.length() - 1);
			name.append(".net.sve");
			dr_remove("temp-load.sve"); // we load under tempary name if there was a crash => no reloading next time
			if (!dr_rename(name.c_str(),"temp-load.sve")  &&  file.rd_open("temp-load.sve") == loadsave_t::FILE_STATUS_OK) {
				uint8 pn;
				intr_disable();
				file.rdwr_byte(pn);
				welt->switch_active_player(pn, true);
				rdwr_all_win(&file);
				intr_enable();
			}
			// rename back, so we could get the same windows after a desync (when using the commandline to join)
			dr_rename( "temp-load.sve", name.c_str() );
		}
	}

	welt->set_fast_forward(false);
	baum_t::recalc_outline_color();

	uint32 quit_month = 0x7FFFFFFFu;

#if defined DEBUG || defined PROFILE
	// do a render test?
	if (args.has_arg("-times")) {
		show_times(welt, view);
	}
#endif

	// finish after a certain month? (must be entered decimal, i.e. 12*year+month
	if(  args.has_arg("-until")  ) {
		const char *until = args.gimme_arg("-until", 1);
		int year = -1, month = -1;
		// %d, as %i would read the month 08 as octal
		if ( sscanf(until, "%d.%d", &year, &month) == 2) {
			quit_month = month+year*12-1;
		}
		else {
			quit_month = atoi(until);
		}
		welt->set_fast_forward(true);
	}

	welt->reset_timer();
	if(  !env_t::networkmode  &&  !env_t::server  ) {
#ifdef display_in_main
		view->display(true);
		intr_refresh_display(true);
#endif
		intr_enable();
	}
	else {
		intr_disable();
	}


#ifdef USE_SOFTPOINTER
	// give user a mouse to work with
	if (skinverwaltung_t::mouse_cursor != NULL) {
		// we must use our softpointer (only Allegro!)
		gfx->set_default_cursor(skinverwaltung_t::mouse_cursor->get_image_id(0));
	}
#endif
	gfx->set_cursor_visible(true);
	gfx->set_show_load_cursor(false);

	welt->set_dirty();

	// simgraph_init loads default fonts, now we need to load
	// the real fonts for the current language, if not set otherwise
	sprachengui_t::init_font_from_lang();

	if(   !(env_t::reload_and_save_on_quit  &&  !new_world)  ) {
		destroy_all_win(true);
	}
	env_t::restore_UI = old_restore_UI;

	if(  !env_t::networkmode  &&  !env_t::server  &&  new_world  ) {
		welt->get_message()->clear();
		welt->get_chat_message()->clear();
	}
#ifdef USE_FLUIDSYNTH_MIDI
	if(  strcmp( env_t::soundfont_filename.c_str(), "Error" ) == 0  ) {
		create_win({ 0,0 }, new news_img("No soundfont found!\n\nMusic won't play until you load a soundfont from the sound options menu."), w_info, magic_none );
	}
#endif

	simachievements_t::check_pakset_ach();

	while(  !env_t::quit_simutrans  ) {
		// play next tune?
		check_midi();

#if COLOUR_DEPTH != 0
		if(  new_world  &&  !ai_soak  ) {
			dbg->message("simu_main()", "Show banner ... " );
			ticker::add_msg("Welcome to Simutrans", koord3d::invalid, PLAYER_FLAG | 1);
			modal_dialogue( new banner_t(), magic_none, welt, never_quit, true );
			// only show new world, if no other dialogue is active ...
			new_world = win_get_open_count()==0;
		}
#endif

		// to purge all previous old messages
		welt->get_message()->set_message_flags(env_t::message_flags[0], env_t::message_flags[1], env_t::message_flags[2], env_t::message_flags[3]);

		if (pakset_manager_t::needs_doubled_warning_message()) {
			welt->get_message()->add_message(pakset_manager_t::get_doubled_warning_message(), koord3d::invalid, message_t::general | message_t::DO_NOT_SAVE_MSG);
		}

		if(  !env_t::networkmode  &&  !env_t::server  ) {
			welt->set_pause( pause_after_load );
			pause_after_load = false;

			// -fast: run flat out. set_fast_forward still throttles toward
			// max_acceleration, so uncap it too; then idle_time falls to 0
			// and steps run back-to-back. The test harness passes this,
			// and -ai_soak implies it.
			if(  args.has_arg("-fast")  ||  ai_soak  ) {
				env_t::max_acceleration = 0x7FFF;
				welt->set_fast_forward( true );
			}
		}

		dbg->message("simu_main()", "Running world, pause=%i, fast forward=%i ... ", welt->is_paused(), welt->is_fast_forward() );
		loadgame = ""; // only first time

		// run the loop
		if(  ai_soak  ) {
			uint32 snapshot_months = 0;
			if(  args.has_arg("-ai_snapshot")  ) {
				const char *every = args.gimme_arg("-ai_snapshot", 1);
				snapshot_months = every  &&  atoi(every) > 0 ? atoi(every) : 12;
			}
			ai_soak_run(welt, quit_month, snapshot_months);
		}
		else {
			welt->interactive(quit_month);
		}

		new_world = true;
		welt->get_message()->get_message_flags(&env_t::message_flags[0], &env_t::message_flags[1], &env_t::message_flags[2], &env_t::message_flags[3]);
		welt->set_fast_forward(false);
		welt->set_pause(false);
		setsimrand(dr_time(), dr_time());

		dbg->message("simu_main()", "World finished ..." );
	}

	intr_disable();

	// save settings
	{
		dr_chdir( env_t::user_dir );
		loadsave_t settings_file;
		if(  settings_file.wr_open("settings.xml",loadsave_t::xml,0,"settings only/") == loadsave_t::FILE_STATUS_OK  ) {
			env_t::rdwr(&settings_file);
			env_t::default_settings.rdwr(&settings_file);
			settings_file.close();
		}
	}

	destroy_all_win( true );
	tool_t::exit_menu();

	delete welt;
	welt = NULL;

	delete view;
	view = NULL;

	delete eventmanager;
	eventmanager = NULL;

	remove_port_forwarding( env_t::server );
	network_core_shutdown();

	gfx->exit();

	close_midi();

#ifdef TRACK_DESCRIPTORS
	// World and renderer are gone, so nothing should still reference the
	// pakset descriptors: free the DAG for a clean LeakSanitizer report at
	// exit.  After gfx->exit() so the renderer's image table (holding
	// image_t* from register_image) is down first.  See TODO for the static
	// holders that may still need ordering once this runs under a real game.
	pakset_manager_t::free_all_descriptors();
#endif

#if 0
	// free all list memories (not working, since there seems to be unitialized list still waiting for automated destruction)
	freelist_t::free_all_nodes();
#endif

	social_shutdown();

	return EXIT_SUCCESS;
}
