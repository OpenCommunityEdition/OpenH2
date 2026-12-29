/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/real_math.h"
#include "models/models.h"
#include "models/render_models.h"
#include "models/render_model_definitions.h"
#include "physics/havok_memory.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_sky.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_sky.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: bound the sky inputs by their loaded tag blocks. */
#include "cache/cache_file_tag_blocks.h"
#include "models/model_definitions.h"
#include <stdexcept>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\render\\render_sky.cpp"

enum
{
	MAXIMUM_NODES_PER_SKY_MODEL = 32,
	MAXIMUM_ANIMATIONS_PER_SKY = 8,
	MAXIMUM_SHADER_FUNCTIONS_PER_SKY = 8,
	k_maximum_lens_flares_per_sky = 64
};

/* ---------- types */

struct s_render_sky_globals
{
	real animation_states[MAXIMUM_ANIMATIONS_PER_SKY];
	bool node_matrices_valid;
	long node_matrix_count;
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_SKY_MODEL];
};

/* ---------- globals */

static s_render_sky_globals render_sky_globals;

static profile_section profile_section_render_sky = { "render_sky", NONE, true };

/* ---------- public code */

void render_sky_initialize_for_new_map(void)
{
	csmemset(&render_sky_globals, 0, sizeof(render_sky_globals));
}

bool render_sky_visible(void)
{
	bool visible = render_sky_enabled && render.visible_sky_model && render.visible_sky_index != NONE && !render_debug_lost_camera();

	return visible;
}

#ifdef OPENH2_NATIVE
/* port: the matrix builder visits each sky node once, starting at the root. */
static bool render_sky_nodes_valid(tag_block const &block)
{
	if (block.count >= MAXIMUM_NODES_PER_SKY_MODEL || !cache_file_tag_block_valid<render_model_node>(block))
		return false;
	if (!block.count)
		return true;

	render_model_node const *nodes = (render_model_node const *)block.address;
	render_model_node const *root = &nodes[MODEL_ROOT_NODE_INDEX];
	if (root->parent_node_index != NONE || root->next_sibling_node_index != NONE)
		return false;

	short pending[MAXIMUM_NODES_PER_SKY_MODEL];
	pending[0] = MODEL_ROOT_NODE_INDEX;
	long count = 1;
	for (long index = 0; index < count; index++)
	{
		short parent = pending[index];
		for (short child = nodes[parent].first_child_node_index; child != NONE; child = nodes[child].next_sibling_node_index)
		{
			if (!VALID_INDEX(child, block.count) || nodes[child].parent_node_index != parent || count >= block.count)
				return false;
			pending[count++] = child;
		}
	}
	return count == block.count;
}

/* port: sky preparation and drawing use different fixed arrays for the same model. */
static void render_sky_check_model(s_sky_definition const *sky, render_model_definition const *model)
{
	if (!render_sky_nodes_valid(model->nodes) ||
		model->regions.count > MAXIMUM_REGIONS_PER_MODEL ||
		sky->shader_functions.count > MAXIMUM_SHADER_FUNCTIONS_PER_SKY ||
		!cache_file_tag_block_valid<render_model_region>(model->regions) ||
		!cache_file_tag_block_valid<s_sky_shader_function>(sky->shader_functions))
	{
		render_sky_globals.node_matrices_valid = false;
		render_sky_globals.node_matrix_count = 0;
		throw std::runtime_error("Invalid sky model");
	}
}
#endif

