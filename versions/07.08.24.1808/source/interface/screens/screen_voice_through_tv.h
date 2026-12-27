#ifndef __SCREEN_VOICE_THROUGH_TV_H__
#define __SCREEN_VOICE_THROUGH_TV_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "saved_games/player_profile.h"

/* ---------- classes */

class c_voice_through_tv_list : public c_list_widget
{
public:
	c_voice_through_tv_list(short controller_mask);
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

	void setting_selected(s_event_record *const &event, long const &datum_index);

	void set_immediate_save(bool immediate_save)
	{
		m_immediate_save = immediate_save;
	}

private:
	c_list_item_widget m_list_items[k_voice_output_setting_count];
	bool m_immediate_save;
	c_slot2<c_voice_through_tv_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_voice_through_tv : public c_screen_with_menu
{
public:
	c_screen_voice_through_tv(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_voice_through_tv, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_voice_through_tv::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_voice_through_tv *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_voice_through_tv.h", 65)
			c_screen_voice_through_tv(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_voice_through_tv.h", 66, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_in_game(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_voice_through_tv *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_voice_through_tv.h", 75)
			c_screen_voice_through_tv(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_voice_through_tv.h", 76, screen != NULL);
		screen->set_allocated(true);
		screen->set_immediate_save(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

protected:
	void set_immediate_save(bool immediate_save)
	{
		m_list.set_immediate_save(immediate_save);
	}

private:
	c_voice_through_tv_list m_list;
};

#endif // __SCREEN_VOICE_THROUGH_TV_H__
