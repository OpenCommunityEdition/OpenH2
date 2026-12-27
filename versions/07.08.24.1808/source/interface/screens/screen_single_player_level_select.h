#ifndef __SCREEN_SINGLE_PLAYER_LEVEL_SELECT_H__
#define __SCREEN_SINGLE_PLAYER_LEVEL_SELECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/levels.h"

/* ---------- constants */

enum
{
	k_single_player_level_list_item_count = 15
};

/* ---------- classes */

class c_single_player_level_list : public c_list_widget
{
public:
	c_single_player_level_list(short controller_mask, bool coop);
	virtual void initialize();
	virtual bool handle_event(s_event_record *event);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void single_player_level_selected(s_event_record *const &event, long const &datum_index);

	bool get_coop()
	{
		return m_coop;
	}

private:
	c_list_item_widget m_list_items[k_single_player_level_list_item_count];
	c_slot2<c_single_player_level_list, s_event_record *, long> m_item_selected_slot;
	bool m_coop;
	bool m_has_persistent_storage;
	e_map_id m_last_map_id;
};

class c_screen_single_player_level_select : public c_screen_with_menu
{
public:
	c_screen_single_player_level_select(e_user_interface_channel channel, e_window_index window_index, short controller_mask, bool coop) :
		c_screen_with_menu(_screen_single_player_level_select, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask, coop)
	{
	}

	virtual void update();

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return m_list.get_coop() ?
			&c_screen_single_player_level_select::load_for_coop :
			&c_screen_single_player_level_select::load_for_single_player;
	}

	static c_screen_widget *load_for_single_player(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_single_player_level_select *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_single_player_level_select.h", 74)
			c_screen_single_player_level_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, false);
		if (screen != NULL)
		{
			screen->set_allocated(true);
			user_interface_advance_to_screen(screen, parameters);
		}
		return screen;
	}

	static c_screen_widget *load_for_coop(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_single_player_level_select *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_single_player_level_select.h", 91)
			c_screen_single_player_level_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, true);
		if (screen != NULL)
		{
			screen->set_allocated(true);
			user_interface_advance_to_screen(screen, parameters);
		}
		return screen;
	}

private:
	c_single_player_level_list m_list;
};

/* ---------- globals */

extern bool g_force_campaign_maps_unlocked;

#endif // __SCREEN_SINGLE_PLAYER_LEVEL_SELECT_H__
