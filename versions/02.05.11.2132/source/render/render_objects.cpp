/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "cseries/profile.h"
#include "editor/editor_stubs.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/light_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_models.h"
#include "render/render.h"
#include "render/render_lod.h"
#include "render/render_objects.h"
#include "render/render_visibility.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_objects.cpp"

enum
{
	k_maximum_cached_object_render_states = 512
};

/* ---------- macros */

#define object_render_state_get(index) (DATUM_GET(cached_object_render_states, index, object_render_state))

/* ---------- types */

/* An element of cached_object_render_states. */
struct object_render_state
{
	short identifier;
	word pad;
	long object_index;
	long refresh_frame_index;
	long render_scene_index;
	long render_frame_index;
	render_radiosity radiosity;
	render_radiosity desired_radiosity;
	render_lighting lighting;
	real lod_pixels;
};

struct s_render_object_globals
{
	long first_person_camera_object_index;
	long first_person_model_count;
	render_first_person_model first_person_models[MAXIMUM_NUMBER_OF_FIRST_PERSON_MODELS];

	/* of render_objects_submit_lit_objects */
	light_definition const *light_definition;
	long light_parent_object_index;
	long light_ultimate_parent_object_index;
};

/* ---------- prototypes */

static void render_build_submission_parameter_functions_for_object(long object_index, s_render_submission_parameters *parameters);
static void render_objects_submit_visible_object(long object_index);
static void render_objects_submit_lit_object(long object_index, bool lit, bool shadow, bool shadow_carmack_reverse);
static long object_get_cached_render_state(long object_index, real level_of_detail_pixels);
static void object_render_state_refresh(long cache_index, long object_index, real level_of_detail_pixels, bool dirty);
static void interpolate_pixel32(pixel32 *current, pixel32 *desired, real maximum_speed);
static void interpolate_real_rgb_color(real_rgb_color *current, real_rgb_color *desired, real maximum_speed);
static void interpolate_normal(real_vector3d *current, real_vector3d *desired, real maximum_speed);
static void interpolate_vector(real_vector3d *current, real_vector3d *desired, real maximum_speed);

/* ---------- globals */

static s_render_object_globals render_object_globals;
s_data_array *cached_object_render_states;
bool debug_inactive_objects;
bool debug_objects;

/* ---------- code */

void render_objects_initialize(void)
{
	cached_object_render_states = game_state_data_new("cached object render states", k_maximum_cached_object_render_states, sizeof(object_render_state));
	match_assert(THIS_FILE, 131, cached_object_render_states);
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
		if (director_get_perspective(render.user_index) == _director_perspective_first_person)
		{
			render_object_globals.first_person_camera_object_index = USER_GET_UNIT_INDEX(render.user_index);
			render_object_globals.first_person_model_count = first_person_weapon_build_models(
				render.user_index,
				render_object_globals.first_person_camera_object_index,
				MAXIMUM_NUMBER_OF_FIRST_PERSON_MODELS,
				render_object_globals.first_person_models);
		}
	}
}

void render_objects_rendered_model_storage_reset(void)
{
	c_object_iterator<object_datum> iterator;
	long model_index;

	iterator.begin(_object_mask_all, 0);

	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();

		rendered_model_storage_initialize(&object->object.rendered_model_storage);
	}

	for (model_index = 0; model_index < render_object_globals.first_person_model_count; model_index++)
	{
		render_first_person_model *first_person_model = &render_object_globals.first_person_models[model_index];

		rendered_model_storage_initialize(&first_person_model->rendered_model_storage);
	}
}

static void render_build_submission_parameter_functions_for_object(long object_index, s_render_submission_parameters *parameters)
{
	object_datum const *object = object_get(object_index);
	object_definition const *object_definition = object_definition_get(object->definition_index);

	match_assert(THIS_FILE, 238, parameters);

	parameters->function_value_count = (byte)MIN(object_definition->object.functions.count, k_maximum_rasterizer_model_function_values);

	for (long function_index = 0; function_index < parameters->function_value_count; function_index++)
	{
		object_function_definition const *function = TAG_BLOCK_GET_ELEMENT(&object_definition->object.functions, function_index, object_function_definition);

		parameters->function_names[function_index] = function->usage.m_id;
		parameters->function_values[function_index] = object->object.outgoing_function_values[function_index];
	}

	parameters->change_color_count = (byte)MIN(object_definition->object.change_colors.count, k_maximum_rasterizer_model_change_colors);

	for (long change_color_index = 0; change_color_index < parameters->change_color_count; change_color_index++)
	{
		parameters->change_colors[change_color_index] = real_rgb_color_to_pixel32(&object->object.outgoing_change_colors[change_color_index]);
	}
}

