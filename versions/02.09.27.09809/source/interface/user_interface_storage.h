#include "input/controllers.h"
#ifndef __USER_INTERFACE_STORAGE_H__
#define __USER_INTERFACE_STORAGE_H__
#pragma once

/* ---------- forward declarations */

class c_user_interface_storage_work_pool;
struct s_game_variant;
struct s_player_profile;
struct s_saved_game_io_completion;

/* ---------- prototypes */

bool user_interface_storage_io_in_progress(void);
c_user_interface_storage_work_pool *user_interface_storage_work_pool_create(void);
s_saved_game_io_completion *user_interface_storage_allocate_io_completion(c_user_interface_storage_work_pool *work_pool);
void user_interface_storage_block_input_on_work_pool_completion(c_user_interface_storage_work_pool *work_pool, bool pause_game);
void user_interface_storage_save_game_variant(e_controller_index controller_index, long variant_index, s_game_variant *variant, c_user_interface_storage_work_pool *work_pool);
void user_interface_storage_save_player_profile(e_controller_index controller_index, long profile_index, s_player_profile *profile, c_user_interface_storage_work_pool *work_pool);

/* ---------- globals */

extern bool g_ui_force_long_progress;

#endif // __USER_INTERFACE_STORAGE_H__
