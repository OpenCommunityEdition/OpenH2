#ifndef __SCREEN_GAME_DETAILS_H__
#define __SCREEN_GAME_DETAILS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "networking/logic/network_logic.h"
#include "networking/network_game_definitions.h"

/* ---------- constants */

#define SCREEN_GAME_DETAILS_H "e:\\h2v\\main\\source\\interface\\screens\\screen_game_details.h"

enum
{
	k_number_of_game_details_items = 1
};

/* ---------- types */

struct s_screen_game_details_setup_parameters : c_screen_widget_setup_parameters
{
	long available_squad_index;
};

/* ---------- classes */

class c_game_details_list : public c_list_widget
{
public:
	c_game_details_list(short controller_mask);
	virtual bool handle_event(s_event_record *event);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_game_details_items;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record * const &event, long const &data_index);

	void set_game(long available_squad_index, s_available_session const *game_info)
	{
		match_assert(SCREEN_GAME_DETAILS_H, 63, game_info==NULL || available_squad_index==NONE);

		m_available_squad_index = available_squad_index;

		if (game_info != NULL)
		{
			m_game_info = *game_info;
			m_game_info_valid = true;
		}
		else
		{
			csmemset(&m_game_info, 0, sizeof(m_game_info));
			m_game_info_valid = false;
		}
	}

	void set_unknown14C(bool value)
	{
		m_unknown14C = value;
	}

private:
	c_list_item_widget m_list_items[k_number_of_game_details_items];
	c_slot2<c_game_details_list, s_event_record *, long> m_item_selected_slot;
	bool m_unknown14C;                            /* the setup parameters' unknownC; nothing here reads it */
	s_available_session m_game_info;
	bool m_game_info_valid;
	long m_available_squad_index;
};

/* A game that the squad browser found (kept as a copy, or followed by its index), or that of the current session. The names of the members are ours but for m_playlist_index. */
class c_screen_game_details : public c_screen_with_menu
{
public:
	c_screen_game_details(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_game_details, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_game_info_valid(false),
		m_available_squad_index(NONE),
		m_playlist_index(0),
		m_xbox_live(false)
	{
	}

	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void post_initialize();

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	static c_screen_widget *load_internal(c_screen_widget_setup_parameters *parameters, bool xbox_live, bool current_session)
	{
		c_screen_game_details *screen = UI_NEW(SCREEN_GAME_DETAILS_H, 117)
			c_screen_game_details(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);

		match_assert(SCREEN_GAME_DETAILS_H, 118, screen != NULL);

		screen->set_allocated(true);
		m_error_displayed = false;

		s_available_session const *game_info = NULL;
		long available_squad_index = static_cast<s_screen_game_details_setup_parameters *>(parameters)->available_squad_index;

		if (xbox_live)
		{
			screen->m_available_squad_index = available_squad_index;
		}
		else
		{
			screen->m_available_squad_index = NONE;
			game_info = user_interface_available_squad_get(available_squad_index);

			if (game_info != NULL && (!game_info->session_valid || !game_info->status_data_valid))
			{
				game_info = NULL;
			}
		}

		if (game_info != NULL)
		{
			screen->m_game_info = *game_info;
			screen->m_game_info_valid = true;
		}
		else
		{
			csmemset(&screen->m_game_info, 0, sizeof(screen->m_game_info));
			screen->m_game_info_valid = false;
		}

		screen->m_list.set_game(screen->m_available_squad_index, game_info);
		screen->m_list.set_unknown14C(parameters->m_unknownC != 0);
		screen->m_xbox_live = xbox_live;
		screen->m_current_session = current_session;
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return load_internal(parameters, false, false);
	}

	static c_screen_widget *load_for_xbox_live(c_screen_widget_setup_parameters *parameters)
	{
		return load_internal(parameters, true, false);
	}

protected:
	s_network_squad_status_data const *get_status_data();
	s_available_session const *get_game_info();
	bool qos_successful();
	void update_text();
	void update_bitmaps();
	void update_button_keys();
	void update_players();

	static bool m_error_displayed;

	c_game_details_list m_list;
	s_available_session m_game_info;
	bool m_game_info_valid;
	long m_available_squad_index;
	long m_playlist_index;
	bool m_xbox_live;
	bool m_current_session;
};

#endif // __SCREEN_GAME_DETAILS_H__
