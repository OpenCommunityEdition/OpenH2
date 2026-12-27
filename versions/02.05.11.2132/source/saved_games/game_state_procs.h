#ifndef __GAME_STATE_PROCS_H__
#define __GAME_STATE_PROCS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void game_state_call_before_save_procs(void);
void game_state_call_after_save_procs(void);
void game_state_call_before_load_procs(void);
void game_state_call_after_load_procs(void);

#endif // __GAME_STATE_PROCS_H__
