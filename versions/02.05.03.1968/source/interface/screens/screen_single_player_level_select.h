#ifndef __SCREEN_SINGLE_PLAYER_LEVEL_SELECT_H__
#define __SCREEN_SINGLE_PLAYER_LEVEL_SELECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_window.h"
#include "main/levels.h"

/* ---------- forward declarations */

class c_list_item_widget;

/* ---------- classes */

class c_single_player_level_list : public c_list_widget
{
public:
	c_single_player_level_list(short controller_mask);
	virtual void initialize();
	virtual void dispose();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void single_player_level_selected(s_event_record *const &event, long const &datum_index);

	static short get_next_desired_single_player_map_index()
	{
		return g_next_desired_single_player_map_index;
	}

protected:
	static wchar_t *g_campaign_map_names[NUMBER_OF_CAMPAIGN_LEVELS];
	static short g_next_desired_single_player_map_index;

	c_list_item_widget *m_list_items[NUMBER_OF_CAMPAIGN_LEVELS];
	c_slot2<c_single_player_level_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_single_player_level_select : public c_screen_widget
{
public:
	c_screen_single_player_level_select(e_user_interface_channel channel, e_window_index window_index);
	virtual void allocate_interactive_child_widget_objects();
	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

protected:
	c_single_player_level_list *m_list;
};

#endif // __SCREEN_SINGLE_PLAYER_LEVEL_SELECT_H__
