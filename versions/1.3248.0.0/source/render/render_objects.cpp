#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "bitmaps/bitmap_group.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "main/halo_frame_interpolator.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_memory.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_lod_new.h"
#include "render/render_objects.h"
#include "render/render_sky.h"
#include "render/render_visibility.h"
#include "render/shader_extern_info.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_objects.cpp"

static real const k_dead_biped_shadow_fade_begin_seconds = 2.0f;
static real const k_dead_biped_shadow_fade_end_seconds = 3.0f;
static real const k_lighting_refresh_minimum_distance = 0.05f;

/* ---------- macros */

#define object_render_state_get(index) (DATUM_GET(cached_object_render_states, index, object_render_state))

/* ---------- prototypes */

void object_refresh_lighting(long render_state_index, long object_index, real level_of_detail_pixels);
void interpolate_pixel32(pixel32 *current, pixel32 *desired, real maximum_speed);
static void interpolate_real_rgb_color(real_rgb_color *current, real_rgb_color *desired, real maximum_speed);
static void interpolate_vector(real_vector3d *current, real_vector3d *desired, real maximum_speed);

/* ---------- globals */

extern long g_vertex_shader_platform;
s_render_object_globals render_object_globals;
bool debug_objects;
bool debug_inactive_objects;
bool render_debug_fake_lightprobes;
bool render_debug_object_lighting;
bool render_debug_object_lighting_refresh;
s_data_array *cached_object_render_states;

/* ---------- code */

void render_objects_initialize(void)
{
	cached_object_render_states = data_new("cached object render states", k_maximum_cached_object_render_states, sizeof(object_render_state), 0, THIS_FILE, 96, g_gamestate_allocation);
	match_assert(THIS_FILE, 97, cached_object_render_states);
	render_object_globals.first_person_camera_object_index = NONE;
}

void render_objects_initialize_for_new_map(void)
{
	data_make_valid(cached_object_render_states);
}

void render_objects_dispose_from_old_map(void)
{
	if (cached_object_render_states && cached_object_render_states->valid)
	{
		data_make_invalid(cached_object_render_states);
	}
}

void render_objects_dispose(void)
{
	cached_object_render_states = NULL;
}

void render_objects_prepare_for_window(void)
{
	render_object_globals.first_person_camera_object_index = NONE;
	render_object_globals.first_person_model_count = 0;

	if (render_object_globals.first_person_camera_object_index == NONE)
	{
		render_object_globals.first_person_camera_object_index = scripted_camera_get_first_person_camera_object();
	}

	if (render_object_globals.first_person_camera_object_index == NONE)
	{
		render_object_globals.first_person_camera_object_index = rasterizer_dynamic_reflect_get_camera_object();
	}

	if (render_object_globals.first_person_camera_object_index == NONE && render.user_index != NONE)
	{
		bool first_person = director_get_perspective(render.user_index) == _director_perspective_first_person;

#ifndef TAG_BUILD
		if (debug_first_person_models)
		{
			first_person = true;
		}

#endif
		if (first_person)
		{
			render_object_globals.first_person_camera_object_index = player_get_unit_index_from_user_index(render.user_index);
#ifdef TAG_BUILD
			render_object_globals.first_person_model_count = 0;
#else
			render_object_globals.first_person_model_count = first_person_weapon_build_models(
				render.user_index,
				render_object_globals.first_person_camera_object_index,
				&render.camera.position,
				&render.camera.forward,
				&render.camera.up,
				MAXIMUM_NUMBER_OF_FIRST_PERSON_MODELS,
				render_object_globals.first_person_models,
				false);
#endif
		}
	}
}

void render_objects_reset_render_state(long game_state_proc_flags)
{
	c_object_iterator<object_datum> iterator;

	iterator.begin(_object_mask_all, 0);

	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();

		object->object.cached_render_state_index = NONE;
	}
}

short render_object_get_render_model_count(long object_index, bool first_person)
{
	short count;
	object_datum const *object = object_get(object_index);
	object_definition const *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 216, object_definition);
	s_model_definition const *model_definition = model_definition_get(object_definition->object.model.index);

	if (first_person)
	{
		count = (short)render_object_globals.first_person_model_count;
	}
	else
	{
		match_assert(THIS_FILE, 225, model_definition);
		count = model_definition->render_model.index != NONE;
	}

	return count;
}

bool render_object_first_person_globals_valid(void)
{
	return object_try_and_get(render_object_globals.first_person_camera_object_index) != NULL;
}

