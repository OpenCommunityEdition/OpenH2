/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/players.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_models.h"
#include "rasterizer/xbox/rasterizer_xbox_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_compute.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_objects.h"
#include "scenario/scenario.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_models.cpp"

enum
{
	k_rasterizer_plane_size_in_bytes = 16,
	k_rasterizer_memory_block_size_in_bytes = 64
};

enum
{
	_region_memory_usage_has_vertices_bit = 0
};

/* ---------- types */

struct s_rasterizer_model_region_memory_usage
{
	unsigned long flags;
	long plane_count;
	long vertex_count;
	long vertex_stride;
};

struct s_rasterizer_model_memory_usage
{
	long skinning_matrix_count;
	s_rasterizer_model_region_memory_usage regions[MAXIMUM_REGIONS_PER_MODEL];
	long unknown104; /* 0x104 */
	long plane_count;
	long vertex_count;
	long unknown110; /* 0x110 */
	long section_vertex_count;
};

/* ---------- prototypes */

static void rasterizer_model_compute_fake_lighting(s_render_submission_parameters const *parameters, s_rasterizer_model *model);
static void rasterizer_model_compute_region_section_indices(s_rendered_model_info const *info, byte *region_section_indices);
static void rasterizer_model_compute_functions_and_change_colors(s_render_submission_parameters const *parameters, s_rasterizer_model *model);
static void rasterizer_model_compute_memory_usage(s_rendered_model_info const *info, byte const *region_section_indices, s_rasterizer_model_memory_usage *memory_usage);
static void rasterizer_model_allocate_memory(s_rasterizer_model_memory_usage const *memory_usage, s_rasterizer_model *model);
static bool rasterizer_model_load(s_rasterizer_model const *model);
static void rasterizer_model_build_skinning_matrices(long skinning_matrix_count, s_rasterizer_model const *model);

/* ---------- public code */

s_rasterizer_model_region *rasterizer_model_get_region(s_rasterizer_model *rasterizer_model, long region_index)
{
	match_assert(THIS_FILE, 73, rasterizer_model);
	match_assert(THIS_FILE, 74, region_index>=0 && region_index<NUMBEROF(rasterizer_model->regions));

	return &rasterizer_model->regions[region_index];
}

s_rasterizer_model_region const *rasterizer_model_get_region_const(s_rasterizer_model const *rasterizer_model, long region_index)
{
	match_assert(THIS_FILE, 83, rasterizer_model);
	match_assert(THIS_FILE, 84, region_index>=0 && region_index<NUMBEROF(rasterizer_model->regions));

	return &rasterizer_model->regions[region_index];
}

s_model_skinning *rasterizer_model_get_skinning(s_rasterizer_model const *model)
{
	match_assert(THIS_FILE, 92, model);

	return (s_model_skinning *)rasterizer_memory_get(model->skinning_memory_index);
}

void rasterizer_model_compute_cost(s_rendered_model_info const *info, bool ignore_memory, s_rasterizer_memory_cost *cost)
{
	byte region_section_indices[MAXIMUM_REGIONS_PER_MODEL];

	match_assert(THIS_FILE, 104, info);
	match_assert(THIS_FILE, 105, cost);

	rasterizer_memory_zero_cost(cost);
	if (info->level_of_detail!=NONE)
	{
		s_rasterizer_model_memory_usage memory_usage;

		rasterizer_model_compute_region_section_indices(info, region_section_indices);
		rasterizer_model_compute_memory_usage(info, region_section_indices, &memory_usage);
		cost->GPU_frontend_cost= (real)memory_usage.section_vertex_count;
		if (!ignore_memory)
		{
			long CPU_memory_in_bytes= memory_usage.plane_count*k_rasterizer_plane_size_in_bytes + render_model_get_skinning_size_in_bytes(memory_usage.skinning_matrix_count);
			long GPU_memory_in_bytes= memory_usage.vertex_count*sizeof(real_point3d);
			long CPU_memory_blocks= (CPU_memory_in_bytes + k_rasterizer_memory_block_size_in_bytes - 1)/k_rasterizer_memory_block_size_in_bytes;
			long GPU_memory_blocks= (GPU_memory_in_bytes + k_rasterizer_memory_block_size_in_bytes - 1)/k_rasterizer_memory_block_size_in_bytes;

			match_assert(THIS_FILE, 141, CPU_memory_blocks<=UNSIGNED_SHORT_MAX);
			match_assert(THIS_FILE, 142, GPU_memory_blocks<=UNSIGNED_SHORT_MAX);

			cost->CPU_memory_in_blocks= (word)CPU_memory_blocks;
			cost->GPU_memory_in_blocks= (word)GPU_memory_blocks;
		}
	}
}

