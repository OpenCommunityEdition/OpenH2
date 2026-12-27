/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shadowbuffer.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_primitive.h"
#include "shaders/shader_definitions.h"

#ifdef _XBOX
#include "cseries/system_headers.h"
#endif
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\render\\render_layers.cpp"

/* ---------- types */

struct s_layer_settings
{
	long layer;
	long rasterizer_target;
	long clear_flags;
	pixel32 clear_color;
	real clear_z;
	byte clear_stencil;
	long profile;
	long stipple_mode;
	long scene_type;
};

struct s_render_layer_globals
{
	long current_render_layer;
	long scene_type;
	c_render_primitive_list *primitive_list;
};

/* ---------- prototypes */

static bool render_layer_lightmap(bool begin);
static bool render_layer_selfibloomination(bool begin);
static bool render_layer_fog(bool begin);

/* ---------- globals */

/* The layers that are drawn from the primitive list of their scene. Without the braces the compiler would use the
   value instead of the variable. */
static unsigned long const g_primitive_list_layers =
{
	FLAG(_render_layer_texaccum) |
	FLAG(_render_layer_overlay) |
	FLAG(_render_layer_lightmap_indirect) |
	FLAG(_render_layer_sh_prt) |
	FLAG(_render_layer_water_alpha) |
	FLAG(_render_layer_selfillumination) |
	FLAG(_render_layer_environment_map) |
	FLAG(_render_layer_shadow_buffer_generate) |
	FLAG(_render_layer_shadow_buffer_apply) |
	FLAG(_render_layer_lightaccum_diffuse) |
	FLAG(_render_layer_lightaccum_specular) |
	FLAG(_render_layer_lightaccum_albedo) |
	FLAG(_render_layer_transparent) |
	FLAG(_render_layer_fog) |
	FLAG(_render_layer_selfibloomination) |
	FLAG(_render_layer_active_camo) |
	FLAG(_render_layer_active_camo_stencil_modulate) |
	FLAG(_render_layer_decal) |
	FLAG(_render_layer_hologram) |
	FLAG(_render_layer_debug_view)
};

static s_layer_settings const g_layer_settings[k_number_of_render_layers] =
{
	{ _render_layer_none, NONE, 0, 0, 0.0f, 0, NONE, _rasterizer_stipple_mode_disabled, NONE },
	{ _render_layer_texaccum, _rasterizer_target_texture_accumulate, FLAG(_rasterizer_clear_target_bit), 0, 0.0f, 0, _rasterizer_profile_texture_accumulate, _rasterizer_stipple_mode_enabled, _render_primitive_list_type_visible },
	{ _render_layer_overlay, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_overlay, _rasterizer_stipple_mode_enabled, _render_primitive_list_type_visible },
	{ _render_layer_lightmap_indirect, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_lightmap, _rasterizer_stipple_mode_enabled, _render_primitive_list_type_visible },
	{ _render_layer_lightmap_specular, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_lightmap, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_sh_prt, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_sh_prt, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_water_alpha, NONE, FLAG(_rasterizer_clear_target_alpha_bit), 0, 0.0f, 0, _rasterizer_profile_water_alpha, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_selfillumination, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_selfillumination, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_environment_map, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_environment_map, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_stencil_shadows, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_stencil, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_shadow_casting },
	{ _render_layer_shadow_buffer_generate, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_shadow_buffer_generate, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_shadow_casting },
	{ _render_layer_shadow_buffer_apply, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_shadow_buffer, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_lit },
	{ _render_layer_lightaccum_diffuse, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_lightaccum_diffuse, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_lit },
	{ _render_layer_lightaccum_specular, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_lightaccum_specular, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_lit },
	{ _render_layer_lightaccum_albedo, _rasterizer_target_texture_accumulate, 0, 0, 0.0f, 0, _rasterizer_profile_lightaccum_albedo, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_lit },
	{ _render_layer_transparent, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_transparent, _rasterizer_stipple_mode_enabled, _render_primitive_list_type_visible },
	{ _render_layer_fog, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_fog, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_selfibloomination, NONE, FLAG(_rasterizer_clear_target_alpha_bit), 0, 0.0f, 0, _rasterizer_profile_bloomination, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_active_camo, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_transparent, _rasterizer_stipple_mode_enabled, _render_primitive_list_type_visible },
	{ _render_layer_active_camo_stencil_modulate, _rasterizer_target_z, 0, 0, 0.0f, 0, _rasterizer_profile_transparent, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_decal, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_overlay, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_hologram, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_transparent, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_error_report, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_error, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_debug_view, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_debug, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_hud, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_interface_overlay, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible }
};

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

