#ifndef __NEW_HUD_DRAW_H__
#define __NEW_HUD_DRAW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_hud_bitmap_widget_definition;
struct s_hud_screen_effect_widget_definition;
struct s_hud_text_widget_definition;
struct s_new_hud_temporary_user_state;
struct shader_extern_info;
union real_point2d;
union real_rectangle2d;
union rectangle2d;

/* ---------- prototypes */

void new_hud_draw_emblem_in_rect(rectangle2d *rect, long shader_index, long bitmap_group_index, long bitmap_index, long player_index, real alpha);
bool new_hud_use_elite_hud(long user_index);
void new_hud_draw_bitmap_quad(real_point2d *points, long bitmap_group_index, long bitmap_index, real_rectangle2d *texture_bounds, long shader_index);
void new_hud_draw_bitmap_widget(long user_index, s_new_hud_temporary_user_state *state, s_hud_bitmap_widget_definition const *definition, real *input_values);
void new_hud_draw_initialize_for_new_map(void);
void new_hud_draw_screen_effect_widget(long user_index, s_new_hud_temporary_user_state *state, s_hud_screen_effect_widget_definition const *definition, real *input_values);
void new_hud_draw_text_widget(long user_index, s_new_hud_temporary_user_state *state, s_hud_text_widget_definition *definition, real *input_values);
shader_extern_info *new_hud_get_shader_extern_info(void);
bool new_hud_is_bitmap_widget_cached(long user_index, s_new_hud_temporary_user_state *state, s_hud_bitmap_widget_definition const *definition);
bool new_hud_is_screen_effect_widget_cached(long user_index, s_new_hud_temporary_user_state *state, s_hud_screen_effect_widget_definition const *definition, real *input_values);
bool new_hud_is_text_widget_cached(long user_index, s_new_hud_temporary_user_state *state, s_hud_text_widget_definition *definition, real *input_values);

#endif // __NEW_HUD_DRAW_H__