void rasterizer_model_degrade_level_of_detail(s_rendered_model_info *info)
{
	render_model_definition const *render_model= NULL;
	byte old_region_section_indices[MAXIMUM_REGIONS_PER_MODEL];

	match_assert(THIS_FILE, 163, info);

	render_model= render_model_definition_get(info->render_model_index);
	rasterizer_model_compute_region_section_indices(info, old_region_section_indices);
	for (info->level_of_detail--; info->level_of_detail>=0; info->level_of_detail--)
	{
		byte region_section_indices[MAXIMUM_REGIONS_PER_MODEL];

		rasterizer_model_compute_region_section_indices(info, region_section_indices);
		if (csmemcmp(old_region_section_indices, region_section_indices, render_model->regions.count)!=0)
		{
			break;
		}
	}
}

bool rasterizer_model_process(s_render_submission_parameters const *parameters, s_rendered_model_info const *info, bool shadow_carmack_reverse, s_rasterizer_model *model)
{
	bool success= true;
	s_rasterizer_model_memory_usage memory_usage;

	match_assert(THIS_FILE, 197, parameters);
	match_assert(THIS_FILE, 198, info);
	match_assert(THIS_FILE, 199, info->model_alpha>0.0f && info->model_alpha<=1.0f);
	match_assert(THIS_FILE, 200, info->shadow_alpha>=0.0f && info->shadow_alpha<=1.0f);
	match_assert(THIS_FILE, 201, model);

	model->render_model_index= info->render_model_index;
	model->object_node_matrices= info->node_matrices;
	model->lightmap_index= (short)rasterizer_model_compute_lightmap_index_from_object(parameters->object_index);
	model->level_of_detail= (char)info->level_of_detail;
	model->model_alpha= (byte)(info->model_alpha*UNSIGNED_CHAR_MAX);
	model->shadow_alpha= (byte)(info->shadow_alpha*UNSIGNED_CHAR_MAX);
	model->object_index= info->object_index;
	rasterizer_model_compute_fake_lighting(parameters, model);
	rasterizer_model_compute_region_section_indices(info, model->region_section_indices);
	rasterizer_model_compute_functions_and_change_colors(parameters, model);
	rasterizer_model_compute_memory_usage(info, model->region_section_indices, &memory_usage);
	rasterizer_model_allocate_memory(&memory_usage, model);
	success= rasterizer_model_load(model);
	if (success)
	{
		rasterizer_model_build_skinning_matrices(memory_usage.skinning_matrix_count, model);
#ifdef _XBOX
		rasterizer_stencilshadow_isq_object_do_skinning_work(model);
#endif
	}
	else
	{
		real_point3d center;
		real radius;
		char name[256];

		if (model->object_index==NONE)
		{
			center= model->object_node_matrices->position;
			radius= 2.0f;
		}
		else
		{
			object_get_bounding_sphere(model->object_index, &center, &radius);
		}
		csnzprintf(name, sizeof(name), "STABBED %s", tag_name_strip_path(tag_get_name(model->render_model_index)));
		OLD_render_debug_sphere(false, &center, radius, global_real_argb_yellow);
		OLD_render_debug_string_at_point(&center, name, global_real_argb_yellow);
	}

	return success;
}

