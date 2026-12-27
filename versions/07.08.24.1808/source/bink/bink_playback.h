#ifndef __BINK_PLAYBACK_H__
#define __BINK_PLAYBACK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The flags of bink_playback_start. */
enum
{
	_bink_playback_loop_bit = 0,
	_bink_playback_button_click_stops_movie_bit,
	_bink_playback_prevent_events_to_ui_bit,
	_bink_playback_dont_render_ui_bit,
	_bink_playback_full_screen_bit,
	_bink_playback_unknown5_bit, /* new in 2007: the loading movie has this one or the one before it */
	_bink_playback_return_to_main_menu_when_finished_bit,
	_bink_playback_unknown7_bit, /* new in 2007: the intro movie has it */
	_bink_playback_dont_allow_skipping_if_filesystem_check_thread_is_active_bit,
	_bink_playback_unused9_bit,

	/* Takes more memory, to load the whole movie before the map. Can only be skipped once the map is there. */
	_bink_playback_mask_loading_times_bit,

	_bink_playback_starting_before_a_map_load_bit,
	_bink_playback_outro_bit,
	k_bink_playback_flag_count
};

/* ---------- prototypes */

void bink_playback_initialize(void);
void bink_playback_dispose(void);
void bink_playback_prepare_for_game_state_load(long game_state_flags);
bool bink_playback_active(void);
bool bink_playback_ui_rendering_inhibited(void);
void bink_playback_update(void);
void bink_playback_render(void);
void bink_notify_load_masking_complete(void);
void bink_playback_start(char const *full_pathname, unsigned long flags);
bool bink_playback_in_progress(void);
bool bink_playback_done(void);
bool wmv_playback_disabled(void);
void wmv_playback_skipped(void);
long bink_playback_time_left_hs_ticks(void);
void bink_playback_stop(void);
void bink_playback_stop_due_to_input_device_change(void);
void bink_playback_resize(word width, word height); // the window has another size; the name is ours
void play_credits_movie(void);
void play_bink_movie(char const *name);

/* ---------- globals */

extern bool debug_bink;

#endif // __BINK_PLAYBACK_H__
