/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef GUI_SETTINGS_STATS_H
#define GUI_SETTINGS_STATS_H


#include <math.h>

#include "../tpl/vector_tpl.h"
#include "../utils/cbuffer.h"

#include "components/gui_container.h"
#include "components/gui_component.h"
#include "components/gui_numberinput.h"
#include "components/gui_label.h"

#include "components/action_listener.h"
#include "components/gui_combobox.h"
#include "components/gui_button.h"

class settings_t;

/* With the following macros, elements could be added to the property lists.
 * ATTENTION: In the init and read procedures, the order of the items MUST be identical!
 *
 * The _ENV rows show env_t, what the game keeps for the player rather than for a map;
 * they are not compared with env_t::shipped_settings.
 */

// call this before any init is done ...
#define INIT_INIT \
	new_world = (win_get_magic( magic_welt_gui_t )!=NULL);\
	numinp.clear(); \
	button.clear(); \
	compared_rows.clear(); \
	remove_all(); \
	set_table_layout(1,0); \
	add_table(2,0);

// at the end of init
#define INIT_END \
	end_table();\
	set_size( get_min_size());


#define INIT_NUM_ROW(t,a,b,c,d,e,compared) \
{\
	gui_numberinput_t *ni = new_component<gui_numberinput_t>();\
	ni->init( (sint32)(a), (b), (c), (d), (e) );\
	numinp.append( ni );\
	gui_label_t *lb = new_component<gui_label_t>();\
	lb->set_text_pointer(t);\
	if(  compared  ) add_row( ni, lb );\
}

#define INIT_NUM(t,a,b,c,d,e) INIT_NUM_ROW( (t), (a), (b), (c), (d), (e), true )
#define INIT_NUM_ENV(t,a,b,c,d,e) INIT_NUM_ROW( (t), (a), (b), (c), (d), (e), false )

#define INIT_NUM_NEW(t,a,b,c,d,e) if(  new_world  ) INIT_NUM( (t), (a), (b), (c), (d) , (e) )


#define INIT_COLOR_ROW(t,val,step,compared) {\
	gui_numberinput_t *ni = new_component<gui_numberinput_t>();\
	ni->init((sint32)((val).r << 16 | (val).g << 8 | (val).b), 0, 0x00FFFFFF, (step), 0);\
	numinp.append(ni);\
	gui_label_t *lb = new_component<gui_label_t>();\
	lb->set_text_pointer(t);\
	if(  compared  ) add_row( ni, lb );\
}

#define INIT_COLOR(t,val,step) INIT_COLOR_ROW( (t), (val), (step), true )
#define INIT_COLOR_ENV(t,val,step) INIT_COLOR_ROW( (t), (val), (step), false )

#define INIT_COLOR_NEW(t,val,step) if (new_world) INIT_COLOR( (t), (val), (step) )


#define INIT_COST(t,a,b,c,d,e) \
{\
	gui_numberinput_t *ni = new_component<gui_numberinput_t>();\
	ni->init( (sint32)( (a)/(sint64)100 ), (b), (c), (d), (e) );\
	numinp.append( ni );\
	gui_label_t *lb = new_component<gui_label_t>();\
	lb->set_text_pointer(t);\
	add_row( ni, lb );\
}\

#define INIT_COST_NEW(t,a,b,c,d,e) if(  new_world  ) INIT_COST( (t), (a), (b), (c), (d) , (e) )

#define INIT_LB(t) \
{\
	gui_label_t *lb = new_component<gui_label_t>();\
	lb->set_text_pointer(t);\
}\

#define INIT_LB_NEW(t) if(  new_world  ) INIT_LB( (t) )

#define INIT_BOOL_ROW(t,a,compared) \
{\
	button_t *bt = new_component_span<button_t>(2);\
	bt->init(button_t::square_automatic, (t));\
	button.append( bt );\
	if(  compared  ) add_row( bt );\
	bt->pressed = (a);\
}

#define INIT_BOOL(t,a) INIT_BOOL_ROW( (t), (a), true )
#define INIT_BOOL_ENV(t,a) INIT_BOOL_ROW( (t), (a), false )

#define INIT_BOOL_NEW(t,a) if(  new_world  ) INIT_BOOL( (t), (a) )

#define SEPERATOR \
	new_component_span<gui_divider_t>(2);


// call this before and READ_...
#define READ_INIT \
	slist_tpl<gui_numberinput_t*>::const_iterator numiter  = numinp.begin(); \
	slist_tpl<button_t*>::const_iterator          booliter = button.begin();

