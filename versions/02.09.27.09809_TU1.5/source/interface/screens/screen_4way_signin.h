#ifndef __SCREEN_4WAY_SIGNIN_H__
#define __SCREEN_4WAY_SIGNIN_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget_window.h"

/* ---------- classes */

/* The screen on which the four controllers sign in before a multiplayer game. */
class c_screen_4way_signin : public c_screen_widget
{
public:
	enum e_multiplayer_mode
	{
		_multiplayer_mode_coop = 0,
		_multiplayer_mode_splitscreen,
		_multiplayer_mode_system_link,
		_multiplayer_mode_xbox_live,
		_multiplayer_mode_game_invite
	};

	static c_screen_4way_signin *allocate(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_coop(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_splitscreen(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_system_link(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_xbox_live(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_game_invite(c_screen_widget_setup_parameters *parameters);

	c_screen_4way_signin(e_user_interface_channel channel, e_window_index window_index, short controller_mask);

	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	void set_multiplayer_mode(e_multiplayer_mode mode)
	{
		m_multiplayer_mode = mode;
	}

	bool handle_automation_event(s_event_record *event);
	bool handle_signed_in_controller_button_event(s_event_record *event);
	bool handle_signed_out_controller_button_event(s_event_record *event);

private:
	e_multiplayer_mode m_multiplayer_mode;
};

#endif // __SCREEN_4WAY_SIGNIN_H__
