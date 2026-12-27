#ifndef __GAME_SAVE_H__
#define __GAME_SAVE_H__
#pragma once

/* ---------- prototypes */

void game_save_initialize(void);
void game_save_dispose(void);
void game_save_initialize_for_new_map(void);
void game_save_dispose_from_old_map(void);
void game_save_initialize_for_saved_game(long game_state_proc_flags);
void game_save_immediate(void);
bool game_safe_to_save(void);
void game_save_update(void);
void game_save_cancel(void);
bool game_safe_to_speak(void);
bool game_all_quiet(void);
void game_save_safe(void);
void game_save_no_timeout(void);
bool game_saving(void);
void game_save_cinematic_skip(void);

/* ---------- globals */

extern bool debug_game_save;

#endif // __GAME_SAVE_H__
