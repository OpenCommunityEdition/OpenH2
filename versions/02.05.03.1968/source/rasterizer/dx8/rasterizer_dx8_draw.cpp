/* ---------- headers */

#include "cseries/cseries.h"
#include "geometry/geometry_definitions_new.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_models.h"
#include "rasterizer/dx8/rasterizer_dx8_stencilshadow_environment.h"
#include "rasterizer/rasterizer_debug_draw.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_models.h"
#include "rasterizer/xbox/rasterizer_xbox_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\dx8\\rasterizer_dx8_draw.cpp"

/* ---------- code */

void rasterizer_pass_begin(long pass_index)
{
	match_assert(THIS_FILE, 20, global_rasterizer_state.pass_index==_render_layer_none);
	global_rasterizer_state.pass_index= pass_index;
}

void rasterizer_environment_draw(long scene_type)
{
	if (rasterizer_debug_options.environment)
	{
		match_assert(THIS_FILE, 41, global_rasterizer_state.pass_index!=_render_layer_none);
		match_assert(THIS_FILE, 42, (scene_type >= 0) && (scene_type < NUMBER_OF_RENDER_SCENE_TYPES));

		global_rasterizer_state.environment_scene_type= scene_type;

		switch (global_rasterizer_state.pass_index)
		{
		case _render_layer_texaccum:
			rasterizer_dx8_draw_environment_simple_lighting();
			break;
		case _render_layer_error_report:
			rasterizer_draw_environment_error_report();
			break;
		}

		global_rasterizer_state.environment_scene_type= NONE;
	}
}

bool rasterizer_model_begin(render_model_definition const *render_model, bool first_person)
{
	bool result= true;

	match_assert(THIS_FILE, 68, global_rasterizer_state.pass_index!=_render_layer_none);
	match_assert(THIS_FILE, 69, render_model);

	global_rasterizer_state.model_first_person= first_person;

	if (debug_render_model_no_geometry && global_rasterizer_state.pass_index!=_render_layer_error_report)
	{
		result= false;
	}

	switch (global_rasterizer_state.pass_index)
	{
	case _render_layer_texaccum:
		rasterizer_dx8_model_simple_lighting_begin();
		break;
	case _render_layer_error_report:
		rasterizer_error_report_model_begin();
		break;
	default:
		result= false;
		break;
	}

	return result;
}

void rasterizer_model_section_draw(long region_index, long section_index)
{
	render_model_definition const *render_model= render_model_definition_get(global_rasterizer_state.model->render_model_index);
	render_model_section const *section= TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

	match_assert(THIS_FILE, 102, global_rasterizer_state.pass_index!=_render_layer_none);

	if (section->section_info.total_vertex_count>0
		&& section->section_info.total_triangle_count>0
		&& section->section_info.total_part_count>0)
	{
		global_rasterizer_state.model_region_index= region_index;
		global_rasterizer_state.model_section_index= section_index;
		global_rasterizer_state.model_section= section;

		rasterizer_set_model_skinning(region_index);

		switch (global_rasterizer_state.pass_index)
		{
		case _render_layer_texaccum:
			rasterizer_dx8_model_simple_lighting_section_draw();
			break;
		case _render_layer_error_report:
			rasterizer_error_report_model_section_draw();
			break;
		}

		global_rasterizer_state.model_region_index= NONE;
		global_rasterizer_state.model_section_index= NONE;
		global_rasterizer_state.model_section= NULL;
	}
}

void rasterizer_model_end(void)
{
	match_assert(THIS_FILE, 137, global_rasterizer_state.pass_index!=_render_layer_none);

	switch (global_rasterizer_state.pass_index)
	{
	case _render_layer_texaccum:
		rasterizer_dx8_model_simple_lighting_end();
		break;
	case _render_layer_error_report:
		rasterizer_error_report_model_end();
		break;
	}

	global_rasterizer_state.model_first_person= false;
}

void rasterizer_pass_end(void)
{
	match_assert(THIS_FILE, 159, global_rasterizer_state.pass_index!=_render_layer_none);
	global_rasterizer_state.pass_index= _render_layer_none;
}

bool rasterizer_pass_needs_geometry(void)
{
	return true;
}
