/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "geometry/geometry_definitions_new.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer_debug_draw.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_models.h"
#include "rasterizer/xbox/rasterizer_xbox_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_environment.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_models.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_compute.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_draw.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>
#include <d3d8perf.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_draw.cpp"

/* ---------- macros */

#define PROFILE_EVENT_COLOR D3DCOLOR_ARGB(255, 255, 255, 127)

/* ---------- code */

void rasterizer_pass_begin(long pass_index)
{
	global_rasterizer_state.pass_index = pass_index;

	if (rasterizer_debug_options.karma_events)
	{
		char const *pass_name;

		switch (global_rasterizer_state.pass_index)
		{
		case _render_layer_bumpaccum_utility:
			pass_name = "bump accumulate utility";
			break;
		case _render_layer_bumpaccum:
			pass_name = "bump accumulate";
			break;
		case _render_layer_texaccum_utility:
			pass_name = "texture accumulate utility";
			break;
		case _render_layer_texaccum:
			pass_name = "texture accumulate";
			break;
		case _render_layer_lightmap_indirect:
			pass_name = "lightmap (indirect)";
			break;
		case _render_layer_lightmap_shadow:
			pass_name = "lightmap (shadow)";
			break;
		case _render_layer_lightmap_diffuse:
			pass_name = "lightmap (diffuse)";
			break;
		case _render_layer_lightmap_specular:
			pass_name = "lightmap (specular)";
			break;
		case _render_layer_self_illumination_utility:
			pass_name = "self illumination utility";
			break;
		case _render_layer_self_illumination:
			pass_name = "self illumination";
			break;
		case _render_layer_environment_map_utility:
			pass_name = "env map utility";
			break;
		case _render_layer_environment_map:
			pass_name = "env map";
			break;
		case _render_layer_stencil_shadow:
			pass_name = "stencil shadows";
			break;
		case _render_layer_shadow_buffer_generate:
			pass_name = "shadow buffer generate";
			break;
		case _render_layer_shadow_buffer_apply:
			pass_name = "shadow buffer apply";
			break;
		case _render_layer_lightaccum_utility:
			pass_name = "lightaccum utility";
			break;
		case _render_layer_lightaccum:
			pass_name = "lightaccum";
			break;
		case _render_layer_overlay_utility:
			pass_name = "overlay utility";
			break;
		case _render_layer_overlay:
			pass_name = "overlay";
			break;
		case _render_layer_transparent:
			pass_name = "transparent";
			break;
		case _render_layer_fog_utility:
			pass_name = "fog utility";
			break;
		case _render_layer_fog:
			pass_name = "fog";
			break;
		case _render_layer_error_report:
			pass_name = "error report";
			break;
		case _render_layer_debug_view:
			pass_name = "debug view";
			break;
		default:
			match_unreachable(THIS_FILE, 59);
		}

		D3DPERF_BeginEvent(PROFILE_EVENT_COLOR, "pass %s", pass_name);
	}

	switch (global_rasterizer_state.pass_index)
	{
	case _render_layer_bumpaccum:
		rasterizer_stencilshadow_bump_begin();
		break;
	case _render_layer_lightmap_shadow:
	case _render_layer_stencil_shadow:
		rasterizer_stencilshadow_shadows_begin();
		break;
	case _render_layer_texaccum:
		rasterizer_stencilshadow_texture_accumulate_begin();
		break;
	case _render_layer_lightaccum_utility:
		rasterizer_stencilshadow_dpndnt_util_begin();
		break;
	case _render_layer_lightaccum:
		rasterizer_stencilshadow_dpndnt_light_begin();
		break;
	case _render_layer_environment_map:
		rasterizer_stencilshadow_env_dprs_begin();
		break;
	case _render_layer_self_illumination:
		rasterizer_stencilshadow_emissive_begin();
		break;
	case _render_layer_fog:
		rasterizer_stencilshadow_fog_begin();
		break;
	case _render_layer_lightmap_indirect:
		rasterizer_stencilshadow_lightmaps_begin();
		break;
	case _render_layer_transparent:
		break;
	case _render_layer_error_report:
		break;
	case _render_layer_debug_view:
		rasterizer_stencilshadow_debug_view_begin();
		break;
	default:
		match_unreachable(THIS_FILE, 86);
	}
}

