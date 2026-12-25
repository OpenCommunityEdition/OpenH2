#ifndef __GAME_STATE_PROCS_H__
#define __GAME_STATE_PROCS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* Every bit is proven by the procedures that test it. */
enum e_game_state_proc_flags
{
	_dont_rebuild_havok_bit = 0,
	_flush_physics_environment_bit,
	_flush_networking_bit,
	_rebuild_players_bit,
	_doesnt_effect_location_after_death_bit,
	_restored_by_scripting_bit,
	_keep_playing_cinematic_outros_bit,
	_dont_cancel_pending_game_save_bit,
	k_game_state_proc_flags_count
};

/* ---------- prototypes */

void game_state_call_before_save_procs(long game_state_proc_flags);
void game_state_call_after_save_procs(long game_state_proc_flags);
void game_state_call_before_load_procs(long game_state_proc_flags);
void game_state_call_after_load_procs(long game_state_proc_flags);

#endif // __GAME_STATE_PROCS_H__
