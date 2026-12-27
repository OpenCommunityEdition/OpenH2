#ifndef __SCREEN_INVERT_DUAL_WIELD_SETTING_H__
#define __SCREEN_INVERT_DUAL_WIELD_SETTING_H__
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

#define SCREEN_INVERT_DUAL_WIELD_SETTING_H "e:\\h2v\\main\\source\\interface\\screens\\screen_invert_dual_wield_setting.h"

enum
{
	_invert_dual_wield_setting_on = 0,
	_invert_dual_wield_setting_off,
	k_number_of_invert_dual_wield_settings
};

/* ---------- classes */

class c_invert_dual_wield_setting_edit_list : public c_list_widget
{
public:
	c_invert_dual_wield_setting_edit_list(short controller_mask);
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_invert_dual_wield_settings;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record * const &event, long const &data_index);

	void set_immediate_save(bool immediate_save)
	{
		m_immediate_save = immediate_save;
	}

protected:
	c_list_item_widget m_list_items[k_number_of_invert_dual_wield_settings];
	bool m_immediate_save;
	c_slot2<c_invert_dual_wield_setting_edit_list, s_event_record *, long> m_item_selected_slot;
};


class c_screen_invert_dual_wield_setting_menu : public c_screen_with_menu
{
public:
	c_screen_invert_dual_wield_setting_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_invert_dual_wield_setting_menu, channel, window_index, controller_mask, &m_edit_list),
		m_edit_list(controller_mask)
	{
	}

	virtual void post_initialize()
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();

		if (profile != NULL)
		{
			if (profile->controller_settings.flags.test(_controller_settings_flag_invert_dual_wield))
			{
				m_edit_list.restore_focused_list_item_by_absolute_index(_invert_dual_wield_setting_on);
			}
			else
			{
				m_edit_list.restore_focused_list_item_by_absolute_index(_invert_dual_wield_setting_off);
			}
		}

		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_invert_dual_wield_setting_menu *screen = UI_NEW(SCREEN_INVERT_DUAL_WIELD_SETTING_H, 57) c_screen_invert_dual_wield_setting_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_INVERT_DUAL_WIELD_SETTING_H, 58, screen != NULL);

		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

	static c_screen_widget *load_for_in_game(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_invert_dual_wield_setting_menu *screen = UI_NEW(SCREEN_INVERT_DUAL_WIELD_SETTING_H, 67) c_screen_invert_dual_wield_setting_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_INVERT_DUAL_WIELD_SETTING_H, 68, screen != NULL);

		screen->set_allocated(true);
		screen->set_immediate_save(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

protected:
	void set_immediate_save(bool immediate_save)
	{
		m_edit_list.set_immediate_save(immediate_save);
	}

	c_invert_dual_wield_setting_edit_list m_edit_list;
};

#endif // __SCREEN_INVERT_DUAL_WIELD_SETTING_H__
