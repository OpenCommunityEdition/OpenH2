#ifndef __SCREEN_MATCHMAKING_PROGRESS_H__
#define __SCREEN_MATCHMAKING_PROGRESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_window.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_quick_options = 6
};

/* the names of the panes are those of 2004, the last one is gone */
enum e_matchmaking_stage_pane
{
	_matchmaking_stage_pane_searching = 0,
	_matchmaking_stage_pane_gathering,
	_matchmaking_stage_pane_configuring,
	k_number_of_matchmaking_stage_panes
};

/* ---------- classes */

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

	string_id get_matchmaking_state_string();
	void handle_matchmaking_failure(s_event_record *event);
	void leave_matchmaking();
	void update_configuring();
	void update_gathering();
	void update_map_bitmap();
	void update_searching();

protected:
	c_static_wchar_string<512> m_quick_options_strings[k_maximum_quick_options];
	bool m_matchmaking_started;
	bool m_unknown225D;                           /* always false; update does nothing when it is set */
	bool m_unknown225E;                           /* always false, never read */
};

#endif // __SCREEN_MATCHMAKING_PROGRESS_H__
