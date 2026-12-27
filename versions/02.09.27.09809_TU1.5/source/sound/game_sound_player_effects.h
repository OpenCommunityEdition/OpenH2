#ifndef __GAME_SOUND_PLAYER_EFFECTS_H__
#define __GAME_SOUND_PLAYER_EFFECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum string_id;

/* ---------- prototypes */

void game_sound_player_effects_initialize(void);
void game_sound_player_effects_dispose(void);
void game_sound_player_effects_initialize_for_new_map(void);
void game_sound_player_effects_dispose_from_old_map(void);
void game_sound_player_effects_handle_tag_reload(void);
void game_sound_player_effects_restore(void);
void game_sound_player_effects_update(real dt);
void game_sound_player_effects_start_impulse(long damage_effect_definition_index, long response_index);
void scripted_game_sound_player_effects_set_global_effect(string_id effect_name, real scale);
void scripted_game_sound_player_effects_set_global_effect_scale(string_id effect_name, real scale);

#endif // __GAME_SOUND_PLAYER_EFFECTS_H__
