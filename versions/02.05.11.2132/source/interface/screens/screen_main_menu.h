#ifndef __SCREEN_MAIN_MENU_H__
#define __SCREEN_MAIN_MENU_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_window.h"

/* ---------- forward declarations */

class c_main_menu_button;

/* ---------- classes */

class c_screen_main_menu : public c_screen_widget
{
public:
	c_screen_main_menu(e_user_interface_channel channel, e_window_index window_index);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void allocate_interactive_child_widget_objects();
	virtual void initialize(s_screen_widget_setup_parameters *parameters);
	virtual void post_initialize();

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

	void campaign(s_event_record *const &event, short const &button_index);
	void multiplayer(s_event_record *const &event, short const &button_index);
	void bungienet(s_event_record *const &event, short const &button_index);
	void saved_films(s_event_record *const &event, short const &button_index);
	void options(s_event_record *const &event, short const &button_index);
	void xdemos(s_event_record *const &event, short const &button_index);
	bool split_screen_game_initialize();

protected:
	c_main_menu_button *m_campaign_button;
	c_main_menu_button *m_multiplayer_button;
	c_main_menu_button *m_bungienet_button;
	c_main_menu_button *m_saved_films_button;
	c_main_menu_button *m_options_button;
	c_main_menu_button *m_xdemos_button;
	c_slot2<c_screen_main_menu, s_event_record *, short> m_campaign_slot;
	c_slot2<c_screen_main_menu, s_event_record *, short> m_multiplayer_slot;
	c_slot2<c_screen_main_menu, s_event_record *, short> m_bungienet_slot;
	c_slot2<c_screen_main_menu, s_event_record *, short> m_saved_films_slot;
	c_slot2<c_screen_main_menu, s_event_record *, short> m_options_slot;
	c_slot2<c_screen_main_menu, s_event_record *, short> m_xdemos_slot;
};

#endif // __SCREEN_MAIN_MENU_H__