void rasterizer_model_draw(s_rasterizer_model const *model, long object_index)
{
	render_model_definition const *render_model= NULL;
	bool draw_model= true;

	match_assert(THIS_FILE, 288, global_rasterizer_state.pass_index!=_render_layer_none);
	match_assert(THIS_FILE, 289, model);
	match_assert(THIS_FILE, 290, model->object_node_matrices);
	match_assert(THIS_FILE, 291, model->level_of_detail>=0 && model->level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

	if (global_rasterizer_state.pass_index==_render_layer_lightmap_shadow && !model->shadow_manifold)
	{
		draw_model= false;
	}
	if ((global_rasterizer_state.pass_index==_render_layer_lightmap_shadow || global_rasterizer_state.pass_index==_render_layer_lightmap_shadow) && !model->shadow_alpha)
	{
		draw_model= false;
	}

	if (draw_model)
	{
		global_rasterizer_state.model= model;
		global_rasterizer_state.model_skinning= rasterizer_model_get_skinning(model);
		global_rasterizer_state.lighting= NULL;
		render_model= render_model_definition_get(model->render_model_index);
		global_rasterizer_state.lighting= model->lighting;
		global_rasterizer_state.object_index= object_index;
		global_rasterizer_state.object_name= object_index==NONE ? NULL : tag_get_name(object_get(object_index)->definition_index);
		if (rasterizer_model_begin(render_model, model->shadow_carmack_reverse))
		{
			long region_index;

			for (region_index= 0; region_index<render_model->regions.count; region_index++)
			{
				long section_index= model->region_section_indices[region_index];

				rasterizer_model_section_draw(region_index, section_index);
			}
			rasterizer_model_end();
		}
		global_rasterizer_state.model= NULL;
		global_rasterizer_state.model_skinning= NULL;
		global_rasterizer_state.object_index= NONE;
		global_rasterizer_state.object_name= NULL;
	}
}

/* ---------- private code */

static void rasterizer_model_compute_fake_lighting(s_render_submission_parameters const *parameters, s_rasterizer_model *model)
{
	match_assert(THIS_FILE, 371, parameters);
	match_assert(THIS_FILE, 372, model);

	model->shadow_manifold= false;
	if (parameters->object_index!=NONE)
	{
		long const level_of_detail_pixels= 101;
		object_datum const *object;

		model->lighting= object_get_cached_render_lighting(object_get_ultimate_parent(parameters->object_index), (real)level_of_detail_pixels);
		object= object_get(parameters->object_index);
		if ((object->object.type==_object_type_biped || object->object.type==_object_type_vehicle) &&
			render_model_check_shadow_manifold(model->render_model_index, object->object.region_states))
		{
			model->shadow_manifold= true;
		}
	}
	else if (render.user_index!=NONE)
	{
		observer_result const *camera= observer_get_camera(render.user_index);

		match_assert(THIS_FILE, 407, camera);
		if (director_get_perspective(render.user_index)==_director_perspective_first_person)
		{
			long unit_index= USER_GET_UNIT_INDEX(render.user_index);

			if (unit_index!=NONE)
			{
				real level_of_detail_pixels= 480.0f;

				model->lighting= object_get_cached_render_lighting(unit_index, level_of_detail_pixels);
			}
		}
	}
}

static void rasterizer_model_compute_region_section_indices(s_rendered_model_info const *info, byte *region_section_indices)
{
	long region_index;
	object_datum const *object= NULL;
	render_model_definition const *render_model= NULL;

	match_assert(THIS_FILE, 434, info);
	match_assert(THIS_FILE, 435, info->level_of_detail>=0 && info->level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
	match_assert(THIS_FILE, 436, region_section_indices);

	if (info->object_index!=NONE)
	{
		object= object_get(info->object_index);
	}
	render_model= render_model_definition_get(info->render_model_index);
	for (region_index= 0; region_index<render_model->regions.count; region_index++)
	{
		long permutation_index= object ? object->object.region_states[region_index] : 0;
		render_model_region const *region= TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);
		render_model_permutation const *permutation= TAG_BLOCK_GET_ELEMENT(&region->permutations, PIN(permutation_index, 0, region->permutations.count - 1), render_model_permutation);
		long section_index= permutation->section_indices[info->level_of_detail];

		match_assert(THIS_FILE, 452, section_index>=0 && section_index<render_model->sections.count);
		region_section_indices[region_index]= (byte)section_index;
	}
}

static void rasterizer_model_compute_functions_and_change_colors(s_render_submission_parameters const *parameters, s_rasterizer_model *model)
{
	long function_index;

	match_assert(THIS_FILE, 464, parameters);
	match_assert(THIS_FILE, 465, model);
	match_assert(THIS_FILE, 471, parameters->function_value_count>=0);
	match_assert(THIS_FILE, 472, parameters->function_value_count<=NUMBEROF(model->function_values));

	model->function_value_count= parameters->function_value_count;
	for (function_index= 0; function_index<model->function_value_count; function_index++)
	{
		s_rasterizer_model_function_value *function_value= &model->function_values[function_index];

		function_value->name= parameters->function_names[function_index];
		function_value->value= parameters->function_values[function_index];
	}

	match_assert(THIS_FILE, 486, parameters->change_color_count>=0);
	match_assert(THIS_FILE, 487, parameters->change_color_count<=NUMBEROF(model->change_colors));

	model->change_color_count= parameters->change_color_count;
	csmemcpy(model->change_colors, parameters->change_colors, model->change_color_count*sizeof(model->change_colors[0]));
}

long rasterizer_model_compute_lightmap_index_from_object(long object_index)
{
	long lightmap_index= NONE;

	if (object_index!=NONE && object_get_type(object_index)==_object_type_scenery && global_structure_lightmap_get())
	{
		scenery_datum const *scenery= scenery_get(object_index);
		long checksum= 0;

		if (scenery->definition_index!=NONE && scenery->scenery.lightmap_object_index!=NONE)
		{
			scenery_definition const *definition= scenery_definition_get(scenery->definition_index);

			if (definition->object.model.index!=NONE)
			{
				s_model_definition const *model= model_definition_get(definition->object.model.index);

				if (model->render_model.index!=NONE)
				{
					render_model_definition const *render_model= render_model_definition_get(model->render_model.index);
					structure_lightmap const *global_lightmap= global_structure_lightmap_get();
					structure_lightmap_group const *lightmap_group= TAG_BLOCK_GET_ELEMENT(&global_lightmap->groups, 0, structure_lightmap_group);
					structure_lightmap_scenery_object const *scenery_object= TAG_BLOCK_GET_ELEMENT(&lightmap_group->scenery_objects, scenery->scenery.lightmap_object_index, structure_lightmap_scenery_object);

					checksum= get_real_point3d_checksum(&scenery->object.position) ^
						get_real_vector3d_checksum(&scenery->object.forward) ^
						get_real_vector3d_checksum(&scenery->object.up) ^
						render_model->runtime_import_info_checksum;
					if (checksum==scenery_object->checksum)
					{
						lightmap_index= scenery->scenery.lightmap_object_index;
					}
				}
			}
		}
	}

	return lightmap_index;
}

static void rasterizer_model_compute_memory_usage(s_rendered_model_info const *info, byte const *region_section_indices, s_rasterizer_model_memory_usage *memory_usage)
{
	long region_index;
	render_model_definition const *render_model= NULL;

	match_assert(THIS_FILE, 551, info);
	match_assert(THIS_FILE, 552, info->level_of_detail>=0 && info->level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
	match_assert(THIS_FILE, 553, region_section_indices);
	match_assert(THIS_FILE, 554, memory_usage);

	render_model= render_model_definition_get(info->render_model_index);
	csmemset(memory_usage, 0, sizeof(*memory_usage));
	for (region_index= 0; region_index<render_model->regions.count; region_index++)
	{
#ifdef _XBOX
		long section_index= region_section_indices[region_index];
		render_model_section const *section= TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
		s_rasterizer_model_region_memory_usage *region_usage= &memory_usage->regions[region_index];

		if (section->section_info.geometry_classification_OLD==_geometry_classification_skinned &&
			section->section_info.opaque_vertex_count_OLD>0 &&
			section->section_info.opaque_point_count_OLD>0)
		{
			region_usage->vertex_count+= section->section_info.opaque_vertex_count_OLD;
			region_usage->vertex_stride= sizeof(real_point3d);
			SET_FLAG(region_usage->flags, _region_memory_usage_has_vertices_bit, true);
			region_usage->plane_count+= section->section_info.software_plane_count;
		}

		memory_usage->vertex_count+= region_usage->vertex_count;
		memory_usage->plane_count+= region_usage->plane_count;
		memory_usage->section_vertex_count+= section->section_info.total_vertex_count;
#endif
		memory_usage->skinning_matrix_count= render_model_get_skinning_matrix_count(info->render_model_index, info->level_of_detail, region_section_indices);
	}
}

static void rasterizer_model_allocate_memory(s_rasterizer_model_memory_usage const *memory_usage, s_rasterizer_model *model)
{
	long region_index;
	render_model_definition const *render_model= NULL;

	match_assert(THIS_FILE, 606, memory_usage);
	match_assert(THIS_FILE, 607, model);

	render_model= render_model_definition_get(model->render_model_index);
	for (region_index= 0; region_index<render_model->regions.count; region_index++)
	{
		s_rasterizer_model_region *region= rasterizer_model_get_region(model, region_index);
		s_rasterizer_model_region_memory_usage const *region_usage= &memory_usage->regions[region_index];
		long vertex_memory_index= NONE;

		region->planes= rasterizer_memory_allocate(_rasterizer_memory_pool_CPU, region_usage->plane_count, k_rasterizer_plane_size_in_bytes);
		if (region_usage->flags & FLAG(_region_memory_usage_has_vertices_bit))
		{
			vertex_memory_index= rasterizer_memory_allocate(_rasterizer_memory_pool_GPU, region_usage->vertex_count, sizeof(real_point3d));
			region->vertex_buffer_index= (short)rasterizer_memory_allocate_vertex_buffer(1, sizeof(real_point3d), region_usage->vertex_count, vertex_memory_index, region_usage->vertex_stride);
		}
		else
		{
			region->vertex_buffer_index= NONE;
		}
	}

	if (memory_usage->skinning_matrix_count>0)
	{
		model->skinning_memory_index= rasterizer_memory_allocate(_rasterizer_memory_pool_CPU, 1, render_model_get_skinning_size_in_bytes(memory_usage->skinning_matrix_count));
	}
	else
	{
		model->skinning_memory_index= NONE;
	}
}

static bool rasterizer_model_load(s_rasterizer_model const *model)
{
	long region_index;
	render_model_definition const *render_model= NULL;
	bool success= true;

	match_assert(THIS_FILE, 665, model);

	render_model= render_model_definition_get(model->render_model_index);
	for (region_index= 0; region_index<render_model->regions.count; region_index++)
	{
		long section_index= model->region_section_indices[region_index];
		render_model_section *section= TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

		if (!geometry_cache_block_load(&section->block_info))
		{
			success= false;
		}
	}

	return success;
}

static void rasterizer_model_build_skinning_matrices(long skinning_matrix_count, s_rasterizer_model const *model)
{
	match_assert(THIS_FILE, 689, model);

	if (model->skinning_memory_index!=NONE)
	{
		s_model_skinning *skinning= rasterizer_model_get_skinning(model);

		render_model_build_skinning(model->render_model_index, model->object_node_matrices, model->region_section_indices, model->level_of_detail, skinning_matrix_count, skinning);
	}
}
