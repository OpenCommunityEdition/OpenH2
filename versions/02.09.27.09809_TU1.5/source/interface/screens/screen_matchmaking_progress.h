#ifndef __SCREEN_MATCHMAKING_PROGRESS_H__
#define __SCREEN_MATCHMAKING_PROGRESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_matchmaking_list_items = 16,
	k_maximum_quick_options = 6
};

enum e_matchmaking_stage_pane
{
	_matchmaking_stage_pane_searching = 0,
	_matchmaking_stage_pane_gathering,
	_matchmaking_stage_pane_configuring,
	_matchmaking_stage_pane_countdown,
	k_number_of_matchmaking_stage_panes
};

/* ---------- classes */

class c_matchmaking_list : public c_list_widget
{
public:
	c_matchmaking_list(short controller_mask);
	virtual void initialize();
	virtual void update();
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_maximum_matchmaking_list_items;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void format_anonymous_entry(c_list_item_widget *item);
	void format_empty_entry(c_list_item_widget *item);
	void format_entry(c_list_item_widget *item, long player_index);
	void format_voice_icon(c_list_item_widget *item, long player_index);
	void hide_voice_icon(c_list_item_widget *item);

protected:
	c_list_item_widget m_list_items[k_maximum_matchmaking_list_items];
};

class c_screen_matchmaking_progress : public c_screen_widget
{
public:
	c_screen_matchmaking_progress(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	void get_clan_matchup_string(c_static_wchar_string<256> *out_string);
	string_id get_matchmaking_state_string();
	bool handle_automation_event(s_event_record *event);
	void leave_matchmaking(s_event_record *event);
	void update_configuring();
	void update_countdown();
	void update_gathering();
	void update_map_bitmap();
	void update_searching();

protected:
	e_matchmaking_progress m_matchmaking_progress;
	dword m_last_stage_change_time;
	e_matchmaking_stage_pane m_matchmaking_stage;
	dword m_last_faq_load_time;
	bool m_faq_loaded;
	c_static_wchar_string<256> m_quick_options_strings[k_maximum_quick_options];
	c_static_wchar_string<256> m_faq_string;
	c_matchmaking_list m_matchmaking_list;
};

#endif // __SCREEN_MATCHMAKING_PROGRESS_H__