void render_sky_prepare_for_window(void)
{
	match_assert(THIS_FILE, 80, !render.visible_sky_model || scenario_get_sky_definition(render.visible_sky_index, NULL));

	if (render_sky_visible())
	{
		s_sky_definition *sky = scenario_get_sky_definition((short)render.visible_sky_index, NULL);
		render_model_definition const *sky_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, sky->render_model.index);
#ifdef OPENH2_NATIVE
		/* port: validate the current sky before using the window buffers. */
		render_sky_check_model(sky, sky_model);
#endif
		long node_count = sky_model->nodes.count;
		real_orientation node_orientations[MAXIMUM_NODES_PER_MODEL];

		model_get_node_orientations(sky_model, node_count, node_orientations);

		render_sky_globals.node_matrices_valid = true;
		match_assert(THIS_FILE, 96, sky_model->nodes.count<MAXIMUM_NODES_PER_SKY_MODEL);
		render_sky_globals.node_matrix_count = sky_model->nodes.count;

		model_node_matrices_from_orientations(sky_model, render_sky_globals.node_matrix_count, render_sky_globals.node_matrices, node_count, node_orientations, global_origin3d, global_forward3d, global_up3d);
	}
}

bool render_sky_cluster_is_visible_sky_cluster(long cluster_index)
{
	bool result = false;

	if (cluster_index != NONE && render_sky_visible() && global_structure_bsp_index_get() != NONE && global_structure_bsp_get()->structure_sky_to_owner_cluster_lookup.count > 0)
	{
		if (*TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->structure_sky_to_owner_cluster_lookup, render.visible_sky_index, short) == cluster_index)
		{
			result = true;
		}
	}

	return result;
}

real render_sky_get_scale(void)
{
	real scale = 1.0f;

	if (render_sky_visible())
	{
		s_sky_definition *sky = scenario_get_sky_definition((short)render.visible_sky_index, NULL);

		scale = sky->render_model_scale;
	}

	return scale;
}

bool render_sky_modify_node_matrices(real_vector3d const *offset, real_matrix4x3 const *node_matrices, real_matrix4x3 *destination_matrices, long node_count)
{
	bool success = false;
	bool havok_initialized = is_havok_update_memory_initialized();

	if (havok_initialized)
	{
		havok_memory_update_dispose();
	}

	if (render_sky_visible())
	{
		match_assert(THIS_FILE, 159, offset && node_matrices && destination_matrices);

		s_sky_definition *sky = scenario_get_sky_definition((short)render.visible_sky_index, NULL);
		real_matrix4x3 sky_scale_matrix;
		real_euler_angles2d forward_angles;
		long node_index;
		real_matrix3x3 rotation;
		real_vector3d forward;

		forward_angles.pitch = 0.0f;
		forward_angles.yaw = sky->global_sky_rotation;
		vector3d_from_euler_angles2d(&forward, &forward_angles);
		matrix3x3_from_forward_and_up(&rotation, &forward, global_up3d);

		sky_scale_matrix = *global_identity4x3;
		sky_scale_matrix.matrix3x3 = rotation;
		sky_scale_matrix.scale = sky->render_model_scale;
		sky_scale_matrix.origin.x = sky->movement_scale * render.camera.position.x;
		sky_scale_matrix.origin.y = sky->movement_scale * render.camera.position.y;
		sky_scale_matrix.origin.z = sky->movement_scale * render.camera.position.z;

		for (node_index = 0; node_index < node_count; node_index++)
		{
			destination_matrices[node_index] = node_matrices[node_index];
			point_from_line3d(&destination_matrices[node_index].origin, offset, 1.0f, &destination_matrices[node_index].origin);
			matrix4x3_multiply(&sky_scale_matrix, &destination_matrices[node_index], &destination_matrices[node_index]);
		}

		success = true;
	}

	if (havok_initialized)
	{
		havok_memory_update_initialize();
	}

	return success;
}

