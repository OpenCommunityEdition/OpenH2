#ifndef __ONLINE_MENU_CHANNEL_H__
#define __ONLINE_MENU_CHANNEL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/user_interface_channel.h"
#include "networking/online/online_account_xbox.h"

/* ---------- forward declarations */

class c_screen_online_notification_beeper;

/* ---------- classes */

struct s_online_notification_state
{
	unsigned long display_expiration_time;
	s_online_notification notification;
	bool new_notification;
};

class c_online_menu_channel : public c_user_interface_channel
{
public:
	c_online_menu_channel();
	virtual void dispose_from_old_map();
	virtual void update();
	virtual void render(rectangle2d const *bounds);

	void collapsed_online_menu_update();
	void load_collapsed_online_menu();
	void dispose_collapsed_online_menu();
	void display_online_notification_beeper(e_controller_index controller_index);
	void dispose_online_notification_beeper();
	void check_for_notification_receipt();
	void monitor_notification_beepers();

private:
	c_screen_widget *m_collapsed_online_menu_tab;
	c_screen_online_notification_beeper *m_online_notification_beeper;
	s_online_notification_state m_notifications[k_number_of_controllers];
	unsigned long m_last_notification_check_time;
};

#endif // __ONLINE_MENU_CHANNEL_H__
