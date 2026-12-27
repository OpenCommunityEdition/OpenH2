#ifndef __SCREEN_SQUAD_SETTINGS_H__
#define __SCREEN_SQUAD_SETTINGS_H__
#pragma once

/* ---------- headers */

#include "interface/signal_slot.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum
{
	k_squad_settings_list_item_count = 7
};

/* ---------- classes */

class c_squad_settings_list : public c_list_widget
{
public:
	c_squad_settings_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);
	virtual bool handle_event(s_event_record *event);

	void setting_selected(s_event_record *const &event, long const &datum_index);
	void change_map(s_event_record *const &event);
	void change_variant(s_event_record *const &event);
	void change_quick_options(s_event_record *const &event);
	void change_party_management(s_event_record *const &event);
	void change_lobby_locked(s_event_record *const &event);
	void change_to_custom_game(s_event_record *const &event);
	void change_to_optimatch(s_event_record *const &event);
	void change_optimatch_hopper(s_event_record *const &event);
	long get_focused_item();

	bool get_party_management_removed()
	{
		return m_party_management_removed;
	}

	void set_party_management_removed(bool party_management_removed)
	{
		m_party_management_removed = party_management_removed;
	}

protected:
	c_list_item_widget m_list_items[k_squad_settings_list_item_count];
	c_slot2<c_squad_settings_list, s_event_record *, long> m_item_selected_slot;
	bool m_party_management_removed; /* true when the list does not have the item (any more) */
};

class c_screen_squad_settings : public c_screen_widget
{
public:
	c_screen_squad_settings(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void update();
	virtual bool handle_event(s_event_record *event);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_squad_settings::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

private:
	c_squad_settings_list m_list;
};

#endif // __SCREEN_SQUAD_SETTINGS_H__