void render_sky(void)
{
	profile_enter(profile_section_render_sky);
	rasterizer_profile_begin(_rasterizer_profile_sky);
	rasterizer_profile_insert_section_begin("sky", global_real_argb_yellow);

	match_assert(THIS_FILE, 210, !render.visible_sky_model || scenario_get_sky_definition(render.visible_sky_index, NULL));

	if (render_sky_visible())
	{
		s_sky_definition *sky = scenario_get_sky_definition((short)render.visible_sky_index, NULL);
		render_model_definition const *sky_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, sky->render_model.index);
#ifdef OPENH2_NATIVE
		/* port: validate the current sky before using the window buffers. */
		render_sky_check_model(sky, sky_model);
#endif
		real shader_values[MAXIMUM_SHADER_FUNCTIONS_PER_SKY];
		real_matrix4x3 scaled_node_matrices[MAXIMUM_NODES_PER_MODEL];

		for (long shader_function_index = 0; shader_function_index < sky->shader_functions.count; shader_function_index++)
		{
			s_sky_shader_function *shader_function = TAG_BLOCK_GET_ELEMENT(&sky->shader_functions, shader_function_index, s_sky_shader_function);

			shader_function = shader_function;
			shader_values[shader_function_index] = 1.0f;
		}

		if (sky_model->nodes.count != render_sky_globals.node_matrix_count)
		{
			error(_error_silent, "sky node count != sky matrix count %d!=%d", sky_model->nodes.count, render_sky_globals.node_matrix_count);
			render_sky_globals.node_matrix_count = sky_model->nodes.count;
			render_sky_globals.node_matrices_valid = false;
		}

		if (render_sky_globals.node_matrices_valid)
		{
			render_sky_modify_node_matrices(global_zero_vector3d, render_sky_globals.node_matrices, scaled_node_matrices, sky_model->nodes.count);
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_sky_draw(sky->render_model.index, scaled_node_matrices);
		}
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_sky);
	profile_exit(profile_section_render_sky);
}

void render_sky_submit_lens_flares(void)
{
	if (render_sky_visible() && render_sky_globals.node_matrices_valid)
	{
		s_sky_definition *sky = scenario_get_sky_definition((short)render.visible_sky_index, NULL);
		long light_index;

		for (light_index = 0; light_index < sky->lights.count; light_index++)
		{
			s_sky_light *light = TAG_BLOCK_GET_ELEMENT(&sky->lights, light_index, s_sky_light);

			if (light_index >= k_maximum_lens_flares_per_sky)
			{
				/* an original bug: this is never tested, so the warning comes every frame */
				static bool warn_about_lens_flares = true;

				error(_error_silent, "### WARNING sky exceeded k_maximum_lens_flares_per_sky (%d)", k_maximum_lens_flares_per_sky);
				warn_about_lens_flares = false;
				break;
			}

			if (light->lens_flare.index != NONE)
			{
				object_marker marker;
				real_vector3d offset_vector;
				bool valid = true;

				vector3d_from_euler_angles2d(&offset_vector, &light->direction);

				{
					real_euler_angles2d forward_angles;
					real_matrix3x3 rotation;
					real_vector3d forward;

					forward_angles.pitch = 0.0f;
					forward_angles.yaw = sky->global_sky_rotation;
					vector3d_from_euler_angles2d(&forward, &forward_angles);
					matrix3x3_from_forward_and_up(&rotation, &forward, global_up3d);
					matrix3x3_transform_vector(&rotation, &offset_vector, &offset_vector);
				}

				if (valid && render.fog.sky_fog_alpha < 1.0f)
				{
					rasterizer_shader_submit_initialize();

					point_from_line3d(&render.camera.position, &offset_vector, 1023.875f, &marker.matrix.origin);
					negate_vector3d(&offset_vector, &marker.matrix.forward);
					perpendicular3d(&marker.matrix.forward, &marker.matrix.up);
					normalize3d(&marker.matrix.up);

					match_assert(THIS_FILE, 355, (render.player_window_index>=0) && (render.player_window_index<MAXIMUM_PLAYER_WINDOWS));

					rasterizer_lens_flare_submit(light->lens_flare.index, false, _rasterizer_occlusion_attachment_type_sky, 0, light_index, &marker.matrix.origin, &marker.matrix.forward, &global_real_argb_white->rgb, 1.0f - render.fog.sky_fog_alpha, 1.0f, 1.0f);
				}
			}
		}
	}
}
