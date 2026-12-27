#ifndef __LIGHTMAP_RENDER_MODEL_H__
#define __LIGHTMAP_RENDER_MODEL_H__
#pragma once

/* ---------- prototypes */

void initialize_render_model_lightmap_globals();
void render_render_model_level_of_detail_lightmaps(long source_index, long render_model_index, long level_of_detail);
void render_render_model_lightmaps(char const *name);

#endif // __LIGHTMAP_RENDER_MODEL_H__