char *render_object_get_render_state_last_permutations(long object_index)
{
	char *last_permutations = NULL;
	long render_state_index;

	if (render_globals.player_window_index >= 0 && render_globals.player_window_index < k_number_of_player_windows)
	{
		render_state_index = object_get_cached_render_state(object_index);

		if (render_state_index != NONE)
		{
			object_render_state *render_state = object_render_state_get(render_state_index);

			last_permutations = render_state->last_rendered_permutation_indices[render_globals.player_window_index];
		}
	}

	return last_permutations;
}

char *render_object_get_render_state_last_level_of_detail(long object_index)
{
	char *last_level_of_detail = NULL;
	long render_state_index = object_get_cached_render_state(object_index);

	if (render_state_index != NONE)
	{
		object_render_state *render_state = object_render_state_get(render_state_index);

		last_level_of_detail = render_state->last_level_of_detail_rendered;
	}

	return last_level_of_detail;
}

shader_extern_info *render_object_get_render_state_info(long object_index)
{
	shader_extern_info *render_info = NULL;
	long render_state_index = object_get_cached_render_state(object_index);

	if (render_state_index != NONE)
	{
		object_render_state *render_state = object_render_state_get(render_state_index);

		render_info = &render_state->render_info;
	}

	return render_info;
}

bool render_object_get_render_state_last_sample_position(long object_index, real_point3d *position)
{
	long render_state_index;
	bool success = false;

	match_assert(THIS_FILE, 300, position);

	render_state_index = object_get_cached_render_state(object_index);

	if (render_state_index != NONE)
	{
		object_render_state const *render_state = object_render_state_get(render_state_index);

		*position = render_state->refresh_sample_position;
		success = true;
	}

	return success;
}

void render_object_adjust_skinning_for_sky(long object_index, long skinning_matrix_count, real_matrix4x3 const *object_skinning_matrices, real_matrix4x3 *out_object_skinning_matrices)
{
	object_datum const *object;
	real_vector3d offset;

	match_assert(THIS_FILE, 320, object_skinning_matrices && out_object_skinning_matrices);

	object = object_get(object_index);
	vector_from_points3d(&object->object.relative_position, global_origin3d, &offset);
	render_sky_modify_node_matrices(&offset, object_skinning_matrices, out_object_skinning_matrices, skinning_matrix_count);
}

void render_object_get_render_model_from_index(long object_index, bool first_person, short render_model_index_index, long *flags, long *render_model_object_index, long *render_model_index, real_matrix4x3 const **object_node_matrices, long *object_node_matrix_count)
{
	match_assert(THIS_FILE, 339, flags && object_index && render_model_index && object_node_matrices && object_node_matrix_count);
	match_assert(THIS_FILE, 340, render_model_index_index>=0);
	match_assert(THIS_FILE, 341, render_model_index_index<MAXIMUM_NUMBER_OF_FIRST_PERSON_MODELS);
	match_assert(THIS_FILE, 342, render_model_index_index<render_object_globals.first_person_model_count || !first_person);

	if (first_person)
	{
		render_first_person_model const *first_person_model = &render_object_globals.first_person_models[render_model_index_index];
		render_model_definition const *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, first_person_model->render_model_index);
		match_assert(THIS_FILE, 348, render_model);

		if (render_model->nodes.count > NUMBEROF(first_person_model->node_matrices))
		{
			match_vwarn(THIS_FILE, 353, false, "too many nodes in the first-person model - must increase MAXIMUM_NODES_PER_FIRST_PERSON_MODEL and tell Bernie");
		}

		*render_model_index = first_person_model->render_model_index;
		*object_node_matrices = first_person_model->node_matrices;
		*object_node_matrix_count = _tmpl_MIN<long>(render_model->nodes.count, NUMBEROF(first_person_model->node_matrices));
		*flags = first_person_model->flags;
		*render_model_object_index = first_person_model->object_index;
	}
	else
	{
		object_datum const *object = object_get(object_index);
		object_definition const *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 366, object_definition);
		s_model_definition const *model_definition = model_definition_get(object_definition->object.model.index);
		match_assert(THIS_FILE, 368, model_definition);
		render_model_definition const *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model_definition->render_model.index);
		match_assert(THIS_FILE, 370, render_model);

		match_assert(THIS_FILE, 372, render_model_index_index==0);

		*render_model_index = model_definition->render_model.index;
		real_matrix4x3 const *interpolated_node_matrices = NULL;
		if (halo_frame_interpolator_get_object_node_matrices(object_index, &interpolated_node_matrices, object_node_matrix_count))
		{
			*object_node_matrices = interpolated_node_matrices;
		}
		else
		{
			*object_node_matrices = object_get_node_matrices(object_index, object_node_matrix_count);
			*object_node_matrix_count = render_model->nodes.count;
		}
		match_assert(THIS_FILE, 387, render_model->nodes.count == *object_node_matrix_count);
		*flags = 0;
		*render_model_object_index = object_index;
	}
}

