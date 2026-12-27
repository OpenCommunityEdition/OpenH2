#ifndef __SCREEN_VIDEO_SETTINGS_H__
#define __SCREEN_VIDEO_SETTINGS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "rasterizer/rasterizer_settings.h"

/* ---------- constants */

enum e_video_settings_list_item
{
	_video_settings_list_item_display_mode = 0,
	_video_settings_list_item_resolution,
	_video_settings_list_item_brightness_level,
	_video_settings_list_item_gamma,
	_video_settings_list_item_anti_aliasing,
	_video_settings_list_item_level_of_detail,
	_video_settings_list_item_safe_area,
	_video_settings_list_item_restore_defaults,
	k_number_of_video_settings_list_items
};

/* ---------- classes */

class c_video_settings_list : public c_list_widget
{
public:
	c_video_settings_list(short controller_mask);

	virtual ~c_video_settings_list()
	{
		rasterizer_settings_save();
	}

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

private:
	c_list_item_widget m_list_items[k_number_of_video_settings_list_items];
	c_slot2<c_video_settings_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_video_settings : public c_screen_with_menu
{
public:
	c_screen_video_settings(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_video_settings, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_video_settings *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_video_settings.h", 61)
			c_screen_video_settings(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_video_settings.h", 62, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_video_settings_list m_list;
};

#endif // __SCREEN_VIDEO_SETTINGS_H__
