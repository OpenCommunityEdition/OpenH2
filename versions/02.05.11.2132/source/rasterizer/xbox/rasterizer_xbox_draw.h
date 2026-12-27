#ifndef __RASTERIZER_XBOX_DRAW_H__
#define __RASTERIZER_XBOX_DRAW_H__
#pragma once

/* ---------- types */

struct render_model_definition;

/* ---------- prototypes */

void rasterizer_pass_begin(long pass_index);
void rasterizer_environment_draw(long scene_type);
bool rasterizer_model_begin(render_model_definition const *parameters, bool first_person);
void rasterizer_model_section_draw(long region_index, long section_index);
void rasterizer_model_end(void);
void rasterizer_pass_end(void);
bool rasterizer_pass_needs_geometry(void);

#endif // __RASTERIZER_XBOX_DRAW_H__
