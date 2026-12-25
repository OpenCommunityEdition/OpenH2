#ifndef __SCREEN_SINGLE_PLAYER_PROFILE_SELECT_H__
#define __SCREEN_SINGLE_PLAYER_PROFILE_SELECT_H__
#pragma once

/* ---------- headers */

#include "interface/signal_slot.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum
{
	k_player_profile_list_basic_item_count = 4,
	k_player_profile_list_fancy_item_count = 6,
	k_maximum_decorated_player_profile_name_length = 50
};

/* ---------- types */

struct s_cached_player_profile
{
	s_cached_player_profile()
	{
		reset();
	}

	void reset()
	{
		profile_index = NONE;
		csmemset(&profile, 0, sizeof(profile));
	}

	long profile_index;
	s_player_profile profile;
	wchar_t decorated_name[k_maximum_decorated_player_profile_name_length];
};

/* ---------- classes */

class c_player_profile_list : public c_list_widget
{
public:
	c_player_profile_list(short controller_mask);
	virtual void initialize();
	virtual void dispose();
	virtual void update();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);
	virtual s_cached_player_profile *get_cached_profiles(long *count) = 0;
	virtual s_player_appearance const *get_cached_profile_appearance(long profile_index);
	virtual void update_cached_player_profile_data();
	virtual wchar_t const *get_cached_profile_name(long profile_index, bool include_gamertag);

	void try_setting_list_to_last_used_profile();
	void populate_player_profile_list_contents();
	void reset_player_profile_list_contents();
	bool create_new_profile(e_controller_index controller_index);
	void player_profile_selected(s_event_record *const &event, long const &datum_index);
	bool focused_item_is_create_new_profile();
	s_cached_player_profile *get_focused_cached_profile();

	void set_offer_gamertag_signin(bool offer_gamertag_signin)
	{
		m_offer_gamertag_signin = offer_gamertag_signin;
	}

	void set_editing_settings(bool editing_settings)
	{
		m_editing_settings = editing_settings;
	}

private:
	void reset_profile_list_internal();

protected:
	bool m_offer_gamertag_signin;
	bool m_editing_settings;
	bool m_refresh_list;
	long m_last_edit_profile_index;
	c_slot2<c_player_profile_list, s_event_record *, long> m_item_selected_slot;
};

class c_player_profile_list_basic : public c_player_profile_list
{
public:
	c_player_profile_list_basic(short controller_mask) :
		c_player_profile_list(controller_mask),
		m_list_items(),
		m_cached_profiles()
	{
	}

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual s_cached_player_profile *get_cached_profiles(long *count)
	{
		*count = NUMBEROF(m_cached_profiles);
		return m_cached_profiles;
	}

private:
	c_list_item_widget m_list_items[k_player_profile_list_basic_item_count];
	s_cached_player_profile m_cached_profiles[k_player_profile_list_basic_item_count];
};

class c_player_profile_list_fancy : public c_player_profile_list
{
public:
	c_player_profile_list_fancy(short controller_mask) :
		c_player_profile_list(controller_mask),
		m_list_items(),
		m_cached_profiles()
	{
	}

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual s_cached_player_profile *get_cached_profiles(long *count)
	{
		*count = NUMBEROF(m_cached_profiles);
		return m_cached_profiles;
	}

private:
	c_list_item_widget m_list_items[k_player_profile_list_fancy_item_count];
	s_cached_player_profile m_cached_profiles[k_player_profile_list_fancy_item_count];
};

class c_screen_single_player_profile_select : public c_screen_with_menu
{
public:
	c_screen_single_player_profile_select(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_single_player_profile_select, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_offer_gamertag_signin(false)
	{
	}

	virtual void pre_initialize()
	{
		m_list.set_offer_gamertag_signin(m_offer_gamertag_signin);
		c_screen_widget::pre_initialize();
	}

	virtual void post_initialize();

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return m_offer_gamertag_signin ? &load_with_gamertag_offer : &load_without_gamertag_offer;
	}

	static c_screen_widget *load_without_gamertag_offer(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_single_player_profile_select *screen = UI_NEW("..\\..\\source\\interface\\screens\\screen_single_player_profile_select.h", 194)
			c_screen_single_player_profile_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("..\\..\\source\\interface\\screens\\screen_single_player_profile_select.h", 195, screen != NULL);
		screen->set_allocated(true);
		screen->set_offer_gamertag_signin(false);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_with_gamertag_offer(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_single_player_profile_select *screen = UI_NEW("..\\..\\source\\interface\\screens\\screen_single_player_profile_select.h", 205)
			c_screen_single_player_profile_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("..\\..\\source\\interface\\screens\\screen_single_player_profile_select.h", 206, screen != NULL);
		screen->set_allocated(true);
		screen->set_offer_gamertag_signin(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	void set_offer_gamertag_signin(bool offer_gamertag_signin)
	{
		m_offer_gamertag_signin = offer_gamertag_signin;
	}

private:
	c_player_profile_list_basic m_list;
	bool m_offer_gamertag_signin;
};

class c_screen_single_player_profile_select_fancy : public c_screen_with_menu
{
public:
	c_screen_single_player_profile_select_fancy(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_single_player_profile_select_fancy, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_selected_profile(),
		m_focused_is_create_new_profile(false)
	{
		m_list.set_editing_settings(true);
		csmemset(&m_selected_profile, 0, sizeof(s_cached_player_profile));
	}

	virtual void update();
	virtual void deserialize(s_screen_widget_state *state);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_single_player_profile_select_fancy::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_single_player_profile_select_fancy *screen = UI_NEW("..\\..\\source\\interface\\screens\\screen_single_player_profile_select.h", 282)
			c_screen_single_player_profile_select_fancy(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("..\\..\\source\\interface\\screens\\screen_single_player_profile_select.h", 283, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

protected:
	s_cached_player_profile *get_selected_profile();
	bool get_focused_is_create_new_profile();

	c_player_profile_list_fancy m_list;
	s_cached_player_profile m_selected_profile;
	bool m_focused_is_create_new_profile;
};

/* ---------- globals */

extern bool g_user_interface_tried_silent_signin_on_in_this_boot;

#endif // __SCREEN_SINGLE_PLAYER_PROFILE_SELECT_H__
