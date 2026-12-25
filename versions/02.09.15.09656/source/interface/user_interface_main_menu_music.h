#ifndef __USER_INTERFACE_MAIN_MENU_MUSIC_H__
#define __USER_INTERFACE_MAIN_MENU_MUSIC_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

class c_user_interface_main_menu_music
{
public:
	enum e_music_state
	{
		_music_state_stopped = 0,
		_music_state_playing,
		k_number_of_music_states
	};

	c_user_interface_main_menu_music();
	void update();
	void reset();
	long get_music_fade_time_milliseconds();
	bool music_done_fading_out();
	real fade_out_progress();

private:
	long get_music_index();
	void start();
	void stop();
	void change_state(e_music_state new_state);
	void change_state_update();
	void update_game_shell_music_state();
	void handle_music_for_loading_screen();

	e_music_state m_music_state;
	e_music_state m_next_music_state;
	e_music_state m_game_shell_music_state;
	long m_last_music_state_set_time;
	long m_looping_sound_index;
	dword m_msecs_when_stopped;
};

#endif // __USER_INTERFACE_MAIN_MENU_MUSIC_H__