void render_build_submission_parameters_for_object(long object_index, unsigned long flags, s_render_submission_parameters *parameters)
{
	object_datum const *object = object_get(object_index);
	object_definition const *object_definition = object_definition_get(object->definition_index);
	s_model_definition const *model_definition = model_definition_get(object_definition->object.model.index);

	match_assert(THIS_FILE, 279, parameters);

	parameters->object_index = object_index;
	parameters->render_model_index = model_definition->render_model.index;
	parameters->node_matrices = object_get_node_matrices(object_index);
	parameters->region_permutation_indices = object->object.region_states;
	parameters->rendered_model_storage = render_get_rendered_model_storage_from_object(object_index);

	if (TEST_FLAG(flags, _render_submission_parameters_shader_inputs_bit))
	{
		render_build_submission_parameter_functions_for_object(object_index, parameters);
	}
}

void render_build_submission_parameters_for_first_person_model(long first_person_model_index, unsigned long flags, s_render_submission_parameters *parameters)
{
	render_first_person_model const *first_person_model = &render_object_globals.first_person_models[first_person_model_index];

	match_assert(THIS_FILE, 302, parameters);

	parameters->object_index = NONE;
	parameters->render_model_index = first_person_model->render_model_index;
	parameters->node_matrices = first_person_model->node_matrices;
	parameters->region_permutation_indices = NULL;
	parameters->rendered_model_storage = render_get_rendered_model_storage_from_first_person_model(first_person_model_index);

	if (TEST_FLAG(flags, _render_submission_parameters_shader_inputs_bit))
	{
		render_build_submission_parameter_functions_for_object(first_person_model->object_index, parameters);
	}
}

s_rendered_model_storage *render_get_rendered_model_storage_from_object(long object_index)
{
	object_datum *object = object_get(object_index);

	return &object->object.rendered_model_storage;
}

s_rendered_model_storage *render_get_rendered_model_storage_from_first_person_model(long first_person_model_index)
{
	render_first_person_model *first_person_model = &render_object_globals.first_person_models[first_person_model_index];

	return &first_person_model->rendered_model_storage;
}

