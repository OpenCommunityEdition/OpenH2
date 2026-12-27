#ifndef __RENDER_LAYERS_H__
#define __RENDER_LAYERS_H__
#pragma once

/* ---------- headers */

#include "cseries/profile.h"
#include "render/render.h"

/* ---------- constants */

enum e_render_layer
{
	_render_layer_none = 0,
	_render_layer_bumpaccum_utility,
	_render_layer_bumpaccum,
	_render_layer_texaccum_utility,
	_render_layer_texaccum,
	_render_layer_lightmap_indirect,
	_render_layer_lightmap_shadow,
	_render_layer_lightmap_diffuse,
	_render_layer_lightmap_specular,
	_render_layer_self_illumination_utility,
	_render_layer_self_illumination,
	_render_layer_environment_map_utility,
	_render_layer_environment_map,
	_render_layer_stencil_shadow,
	_render_layer_shadow_buffer_generate,
	_render_layer_shadow_buffer_apply,
	_render_layer_lightaccum_utility,
	_render_layer_lightaccum,
	_render_layer_lightaccum_diffuse,
	_render_layer_lightaccum_specular,
	_render_layer_overlay_utility,
	_render_layer_overlay,
	_render_layer_transparent,
	_render_layer_fog_utility,
	_render_layer_fog,
	_render_layer_error_report,
	_render_layer_debug_view,
	k_number_of_render_layers
};

/* ---------- macros */

#define render_scene_geometry_profile(scene_type, render_layer) \
{ \
	static profile_section profile_section_rsgp##render_layer = { "rsgp" #render_layer, NONE, true }; \
	profile_enter(profile_section_rsgp##render_layer); \
	render_scene_geometry(scene_type, render_layer); \
	profile_exit(profile_section_rsgp##render_layer); \
}

/* ---------- prototypes */

bool render_layer_begin(long layer);
void render_layer_draw(void);
void render_layer_end(void);

/* ---------- globals */

/* flags of e_geometry_part_type */
extern long g_valid_part_types_from_render_layer[k_number_of_render_layers];

#endif // __RENDER_LAYERS_H__
