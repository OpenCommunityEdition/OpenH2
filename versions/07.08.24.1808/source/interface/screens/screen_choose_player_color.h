#ifndef __SCREEN_CHOOSE_PLAYER_COLOR_H__
#define __SCREEN_CHOOSE_PLAYER_COLOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_multiplayer_settings_menu.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "objects/object_constants.h"

/* ---------- constants */

enum
{
	k_choose_color_list_item_count = 4
};

/* ---------- classes */

class c_choose_color_list : public c_list_widget
{
public:
	c_choose_color_list(short controller_mask);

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

	void set_target_color(e_object_change_color_index target_color)
	{
		m_target_color = target_color;
	}

private:
	c_list_item_widget m_list_items[k_choose_color_list_item_count];
	c_slot2<c_choose_color_list, s_event_record *, long> m_item_selected_slot;
	e_object_change_color_index m_target_color;
};

class c_screen_choose_color : public c_screen_player_appearance_base
{
public:
	c_screen_choose_color(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_player_appearance_base(_screen_choose_color, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
		m_list.set_target_color(_object_change_color_primary);
	}

	virtual void update();

	virtual void post_initialize()
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();
		/* an original bug: this tests the primary color, not m_target_color, whose index is used below */
		if (profile != NULL && profile->appearance.change_color_index[_object_change_color_primary].in_range())
		{
			m_list.restore_focused_list_item_by_absolute_index((short)profile->appearance.change_color_index[m_target_color]);
		}

		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *) = load_function_from_change_color_index(m_target_color);
		return load_function;
	}

	static c_screen_widget *load_specified(c_screen_widget_setup_parameters *parameters, e_object_change_color_index target_color)
	{
		c_screen_choose_color *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_choose_player_color.h", 64)
			c_screen_choose_color(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_choose_player_color.h", 65, screen != NULL);
		screen->set_allocated(true);
		screen->set_target_color(target_color);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_primary(c_screen_widget_setup_parameters *parameters)
	{
		return load_specified(parameters, _object_change_color_primary);
	}

	static c_screen_widget *load_secondary(c_screen_widget_setup_parameters *parameters)
	{
		return load_specified(parameters, _object_change_color_secondary);
	}

	static c_screen_widget *load_tertiary(c_screen_widget_setup_parameters *parameters)
	{
		return load_specified(parameters, _object_change_color_tertiary);
	}

	static c_screen_widget *load_quaternary(c_screen_widget_setup_parameters *parameters)
	{
		return load_specified(parameters, _object_change_color_quaternary);
	}

	static c_screen_widget *(*load_function_from_change_color_index(e_object_change_color_index target_color))(c_screen_widget_setup_parameters *)
	{
		c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *) = NULL;

		switch (target_color)
		{
		case _object_change_color_primary:
			load_function = load_primary;
			break;

		case _object_change_color_secondary:
			load_function = load_secondary;
			break;

		case _object_change_color_tertiary:
			load_function = load_tertiary;
			break;

		case _object_change_color_quaternary:
			load_function = load_quaternary;
			break;
		}

		return load_function;
	}

	void set_target_color(e_object_change_color_index target_color)
	{
		m_target_color = target_color;
		m_list.set_target_color(m_target_color);
	}

private:
	c_choose_color_list m_list;
	e_object_change_color_index m_target_color;
};

#endif // __SCREEN_CHOOSE_PLAYER_COLOR_H__