bool render_object_should_be_visible(long object_index, bool *is_first_person_object)
{
	object_datum const *object = object_get(object_index);
	bool visible = false;
	bool first_person = false;

	if (TEST_FLAG(object->object.flags, _object_hidden_bit))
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

bool render_object_should_be_lit(long object_index, light_definition const *light_definition, long parent_object_index, long ultimate_parent_object_index, bool *is_first_person_object)
{
	bool should_be_lit = false;

	match_assert(THIS_FILE, 370, light_definition);

	if (render_object_should_be_visible(object_index, is_first_person_object))
	{
		if (object_index == parent_object_index && TEST_FLAG(light_definition->flags, _light_ignore_parent_object_bit))
		{
		}
		else if (object_index == ultimate_parent_object_index && TEST_FLAG(light_definition->flags, _light_ignore_all_parents_bit))
		{
		}
		else
		{
			should_be_lit = true;
		}
	}

	return should_be_lit;
}

bool render_object_should_cast_shadow(long object_index, light_definition const *light_definition, long parent_object_index, long ultimate_parent_object_index)
{
	object_datum const *object = object_get(object_index);
	bool is_shadow_casting = false;

	match_assert(THIS_FILE, 400, light_definition);

	if (TEST_FLAG(object->object.flags, _object_hidden_bit))
	{
	}
	else if (!editor_should_render_object(object_index))
	{
	}
	else if (object_index == parent_object_index
		&& (TEST_FLAG(light_definition->flags, _light_ignore_parent_object_bit) || TEST_FLAG(light_definition->flags, _light_dont_shadow_parent_bit)))
	{
	}
	else if (object_index == ultimate_parent_object_index && TEST_FLAG(light_definition->flags, _light_ignore_all_parents_bit))
	{
	}
	else
	{
		is_shadow_casting = true;
	}

	return is_shadow_casting;
}

void render_objects_submit_visible_objects(long depth_range)
{
	render_lod_visible_models_begin();
	render_visible_objects_iterate(render_objects_submit_visible_object);
	render_lod_visible_models_end();
}

static void render_objects_submit_visible_object(long object_index)
{
	while (object_index != NONE)
	{
		object_datum const *object = object_get(object_index);
		bool first_person;

		if (render_object_should_be_visible(object_index, &first_person))
		{
			if (first_person)
			{
				long model_index;

				for (model_index = 0; model_index < render_object_globals.first_person_model_count; model_index++)
				{
					render_lod_submit_model(render_build_submission_parameters_for_first_person_model, model_index, 0);
				}
			}
			else
			{
				object_definition const *object_definition = object_definition_get(object->definition_index);

				if (object_definition->object.model.index != NONE)
				{
					s_model_definition const *model_definition = model_definition_get(object_definition->object.model.index);

					if (model_definition->render_model.index != NONE)
					{
						render_lod_submit_model(render_build_submission_parameters_for_object, object_index, 0);
					}
				}

				render_objects_submit_visible_object(object->object.first_child_object_index);
			}
		}

		object_index = object->object.next_object_index;
	}
}

void render_objects_submit_lit_objects(light_definition const *light_definition, long parent_object_index, long ultimate_parent_object_index)
{
	static profile_section render_objects_submit_lit_objects_section = { "render_objects_submit_lit_objects", NONE, true };

	profile_enter(render_objects_submit_lit_objects_section);

	render_object_globals.light_definition = light_definition;
	render_object_globals.light_parent_object_index = parent_object_index;
	render_object_globals.light_ultimate_parent_object_index = ultimate_parent_object_index;

	render_lod_lit_models_begin();
	render_lit_objects_iterate(render_objects_submit_lit_object);
	render_lod_lit_models_end();

	profile_exit(render_objects_submit_lit_objects_section);
}

static void render_objects_submit_lit_object(long object_index, bool lit, bool shadow, bool shadow_carmack_reverse)
{
	while (object_index != NONE)
	{
		object_datum const *object = object_get(object_index);
		bool first_person = object_index == render_object_globals.first_person_camera_object_index;
		bool is_lit = lit && render_object_should_be_lit(
			object_index,
			render_object_globals.light_definition,
			render_object_globals.light_parent_object_index,
			render_object_globals.light_ultimate_parent_object_index,
			&first_person);
		bool is_shadow_casting = shadow && render_object_should_cast_shadow(
			object_index,
			render_object_globals.light_definition,
			render_object_globals.light_parent_object_index,
			render_object_globals.light_ultimate_parent_object_index);

		if (first_person && is_lit)
		{
			long model_index;

			for (model_index = 0; model_index < render_object_globals.first_person_model_count; model_index++)
			{
				render_first_person_model const *first_person_model = &render_object_globals.first_person_models[model_index];
				unsigned long flags = 0;

				if (!render_model_check_shadow_manifold(first_person_model->render_model_index, NULL))
				{
					SET_FLAG(flags, _render_lod_model_no_shadow_bit, true);
				}

				SET_FLAG(flags, _render_lod_model_no_shadow_bit, true);
				render_lod_submit_model(render_build_submission_parameters_for_first_person_model, model_index, flags);
			}

			is_lit = false;
		}

		if (is_lit || is_shadow_casting)
		{
			object_definition const *object_definition = object_definition_get(object->definition_index);

			if (object_definition->object.model.index != NONE)
			{
				s_model_definition const *model_definition = model_definition_get(object_definition->object.model.index);
				unsigned long flags = 0;

				if (is_shadow_casting && render_model_check_shadow_manifold(model_definition->render_model.index, object->object.region_states))
				{
					SET_FLAG(flags, _render_lod_model_shadow_carmack_reverse_bit, shadow_carmack_reverse);
					SET_FLAG(flags, _render_lod_model_shadow_only_bit, !is_lit);
				}
				else
				{
					SET_FLAG(flags, _render_lod_model_no_shadow_bit, true);
				}

				if (model_definition->render_model.index != NONE)
				{
					render_lod_submit_model(render_build_submission_parameters_for_object, object_index, flags);
				}
			}

			render_objects_submit_lit_object(object->object.first_child_object_index, is_lit, is_shadow_casting, shadow_carmack_reverse);
		}

		object_index = object->object.next_object_index;
	}
}

void render_debug_objects(void)
{
	if (debug_objects)
	{
		render_visible_objects_iterate(object_type_render_debug);
	}
}

render_lighting *object_get_cached_render_lighting(long object_index, real level_of_detail_pixels)
{
	static render_lighting lighting_storage;
	render_lighting *lighting;
	long render_state_index;

	match_assert(THIS_FILE, 722, object_index!=NONE);

	render_state_index = object_get_cached_render_state(object_index, level_of_detail_pixels);

	if (render_state_index != NONE)
	{
		lighting = &object_render_state_get(render_state_index)->lighting;
	}
	else
	{
		object_datum const *object = object_get(object_index);
		unsigned long flags = 0;
		render_radiosity radiosity;

		if (TEST_FLAG(object->object.flags, _object_static_lighting_raycast_sideways_bit))
		{
			SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
		}

		if (TEST_FLAG(object_definition_get(object->definition_index)->object.flags, _object_artificially_bright_bit))
		{
			SET_FLAG(flags, _distant_lighting_artificially_bright_bit, true);
		}

		lights_prepare_for_object_static(object_index, &radiosity);
		build_distant_lights(flags, &radiosity, &lighting_storage);
		lights_prepare_for_object_dynamic(object_index, &lighting_storage);
		lighting = &lighting_storage;
	}

	return lighting;
}

static long object_get_cached_render_state(long object_index, real level_of_detail_pixels)
{
	long cache_index = NONE;
	object_datum *object = object_get(object_index);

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
			real best_entry_score = REAL_MIN;

			for (long starting_datum_index = data_next_index(cached_object_render_states, NONE);
				starting_datum_index != NONE;
				starting_datum_index = data_next_index(cached_object_render_states, starting_datum_index))
			{
				object_render_state const *state = object_render_state_get(starting_datum_index);
				real score = (real)(render_globals.scene_index - state->render_scene_index);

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
			object_render_state_refresh(cache_index, object_index, level_of_detail_pixels, true);
			object->object.cached_render_state_index = cache_index;
		}
	}
	else
	{
		object_render_state_refresh(cache_index, object_index, level_of_detail_pixels, false);
	}

	return cache_index;
}

