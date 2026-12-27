#ifndef __SCREEN_SINGLE_PLAYER_DIFFICULTY_SELECT_H__
#define __SCREEN_SINGLE_PLAYER_DIFFICULTY_SELECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/campaign.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- classes */

class c_single_player_difficulty_list : public c_list_widget
{
public:
	c_single_player_difficulty_list(short controller_mask);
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

	void single_player_difficulty_selected(s_event_record *const &event, long const &datum_index);
	bool handle_automation_event(s_event_record *event);

	bool get_coop()
	{
		return m_coop;
	}

	void set_coop(bool coop)
	{
		m_coop = coop;
	}

private:
	c_list_item_widget m_list_items[k_campaign_difficulty_levels_count];
	c_slot2<c_single_player_difficulty_list, s_event_record *, long> m_item_selected_slot;
	bool m_coop;
	bool m_automated;
};

class c_screen_single_player_difficulty_select : public c_screen_with_menu
{
public:
	c_screen_single_player_difficulty_select(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_single_player_difficulty_select, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return m_list.get_coop() ?
			&c_screen_single_player_difficulty_select::load_for_coop :
			&c_screen_single_player_difficulty_select::load_for_single_player;
	}

	static c_screen_widget *load_for_single_player(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_single_player_difficulty_select *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_single_player_difficulty_select.h", 70)
			c_screen_single_player_difficulty_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_single_player_difficulty_select.h", 71, screen != NULL);
		screen->set_allocated(true);
		screen->m_list.set_coop(false);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_coop(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_single_player_difficulty_select *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_single_player_difficulty_select.h", 81)
			c_screen_single_player_difficulty_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_single_player_difficulty_select.h", 82, screen != NULL);
		screen->set_allocated(true);
		screen->m_list.set_coop(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_single_player_difficulty_list m_list;
};

#endif // __SCREEN_SINGLE_PLAYER_DIFFICULTY_SELECT_H__