void render_objects_cache_first_person_models(void)
{
	for (long model_index = 0; model_index < render_object_globals.first_person_model_count; model_index++)
	{
		render_first_person_model const *first_person_model = &render_object_globals.first_person_models[model_index];
		render_model_definition const *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, first_person_model->render_model_index);
		match_assert(THIS_FILE, 402, render_model);

		for (long section_index = 0; section_index < render_model->sections.count; section_index++)
		{
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

			geometry_cache_block_important_precache(&section->block_info);
		}

		for (long material_index = 0; material_index < render_model->materials.count; material_index++)
		{
			geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, material_index, geometry_material);

			if (material->shader.index != NONE)
			{
				s_shader_definition const *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
				s_shader_postprocess_definition_new const *postprocess_def = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);
				match_assert(THIS_FILE, 418, postprocess_def);

				for (long postprocess_bitmap_index = 0; postprocess_bitmap_index < postprocess_def->bitmaps.count; postprocess_bitmap_index++)
				{
					s_shader_postprocess_bitmap_new const *postprocess_bitmap = postprocess_def->get_bitmap(postprocess_bitmap_index);

					if (postprocess_bitmap->bitmap_group_index != NONE)
					{
						bitmap_group const *bitmap_group = bitmap_group_get(postprocess_bitmap->bitmap_group_index);

						for (long bitmap_index = 0; bitmap_index < bitmap_group->bitmaps.count; bitmap_index++)
						{
							bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 417, bitmap_group)->bitmaps, bitmap_index, bitmap_data);

							if (bitmap)
							{
								texture_cache_bitmap_high_resolution_important_precache(bitmap);
							}
						}
					}
				}
			}
		}
	}
}

bool render_object_should_be_visible(long object_index, bool *is_first_person_object)
{
	bool visible = false;
	bool first_person = false;

	if (object_is_hidden(object_index))
	{
	}
	else if (!editor_should_render_object(object_index))
	{
	}
	else
	{
		visible = true;
		first_person = object_index == render_object_globals.first_person_camera_object_index;
	}

	if (is_first_person_object)
	{
		*is_first_person_object = first_person;
	}

	return visible;
}

bool render_object_should_be_lit(long object_index, light_definition const *light, long light_index, long light_object_index, bool *is_first_person_object)
{
	bool should_be_lit = false;

	if (render_object_should_be_visible(object_index, is_first_person_object))
	{
		should_be_lit = true;
	}

	return should_be_lit;
}

bool render_object_should_cast_shadow(long object_index, light_definition const *light, long light_index, long light_object_index)
{
	bool should_cast_shadow = false;

	if (object_is_hidden(object_index))
	{
	}
	else if (!editor_should_render_object(object_index))
	{
	}
	else
	{
		should_cast_shadow = true;
	}

	return should_cast_shadow;
}

