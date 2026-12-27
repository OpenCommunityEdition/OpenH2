#ifndef __GAME_SOUND_DETERMINISTIC_H__
#define __GAME_SOUND_DETERMINISTIC_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- types */

struct s_game_sound_deterministic_permutation
{
	c_enum<long, char, NONE, 9> pitch_range_index;
	c_enum<long, char, NONE, 32> permutation_index;
};

/* ---------- forward declarations */

struct s_game_sound_deterministic_globals;

/* ---------- prototypes */

void game_sound_deterministic_initialize(void);
void game_sound_deterministic_dispose(void);
void game_sound_deterministic_initialize_for_new_map(void);
void game_sound_deterministic_dispose_from_old_map(void);
short game_sound_deterministic_get_permutation_state(long sound_definition_index, unsigned long *state_out);
bool game_sound_deterministic_set_permutation_state(long sound_definition_index, unsigned long state_in);
void game_sound_deterministic_pick_permutation(long sound_definition_index, s_game_sound_deterministic_permutation *out_deterministic_permutation, bool *exhausted_permutations);
real game_sound_deterministic_get_permutation_playing_time(long sound_definition_index, s_game_sound_deterministic_permutation const *deterministic_permutation);
bool game_sound_deterministic_reset_timer(long sound_definition_index, real delay_in_seconds);
bool game_sound_deterministic_sound_delayed(long sound_definition_index);
bool game_sound_deterministic_permutation_valid(s_game_sound_deterministic_permutation const *permutation);
void game_sound_deterministic_update_timers(void);
#ifdef TAG_BUILD
void game_sound_deterministic_handle_tag_reload(void);
#endif

/* ---------- globals */

extern s_game_sound_deterministic_globals *g_game_sound_deterministic_globals;

#endif // __GAME_SOUND_DETERMINISTIC_H__
