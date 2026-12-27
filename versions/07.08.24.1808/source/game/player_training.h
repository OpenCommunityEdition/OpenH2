#ifndef __PLAYER_TRAINING_H__
#define __PLAYER_TRAINING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum string_id;
struct player_action;
#ifdef TAG_BUILD
struct tag_block;
#endif

/* ---------- types */

/* a player profile keeps this: how often every piece of training was completed, in two bits */
struct s_player_training_profile_data
{
	unsigned long training_blob_bitvector_low;
	unsigned long training_blob_bitvector_high;
	long expansion[6];
};

/* ---------- prototypes */

void player_training_handle_saved_game(long game_state_proc_flags);
void player_training_notify_kill(long killing_player_index, long dead_object_index, byte damage_reporting_info);
void player_training_notify_grenade_pickup(long player_index);
void player_training_unit_submitted_action(long player_index, long unit_index, long action_index, bool action_result);
void player_training_device_touched(long device_index, long player_index);
void player_training_examine_action(long player_index, player_action const *action);
void player_training_update_player(long player_index);
void player_training_initialize(void);
void player_training_dispose(void);
void player_training_initialize_for_new_map(void);
void player_training_dispose_from_old_map(void);
void player_training_notify_players_created(void);
void player_training_render_screen(long user_index);
void player_training_activate_flashlight(void);
void player_training_activate_crouch(void);
void player_training_activate_stealth(void);
void player_training_set_scripted_training_text(string_id string_id_text);
void player_training_show_scripted_training_text(bool show);
void player_training_enable_scripted(bool enable);
#ifdef TAG_BUILD
char *player_training_entry_data_format_proc(long tag_index, tag_block *block, long element_index, char *string, long string_size);
#endif

/* ---------- globals */

extern bool player_training_debug;
extern bool player_training_disable;

#endif // __PLAYER_TRAINING_H__
