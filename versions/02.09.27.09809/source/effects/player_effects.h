#ifndef __PLAYER_EFFECTS_H__
#define __PLAYER_EFFECTS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- constants */

enum
{
	_damage_indicate_top = 0,
	_damage_indicate_left,
	_damage_indicate_bottom,
	_damage_indicate_right,
	NUMBER_OF_DAMAGE_INDICATOR_DIRECTIONS
};

/* ---------- forward declarations */

struct real_matrix4x3;
union real_vector3d;
struct render_screen_flash;
struct s_damage_owner;
struct screen_flash_definition;

/* ---------- prototypes */

void player_effect_initialize(void);
void player_effect_dispose(void);
void player_effect_initialize_for_new_map(void);
void player_effect_dispose_from_old_map(void);
void player_effect_update(void);
void scripted_player_effect_set_translation(real x, real y, real z);
void scripted_player_effect_set_rotation(real yaw, real pitch, real roll);
void scripted_player_effect_set_rumble(real left_frequency, real right_frequency);
void scripted_player_effect_start(real max_intensity, real attack);
void scripted_player_effect_stop(real decay);
void player_effect_screen_flash(long user_index, screen_flash_definition *screen_flash, real scale);
void player_effect_screen_flash_stop(long user_index);
void player_telefrag_effect_start(long user_index, real scale);
void player_telefrag_effect_stop(long player_index);
void player_effect_start(long user_index, long damage_effect_definition_index, s_damage_owner const *damage_owner, real_vector3d const *direction, real damage_scale, real shake_scale, bool any_damage_dealt);
void scripted_player_effect_screen_fade_in(real red, real green, real blue, short hs_ticks);
void scripted_player_effect_screen_fade_out(real red, real green, real blue, short hs_ticks);
#ifdef TAG_BUILD
void player_effect_clear_initial_screen_fade(void);
#endif
void player_effect_get_screen_flash(long user_index, render_screen_flash *screen_flash);
void player_effect_get_damage_indicators(long user_index, byte *damage_indicators, real_vector3d *damage_direction_in_viewspace, byte *damage_ticks);
void player_effect_clear_damage_indicators(long user_index);
void player_effect_apply_camera_effect_matrix(long user_index, real_matrix4x3 *matrix);

#endif // __PLAYER_EFFECTS_H__
