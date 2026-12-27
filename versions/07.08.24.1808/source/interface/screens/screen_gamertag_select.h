#ifndef __SCREEN_GAMERTAG_SELECT_H__
#define __SCREEN_GAMERTAG_SELECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum
{
	k_gamertag_list_item_count = 4,
#ifdef _XBOX
	k_maximum_gamertag_list_items = 34,
#else
	k_maximum_gamertag_list_items = 4,
#endif
	k_displayed_gamertag_name_length = 64
};

/* ---------- forward declarations */

struct _XONLINE_USER;

/* ---------- classes */

class c_gamertag_list : public c_list_widget
{
public:
	c_gamertag_list(short controller_mask);
	virtual void initialize();
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_gamertag_list_item_count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void gamertag_selected(s_event_record * const &event, long const &datum_index);
	static bool gamertag_creation_confirmation(e_controller_index controller_index);
	void refresh_gamertag_list_if_needed();
	void try_setting_list_to_last_used_profile();

protected:
	word get_first_available_guest_for_account(_XONLINE_USER *account, _XONLINE_USER * const signed_in_accounts);

private:
	c_list_item_widget m_list_items[k_gamertag_list_item_count];
	wchar_t displayed_gamertag_names[k_maximum_gamertag_list_items][k_displayed_gamertag_name_length];
	c_slot2<c_gamertag_list, s_event_record *, long> m_gamertag_selected_slot;
	long m_last_memory_units_change_time;
};

class c_screen_gamertag_select : public c_screen_with_menu
{
public:
	c_screen_gamertag_select(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

private:
	c_gamertag_list m_list;
};

#endif // __SCREEN_GAMERTAG_SELECT_H__
