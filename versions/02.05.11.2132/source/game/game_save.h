#ifndef __GAME_SAVE_H__
#define __GAME_SAVE_H__
#pragma once

/* ---------- prototypes */

void game_save_immediate(void);
bool game_safe_to_save(void);
void game_save_update(void);
void game_save_cancel(void);
bool game_safe_to_speak(void);
bool game_all_quiet(void);
void game_save_safe(void);
void game_save_no_timeout(void);
bool game_saving(void);

/* ---------- globals */

extern bool debug_game_save;

#endif // __GAME_SAVE_H__
