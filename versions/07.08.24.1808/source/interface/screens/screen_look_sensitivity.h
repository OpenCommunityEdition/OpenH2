#ifndef __SCREEN_LOOK_SENSITIVITY_H__
#define __SCREEN_LOOK_SENSITIVITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

#define SCREEN_LOOK_SENSITIVITY_H "e:\\h2v\\main\\source\\interface\\screens\\screen_look_sensitivity.h"

enum
{
	k_number_of_visible_look_sensitivities = 4
};

/* ---------- classes */

class c_look_sensitivity_edit_list : public c_list_widget
{
public:
	c_look_sensitivity_edit_list(short controller_mask);
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_visible_look_sensitivities;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record * const &event, long const &data_index);

	void set_immediate_save(bool immediate_save)
	{
		m_immediate_save = immediate_save;
	}

	void set_mouse(bool mouse)
	{
		m_mouse = mouse;
	}

protected:
	c_list_item_widget m_list_items[k_number_of_visible_look_sensitivities];
	bool m_immediate_save;
	c_slot2<c_look_sensitivity_edit_list, s_event_record *, long> m_item_selected_slot;
	bool m_mouse;                                 /* the setting of the mouse, not that of the controller */
};

class c_screen_look_sensitivity_menu : public c_screen_with_menu
{
public:
	c_screen_look_sensitivity_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_look_sensitivity_menu, channel, window_index, controller_mask, &m_edit_list),
		m_edit_list(controller_mask)
	{
	}

	virtual void post_initialize()
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();

		if (profile != NULL)
		{
			short sensitivity = PIN(m_mouse ? profile->controller_settings.mouse_look_sensitivity : profile->controller_settings.look_sensitivity, 1, 10);

			sensitivity = sensitivity - 1;
			m_edit_list.restore_focused_list_item_by_absolute_index(sensitivity);
		}

		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return m_mouse ? load_for_mouse : load;
	}

	static c_screen_widget *load_internal(c_screen_widget_setup_parameters *parameters, bool immediate_save, bool mouse)
	{
		c_screen_look_sensitivity_menu *screen = UI_NEW(SCREEN_LOOK_SENSITIVITY_H, 62) c_screen_look_sensitivity_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_LOOK_SENSITIVITY_H, 63, screen != NULL);

		screen->set_allocated(true);
		screen->set_mouse(mouse);
		if (immediate_save)
		{
			screen->set_immediate_save(true);
		}
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return load_internal(parameters, false, false);
	}

	static c_screen_widget *load_for_in_game(c_screen_widget_setup_parameters *parameters)
	{
		return load_internal(parameters, true, false);
	}

	static c_screen_widget *load_for_mouse(c_screen_widget_setup_parameters *parameters)
	{
		return load_internal(parameters, false, true);
	}

	static c_screen_widget *load_for_mouse_in_game(c_screen_widget_setup_parameters *parameters)
	{
		return load_internal(parameters, true, true);
	}

protected:
	void set_immediate_save(bool immediate_save)
	{
		m_edit_list.set_immediate_save(immediate_save);
	}

	void set_mouse(bool mouse)
	{
		m_mouse = mouse;
		m_edit_list.set_mouse(mouse);
	}

	c_look_sensitivity_edit_list m_edit_list;
	bool m_mouse;
};

#endif // __SCREEN_LOOK_SENSITIVITY_H__