static void object_render_state_refresh(long cache_index, long object_index, real level_of_detail_pixels, bool dirty)
{
	object_render_state *state = object_render_state_get(cache_index);
	long scenes_since_render = render_globals.scene_index - state->render_scene_index;
	long frames_since_render = render_globals.frame_index - state->render_frame_index;
	long frames_since_refresh = render_globals.frame_index - state->refresh_frame_index;
	bool refresh = false;

	if (frames_since_refresh < 0 || scenes_since_render < 0)
	{
		frames_since_refresh = 1;
		scenes_since_render = 1;
	}

	if (TEST_FLAG(object_get(object_index)->object.flags, _object_static_lighting_recompute_bit))
	{
		if (level_of_detail_pixels > 400.0f)
		{
			refresh = frames_since_refresh > 0;
		}
		else if (level_of_detail_pixels > 100.0f)
		{
			refresh = frames_since_refresh > 3;
		}
		else
		{
			refresh = frames_since_refresh > 10;
		}
	}

	if (refresh && frames_since_render > 1 && TEST_FLAG(object_get(object_index)->object.flags, _object_static_lighting_recompute_bit))
	{
		dirty = true;
	}

	if (dirty || refresh)
	{
		state->object_index = object_index;
		state->lod_pixels = level_of_detail_pixels;

		if (lights_prepare_for_object_static(object_index, &state->desired_radiosity))
		{
			state->refresh_frame_index = render_globals.frame_index;
		}
	}

	if (dirty || scenes_since_render > 0)
	{
		lights_prepare_for_object_dynamic(object_index, &state->lighting);
	}

	if (dirty || refresh)
	{
		if (!dirty && object_light_interpolate)
		{
			render_radiosity *current = &state->radiosity;
			render_radiosity *desired = &state->desired_radiosity;
			real_vector3d translational_velocity;

			object_get_velocities(object_index, &translational_velocity, NULL);

			if (translational_velocity.i != 0.0f
				|| translational_velocity.j != 0.0f
				|| translational_velocity.k != 0.0f
				|| object_try_and_get_and_verify_type(object_index, _object_mask_machine))
			{
				real const maximum_speed = 0.03f;

				interpolate_vector(&current->incident_radiosity_vector, &desired->incident_radiosity_vector, maximum_speed);
				interpolate_normal(&current->normal, &desired->normal, maximum_speed);
				interpolate_pixel32(&current->lightmap_color, &desired->lightmap_color, maximum_speed);
				interpolate_pixel32(&current->diffuse_color, &desired->diffuse_color, maximum_speed);
				interpolate_pixel32(&current->ambient_color, &desired->ambient_color, maximum_speed);
			}
		}
		else
		{
			state->radiosity = state->desired_radiosity;
		}

		{
			unsigned long flags = 0;

			if (state->object_index != NONE)
			{
				object_datum const *object = object_get(state->object_index);

				if (TEST_FLAG(object->object.flags, _object_static_lighting_raycast_sideways_bit))
				{
					SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
				}

				if (TEST_FLAG(object_definition_get(object->definition_index)->object.flags, _object_artificially_bright_bit))
				{
					SET_FLAG(flags, _distant_lighting_artificially_bright_bit, true);
				}
			}

			build_distant_lights(flags, &state->radiosity, &state->lighting);
		}
	}

	state->render_scene_index = render_globals.scene_index;
	state->render_frame_index = render_globals.frame_index;
}

static void interpolate_pixel32(pixel32 *current, pixel32 *desired, real maximum_speed)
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

static void interpolate_normal(real_vector3d *current, real_vector3d *desired, real maximum_speed)
{
	interpolate_vector(current, desired, maximum_speed);
	normalize3d(current);
}

static void interpolate_vector(real_vector3d *current, real_vector3d *desired, real maximum_speed)
{
	interpolate_scalar(&current->i, desired->i, maximum_speed);
	interpolate_scalar(&current->j, desired->j, maximum_speed);
	interpolate_scalar(&current->k, desired->k, maximum_speed);
}