void rasterizer_environment_draw(long scene_type)
{
	if (rasterizer_debug_options.environment)
	{
		match_assert(THIS_FILE, 97, global_rasterizer_state.pass_index!=_render_layer_none);
		match_assert(THIS_FILE, 98, scene_type>=0 && scene_type<NUMBER_OF_RENDER_SCENE_TYPES);

		global_rasterizer_state.environment_scene_type = scene_type;

		if (rasterizer_debug_options.karma_events)
		{
			D3DPERF_BeginEvent(PROFILE_EVENT_COLOR, "environment");
		}

		switch (global_rasterizer_state.pass_index)
		{
		case _render_layer_bumpaccum:
			rasterizer_xbox_stencilshadow_draw_environment_bump();
			break;
		case _render_layer_stencil_shadow:
			rasterizer_draw_environment_shadows();
			break;
		case _render_layer_texaccum:
			rasterizer_xbox_stencilshadow_draw_environment_texaccum();
			break;
		case _render_layer_lightaccum_utility:
			rasterizer_xbox_stencilshadow_draw_environment_dpndnt_setup();
			break;
		case _render_layer_lightaccum:
			rasterizer_xbox_stencilshadow_draw_environment_dpndnt_light();
			break;
		case _render_layer_environment_map:
			rasterizer_xbox_stencilshadow_draw_environment_env_dprs();
			break;
		case _render_layer_self_illumination:
			rasterizer_xbox_stencilshadow_draw_environment_emissive();
			break;
		case _render_layer_fog:
			rasterizer_xbox_stencilshadow_draw_environment_fog();
			break;
		case _render_layer_lightmap_indirect:
			rasterizer_xbox_stencilshadow_draw_environment_lightmaps();
			break;
		case _render_layer_transparent:
			rasterizer_xbox_stencilshadow_draw_environment_transparent();
			break;
		case _render_layer_error_report:
			rasterizer_draw_environment_error_report();
			break;
		case _render_layer_debug_view:
			rasterizer_xbox_stencilshadow_draw_environment_debug_view();
			break;
		default:
			match_unreachable(THIS_FILE, 127);
		}

		if (rasterizer_debug_options.karma_events)
		{
			D3DPERF_EndEvent();
		}

		global_rasterizer_state.environment_scene_type = NONE;

		global_d3d_device->SetVertexShaderInput(0, 0, NULL);
	}
}

bool rasterizer_model_begin(render_model_definition const *parameters, bool first_person)
{
	bool result = true;

	match_assert(THIS_FILE, 150, global_rasterizer_state.pass_index!=_render_layer_none);

	global_rasterizer_state.model_first_person = first_person;

	if (debug_render_model_no_geometry && global_rasterizer_state.pass_index != _render_layer_error_report)
	{
		result = false;
	}

	if (rasterizer_debug_options.karma_events)
	{
		char const *object_name = global_rasterizer_state.object_name ? strrchr(global_rasterizer_state.object_name, '\\') : "first person object";

		D3DPERF_BeginEvent(PROFILE_EVENT_COLOR, "object: %s", object_name);
	}

	switch (global_rasterizer_state.pass_index)
	{
	case _render_layer_bumpaccum:
		rasterizer_stencilshadow_bump_model_begin();
		break;
	case _render_layer_stencil_shadow:
		rasterizer_stencilshadow_shadows_model_begin();
		break;
	case _render_layer_lightmap_shadow:
		rasterizer_stencilshadow_lightmap_shadows_model_begin();
		break;
	case _render_layer_texaccum:
		rasterizer_stencilshadow_texture_accumulate_model_begin();
		break;
	case _render_layer_lightaccum_utility:
		rasterizer_stencilshadow_dpndnt_util_model_begin();
		break;
	case _render_layer_lightaccum:
		if (rasterizer_get_light_type() == _light_type_spherical)
		{
			rasterizer_stencilshadow_dpndnt_light_model_begin();
		}
		break;
	case _render_layer_environment_map:
		rasterizer_stencilshadow_env_dprs_model_begin();
		break;
	case _render_layer_self_illumination:
		rasterizer_stencilshadow_emissive_model_begin();
		break;
	case _render_layer_fog:
		rasterizer_stencilshadow_fog_model_begin();
		break;
	case _render_layer_lightmap_indirect:
		rasterizer_stencilshadow_lightmaps_model_begin();
		break;
	case _render_layer_transparent:
		break;
	case _render_layer_error_report:
		rasterizer_error_report_model_begin();
		break;
	case _render_layer_debug_view:
		rasterizer_stencilshadow_debug_view_model_begin();
		break;
	default:
		match_unreachable(THIS_FILE, 196);
	}

	return result;
}