static s_render_layer_globals g_render_layer_globals = { _render_layer_none, NONE, NULL };
static unsigned long g_render_layer_enabled_bits = 0xffffffff;
static unsigned long g_render_layer_multisample_bits;

/* ---------- code */

bool get_layer_stipple_enabled(long layer_index)
{
	match_assert(THIS_FILE, 202, layer_index>=0 && layer_index<k_number_of_render_layers);

	return g_layer_settings[layer_index].stipple_mode == _rasterizer_stipple_mode_enabled;
}

bool render_layer_begin(long layer)
{
	bool success = true;
	long scene_type;
	c_render_primitive_list *primitive_list;

	match_assert(THIS_FILE, 326, layer>=0 && layer<k_number_of_render_layers);
	match_assert(THIS_FILE, 327, g_render_layer_globals.current_render_layer==_render_layer_none);
	match_assert(THIS_FILE, 328, g_layer_settings[layer].layer==layer);

	scene_type = g_layer_settings[layer].scene_type;
	match_assert(THIS_FILE, 331, scene_type != NONE);
	primitive_list = c_render_primitive_list::get_primitive_list_by_type(scene_type);

	if (FLAG(layer) & g_primitive_list_layers)
	{
		match_assert(THIS_FILE, 337, primitive_list!=NULL);
		success = !primitive_list->layer_is_empty(layer);
	}

	if (success)
	{
		switch (layer)
		{
		case _render_layer_environment_map:
			success = render.split_screen_lod.draw_environment_maps;
			break;
		case _render_layer_selfibloomination:
			success = render.split_screen_lod.draw_selfibloomination;
			break;
		case _render_layer_overlay:
			success = render.split_screen_lod.draw_overlays;
			break;
		}
	}

	if (success)
	{
		long rasterizer_target = global_rasterizer_state.rasterizer_target;
		char const *description;

		g_render_layer_globals.current_render_layer = layer;
		g_render_layer_globals.scene_type = scene_type;
		g_render_layer_globals.primitive_list = primitive_list;

		description = NULL;

		switch (g_render_layer_globals.current_render_layer)
		{
		case _render_layer_texaccum: description = "texture accumulate"; break;
		case _render_layer_overlay: description = "overlay"; break;
		case _render_layer_lightmap_indirect: description = "lightmap (indirect)"; break;
		case _render_layer_lightmap_specular: description = "lightmap (specular)"; break;
		case _render_layer_sh_prt: description = "spherical harmonics PRT"; break;
		case _render_layer_water_alpha: description = "water alpha masks"; break;
		case _render_layer_selfillumination: description = "selfillumination"; break;
		case _render_layer_environment_map: description = "env map"; break;
		case _render_layer_stencil_shadows: description = "stencil shadows"; break;
		case _render_layer_shadow_buffer_generate: description = "shadow buffer generate"; break;
		case _render_layer_shadow_buffer_apply: description = "shadow buffer apply"; break;
		case _render_layer_lightaccum_diffuse: description = "lightaccum diffuse"; break;
		case _render_layer_lightaccum_specular: description = "lightaccum specular"; break;
		case _render_layer_lightaccum_albedo: description = "lightaccum albedo"; break;
		case _render_layer_transparent: description = "transparent"; break;
		case _render_layer_fog: description = "fog"; break;
		case _render_layer_selfibloomination: description = "selfibloomination"; break;
		case _render_layer_error_report: description = "error report"; break;
		case _render_layer_debug_view: description = "debug view"; break;
		case _render_layer_hud: description = "hud"; break;
		case _render_layer_active_camo: description = "active camo"; break;
		case _render_layer_active_camo_stencil_modulate: description = "active camo stencil modulate"; break;
		case _render_layer_decal: description = "decal"; break;
		case _render_layer_hologram: description = "hologram"; break;
		default: match_unreachable(THIS_FILE, 398); break;
		}

		rasterizer_profile_insert_section_begin(description, global_real_argb_yellow);

		if (g_layer_settings[layer].rasterizer_target != NONE)
		{
			rasterizer_target = g_layer_settings[layer].rasterizer_target;
		}
		else if (layer == _render_layer_shadow_buffer_generate)
		{
			if (global_render_light_get_flag(_global_render_light_is_lightmap_bit) && !global_render_light_get_flag(_global_render_light_is_self_shadowing_bit))
			{
				rasterizer_target = _rasterizer_target_shadow_primary;
			}
			else
			{
				rasterizer_target = _rasterizer_target_shadow_buffer;
			}
		}
		else
		{
			rasterizer_target = global_rasterizer_state.rasterizer_target;
		}

		global_rasterizer_state.layer_target = rasterizer_target;
		rasterizer_set_target(rasterizer_target, 0, true);

		if (g_layer_settings[layer].clear_flags)
		{
			if (!global_rasterizer_state.rendering_active_camo && !global_rasterizer_state.first_person)
			{
				rasterizer_clear(g_layer_settings[layer].clear_flags, g_layer_settings[layer].clear_color, g_layer_settings[layer].clear_z, g_layer_settings[layer].clear_stencil);
			}
		}
		else if (layer == _render_layer_shadow_buffer_generate)
		{
			if (global_render_light_get_flag(_global_render_light_is_lightmap_bit) && !global_render_light_get_flag(_global_render_light_is_self_shadowing_bit))
			{
				rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0x00ffffff, 0.0f, 0);
			}
			else
			{
				rasterizer_clear(FLAG(_rasterizer_clear_z_bit) | FLAG(_rasterizer_clear_stencil_bit), 0, 1.0f, 0);
			}
		}

		if (g_layer_settings[layer].profile != NONE)
		{
			rasterizer_profile_begin(g_layer_settings[layer].profile);
		}

		if (!rasterizer_screenshot_in_progress())
		{
			rasterizer_set_stipple_mode(g_layer_settings[layer].stipple_mode);
		}
		else
		{
			rasterizer_set_stipple_mode(_rasterizer_stipple_mode_disabled);
		}

		switch (layer)
		{
		case _render_layer_lightmap_indirect:
			success = render_layer_lightmap(true);
			break;
		case _render_layer_shadow_buffer_generate:
			success = true;
#ifdef _XBOX
			rasterizer_shadowbuffer_generation_begin();
#endif
			break;
		case _render_layer_shadow_buffer_apply:
			success = true;
#ifdef _XBOX
			rasterizer_shadowbuffer_application_begin();
#endif
			break;
		case _render_layer_fog:
			success = render_layer_fog(true);
			break;
		case _render_layer_selfibloomination:
			success = render_layer_selfibloomination(true);
			break;
		}

#ifdef _XBOX
		if (render_layer_multisampled(layer))
		{
			rasterizer_submit_renderstate(D3DRS_MULTISAMPLERENDERTARGETMODE, D3DMULTISAMPLEMODE_4X);
		}
#endif
	}

	if (!success)
	{
		g_render_layer_globals.current_render_layer = _render_layer_none;
		rasterizer_profile_insert_section_end();
	}

	if (layer == _render_layer_lightmap_indirect || layer == _render_layer_texaccum)
	{
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_world);
	}
	else
	{
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
	}

	return success;
}

