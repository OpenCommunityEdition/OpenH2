#ifndef __RASTERIZER_DX8_MODELS_H__
#define __RASTERIZER_DX8_MODELS_H__
#pragma once

/* ---------- forward declarations */

struct render_model_definition;
struct render_model_section;

/* ---------- prototypes */

void rasterizer_dx8_model_simple_lighting_begin(void);
void rasterizer_dx8_model_simple_lighting_section_draw(void);
void rasterizer_dx8_model_simple_lighting_end(void);

#endif // __RASTERIZER_DX8_MODELS_H__
