#ifndef __SCREEN_MULTIPLAYER_CHANGE_TEAMS_H__
#define __SCREEN_MULTIPLAYER_CHANGE_TEAMS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

#define SCREEN_MULTIPLAYER_CHANGE_TEAMS_H "e:\\h2v\\main\\source\\interface\\screens\\screen_multiplayer_change_teams.h"

enum
{
	k_multiplayer_change_team_list_item_count = 5
};

/* ---------- classes */

class c_multiplayer_change_team_list : public c_list_widget
{
public:
	c_multiplayer_change_team_list(short controller_mask);
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_multiplayer_change_team_list_item_count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record * const &event, long const &datum_index);

private:
	c_list_item_widget m_list_items[k_multiplayer_change_team_list_item_count];
	c_slot2<c_multiplayer_change_team_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_multiplayer_change_team : public c_screen_with_menu
{
public:
	c_screen_multiplayer_change_team(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_multiplayer_change_team, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_widget *screen = UI_NEW(SCREEN_MULTIPLAYER_CHANGE_TEAMS_H, 55) c_screen_multiplayer_change_team(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_MULTIPLAYER_CHANGE_TEAMS_H, 56, screen != NULL);

		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

private:
	c_multiplayer_change_team_list m_list;
};

#endif // __SCREEN_MULTIPLAYER_CHANGE_TEAMS_H__