void rasterizer_model_section_draw(long region_index, long section_index)
{
	render_model_definition const *render_model = render_model_definition_get(global_rasterizer_state.model->render_model_index);
	render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
	bool draw_section = true;

	match_assert(THIS_FILE, 235, global_rasterizer_state.pass_index!=_render_layer_none);

	if (section->section_info.total_vertex_count > 0
		&& section->section_info.total_triangle_count > 0
		&& section->section_info.total_part_count > 0)
	{
		global_rasterizer_state.model_region_index = region_index;
		global_rasterizer_state.model_section_index = section_index;
		global_rasterizer_state.model_section = section;

		if (global_rasterizer_state.pass_index == _render_layer_bumpaccum
			|| global_rasterizer_state.pass_index == _render_layer_lightaccum_utility
			|| global_rasterizer_state.pass_index == _render_layer_environment_map
			|| global_rasterizer_state.pass_index == _render_layer_transparent
			|| section->section_info.geometry_classification_OLD == _geometry_classification_rigid_boned)
		{
			rasterizer_set_model_skinning(region_index);
		}

		if (section->rigid_node_index != NONE)
		{
			s_model_skinning_matrix const *node_matrix = model_skinning_get_node_matrix(global_rasterizer_state.model_skinning, section->rigid_node_index, NULL);

			IDirect3DDevice8_SetVertexData4f(global_d3d_device, 12, node_matrix->x.i, node_matrix->x.j, node_matrix->x.k, node_matrix->x.l);
			IDirect3DDevice8_SetVertexData4f(global_d3d_device, 13, node_matrix->y.i, node_matrix->y.j, node_matrix->y.k, node_matrix->y.l);
			IDirect3DDevice8_SetVertexData4f(global_d3d_device, 14, node_matrix->z.i, node_matrix->z.j, node_matrix->z.k, node_matrix->z.l);
		}

		if (global_rasterizer_state.pass_index != _render_layer_stencil_shadow
			&& global_rasterizer_state.pass_index != _render_layer_lightmap_shadow)
		{
			draw_section = false;
		}

		if (draw_section)
		{
			if (rasterizer_debug_options.karma_events)
			{
				D3DPERF_BeginEvent(PROFILE_EVENT_COLOR, "section: %d", section_index);
			}

			switch (global_rasterizer_state.pass_index)
			{
			case _render_layer_lightmap_shadow:
			case _render_layer_stencil_shadow:
				rasterizer_stencilshadow_shadows_model_section_draw();
				break;
			case _render_layer_bumpaccum:
				rasterizer_stencilshadow_bump_model_section_draw();
				break;
			case _render_layer_texaccum:
				rasterizer_stencilshadow_texture_accumulate_model_section_draw();
				break;
			case _render_layer_lightaccum_utility:
				rasterizer_stencilshadow_dpndnt_util_model_section_draw();
				break;
			case _render_layer_lightaccum:
				rasterizer_stencilshadow_dpndnt_light_model_section_draw();
				break;
			case _render_layer_environment_map:
				rasterizer_stencilshadow_env_dprs_model_section_draw();
				break;
			case _render_layer_self_illumination:
				rasterizer_stencilshadow_emissive_model_section_draw();
				break;
			case _render_layer_fog:
				rasterizer_stencilshadow_fog_model_section_draw();
				break;
			case _render_layer_lightmap_indirect:
				rasterizer_stencilshadow_lightmaps_model_section_draw();
				break;
			case _render_layer_transparent:
				rasterizer_model_transparent_geometry_draw();
				break;
			case _render_layer_error_report:
				rasterizer_error_report_model_section_draw();
				break;
			case _render_layer_debug_view:
				rasterizer_stencilshadow_debug_view_model_section_draw();
				break;
			default:
				match_unreachable(THIS_FILE, 310);
			}

			if (rasterizer_debug_options.karma_events)
			{
				D3DPERF_EndEvent();
			}
		}

		global_rasterizer_state.model_region_index = NONE;
		global_rasterizer_state.model_section_index = NONE;
		global_rasterizer_state.model_section = NULL;
	}
}

