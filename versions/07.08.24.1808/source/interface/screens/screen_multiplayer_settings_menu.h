#ifndef __SCREEN_MULTIPLAYER_SETTINGS_MENU_H__
#define __SCREEN_MULTIPLAYER_SETTINGS_MENU_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_widget_window.h"
#include "saved_games/player_profile.h"

/* ---------- classes */

/* A screen that edits the appearance of a player, and puts the old one back when it is cancelled. */
class c_screen_player_appearance_base : public c_screen_with_menu
{
public:
	c_screen_player_appearance_base(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask, c_list_widget *menu) :
		c_screen_with_menu(screen_id, channel, window_index, controller_mask, menu),
		m_profile_valid(false)
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();
		if (profile != NULL)
		{
			m_profile_valid = true;
			m_backup_profile = *profile;
		}
	}

	virtual bool handle_event(s_event_record *event)
	{
		bool handled = false;

		if (event->type == _event_type_button_press)
		{
			switch (event->component)
			{
			case _controller_component_button_b:
			case _controller_component_button_back:
				if (m_profile_valid)
				{
					s_player_profile *profile = user_interface_get_edit_player_profile();
					if (profile != NULL)
					{
						*profile = m_backup_profile;
					}
				}
				break;
			}
		}

		if (!handled)
		{
			handled = c_screen_with_menu::handle_event(event);
		}

		return handled;
	}

protected:
	bool m_profile_valid;
	s_player_profile m_backup_profile;
};

#endif // __SCREEN_MULTIPLAYER_SETTINGS_MENU_H__