#define READ_NUM(t)            (t)((*numiter++)->get_value())
#define READ_NUM_NEW(t)        if(new_world) { READ_NUM(t); }
#define READ_COST(t)           (t)((sint64)((*numiter++)->get_value()) * 100)
#define READ_NUM_VALUE(t)      (t) = (*numiter++)->get_value()
#define READ_NUM_VALUE_NEW(t)  if(new_world) { READ_NUM_VALUE(t); }
#define READ_COL_VALUE(t)      do { const uint32_t v = (*numiter++)->get_value(); (t).r = v >> 16; (t).g = v >> 8; (t).b = v; } while (false)
#define READ_COL_VALUE_NEW(t)  if (new_world) { READ_COL_VALUE(t); }
#define READ_COST_VALUE(t)     (t) = (sint64)((*numiter++)->get_value()) * 100
#define READ_COST_VALUE_NEW(t) if(new_world) { READ_COST_VALUE(t); }
#define READ_BOOL(t)           (t)((*booliter++)->pressed)
#define READ_BOOL_NEW(t)       if(new_world) { READ_BOOL(t); }
#define READ_BOOL_VALUE(t)     (t) = (*booliter++)->pressed
#define READ_BOOL_VALUE_NEW(t) if(new_world) { READ_BOOL_VALUE(t); }



/**
 * The name of a setting in a dialog: a label, or a checkbox that names itself.
 * It is coloured while the setting differs from env_t::shipped_settings,
 * the settings the game and the pakset ship.
 */
class setting_name_t
{
	gui_label_t *label = NULL;
	button_t *checkbox = NULL;

public:
	setting_name_t() {}
	setting_name_t(gui_label_t *label) : label(label) {}
	setting_name_t(button_t *checkbox) : checkbox(checkbox) {}

	void mark(bool differs) const;
};


/// Colours the name of each row that differs; rows may share a name
template<class R, class F> void mark_rows(const vector_tpl<R> &rows, F differs)
{
	for(  R const& row : rows  ) {
		row.name.mark( false );
	}
	for(  uint32 i = 0;  i < rows.get_count();  i++  ) {
		if(  differs(i)  ) {
			rows[i].name.mark( true );
		}
	}
}


/**
 * The rows of a dialog that writes each change into its settings at once,
 * each the name and a field of the settings it shows.
 */
class shipped_fields_t
{
	struct row_t
	{
		setting_name_t name;
		uint32 offset, size;
	};

	settings_t *sets = NULL;
	vector_tpl<row_t> rows;

	void add_bytes(setting_name_t name, const void *field, uint32 size);

public:
	void set_settings(settings_t *s) { sets = s; }

	/// @p field is a member of the settings; fields may share a name
	template<class T> void add(setting_name_t name, const T &field) { add_bytes( name, &field, sizeof(T) ); }

	void mark() const;

	/// Copies the fields from env_t::shipped_settings; the dialog then shows them
	void restore() const;
};


/**
 * Settings for property lists
 */
class settings_stats_t
{
protected:
	bool new_world;
	// since the copy constructor will not copy the right action listener => pointer
	slist_tpl<gui_numberinput_t *> numinp;
	slist_tpl<button_t *> button;

	/// An input and its name, compared with env_t::shipped_settings; the _ENV rows have none
	struct row_t
	{
		setting_name_t name;
		gui_numberinput_t *num = NULL;
		button_t *checkbox = NULL;
		gui_combobox_t *combo = NULL;

		/// what the input shows: a number with its limits, a checkbox or a choice
		struct shown_t
		{
			sint32 value, min, max;
		};
		shown_t get_shown() const;
		void show(shown_t shown) const;
	};
	vector_tpl<row_t> compared_rows;

	/// what the rows show for env_t::shipped_settings
	vector_tpl<row_t::shown_t> shipped;

	void add_row(gui_numberinput_t *num, setting_name_t name);
	void add_row(button_t *checkbox);
	void add_row(gui_combobox_t *combo, gui_label_t *label);

public:
	settings_stats_t() {}

	/// Remembers what @p twin, the same list made for env_t::shipped_settings, shows
	void take_shipped(const settings_stats_t &twin);

	void mark_shipped() const;

	/// Shows env_t::shipped_settings; read() then sets them
	void restore_shipped() const;
};



// the only task left are the respective init/reading routines
class settings_general_stats_t : public settings_stats_t, public gui_aligned_container_t
{
public:
	void init(settings_t const*);
	void read(settings_t*);
};

class settings_display_stats_t : public settings_stats_t, public gui_aligned_container_t
{
public:
	void init(settings_t const*);
	void read(settings_t*);
};

class settings_routing_stats_t : public settings_stats_t, public gui_aligned_container_t
{
public:
	void init(settings_t const*);
	void read(settings_t*);
};

class settings_economy_stats_t : public settings_stats_t, public gui_aligned_container_t
{
public:
	void init(settings_t const*);
	void read(settings_t*);
};

class settings_costs_stats_t : public settings_stats_t, public gui_aligned_container_t
{
public:
	void init(settings_t const*);
	void read(settings_t*);
};

class settings_climates_stats_t : public settings_stats_t, public gui_aligned_container_t, public action_listener_t
{
private:
	gui_combobox_t climate_generate;
	gui_combobox_t tree_generate;
	gui_combobox_t wind_direction;

	settings_t* local_sets;
public:
	void init(settings_t*);
	void read(settings_t*);

	bool action_triggered(gui_action_creator_t*, value_t) OVERRIDE;
};

#endif
