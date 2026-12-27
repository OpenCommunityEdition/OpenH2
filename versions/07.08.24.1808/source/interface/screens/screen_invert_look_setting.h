#ifndef __SCREEN_INVERT_LOOK_SETTING_H__
#define __SCREEN_INVERT_LOOK_SETTING_H__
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

#define SCREEN_INVERT_LOOK_SETTING_H "e:\\h2v\\main\\source\\interface\\screens\\screen_invert_look_setting.h"

enum
{
	_invert_look_setting_on = 0,
	_invert_look_setting_off,
	k_number_of_invert_look_settings
};

/* ---------- classes */

class c_invert_look_setting_edit_list : public c_list_widget
{
public:
	c_invert_look_setting_edit_list(short controller_mask);
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_invert_look_settings;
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
	c_list_item_widget m_list_items[k_number_of_invert_look_settings];
	bool m_immediate_save;
	c_slot2<c_invert_look_setting_edit_list, s_event_record *, long> m_item_selected_slot;
	bool m_mouse;                                 /* the setting of the mouse, not that of the controller */
};

class c_screen_invert_look_setting_menu : public c_screen_with_menu
{
public:
	c_screen_invert_look_setting_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask, e_screen_id screen_id) :
		c_screen_with_menu(screen_id, channel, window_index, controller_mask, &m_edit_list),
		m_edit_list(controller_mask)
	{
	}

	virtual void post_initialize()
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();

		if (profile != NULL)
		{
			if (profile->controller_settings.flags.test(m_mouse ? _controller_settings_flag_mouse_invert_look : _controller_settings_flag_invert_look))
			{
				m_edit_list.restore_focused_list_item_by_absolute_index(_invert_look_setting_on);
			}
			else
			{
				m_edit_list.restore_focused_list_item_by_absolute_index(_invert_look_setting_off);
			}
		}

		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return m_mouse ? load_for_mouse : load;
	}

	static c_screen_widget *load_internal(c_screen_widget_setup_parameters *parameters, bool immediate_save, bool mouse, e_screen_id screen_id)
	{
		c_screen_invert_look_setting_menu *screen = UI_NEW(SCREEN_INVERT_LOOK_SETTING_H, 66) c_screen_invert_look_setting_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, screen_id);
		match_assert(SCREEN_INVERT_LOOK_SETTING_H, 67, screen != NULL);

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
		return load_internal(parameters, false, false, _screen_invert_look_setting_menu);
	}

	static c_screen_widget *load_for_in_game(c_screen_widget_setup_parameters *parameters)
	{
		return load_internal(parameters, true, false, _screen_invert_look_setting_menu);
	}

	static c_screen_widget *load_for_mouse(c_screen_widget_setup_parameters *parameters)
	{
		return load_internal(parameters, false, true, _screen_mouse_invert_look_setting_menu);
	}

	static c_screen_widget *load_for_mouse_in_game(c_screen_widget_setup_parameters *parameters)
	{
		return load_internal(parameters, true, true, _screen_mouse_invert_look_setting_menu);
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

	c_invert_look_setting_edit_list m_edit_list;
	bool m_mouse;
};

#endif // __SCREEN_INVERT_LOOK_SETTING_H__
