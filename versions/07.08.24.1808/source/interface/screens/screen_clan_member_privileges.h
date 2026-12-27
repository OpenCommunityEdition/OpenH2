#ifndef __SCREEN_CLAN_MEMBER_PRIVILEGES_H__
#define __SCREEN_CLAN_MEMBER_PRIVILEGES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "networking/online/online_clan_xbox.h"

/* ---------- classes */

class c_clan_member_privileges_list : public c_list_widget
{
public:
	c_clan_member_privileges_list(short controller_mask);

	virtual ~c_clan_member_privileges_list()
	{
		m_privilege_list = NULL;
	}

	virtual void initialize();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void try_setting_list_to_target_player_clan_privilege_level();
	void item_selected(s_event_record *const &event, long const &datum_index);

	e_game_clan_privilege_level get_new_level() const
	{
		return m_new_level;
	}

protected:
	static bool confirm_change_clan_member_level_callback(e_controller_index controller_index);

	static c_clan_member_privileges_list *m_privilege_list;

private:
	c_list_item_widget m_list_items[NUMBER_OF_CLAN_PRIVILEGE_LEVELS];
	c_slot2<c_clan_member_privileges_list, s_event_record *, long> m_item_selected_slot;
	e_game_clan_privilege_level m_new_level;
};

class c_screen_clan_member_privileges : public c_screen_with_menu
{
public:
	c_screen_clan_member_privileges(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_clan_member_privileges, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_clan_member_privileges::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_clan_member_privileges *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_clan_member_privileges.h", 65)
			c_screen_clan_member_privileges(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_clan_member_privileges.h", 66, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_clan_member_privileges_list m_list;
};

#endif // __SCREEN_CLAN_MEMBER_PRIVILEGES_H__
