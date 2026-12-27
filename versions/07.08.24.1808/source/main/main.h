#ifndef __MAIN_H__
#define __MAIN_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_main_pregame_frame;

/* ---------- prototypes */

void main_debug_flag_set(long index, bool value);
bool main_debug_flag_get(long index);
void main_loop(void);
void main_loop_pregame(e_main_pregame_frame pregame_frame, char const *text);
void main_loop_blocking_load(real progress);
void main_exit_game(void);
bool main_exit_game_pending(void);
void main_load_map_and_wait(void);
void main_cinematic_sound_sync_begin(void);
bool main_cinematic_sound_sync_in_progress(void);
bool main_cinematic_sound_sync_completed(void);
void main_revert_map(void);
void main_revert_map_scripting(void);
void main_save_and_exit_campaign(void);
void main_unknown4F_set(bool value);
bool main_unknown4F_get(void);
void main_skip_cinematic(void);
bool main_save_map_pending(void);
void main_save_map(void);
void main_save_core(void);
void main_load_core(void);
void main_load_core_name(char const *core_name);
void main_switch_structure_bsp(short new_structure_bsp_index);
void main_update_pending_structure_bsp_switch(void);
void main_user_interface_save_files(void);
void main_run_demos(void);
bool main_time_halted(void);
void main_events_reset(void);
bool main_events_pending(void);
void main_halt_and_display_errors(void);
bool main_startup_sequence_pending(void);
bool main_halted_with_errors(void);
void main_verify_memory(void);
void main_crash(char const *str);
#ifdef TAG_BUILD
inline void main_status_print(void) {}
#else
void main_status_print(void);
#endif
void main_status_dump(void);
void main_print_version(void);
void main_prepare_for_xlaunch_new_image(void);
void main_kick_startup_masking_sequence(bool starting_for_blocking_map_load);
bool main_startup_sequence(void);
void main_halt_and_catch_fire(void);
void main_save_core_name(char const *core_name);
void main_menu_launch(void);
void main_reset_map(void);
void main_status(char const *status_type, char const *status_format, ...);

/* ---------- globals */

extern bool debug_console_pauses_game;
extern bool debug_no_drawing;
extern bool check_system_heap;
extern bool force_crash_uploads;
extern bool main_map_load_thread_is_running;

#endif // __MAIN_H__
