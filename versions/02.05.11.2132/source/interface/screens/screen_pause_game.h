#ifndef __SCREEN_PAUSE_GAME_H__
#define __SCREEN_PAUSE_GAME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_window.h"

/* ---------- classes */

class c_screen_pause_game : public c_screen_widget
{
public:
	c_screen_pause_game(e_user_interface_channel channel, e_window_index window_index);
	virtual void dispose();

	virtual void allocate_interactive_child_widget_objects()
	{
	}

	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

	void continue_game(s_event_record *const &event, short const &button_index);
	void revert_to_last_save(s_event_record *const &event, short const &button_index);
	void restart_level(s_event_record *const &event, short const &button_index);
	void save_and_quit(s_event_record *const &event, short const &button_index);

protected:
	c_button_widget m_continue_button;
	c_button_widget m_revert_button;
	c_button_widget m_restart_button;
	c_button_widget m_quit_button;
	c_slot2<c_screen_pause_game, s_event_record *, short> m_continue_slot;
	c_slot2<c_screen_pause_game, s_event_record *, short> m_revert_slot;
	c_slot2<c_screen_pause_game, s_event_record *, short> m_restart_slot;
	c_slot2<c_screen_pause_game, s_event_record *, short> m_quit_slot;
};

#endif // __SCREEN_PAUSE_GAME_H__