bool render_object_should_cast_lightmap_shadows(long object_index, real *out_lightmap_shadow_alpha, bool *out_is_creature)
{
	object_datum const *object = object_get(object_index);
	long object_type = object->object.object_identifier.get_type();
	bool lightmap_shadows = false;
	real lightmap_shadow_alpha = 0.0f;

	match_assert(THIS_FILE, 522, out_lightmap_shadow_alpha);

	if (!object->object.flags.test(_object_shadowless_bit))
	{
		object_definition const *definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 528, definition);

		switch (definition->object.lightmap_shadow_mode)
		{
		case _object_lightmap_shadow_mode_never:
			break;
		case _object_lightmap_shadow_mode_always:
		{
			byte model_alpha;
			byte shadow_alpha;
			real_point3d object_center;
			real radius;
			real lod_distance;

			object_get_bounding_sphere(object_index, &object_center, &radius);
			lod_distance = distance3d(&render.camera.position, &object_center);
			lod_distance *= render.camera.field_of_view_scale;
			render_lod_new_compute_alpha_and_shadow_alpha(object_index, lod_distance, &model_alpha, &shadow_alpha);
			lightmap_shadow_alpha = shadow_alpha / 255.0f;
			break;
		}
		case _object_lightmap_shadow_mode_default:
			if (object_type == _object_type_biped || object_type == _object_type_vehicle)
			{
				byte model_alpha;
				byte shadow_alpha;
				real_point3d object_center;
				real radius;
				real lod_distance;

				object_get_bounding_sphere(object_index, &object_center, &radius);
				lod_distance = distance3d(&render.camera.position, &object_center);
				lod_distance *= render.camera.field_of_view_scale;
				render_lod_new_compute_alpha_and_shadow_alpha(object_index, lod_distance, &model_alpha, &shadow_alpha);
				lightmap_shadow_alpha = shadow_alpha / 255.0f;
			}
			break;
		default:
			match_unreachable(THIS_FILE, 569);
		}
	}

	lightmap_shadows = lightmap_shadow_alpha > 0.0f;

	if (lightmap_shadows && object_type == _object_type_biped)
	{
		if (object->object.damage_flags.test(_object_dead_bit))
		{
			real seconds_at_rest = game_ticks_to_seconds((real)(game_time_get() - object->object.last_motion_time));

			lightmap_shadow_alpha = 1.0f - (seconds_at_rest - k_dead_biped_shadow_fade_begin_seconds) / (k_dead_biped_shadow_fade_end_seconds - k_dead_biped_shadow_fade_begin_seconds);
			lightmap_shadow_alpha = PIN(lightmap_shadow_alpha, 0.0f, 1.0f);
			lightmap_shadows = lightmap_shadow_alpha > 0.0f;
		}

		unit_datum const *unit = unit_get(object_index);

		if (IN_RANGE(unit->unit.active_camouflage, 0.0f, 1.0f))
		{
			lightmap_shadow_alpha = (1.0f - unit->unit.active_camouflage) * lightmap_shadow_alpha;
		}
	}

	if (!lightmap_shadows && object->object.parent_object_index != NONE)
	{
		lightmap_shadows = render_object_should_cast_lightmap_shadows(object_get_ultimate_parent(object_index), &lightmap_shadow_alpha, out_is_creature);
	}

	if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_unit))
	{
		bool active = false;
		real active_camo_amount = 0.0f;

		if (unit_compute_function_value(object_index, _string_id_active_camouflage, &active_camo_amount, &active))
		{
			lightmap_shadow_alpha = (1.0f - active_camo_amount) * lightmap_shadow_alpha;

			if (lightmap_shadow_alpha <= 0.0f)
			{
				lightmap_shadows = false;
			}
		}
	}

	match_assert(THIS_FILE, 620, lightmap_shadows==(lightmap_shadow_alpha>0.0f));

	*out_lightmap_shadow_alpha = lightmap_shadow_alpha;
	*out_is_creature = object_type == _object_type_creature;

	return lightmap_shadows;
}

void render_debug_objects(void)
{
	if (debug_objects)
	{
		render_visible_objects_iterate(object_type_render_debug, 0);
	}
}

render_lighting *object_update_cached_render_lighting(long object_index, real level_of_detail_pixels)
{
	static render_lighting lighting_storage;

	object_datum const *object = NULL;
	render_lighting *lighting;
	long render_state_index;

	match_assert(THIS_FILE, 654, object_index!=NONE);

	object = object_get(object_index);

	if (object->object.flags.test(_object_uses_cinematic_lighting_bit))
	{
		lighting = objects_get_cinematic_lighting();
	}
	else if (object->object.structure_bsp_fake_lightprobe_block_index != NONE)
	{
		structure_bsp *bsp = global_structure_bsp_get();
		s_object_fake_lightprobe *fake_lightprobe = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 665, bsp)->object_fake_lightprobes, object->object.structure_bsp_fake_lightprobe_block_index, s_object_fake_lightprobe);

		lighting = &fake_lightprobe->lighting;

		if (render_debug_fake_lightprobes)
		{
			object_lights_setup_fake_lightprobe(object_index, fake_lightprobe);
		}
	}
	else
	{
		long ultimate_parent_index = object_get_ultimate_parent(object_index);

		render_state_index = object_get_cached_render_state(ultimate_parent_index);

		if (render_state_index != NONE)
		{
			bool is_child = ultimate_parent_index != object_index;
			object_render_state *state = object_render_state_get(render_state_index);

			if (!is_child)
			{
				object_refresh_lighting(render_state_index, object_index, level_of_detail_pixels);
			}
			else
			{
				long object_render_state_index = object_get_cached_render_state(object_index);

				if (object_render_state_index != NONE)
				{
					object_render_state *object_state = object_render_state_get(object_render_state_index);

					object_state->render_info.lighting = state->render_info.lighting;
					object_state->radiosity = object_state->desired_radiosity = state->radiosity;
				}
			}

			lighting = &state->render_info.lighting;
		}
		else
		{
			object_datum const *parent_object = object_get(ultimate_parent_index);
			object_definition const *definition = object_definition_get(parent_object->definition_index);
			render_radiosity radiosity_storage;
			unsigned long flags = 0;

			if (parent_object->object.flags.test(_object_static_lighting_raycast_sideways_bit))
			{
				SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
			}

			if (definition->object.flags.test(_object_searches_lightmaps_on_failure_bit))
			{
				SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
			}

			lights_prepare_for_object_static(ultimate_parent_index, true, &radiosity_storage);
			build_distant_lights(flags, definition->object.type, &radiosity_storage, &lighting_storage);
			lighting = &lighting_storage;
		}
	}

	return lighting;
}

