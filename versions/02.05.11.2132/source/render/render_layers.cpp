/* ---------- headers */

#include "cseries/cseries.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_primitive.h"
#include "rasterizer/rasterizer_profile.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lod.h"

#include <math.h>
#include "cseries/cseries_platform.h"

#include "rasterizer/xbox/rasterizer_xbox_draw.h"

#ifdef _XBOX

#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_environment.h"
#include "rasterizer/xbox/rasterizer_xbox_fog.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include <d3d8perf.h>

#endif // _XBOX

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_layers.cpp"

/* ---------- types */

struct s_render_layer_globals
{
	long current_render_layer;
	long scene_type;
	c_rasterizer_primitive_list *primitive_list;
};

/* ---------- prototypes */

static void render_layer_texaccum(bool begin);
static void render_layer_error_report(bool begin);

#ifdef _XBOX

static void render_layer_utility(bool begin);
static void render_layer_bumpaccum(bool begin);
static void render_layer_lightmap(bool begin);
static void render_layer_self_illumination(bool begin);
static void render_layer_lightmap_diffuse(bool begin);
static void render_layer_environment_map(bool begin);
static void render_layer_stencil_shadow(bool begin);
static void render_layer_shadow_buffer_generate(bool begin);
static void render_layer_shadow_buffer_apply(bool begin);
static void render_layer_lightaccum(bool begin);
static void render_layer_overlay(bool begin);
static void render_layer_transparent(bool begin);
static void render_layer_fog(bool begin);
static void render_layer_debug_view(bool begin);
static void clip_d3d_rect_to_screen(D3DRECT *rect);
static bool render_layer_lightmap_diffuse_setup(void *data);
static bool render_layer_lightmap_diffuse_get_register(long stream_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool rasterizer_stencilshadow_bumpmaps_setup(void *data);
static bool rasterizer_stencilshadow_bumpmaps_get_register(long stream_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

#endif // _XBOX

/* ---------- globals */

/* The layers that are drawn from the primitive list of their scene. */
static unsigned long const g_layers_which_use_primitive_lists =
{
	FLAG(_render_layer_bumpaccum_utility) |
	FLAG(_render_layer_bumpaccum) |
	FLAG(_render_layer_texaccum_utility) |
	FLAG(_render_layer_texaccum) |
	FLAG(_render_layer_lightmap_indirect) |
	FLAG(_render_layer_self_illumination_utility) |
	FLAG(_render_layer_self_illumination) |
	FLAG(_render_layer_environment_map_utility) |
	FLAG(_render_layer_environment_map) |
	FLAG(_render_layer_shadow_buffer_generate) |
	FLAG(_render_layer_shadow_buffer_apply) |
	FLAG(_render_layer_lightaccum_utility) |
	FLAG(_render_layer_lightaccum) |
	FLAG(_render_layer_overlay_utility) |
	FLAG(_render_layer_overlay) |
	FLAG(_render_layer_transparent) |
	FLAG(_render_layer_fog_utility) |
	FLAG(_render_layer_fog) |
	FLAG(_render_layer_debug_view)
};

static long g_scene_type_from_render_layer[k_number_of_render_layers] =
{
	NONE, /* _render_layer_none */
	_render_scene_type_visible, /* _render_layer_bumpaccum_utility */
	_render_scene_type_visible, /* _render_layer_bumpaccum */
	_render_scene_type_visible, /* _render_layer_texaccum_utility */
	_render_scene_type_visible, /* _render_layer_texaccum */
	_render_scene_type_visible, /* _render_layer_lightmap_indirect */
	_render_scene_type_visible, /* _render_layer_lightmap_shadow */
	_render_scene_type_visible, /* _render_layer_lightmap_diffuse */
	_render_scene_type_visible, /* _render_layer_lightmap_specular */
	_render_scene_type_visible, /* _render_layer_self_illumination_utility */
	_render_scene_type_visible, /* _render_layer_self_illumination */
	_render_scene_type_visible, /* _render_layer_environment_map_utility */
	_render_scene_type_visible, /* _render_layer_environment_map */
	_render_scene_type_shadow_casting, /* _render_layer_stencil_shadow */
	_render_scene_type_shadow_casting, /* _render_layer_shadow_buffer_generate */
	_render_scene_type_visible, /* _render_layer_shadow_buffer_apply */
	_render_scene_type_lit, /* _render_layer_lightaccum_utility */
	_render_scene_type_lit, /* _render_layer_lightaccum */
	_render_scene_type_lit, /* _render_layer_lightaccum_diffuse */
	_render_scene_type_lit, /* _render_layer_lightaccum_specular */
	_render_scene_type_lit, /* _render_layer_overlay_utility */
	_render_scene_type_lit, /* _render_layer_overlay */
	_render_scene_type_visible, /* _render_layer_transparent */
	_render_scene_type_visible, /* _render_layer_fog_utility */
	_render_scene_type_visible, /* _render_layer_fog */
	_render_scene_type_visible, /* _render_layer_error_report */
	_render_scene_type_visible /* _render_layer_debug_view */
};

long g_valid_part_types_from_render_layer[k_number_of_render_layers] =
{
	0, /* _render_layer_none */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_bumpaccum_utility */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_bumpaccum */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_texaccum_utility */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_texaccum */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_lightmap_indirect */
	FLAG(_geometry_part_type_opaque_shadow_casting), /* _render_layer_lightmap_shadow */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_lightmap_diffuse */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_lightmap_specular */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_self_illumination_utility */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_self_illumination */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_environment_map_utility */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_environment_map */
	FLAG(_geometry_part_type_opaque_shadow_casting), /* _render_layer_stencil_shadow */
	FLAG(_geometry_part_type_opaque_shadow_casting), /* _render_layer_shadow_buffer_generate */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_shadow_buffer_apply */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_lightaccum_utility */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_lightaccum */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_lightaccum_diffuse */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_lightaccum_specular */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_overlay_utility */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_overlay */
	FLAG(_geometry_part_type_transparent), /* _render_layer_transparent */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_fog_utility */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_fog */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing), /* _render_layer_error_report */
	FLAG(_geometry_part_type_opaque_shadow_casting) | FLAG(_geometry_part_type_opaque_non_shadowing) /* _render_layer_debug_view */
};

static s_render_layer_globals g_render_layer_globals = { _render_layer_none, NONE, NULL };

/* ---------- code */

bool render_layer_begin(long layer)
{
	long scene_type;
	c_rasterizer_primitive_list *primitive_list;

	match_assert(THIS_FILE, 713, layer>=0 && layer<k_number_of_render_layers);
	match_assert(THIS_FILE, 714, g_render_layer_globals.current_render_layer==_render_layer_none);

	scene_type = g_scene_type_from_render_layer[layer];
	match_assert(THIS_FILE, 716, scene_type != NONE);

	g_render_layer_globals.current_render_layer = layer;
	g_render_layer_globals.scene_type = scene_type;
	g_render_layer_globals.primitive_list = NULL;

	primitive_list = c_rasterizer_primitive_list::get_by_scene_type(g_scene_type_from_render_layer[layer]);
	g_render_layer_globals.primitive_list = primitive_list;

	match_assert(THIS_FILE, 729, !TEST_FLAG(g_layers_which_use_primitive_lists, layer) || primitive_list!=NULL);

#ifdef _XBOX
	if (rasterizer_debug_options.karma_events)
	{
		char const *description;

		switch (g_render_layer_globals.current_render_layer)
		{
		case _render_layer_bumpaccum_utility: description = "bump accumulate utility"; break;
		case _render_layer_bumpaccum: description = "bump accumulate"; break;
		case _render_layer_texaccum_utility: description = "texture accumulate utility"; break;
		case _render_layer_texaccum: description = "texture accumulate"; break;
		case _render_layer_lightmap_indirect: description = "lightmap (indirect)"; break;
		case _render_layer_lightmap_shadow: description = "lightmap (shadow)"; break;
		case _render_layer_lightmap_diffuse: description = "lightmap (diffuse)"; break;
		case _render_layer_lightmap_specular: description = "lightmap (specular)"; break;
		case _render_layer_self_illumination_utility: description = "self illumination utility"; break;
		case _render_layer_self_illumination: description = "self illumination"; break;
		case _render_layer_environment_map_utility: description = "env map utility"; break;
		case _render_layer_environment_map: description = "env map"; break;
		case _render_layer_stencil_shadow: description = "stencil shadows"; break;
		case _render_layer_shadow_buffer_generate: description = "shadow buffer generate"; break;
		case _render_layer_shadow_buffer_apply: description = "shadow buffer apply"; break;
		case _render_layer_lightaccum_utility: description = "lightaccum utility"; break;
		case _render_layer_lightaccum: description = "lightaccum"; break;
		case _render_layer_lightaccum_diffuse: description = "lightaccum diffuse"; break;
		case _render_layer_lightaccum_specular: description = "lightaccum specular"; break;
		case _render_layer_overlay_utility: description = "overlay utility"; break;
		case _render_layer_overlay: description = "overlay"; break;
		case _render_layer_transparent: description = "transparent"; break;
		case _render_layer_fog_utility: description = "fog utility"; break;
		case _render_layer_fog: description = "fog"; break;
		case _render_layer_error_report: description = "error report"; break;
		case _render_layer_debug_view: description = "debug view"; break;
		default: match_unreachable(THIS_FILE, 762); break;
		}

		D3DPERF_BeginEvent(0xffffff7f, "pass %s", description);
	}
#endif // _XBOX

	if (!TEST_FLAG(g_layers_which_use_primitive_lists, layer) || primitive_list->get_has_layer(layer))
	{
		switch (layer)
		{
#ifdef _XBOX
		case _render_layer_bumpaccum_utility:
		case _render_layer_texaccum_utility:
		case _render_layer_self_illumination_utility:
		case _render_layer_environment_map_utility:
		case _render_layer_lightaccum_utility:
		case _render_layer_overlay_utility:
		case _render_layer_fog_utility:
			render_layer_utility(true);
			break;
		case _render_layer_bumpaccum:
			render_layer_bumpaccum(true);
			break;
		case _render_layer_texaccum:
			render_layer_texaccum(true);
			break;
		case _render_layer_lightmap_indirect:
			render_layer_lightmap(true);
			break;
		case _render_layer_lightmap_shadow:
			render_layer_stencil_shadow(true);
			break;
		case _render_layer_lightmap_diffuse:
			render_layer_lightmap_diffuse(true);
			break;
		case _render_layer_lightmap_specular:
			break;
		case _render_layer_self_illumination:
			render_layer_self_illumination(true);
			break;
		case _render_layer_environment_map:
			render_layer_environment_map(true);
			break;
		case _render_layer_stencil_shadow:
			render_layer_stencil_shadow(true);
			break;
		case _render_layer_shadow_buffer_generate:
			render_layer_shadow_buffer_generate(true);
			break;
		case _render_layer_shadow_buffer_apply:
			render_layer_shadow_buffer_apply(true);
			break;
		case _render_layer_lightaccum:
			render_layer_lightaccum(true);
			break;
		case _render_layer_lightaccum_diffuse:
		case _render_layer_lightaccum_specular:
			break;
		case _render_layer_overlay:
			render_layer_overlay(true);
			break;
		case _render_layer_transparent:
			render_layer_transparent(true);
			break;
		case _render_layer_fog:
			render_layer_fog(true);
			break;
		case _render_layer_error_report:
			render_layer_error_report(true);
			break;
		case _render_layer_debug_view:
			render_layer_debug_view(true);
			break;
#else // _XBOX
		case _render_layer_texaccum:
			render_layer_texaccum(true);
			break;
		case _render_layer_error_report:
			render_layer_error_report(true);
			break;
		case _render_layer_bumpaccum_utility:
		case _render_layer_bumpaccum:
		case _render_layer_texaccum_utility:
		case _render_layer_lightmap_indirect:
		case _render_layer_lightmap_shadow:
		case _render_layer_lightmap_diffuse:
		case _render_layer_lightmap_specular:
		case _render_layer_self_illumination_utility:
		case _render_layer_self_illumination:
		case _render_layer_environment_map_utility:
		case _render_layer_environment_map:
		case _render_layer_stencil_shadow:
		case _render_layer_shadow_buffer_generate:
		case _render_layer_shadow_buffer_apply:
		case _render_layer_lightaccum_utility:
		case _render_layer_lightaccum:
		case _render_layer_lightaccum_diffuse:
		case _render_layer_lightaccum_specular:
		case _render_layer_overlay_utility:
		case _render_layer_overlay:
		case _render_layer_transparent:
		case _render_layer_fog_utility:
		case _render_layer_fog:
		case _render_layer_debug_view:
			break;
#endif // _XBOX
		default:
			match_unreachable(THIS_FILE, 887);
			break;
		}
		return true;
	}
	return false;
}

#ifdef _XBOX

static void render_layer_utility(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_profile_begin(_rasterizer_profile_light_utility);
		rasterizer_set_target(_rasterizer_target_diffuse_accumulate, 0, true);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0x80);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xff);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);

		if (global_rasterizer_state.light.valid && stencilshadow_control.scissor_enable)
		{
			D3DRECT rect;

			rect.x1 = floor(global_rasterizer_state.light.projected_bounds.x0);
			rect.x2 = ceil(global_rasterizer_state.light.projected_bounds.x1);
			rect.y1 = floor(global_rasterizer_state.light.projected_bounds.y0);
			rect.y2 = ceil(global_rasterizer_state.light.projected_bounds.y1);
			clip_d3d_rect_to_screen(&rect);
			D3DDevice::SetScissors(1, FALSE, &rect);
			rasterizer_set_z_clipping(true, -global_rasterizer_state.light.projected_bounds.z1, -global_rasterizer_state.light.projected_bounds.z0);
		}
	}
	else
	{
		rasterizer_profile_end(_rasterizer_profile_light_utility);
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void clip_d3d_rect_to_screen(D3DRECT *rect)
{
	rect->x1 = MAX(rect->x1, rasterizer_globals.screen_bounds.x0);
	rect->x2 = MIN(rect->x2, rasterizer_globals.screen_bounds.x1);
	rect->y1 = MAX(rect->y1, rasterizer_globals.screen_bounds.y0);
	rect->y2 = MIN(rect->y2, rasterizer_globals.screen_bounds.y1);
}

static void render_layer_bumpaccum(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_profile_begin(_rasterizer_profile_bump_accumulate);
		rasterizer_set_target(_rasterizer_target_bump_accumulate, 0, true);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, TRUE);
		rasterizer_unset_hack_palette(0);
	}
	else
	{
		rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);
		rasterizer_submit_stipple(1.0f);
		rasterizer_profile_end(_rasterizer_profile_bump_accumulate);
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_texaccum(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_profile_begin(_rasterizer_profile_texture_accumulate);
		rasterizer_set_target(_rasterizer_target_texture_accumulate, 0, true);
		rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0, 1.0f, 0);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
	else
	{
		rasterizer_profile_end(_rasterizer_profile_texture_accumulate);
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_lightmap(bool begin)
{
	if (begin)
	{
		rasterizer_profile_begin(_rasterizer_profile_lightmap);
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		D3DDevice::SetDebugMarker(625);
	}
	else
	{
		rasterizer_profile_end(_rasterizer_profile_lightmap);
		global_rasterizer_state.pass_index = _render_layer_none;
		D3DDevice::SetDebugMarker(0);
		rasterizer_unset_hack_palette(0);
	}
}

static void render_layer_self_illumination(bool begin)
{
	if (begin)
	{
		rasterizer_profile_begin(_rasterizer_profile_selfillumination);
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
	}
	else
	{
		rasterizer_profile_end(_rasterizer_profile_selfillumination);
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_lightmap_diffuse(bool begin)
{
	if (begin)
	{
		real_rectangle2d bounds;

		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
		rasterizer_draw_fullscreen_quad(&bounds, render_layer_lightmap_diffuse_setup, render_layer_lightmap_diffuse_get_register, NULL, NULL);

		for (long index = 0; index < rasterizer_debug_options.busywork; index++)
		{
			rasterizer_draw_fullscreen_quad(&bounds, render_layer_lightmap_diffuse_setup, render_layer_lightmap_diffuse_get_register, NULL, NULL);
		}

		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
	}
	else
	{
		global_rasterizer_state.pass_index = _render_layer_none;
		global_rasterizer_state.light.valid = false;
	}
}

static bool render_layer_lightmap_diffuse_setup(void *data)
{
	long darkening = (1.0f - stencilshadow_control.lightmap_shadow_darkening) * 255.0f;

	rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ZERO);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
	rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
	rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
	rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
	rasterizer_submit_renderstate(D3DRS_STENCILREF, 0x80);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSAlphaInputs[0] = 0;
	pixel_shader.definition.PSAlphaOutputs[0] = 0;
	pixel_shader.definition.PSFinalCombinerConstant0 = 0xff000000 | (darkening << 16) | (darkening << 8) | darkening;
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);

	return true;
}

static bool render_layer_lightmap_diffuse_get_register(long stream_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (stream_index)
	{
	case 0:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case 1:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	default:
		return false;
	}

	return true;
}

static void render_layer_environment_map(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_profile_begin(_rasterizer_profile_environment_map);
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
	else
	{
		rasterizer_profile_end(_rasterizer_profile_environment_map);
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_stencil_shadow(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_profile_begin(_rasterizer_profile_stencil);
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_clear(FLAG(_rasterizer_clear_stencil_bit), 0, 1.0f, 0x80);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, 0);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESS);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_DEPTHCLIPCONTROL, D3DDCC_CLAMP);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 1);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xff);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0xff);

		if (stencilshadow_control.shadow_view)
		{
			rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);

		if (global_rasterizer_state.light.valid && stencilshadow_control.scissor_enable)
		{
			D3DRECT rect;

			rect.x1 = floor(global_rasterizer_state.light.projected_bounds.x0);
			rect.x2 = ceil(global_rasterizer_state.light.projected_bounds.x1);
			rect.y1 = floor(global_rasterizer_state.light.projected_bounds.y0);
			rect.y2 = ceil(global_rasterizer_state.light.projected_bounds.y1);
			clip_d3d_rect_to_screen(&rect);
			D3DDevice::SetScissors(1, FALSE, &rect);
		}
	}
	else
	{
		rasterizer_profile_end(_rasterizer_profile_stencil);
		rasterizer_submit_stipple(1.0f);
		rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHCLIPCONTROL, D3DDCC_CULLPRIMITIVE);
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_shadow_buffer_generate(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
	else
	{
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_shadow_buffer_apply(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
	else
	{
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_lightaccum(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_profile_begin(_rasterizer_profile_light_accumulate);
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0x80);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xff);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);

		if (global_rasterizer_state.light.valid && stencilshadow_control.scissor_enable)
		{
			D3DRECT rect;

			rect.x1 = floor(global_rasterizer_state.light.projected_bounds.x0);
			rect.x2 = ceil(global_rasterizer_state.light.projected_bounds.x1);
			rect.y1 = floor(global_rasterizer_state.light.projected_bounds.y0);
			rect.y2 = ceil(global_rasterizer_state.light.projected_bounds.y1);
			clip_d3d_rect_to_screen(&rect);
			D3DDevice::SetScissors(1, FALSE, &rect);
			rasterizer_set_z_clipping(true, -global_rasterizer_state.light.projected_bounds.z1, -global_rasterizer_state.light.projected_bounds.z0);
		}
	}
	else
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_profile_end(_rasterizer_profile_light_accumulate);
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_overlay(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
	else
	{
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_transparent(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_profile_begin(_rasterizer_profile_transparent);
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, TRUE);
	}
	else
	{
		rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);
		rasterizer_submit_stipple(1.0f);
		rasterizer_profile_end(_rasterizer_profile_transparent);
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_fog(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
		rasterizer_profile_begin(_rasterizer_profile_fog);
		rasterizer_fog_draw();
	}
	else
	{
		rasterizer_profile_end(_rasterizer_profile_fog);
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_error_report(bool begin)
{
	if (begin)
	{
		rasterizer_pass_begin(_render_layer_error_report);
	}
	else
	{
		rasterizer_pass_end();
	}
}

static void render_layer_debug_view(bool begin)
{
	if (begin)
	{
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
}

#else // _XBOX

static void render_layer_texaccum(bool begin)
{
	if (begin)
	{
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
	}
	else
	{
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

static void render_layer_error_report(bool begin)
{
	if (begin)
	{
		rasterizer_pass_begin(_render_layer_error_report);
		global_rasterizer_state.pass_index = g_render_layer_globals.current_render_layer;
	}
	else
	{
		rasterizer_pass_end();
		global_rasterizer_state.pass_index = _render_layer_none;
	}
}

#endif // _XBOX

void render_layer_draw(void)
{
	match_assert(THIS_FILE, 894, g_render_layer_globals.current_render_layer!=_render_layer_none);

#ifdef _XBOX
	rasterizer_shader_submit_initialize();
#endif // _XBOX

	if (TEST_FLAG(g_layers_which_use_primitive_lists, g_render_layer_globals.current_render_layer))
	{
		match_assert(THIS_FILE, 900, g_render_layer_globals.primitive_list!=NULL);

		g_render_layer_globals.primitive_list->render_primitives(g_render_layer_globals.scene_type, g_render_layer_globals.current_render_layer);
	}
	else
	{
		switch (g_render_layer_globals.current_render_layer)
		{
		case _render_layer_stencil_shadow:
#ifdef _XBOX
			global_rasterizer_state.environment_scene_type = g_render_layer_globals.scene_type;
			rasterizer_draw_environment_shadows();
			rendered_models_draw(g_render_layer_globals.scene_type);
#endif // _XBOX
			break;
		case _render_layer_lightmap_shadow:
#ifdef _XBOX
			global_rasterizer_state.environment_scene_type = g_render_layer_globals.scene_type;
			rendered_models_draw(g_render_layer_globals.scene_type);
#endif // _XBOX
			break;
		case _render_layer_lightmap_diffuse:
			break;
		case _render_layer_lightmap_indirect:
		case _render_layer_error_report:
			if (render_environment_enabled)
			{
				rasterizer_environment_draw(g_render_layer_globals.scene_type);
			}

			if (render_objects_enabled)
			{
				rendered_models_draw(g_render_layer_globals.scene_type);
			}
			break;
		default:
			match_unreachable(THIS_FILE, 951);
			break;
		}
	}
}

void render_layer_end(void)
{
#ifdef _XBOX
	switch (g_render_layer_globals.current_render_layer)
	{
	case _render_layer_lightaccum:
		if (stencilshadow_control.scissor_enable)
		{
			D3DDevice::SetScissors(0, FALSE, NULL);
			rasterizer_set_z_clipping(false, 0.0f, 0.0f);
		}
		break;
	case _render_layer_bumpaccum:
		if (stencilshadow_control.bump_mode_debug)
		{
			real_rectangle2d bounds;

			set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
			rasterizer_draw_fullscreen_quad(&bounds, rasterizer_stencilshadow_bumpmaps_setup, rasterizer_stencilshadow_bumpmaps_get_register, NULL, NULL);
		}
		break;
	}
#endif // _XBOX

	switch (g_render_layer_globals.current_render_layer)
	{
#ifdef _XBOX
	case _render_layer_bumpaccum_utility:
	case _render_layer_texaccum_utility:
	case _render_layer_self_illumination_utility:
	case _render_layer_environment_map_utility:
	case _render_layer_lightaccum_utility:
	case _render_layer_overlay_utility:
	case _render_layer_fog_utility:
		render_layer_utility(false);
		break;
	case _render_layer_bumpaccum:
		render_layer_bumpaccum(false);
		break;
	case _render_layer_texaccum:
		render_layer_texaccum(false);
		break;
	case _render_layer_lightmap_indirect:
		render_layer_lightmap(false);
		break;
	case _render_layer_lightmap_shadow:
		render_layer_stencil_shadow(false);
		break;
	case _render_layer_lightmap_specular:
		break;
	case _render_layer_lightmap_diffuse:
		render_layer_lightmap_diffuse(false);
		break;
	case _render_layer_self_illumination:
		render_layer_self_illumination(false);
		break;
	case _render_layer_environment_map:
		render_layer_environment_map(false);
		break;
	case _render_layer_stencil_shadow:
		render_layer_stencil_shadow(false);
		break;
	case _render_layer_shadow_buffer_generate:
		render_layer_shadow_buffer_generate(false);
		break;
	case _render_layer_shadow_buffer_apply:
		render_layer_shadow_buffer_apply(false);
		break;
	case _render_layer_lightaccum:
		render_layer_lightaccum(false);
		break;
	case _render_layer_lightaccum_diffuse:
	case _render_layer_lightaccum_specular:
		break;
	case _render_layer_overlay:
		render_layer_overlay(false);
		break;
	case _render_layer_transparent:
		render_layer_transparent(false);
		break;
	case _render_layer_fog:
		render_layer_fog(false);
		break;
	case _render_layer_error_report:
		render_layer_error_report(false);
		break;
	case _render_layer_debug_view:
		render_layer_debug_view(false);
		break;
#else // _XBOX
	case _render_layer_texaccum:
		render_layer_texaccum(false);
		break;
	case _render_layer_error_report:
		render_layer_error_report(false);
		break;
	case _render_layer_bumpaccum_utility:
	case _render_layer_bumpaccum:
	case _render_layer_texaccum_utility:
	case _render_layer_lightmap_indirect:
	case _render_layer_lightmap_shadow:
	case _render_layer_lightmap_diffuse:
	case _render_layer_lightmap_specular:
	case _render_layer_self_illumination_utility:
	case _render_layer_self_illumination:
	case _render_layer_environment_map_utility:
	case _render_layer_environment_map:
	case _render_layer_stencil_shadow:
	case _render_layer_shadow_buffer_generate:
	case _render_layer_shadow_buffer_apply:
	case _render_layer_lightaccum_utility:
	case _render_layer_lightaccum:
	case _render_layer_lightaccum_diffuse:
	case _render_layer_lightaccum_specular:
	case _render_layer_overlay_utility:
	case _render_layer_overlay:
	case _render_layer_transparent:
	case _render_layer_fog_utility:
	case _render_layer_fog:
	case _render_layer_debug_view:
		break;
#endif // _XBOX
	default:
		match_unreachable(THIS_FILE, 1163);
	}

#ifdef _XBOX
	if (rasterizer_debug_options.karma_events)
	{
		D3DPERF_EndEvent();
	}
#endif // _XBOX

	g_render_layer_globals.current_render_layer = _render_layer_none;
}

#ifdef _XBOX

static bool rasterizer_stencilshadow_bumpmaps_setup(void *data)
{
	rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
	rasterizer_set_target_as_texture(0, _rasterizer_target_bump_accumulate, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);

	return true;
}

static bool rasterizer_stencilshadow_bumpmaps_get_register(long stream_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (stream_index)
	{
	case 0:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case 1:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	default:
		return false;
	}

	return true;
}

#endif // _XBOX