void rasterizer_model_end(void)
{
	match_assert(THIS_FILE, 333, global_rasterizer_state.pass_index!=_render_layer_none);

	switch (global_rasterizer_state.pass_index)
	{
	case _render_layer_bumpaccum:
		rasterizer_stencilshadow_bump_model_end();
		break;
	case _render_layer_lightmap_shadow:
	case _render_layer_stencil_shadow:
		rasterizer_stencilshadow_shadows_model_end();
		break;
	case _render_layer_texaccum:
		rasterizer_stencilshadow_texture_accumulate_model_end();
		break;
	case _render_layer_lightaccum_utility:
		rasterizer_stencilshadow_dpndnt_util_model_end();
		break;
	case _render_layer_lightaccum:
		rasterizer_stencilshadow_dpndnt_light_model_end();
		break;
	case _render_layer_environment_map:
		rasterizer_stencilshadow_env_dprs_model_end();
		break;
	case _render_layer_self_illumination:
		rasterizer_stencilshadow_emissive_model_end();
		break;
	case _render_layer_fog:
		rasterizer_stencilshadow_fog_model_end();
		break;
	case _render_layer_lightmap_indirect:
		rasterizer_stencilshadow_lightmaps_model_end();
		break;
	case _render_layer_transparent:
		break;
	case _render_layer_error_report:
		rasterizer_error_report_model_end();
		break;
	case _render_layer_debug_view:
		rasterizer_stencilshadow_debug_view_model_end();
		break;
	default:
		match_unreachable(THIS_FILE, 356);
	}

	if (rasterizer_debug_options.karma_events)
	{
		D3DPERF_EndEvent();
	}

	global_rasterizer_state.model_first_person = false;

	global_d3d_device->SetVertexShaderInput(0, 0, NULL);
}

void rasterizer_pass_end(void)
{
	match_assert(THIS_FILE, 378, global_rasterizer_state.pass_index!=_render_layer_none);

	switch (global_rasterizer_state.pass_index)
	{
	case _render_layer_bumpaccum:
		rasterizer_stencilshadow_bump_end();
		break;
	case _render_layer_lightmap_shadow:
	case _render_layer_stencil_shadow:
		rasterizer_stencilshadow_shadows_end();
		break;
	case _render_layer_texaccum:
		rasterizer_stencilshadow_texture_accumulate_end();
		break;
	case _render_layer_lightaccum_utility:
		rasterizer_stencilshadow_dpndnt_util_end();
		break;
	case _render_layer_lightaccum:
		rasterizer_stencilshadow_dpndnt_light_end();
		break;
	case _render_layer_environment_map:
		rasterizer_stencilshadow_env_dprs_end();
		break;
	case _render_layer_self_illumination:
		rasterizer_stencilshadow_emissive_end();
		break;
	case _render_layer_fog:
		rasterizer_stencilshadow_fog_end();
		break;
	case _render_layer_lightmap_indirect:
		rasterizer_stencilshadow_lightmaps_end();
		break;
	case _render_layer_transparent:
		break;
	case _render_layer_error_report:
		break;
	case _render_layer_debug_view:
		rasterizer_stencilshadow_debug_view_end();
		break;
	default:
		match_unreachable(THIS_FILE, 404);
	}

	global_rasterizer_state.pass_index = _render_layer_none;

	if (rasterizer_debug_options.karma_events)
	{
		D3DPERF_EndEvent();
	}
}

bool rasterizer_pass_needs_geometry(void)
{
	bool result = true;

	if (global_rasterizer_state.pass_index == _render_layer_environment_map && stencilshadow_control.ambient_envmap == 0.0f)
	{
		result = false;
	}

	return result;
}