render_lighting const *object_get_cached_render_lighting(long object_index)
{
	object_datum const *object = NULL;
	render_lighting const *lighting = NULL;

	match_assert(THIS_FILE, 738, object_index!=NONE);

	object = object_get(object_index);

	if (object->object.flags.test(_object_uses_cinematic_lighting_bit))
	{
		lighting = objects_get_cinematic_lighting();
	}
	else if (object->object.parent_object_index != NONE)
	{
		lighting = object_get_cached_render_lighting(object_get_ultimate_parent(object_index));
	}
	else
	{
		long object_render_state_index = object_get_cached_render_state(object_index);

		if (object_render_state_index != NONE)
		{
			object_render_state const *object_state = object_render_state_get(object_render_state_index);

			if (object_state->distant_lights_valid)
			{
				lighting = &object_state->render_info.lighting;
			}
		}
	}

	return lighting;
}

void render_object_update_change_colors(long object_index, bool force_update)
{
	object_datum const *object = object_get(object_index);

	if (object->object.cached_render_state_index != NONE)
	{
		object_definition *object_definition = object_definition_get(object->definition_index);

		if (force_update || TEST_BIT(match_assert_return(THIS_FILE, 780, object_definition)->object.runtime_flags, _object_runtime_scaled_change_colors_bit))
		{
			object_render_state *state = object_render_state_get(object->object.cached_render_state_index);

			state->render_info.change_color_count = 0;

			for (long change_color_index = 0; change_color_index < NUMBER_OF_OBJECT_CHANGE_COLORS; change_color_index++)
			{
				real_rgb_color color;

				if (object_get_change_color(object_index, change_color_index, &color))
				{
					state->render_info.change_colors[change_color_index] = real_rgb_color_to_pixel32(&color);
					state->render_info.change_color_count++;
				}
			}
		}
	}
}

long object_get_cached_render_state(long object_index)
{
	long cache_index = NONE;
	object_datum *object = object_get(object_index);
	bool dirty = false;

	if (object->object.cached_render_state_index != NONE)
	{
		object_render_state const *state = object_render_state_get(object->object.cached_render_state_index);

		if (state->object_index == object_index)
		{
			cache_index = object->object.cached_render_state_index;
		}
	}

	if (cache_index == NONE)
	{
		cache_index = datum_new(cached_object_render_states);

		if (cache_index == NONE)
		{
			long starting_datum_index;
			real best_entry_score = k_real_min;

			for (starting_datum_index = data_next_index(cached_object_render_states, NONE);
				starting_datum_index != NONE;
				starting_datum_index = data_next_index(cached_object_render_states, starting_datum_index))
			{
				object_render_state const *state = object_render_state_get(starting_datum_index);
				real score = (real)(render_globals.frame_index - state->render_frame_index);

				if (score < 0.0f)
				{
					score = 1000.0f;
				}

				if (score > best_entry_score)
				{
					best_entry_score = score;
					cache_index = starting_datum_index;
				}
			}
		}

		if (cache_index != NONE)
		{
			dirty = true;
		}
	}

	if (cache_index != NONE)
	{
		object_render_state *state = object_render_state_get(cache_index);

		if (dirty)
		{
			long region_count;
			char *region_permutation_indices;

			state->object_index = object_index;
			state->refresh_frame_index = NONE;
			state->render_frame_index = NONE;
			state->lighting_valid = false;
			state->distant_lights_valid = false;
			initialize_default_shader_extern_info(&state->render_info);
			state->render_info.context = object_index;
			state->render_info.context_interface = object_get_function_value_simple;
			memset(state->last_level_of_detail_rendered, NONE, sizeof(state->last_level_of_detail_rendered));
			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

			for (long window_index = 0; window_index < k_number_of_player_windows; window_index++)
			{
				memcpy(state->last_rendered_permutation_indices[window_index], region_permutation_indices, region_count);
			}

			object->object.cached_render_state_index = cache_index;
			render_object_update_change_colors(object_index, true);
		}
		else
		{
			match_assert(THIS_FILE, 893, object->object.cached_render_state_index==cache_index);
		}
	}
	else
	{
		static long last_warning_frame_index = NONE;

		if (last_warning_frame_index == NONE || render_globals.frame_index >= last_warning_frame_index + game_seconds_integer_to_ticks(3))
		{
			error(_error_silent, "### ran out of object render states (may not render objects)");
			last_warning_frame_index = render_globals.frame_index;
		}
	}

	return cache_index;
}