static bool render_layer_lightmap(bool begin)
{
	bool result = true;

	if (begin)
	{
	}
	else
	{
#ifdef _XBOX
		rasterizer_unset_hack_palette(0);
#endif
	}

	return result;
}

static bool render_layer_selfibloomination(bool begin)
{
	bool result = true;

	if (begin)
	{
#ifdef _XBOX
		global_rasterizer_state.selfibloomination = true;
#endif
	}

	return result;
}

static bool render_layer_fog(bool begin)
{
	bool result = true;

	return result;
}

void render_layer_draw(void)
{
	match_assert(THIS_FILE, 549, g_render_layer_globals.current_render_layer!=_render_layer_none);

	global_rasterizer_state.current_render_layer = g_render_layer_globals.current_render_layer;
#ifdef _XBOX
	rasterizer_shader_submit_initialize();
#endif

	if (FLAG(g_render_layer_globals.current_render_layer) & g_primitive_list_layers)
	{
		bool skip = false;

		match_assert(THIS_FILE, 559, g_render_layer_globals.primitive_list!=NULL);

		if (g_render_layer_globals.current_render_layer == _render_layer_fog)
		{
			skip = true;

			if (render_fog_enabled)
			{
				if (global_window_parameters.fog.mode == _render_fog_mode_planar ||
					global_rasterizer_state.rendering_active_camo ||
					global_rasterizer_state.first_person)
				{
					skip = false;
				}
			}
		}

		if (!skip)
		{
			g_render_layer_globals.primitive_list->render_primitives(g_render_layer_globals.scene_type, g_render_layer_globals.current_render_layer);
		}
	}

	global_rasterizer_state.current_render_layer = NONE;
}

