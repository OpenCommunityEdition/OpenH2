#ifndef __NEW_HUD_DRAW_H__
#define __NEW_HUD_DRAW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct s_hud_bitmap_widget_definition;
struct s_hud_screen_effect_widget_definition;
struct s_hud_text_widget_definition;
struct s_new_hud_temporary_user_state;
struct shader_extern_info;
union rectangle2d;

/* ---------- prototypes */

void new_hud_draw_emblem_in_rect(rectangle2d *rect, long shader_index, long bitmap_group_index, long bitmap_index, long player_index, real alpha);
bool new_hud_use_elite_hud(long user_index);
real new_hud_get_function_value(long user_index, string_id name);
void new_hud_draw_bitmap(real_point2d position, short width, short height, real scale, real theta, long bitmap_group_index, long bitmap_index, real_rectangle2d const *texture_bounds, long shader_index);
void new_hud_draw_bitmap_quad(real_point2d *points, long bitmap_group_index, long bitmap_index, real_rectangle2d *texture_bounds, long shader_index);
void new_hud_draw_bitmap_widget(long user_index, s_new_hud_temporary_user_state *state, s_hud_bitmap_widget_definition const *definition, real *input_values);
void new_hud_draw_initialize_for_new_map(void);
void new_hud_draw_screen_effect_widget(long user_index, s_new_hud_temporary_user_state *state, s_hud_screen_effect_widget_definition const *definition, real *input_values);
void new_hud_draw_text_widget(long user_index, s_new_hud_temporary_user_state *state, s_hud_text_widget_definition *definition, real *input_values);
shader_extern_info *new_hud_get_shader_extern_info(void);
bool new_hud_is_bitmap_widget_cached(long user_index, s_new_hud_temporary_user_state *state, s_hud_bitmap_widget_definition const *definition);
bool new_hud_is_screen_effect_widget_cached(long user_index, s_new_hud_temporary_user_state *state, s_hud_screen_effect_widget_definition const *definition, real *input_values);
bool new_hud_is_text_widget_cached(long user_index, s_new_hud_temporary_user_state *state, s_hud_text_widget_definition *definition, real *input_values);

/* ---------- macros */

/* agent 19: please use the name in new_hud.h, then this goes */
#define g_interface_scale new_hud_screen_scale

#endif // __NEW_HUD_DRAW_H__