void object_refresh_lighting(long render_state_index, long object_index, real level_of_detail_pixels)
{
	object_render_state *state = object_render_state_get(render_state_index);
	long frames_since_refresh = render_globals.frame_index - state->refresh_frame_index;
	bool refreshed_radiosity = false;
	bool refreshed_lighting = false;

	match_assert(THIS_FILE, 927, state->object_index==object_index);

	if (frames_since_refresh != 0)
	{
		long frames_since_render = render_globals.frame_index - state->render_frame_index;
		bool refresh_radiosity = false;
		bool refresh_lighting = false;
		bool skip_interpolation = false;
		object_datum const *object = object_get(object_index);
		bool invalid_state = !state->distant_lights_valid || !state->lighting_valid;

		invalid_state |= render_debug_object_lighting_refresh;

		if (frames_since_refresh < 0)
		{
			frames_since_refresh = 1;
		}

		if (invalid_state)
		{
			refresh_radiosity = true;
			refresh_lighting = true;
			skip_interpolation = true;
		}
		else if (!object->object.physics_flags.test(_object_at_rest_bit))
		{
			refresh_lighting = true;
			refresh_radiosity = true;
		}

		if (refresh_radiosity && state->refresh_frame_index != NONE)
		{
			if (level_of_detail_pixels > 400.0f)
			{
				refresh_radiosity = frames_since_refresh > 6;
			}
			else if (level_of_detail_pixels > 200.0f)
			{
				refresh_radiosity = frames_since_refresh > 12;
			}
			else if (level_of_detail_pixels > 100.0f)
			{
				refresh_radiosity = frames_since_refresh > 18;
			}
			else if (level_of_detail_pixels > 50.0f)
			{
				refresh_radiosity = frames_since_refresh > 30;
			}
			else if (level_of_detail_pixels > 10.0f)
			{
				refresh_radiosity = frames_since_refresh > 90;
			}
			else
			{
				refresh_radiosity = frames_since_refresh > 120;
			}
		}

		if (refresh_lighting && (state->render_frame_index == NONE || frames_since_render > 1))
		{
			skip_interpolation = true;
		}

		if (refresh_radiosity)
		{
			if (state->lighting_valid
				&& distance_squared3d(&state->refresh_sample_position, &object->object.bounding_sphere_center) < k_lighting_refresh_minimum_distance * k_lighting_refresh_minimum_distance
				&& !render_debug_object_lighting_refresh)
			{
			}
			else
			{
				state->refresh_frame_index = render_globals.frame_index;
				refreshed_radiosity = true;

				if (lights_prepare_for_object_static(object_index, invalid_state, &state->desired_radiosity))
				{
					state->lighting_valid = true;
					state->refresh_sample_position = object->object.bounding_sphere_center;
				}
			}
		}

		if (refresh_lighting && state->lighting_valid)
		{
			if (state->distant_lights_valid && object_light_interpolate && !skip_interpolation)
			{
				render_radiosity *current = &state->radiosity;
				render_radiosity *desired = &state->desired_radiosity;
				real_vector3d translational_velocity;
				real velocity_scale;
				real distance_from_sample;
				real speed;
				real const k_min_speed_to_interpolate = 0.15f;
				real const k_max_speed_to_interpolate = 30.0f;
				real const k_min_distance_to_interpolate = 0.05f;
				object_get_velocities(object_index, &translational_velocity, NULL);
				speed = magnitude3d(&translational_velocity);
				velocity_scale = (speed - k_min_speed_to_interpolate) / (k_max_speed_to_interpolate - k_min_speed_to_interpolate);
				velocity_scale = PIN(velocity_scale, 0.0f, 1.0f);
				distance_from_sample = distance3d(&state->refresh_sample_position, &object->object.bounding_sphere_center);

				if (velocity_scale > 0.0f
					|| (distance_from_sample > k_min_distance_to_interpolate && velocity_scale > 0.0f)
					|| object_try_and_get_and_verify_type(object_index, _object_mask_machine))
				{
					real vector_speed = 0.01f * velocity_scale;
					real color_speed = 0.5f * velocity_scale;

					interpolate_vector(&current->incident_radiosity_vector, &desired->incident_radiosity_vector, vector_speed);
					interpolate_pixel32(&current->lightmap_color, &desired->lightmap_color, color_speed);
					interpolate_pixel32(&current->diffuse_color, &desired->diffuse_color, color_speed);
				}
			}
			else
			{
				state->radiosity = state->desired_radiosity;
			}

			{
				unsigned long flags = 0;
				long object_type = NONE;

				if (state->object_index != NONE)
				{
					object_datum const *object = object_get(state->object_index);
					object_definition const *definition = object_definition_get(object->definition_index);
					match_assert(THIS_FILE, 1074, definition);

					object_type = definition->object.type;

					if (object->object.flags.test(_object_static_lighting_raycast_sideways_bit))
					{
						SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
					}

					if (definition->object.flags.test(_object_searches_lightmaps_on_failure_bit))
					{
						SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
					}
				}

				build_distant_lights(flags, object_type, &state->radiosity, &state->render_info.lighting);
			}

			state->distant_lights_valid = true;
			refreshed_lighting = true;
		}
	}

	if (render_debug_object_lighting || (refreshed_radiosity && render_debug_object_lighting_refresh))
	{
		object_datum const *object = object_get(object_index);
		char lighting_string[128];
		real_point3d location = object->object.bounding_sphere_center;
		real_rgb_color lightmap;
		real_rgb_color diffuse;
		render_radiosity const *radiosity = &state->radiosity;

		pixel32_to_real_rgb_color(radiosity->lightmap_color, &lightmap);
		pixel32_to_real_rgb_color(radiosity->diffuse_color, &diffuse);
		csnzprintf(lighting_string, sizeof(lighting_string), "lc: %.2f, %.2f, %.2f   dc: %.2f, %.2f, %.2f",
			lightmap.red, lightmap.green, lightmap.blue,
			diffuse.red, diffuse.green, diffuse.blue);
		location.z += object->object.bounding_sphere_radius;
		render_debug_string_at_point(&location, lighting_string, global_real_argb_white);

		if (render_debug_object_lighting_refresh && !render_debug_object_lighting)
		{
			render_debug_sphere(true, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius, global_real_argb_white);
		}
	}
}

