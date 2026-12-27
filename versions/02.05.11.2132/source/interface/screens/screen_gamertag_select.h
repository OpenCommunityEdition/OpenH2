#ifndef __SCREEN_GAMERTAG_SELECT_H__
#define __SCREEN_GAMERTAG_SELECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum
{
	k_gamertag_list_item_count = 4,
#ifdef _XBOX
	k_maximum_gamertag_list_items = 34,
#else
	k_maximum_gamertag_list_items = k_gamertag_list_item_count,
#endif
	k_displayed_gamertag_name_length = 64
};

/* ---------- forward declarations */

class c_list_item_widget;

/* ---------- classes */

class c_gamertag_list : public c_list_widget
{
public:
	c_gamertag_list(short controller_mask);
	virtual void initialize();
	virtual void dispose();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void gamertag_selected(s_event_record *const &event, long const &datum_index);

protected:
	c_list_item_widget *m_list_items[k_gamertag_list_item_count];
	wchar_t displayed_gamertag_names[k_maximum_gamertag_list_items][k_displayed_gamertag_name_length];
	c_slot2<c_gamertag_list, s_event_record *, long> m_gamertag_selected_slot;
};

class c_screen_gamertag_select : public c_screen_widget
{
public:
	c_screen_gamertag_select(e_user_interface_channel channel, e_window_index window_index);
	virtual bool handle_event(s_event_record *event);
	virtual void allocate_interactive_child_widget_objects();
	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

protected:
	c_gamertag_list *m_list;
};

#endif // __SCREEN_GAMERTAG_SELECT_H__
