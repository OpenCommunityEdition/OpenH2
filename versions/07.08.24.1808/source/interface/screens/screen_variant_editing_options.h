#ifndef __SCREEN_VARIANT_EDITING_OPTIONS_H__
#define __SCREEN_VARIANT_EDITING_OPTIONS_H__
#pragma once

/* ---------- headers */

#include "interface/signal_slot.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum e_variant_editing_option
{
	_variant_editing_option_match = 0,
	_variant_editing_option_players,
	_variant_editing_option_team,
	_variant_editing_option_game,
	_variant_editing_option_vehicles,
	_variant_editing_option_equipment,
	NUMBER_OF_VARIANT_EDITING_OPTIONS
};

/* ---------- classes */

class c_variant_editing_options_list : public c_list_widget
{
public:
	c_variant_editing_options_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record *const &event, long const &datum_index);

protected:
	c_list_item_widget m_list_items[NUMBER_OF_VARIANT_EDITING_OPTIONS];
	c_slot2<c_variant_editing_options_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_variant_editing_options : public c_screen_with_menu
{
public:
	c_screen_variant_editing_options(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_variant_editing_options, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_variant_editing_options::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_variant_editing_options *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_editing_options.h", 60)
			c_screen_variant_editing_options(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_variant_editing_options.h", 61, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static bool delete_edit_variant_confirmation_callback(e_controller_index controller_index)
	{
		user_interface_delete_edit_variant();
		return true;
	}

protected:
	c_variant_editing_options_list m_list;
};

#endif // __SCREEN_VARIANT_EDITING_OPTIONS_H__