bool render_model_load(long render_model_index, byte *region_section_indices)
{
	render_model_definition const *render_model = NULL;
	long region_index;
	bool success = true;

	render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	match_assert(THIS_FILE, 1129, render_model);

	for (region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		long section_index = region_section_indices[region_index];

		if (section_index != UNSIGNED_CHAR_MAX)
		{
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

			if (!geometry_cache_block_load(&section->block_info))
			{
				success = false;
			}
		}
	}

	return success;
}

long render_model_allocate_and_fill_skinning_matrices(long render_model_index, byte *region_section_indices, byte level_of_detail, real_matrix4x3 const *node_matrices, long *skinning_matrix_count, long extra_memory_to_allocate_in_bytes)
{
	long memory_size_in_bytes;
	long cpu_memory_designator;

	match_assert(THIS_FILE, 1160, node_matrices && skinning_matrix_count);
	match_assert(THIS_FILE, 1161, extra_memory_to_allocate_in_bytes>=0);

	*skinning_matrix_count = render_model_get_skinning_matrix_count(render_model_index, level_of_detail, region_section_indices);
	memory_size_in_bytes = render_model_get_skinning_size_in_bytes(*skinning_matrix_count) + extra_memory_to_allocate_in_bytes;
	cpu_memory_designator = rasterizer_memory_allocate(_rasterizer_memory_pool_CPU, 1, memory_size_in_bytes);

	if (cpu_memory_designator != NONE)
	{
		render_model_build_skinning(NONE, render_model_index, node_matrices, region_section_indices, level_of_detail, false, *skinning_matrix_count, (s_model_skinning *)rasterizer_memory_get(cpu_memory_designator));
	}

	return cpu_memory_designator;
}