void render_layer_end(void)
{
	rasterizer_submit_stipple(1.0f);

	switch (g_render_layer_globals.current_render_layer)
	{
	case _render_layer_texaccum:
		if (stencilshadow_control.shader_profile_mode > 0 || render_layers_enabled() == FLAG(_render_layer_texaccum))
		{
			rasterizer_fullscreen_quad_copy_rendertarget(_rasterizer_target_texture_accumulate, global_rasterizer_state.rasterizer_target);
		}
		else if (stencilshadow_control.texture_specular != 1.0f || stencilshadow_control.texture_diffuse != 1.0f)
		{
			rasterizer_fullscreen_quad_color_blend_with_render_target(
				_rasterizer_target_texture_accumulate,
				0x00ffffff,
				_shader_framebuffer_blend_function_inverse_constant_color_blend,
				(real_to_long_round(stencilshadow_control.texture_specular * 255.0f) << 24) |
				(real_to_long_round(stencilshadow_control.texture_diffuse * 255.0f) << 16) |
				(real_to_long_round(stencilshadow_control.texture_diffuse * 255.0f) << 8) |
				real_to_long_round(stencilshadow_control.texture_diffuse * 255.0f));
		}
		break;
#ifdef _XBOX
	case _render_layer_lightmap_indirect:
		render_layer_lightmap(false);
		break;
	case _render_layer_shadow_buffer_generate:
		rasterizer_shadowbuffer_generation_end();
		break;
	case _render_layer_shadow_buffer_apply:
		rasterizer_shadowbuffer_application_end();
		break;
	case _render_layer_fog:
		render_layer_fog(false);
		break;
	case _render_layer_selfibloomination:
		render_layer_selfibloomination(false);
		break;
#endif
	}

#ifdef _XBOX
	if (render_layer_multisampled(g_render_layer_globals.current_render_layer))
	{
		rasterizer_submit_renderstate(D3DRS_MULTISAMPLERENDERTARGETMODE, D3DMULTISAMPLEMODE_1X);
	}

#endif
	rasterizer_profile_insert_section_end();

	if (g_layer_settings[g_render_layer_globals.current_render_layer].profile != NONE)
	{
		rasterizer_profile_end(g_layer_settings[g_render_layer_globals.current_render_layer].profile);
	}

	g_render_layer_globals.current_render_layer = _render_layer_none;
	global_rasterizer_state.layer_target = NONE;
}

bool render_layer_enabled_bits(long layer, unsigned long enabled_bits)
{
	match_assert(THIS_FILE, 675, layer>=0 && layer<k_number_of_render_layers);

	return TEST_BIT(enabled_bits, layer);
}

long render_layers_enabled_bits(unsigned long enabled_bits)
{
	return enabled_bits & MASK(k_number_of_render_layers);
}

void render_layer_enable_bits(char const *render_layer_name, bool enable, unsigned long *enabled_bits)
{
	if (render_layer_name)
	{
		for (long layer = 0; layer < NUMBEROF(g_render_layer_names); layer++)
		{
			if (strstr(g_render_layer_names[layer], render_layer_name))
			{
				SET_BIT(*enabled_bits, layer, enable);
			}
		}
	}
}

void render_layer_enable_all_bits(bool enable, unsigned long *enabled_bits)
{
	*enabled_bits = enable ? 0xffffffff : 0;
}

bool render_layer_enabled(long layer)
{
	return render_layer_enabled_bits(layer, g_render_layer_enabled_bits);
}

long render_layers_enabled(void)
{
	return render_layers_enabled_bits(g_render_layer_enabled_bits);
}

void render_layer_enable(char const *render_layer_name, bool enable)
{
	render_layer_enable_bits(render_layer_name, enable, &g_render_layer_enabled_bits);
}

void render_layer_enable_all(bool enable)
{
	render_layer_enable_all_bits(enable, &g_render_layer_enabled_bits);
}

bool render_layer_multisampled(long layer)
{
	return render_layer_enabled_bits(layer, g_render_layer_multisample_bits);
}

long render_layers_multisampled(void)
{
	return render_layers_enabled_bits(g_render_layer_multisample_bits);
}

void render_layer_multisample(char const *render_layer_name, bool enable)
{
	render_layer_enable_bits(render_layer_name, enable, &g_render_layer_multisample_bits);
}

void render_layer_multisample_all(bool enable)
{
	render_layer_enable_all_bits(enable, &g_render_layer_multisample_bits);
}
