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
	_render_layer_texaccum,
	_render_layer_overlay,
	_render_layer_lightmap_indirect,
	_render_layer_lightmap_specular,
	_render_layer_sh_prt,
	_render_layer_water_alpha,
	_render_layer_selfillumination,
	_render_layer_environment_map,
	_render_layer_stencil_shadows,
	_render_layer_shadow_buffer_generate,
	_render_layer_shadow_buffer_apply,
	_render_layer_lightaccum_diffuse,
	_render_layer_lightaccum_specular,
	_render_layer_lightaccum_albedo,
	_render_layer_transparent,
	_render_layer_fog,
	_render_layer_selfibloomination,
	_render_layer_active_camo,
	_render_layer_active_camo_stencil_modulate,
	_render_layer_decal,
	_render_layer_hologram,
	_render_layer_error_report,
	_render_layer_debug_view,
	_render_layer_hud,
	k_number_of_render_layers
};

/* ---------- macros */

#define render_scene_geometry_profile(collection_type, render_layer) \
{ \
	static profile_section profile_section_rsgp##render_layer = { "rsgp" #render_layer, NONE, true }; \
	profile_enter(profile_section_rsgp##render_layer); \
	render_scene_geometry(collection_type, render_layer, NONE); \
	profile_exit(profile_section_rsgp##render_layer); \
}

/* ---------- prototypes */

bool get_layer_stipple_enabled(long layer_index);
bool render_layer_begin(long layer);
void render_layer_draw(void);
void render_layer_end(void);
bool render_layer_enabled_bits(long layer, unsigned long enabled_bits);
long render_layers_enabled_bits(unsigned long enabled_bits);
void render_layer_enable_bits(char const *render_layer_name, bool enable, unsigned long *enabled_bits);
void render_layer_enable_all_bits(bool enable, unsigned long *enabled_bits);
bool render_layer_enabled(long layer);
long render_layers_enabled(void);
void render_layer_enable(char const *render_layer_name, bool enable);
void render_layer_enable_all(bool enable);
bool render_layer_multisampled(long layer);
long render_layers_multisampled(void);
void render_layer_multisample(char const *render_layer_name, bool enable);
void render_layer_multisample_all(bool enable);

/* ---------- globals */

/* Layer selection and shader diagnostics each have their own copy. */
static char const *g_render_layer_names[k_number_of_render_layers] =
{
	"",
	"texaccum",
	"overlay",
	"lightmap",
	"",
	"sh prt",
	"water alpha",
	"selfillumination",
	"environment_map",
	"stencil_shadow",
	"shadow_buffer_generate",
	"shadow_buffer_apply",
	"lightaccum_diffuse",
	"lightaccum_specular",
	"lightaccum_albedo",
	"transparent",
	"fog",
	"selfibloomination",
	"active_camo",
	"active_camo_stencil",
	"decal",
	"hologram",
	"error_report",
	"",
	""
};

#endif // __RENDER_LAYERS_H__