void render_model_compute_region_section_indices(long object_index, long render_model_index, byte level_of_detail, byte *region_section_indices, size_t region_section_indices_count)
{
	char *region_render_permutation_indices = NULL;
	render_model_definition const *render_model = NULL;
	long region_index;

	match_assert(THIS_FILE, 1203, level_of_detail>=0 && level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
	match_assert(THIS_FILE, 1204, region_section_indices);

	render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
	match_assert(THIS_FILE, 1207, render_model);

	if (object_index != NONE)
	{
		long region_count;

		object_get_region_information(object_index, &region_count, NULL, &region_render_permutation_indices, NULL);
		match_assert(THIS_FILE, 1215, region_count==render_model->regions.count);
		region_render_permutation_indices = render_object_get_render_state_last_permutations(object_index);
	}

	match_assert(THIS_FILE, 1219, render_model->regions.count <= region_section_indices_count);

	for (region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);
		long permutation_index = region_render_permutation_indices == NULL ? 0 : region_render_permutation_indices[region_index];

		if (permutation_index != NONE)
		{
			render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, PIN(permutation_index, 0, region->permutations.count - 1), render_model_permutation);
			match_assert(THIS_FILE, 1230, permutation);
			long section_index = permutation->section_indices[level_of_detail];

			match_assert(THIS_FILE, 1233, section_index>=0 && section_index<render_model->sections.count);

			region_section_indices[region_index] = (byte)section_index;
		}
		else
		{
			region_section_indices[region_index] = NONE;
		}
	}
}

void interpolate_pixel32(pixel32 *current, pixel32 *desired, real maximum_speed)
{
	real_rgb_color current_color;
	real_rgb_color desired_color;

	pixel32_to_real_rgb_color(*current, &current_color);
	pixel32_to_real_rgb_color(*desired, &desired_color);
	interpolate_real_rgb_color(&current_color, &desired_color, maximum_speed);
	*current = real_rgb_color_to_pixel32(&current_color);
}

static void interpolate_real_rgb_color(real_rgb_color *current, real_rgb_color *desired, real maximum_speed)
{
	interpolate_scalar(&current->red, desired->red, maximum_speed);
	interpolate_scalar(&current->green, desired->green, maximum_speed);
	interpolate_scalar(&current->blue, desired->blue, maximum_speed);
}

static void interpolate_vector(real_vector3d *current, real_vector3d *desired, real maximum_speed)
{
	real_vector3d cross;
	real_vector3d local_current;
	real_vector3d local_desired;
	real current_magnitude = PIN(magnitude3d(current), 0.0001f, 10.0f);
	real desired_magnitude = PIN(magnitude3d(desired), 0.0001f, 10.0f);
	real dot;

	scale_vector3d(current, 1.0f / current_magnitude, &local_current);
	scale_vector3d(desired, 1.0f / desired_magnitude, &local_desired);
	dot = dot_product3d(&local_current, &local_desired);

	if (fabs(dot) < 1.0f - 0.0001f && current_magnitude > 0.0001f && desired_magnitude > 0.0001f)
	{
		real angle = acos(dot) * maximum_speed;

		match_assert(THIS_FILE, 1301, realcmp(normalize3d(&local_current), 1.f));
		match_assert(THIS_FILE, 1302, realcmp(normalize3d(&local_desired), 1.f));

		cross_product3d(&local_current, &local_desired, &cross);
		normalize3d(&cross);
		rotate_vector_about_axis(&local_current, &cross, sine(angle), cosine(angle));
		interpolate_scalar(&current_magnitude, desired_magnitude, maximum_speed);
		scale_vector3d(&local_current, current_magnitude, current);
	}
	else
	{
		interpolate_scalar(&current->i, desired->i, maximum_speed);
		interpolate_scalar(&current->j, desired->j, maximum_speed);
		interpolate_scalar(&current->k, desired->k, maximum_speed);
	}
}

bool render_object_is_first_person(long object_index)
{
	bool is_first_person = false;

	if (object_index != NONE && render.user_index != NONE && director_get_perspective(render.user_index) == _director_perspective_first_person)
	{
		long test_object = object_get_ultimate_parent(object_index);

		if (object_get_type(test_object) == _object_type_biped)
		{
			unit_datum const *unit = unit_get(test_object);
			long player_index = player_index_from_user_index(render.user_index);

			if (player_index == unit->unit.player_index)
			{
				is_first_person = true;
			}
		}
	}

	return is_first_person;
}

void render_object_invalidate_render_state(long object_index)
{
	long render_state_index = object_get_cached_render_state(object_index);

	if (render_state_index != NONE)
	{
		object_render_state *render_state = object_render_state_get(render_state_index);

		render_state->lighting_valid = false;
	}
}
