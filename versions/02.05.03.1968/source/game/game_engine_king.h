#ifndef __GAME_ENGINE_KING_H__
#define __GAME_ENGINE_KING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct model_vertex_uncompressed;
struct render_animation;
struct render_lighting;
union real_rgb_color;

/* ---------- prototypes */

void render_dynamic_quad_initialize(void);
void render_dynamic_quad(model_vertex_uncompressed *verts, long shader_index, render_lighting const *lighting, render_animation const *animation, real u_scale, real v_scale);

/* ---------- globals */

extern real_rgb_color global_default_animation_colors[4];
extern real global_default_animation_values[4];

#endif // __GAME_ENGINE_KING_H__
