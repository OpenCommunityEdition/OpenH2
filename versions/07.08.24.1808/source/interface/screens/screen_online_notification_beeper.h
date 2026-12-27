#ifndef __SCREEN_ONLINE_NOTIFICATION_BEEPER_H__
#define __SCREEN_ONLINE_NOTIFICATION_BEEPER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget_window.h"
#include "networking/online/online_xbox.h"

/* ---------- classes */

class c_screen_online_notification_beeper : public c_screen_widget
{
public:
	c_screen_online_notification_beeper(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_online_notification_beeper::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
	void set_sender_gamertag(char const *gamertag);
	void set_icon(long icon_index);

private:
	wchar_t m_sender_gamertag[XONLINE_GAMERTAG_SIZE];
};

#endif // __SCREEN_ONLINE_NOTIFICATION_BEEPER_H__
