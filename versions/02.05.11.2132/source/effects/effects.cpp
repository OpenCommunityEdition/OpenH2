/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "effects/decals.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "effects/particle.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "effects/particle_systems.h"
#include "effects/particles.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "saved_games/game_state.h"
#include "sound/game_sound.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\effects.cpp"

enum
{
	MAXIMUM_EFFECTS_PER_MAP = 256,
	MAXIMUM_EFFECT_LOCATIONS_PER_MAP = 512,
	MAXIMUM_EFFECT_OBJECT_MARKERS = 16,
	MAXIMUM_EFFECT_EVENTS_PER_UPDATE = 8,
	MAXIMUM_SPLIT_SCREEN_PARTICLE_COUNT = 6
};

enum
{
	_effect_in_duration_bit = 0,
	_effect_loop_bit,
	_effect_stopping_bit,
	_effect_stopped_bit,
	_effect_invisible_bit,
	_effect_delete_on_stop_bit,
	_effect_nonviolent_bit,
	_effect_deleted_bit,
	_effect_potentially_first_person_bit,
	NUMBER_OF_EFFECT_FLAGS
};

enum
{
	_effect_location_first_person_bit = 15
};

/* ---------- macros */

#define effect_get(index) ((effect_datum *)datum_get(effect_data, (index)))
#define effect_try_and_get(index) ((effect_datum *)datum_try_and_get(effect_data, (index)))
#define effect_location_get(index) ((effect_location_datum *)datum_get(effect_location_data, (index)))

/* ---------- types */

struct effect_location_datum
{
	short identifier;
	short node_designator;
	long next_instance_location_index;
	real_matrix4x3 matrix;
};

struct effect_datum
{
	short identifier;
	word flags;
	long definition_index;
	short scale_a_function_index;
	short scale_b_function_index;
	short change_color_index;
	location location;
	real_rgb_color color;
	real_vector3d velocity;
	effect_vector_field impulse_field;
	long object_index;
	long owner_object_index;
	long first_person_user_index;
	short event_index;
	short last_event_index;
	real event_time;
	real event_duration;
	real last_event_fraction;
	real scale_a;
	real scale_b;
	long location_datum_indices[MAXIMUM_EFFECT_LOCATIONS];
	byte particles_counts[MAXIMUM_EFFECT_PARTICLES_PER_EVENT];
	long first_particle_system_index;
	long last_particle_system_index;
	long particle_system_count;
};

struct effect_marker_list
{
	short node_index;
	real_matrix4x3 const *node_matrix;
	short count;
	string_id const *names;
	real_point3d const *points;
	real_vector3d const *forwards;
};

typedef short (*t_get_markers_by_string_id)(long object_index, string_id name, object_marker *markers, short maximum_marker_count);

/* ---------- prototypes */

static bool effects_object_is_corpse(long object_index);
static void effect_destroy(long effect_index);
static real effect_scale(effect_datum const *effect, real value, unsigned long a_scale_flags, unsigned long b_scale_flags, short bit_index);
static unsigned long *effect_get_random_seed(long effect_definition_index);
static real effect_real_random_range(unsigned long *seed, effect_datum const *effect, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags, short first_bit_index);
static void effect_random_translational_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d const *forward, real_vector3d *direction, real_vector3d *velocity, real lower_bound, real upper_bound, real cone_angle, unsigned long a_scale_flags, unsigned long b_scale_flags);
static void effect_random_angular_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d *result, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags);
static bool effect_allowed_by_environment(short environment, location const *location, real_point3d const *world_point);
static bool effect_part_allowed_by_disposition(bool effect_is_nonviolent, short part_disposition);
static long effect_allocate(long definition_index, long owner_object_index, bool can_be_deterministic);
static void impulse_effect_initialize(effect_datum *effect, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field);
static void effect_set_event(long effect_index, short event_index);
static void effect_build_locations(effect_datum *effect, t_get_markers_by_string_id get_markers_by_string_id);
static long effect_build_location(effect_datum *effect, object_marker const *marker, short location_index, bool first_person_weapon);
static short effect_marker_list_get_markers_by_string_id(long object_index, string_id name, object_marker *results, short maximum_count);
static void effect_marker_list_get_marker(object_marker *result, effect_marker_list const *marker_list, short effect_marker_index);
static void effect_update(long effect_index, real dt);
static void effect_generate_particles(effect_datum *effect);
static void effect_generate_parts(effect_datum *effect);
static void effect_generate_part(effect_datum const *effect, effect_part_definition const *part_definition, effect_location_datum *location, bool unattached, real_point3d const *world_point, real_vector3d const *world_forward, real_vector3d const *world_up, real scale);
static void effect_generate_particle_systems(long effect_index);
static void effect_disable_particle_systems(effect_datum *effect);
static effect_location_datum *effect_location_get_next_instance(effect_datum const *effect, long *location_datum_index, short camera_mode);
static real_matrix4x3 *effect_get_node_matrix(effect_datum *effect, short node_designator);
static real effect_evaluate_function_integral(short function, real fraction);

/* ---------- globals */

bool effects_corpse_nonviolent = true;
bool debug_effects_nonviolent = false;

s_data_array *effect_data;
s_data_array *effect_location_data;

static effect_marker_list const *global_effect_marker_list;

/* ---------- code */

void effects_initialize(void)
{
	effect_data = game_state_data_new("effect", MAXIMUM_EFFECTS_PER_MAP, sizeof(effect_datum));
	effect_location_data = game_state_data_new("effect location", MAXIMUM_EFFECT_LOCATIONS_PER_MAP, sizeof(effect_location_datum));

	if (effect_data && effect_location_data)
	{
	}
	else
	{
		error(_error_immediate, "couldn't allocate effect globals");
	}

	c_particle_system::initialize_for_game();
}

void effects_dispose(void)
{
	c_particle_system::dispose_from_game();

	if (effect_data)
	{
		effect_data = NULL;
	}

	if (effect_location_data)
	{
		effect_location_data = NULL;
	}
}

void effects_initialize_for_new_map(void)
{
	data_make_valid(effect_data);
	data_make_valid(effect_location_data);

	c_particle_system::initialize_for_map();
}

void effects_dispose_from_old_map(void)
{
	c_particle_system::dispose_from_map();

	data_make_invalid(effect_data);
	data_make_invalid(effect_location_data);
}

void effects_initialize_for_new_structure_bsp(void)
{
	long effect_index;

	for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_datum *effect = effect_get(effect_index);

		if (effect->object_index == NONE)
		{
			long location_datum_index = effect->location_datum_indices[0];
			effect_location_datum const *location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent);

			if (location)
			{
				scenario_location_from_point(&effect->location, &location->matrix.position);
			}
			else
			{
				effect_delete(effect_index);
			}
		}
	}
}

void effects_dispose_from_old_structure_bsp(void)
{
}

long effect_new_looping(long definition_index, long object_index, short scale_a_function_index, short scale_b_function_index, short change_color_index)
{
	long effect_index;

	match_assert(THIS_FILE, 317, object_index!=NONE);
	effect_index = effect_allocate(definition_index, object_index, true);

	if (effect_index != NONE)
	{
		effect_datum *effect = effect_get(effect_index);

		long first_person_user_index = first_person_weapon_get_user_index(object_index);

		effect->object_index = object_index;

		if (first_person_user_index != NONE && first_person_weapon_is_visible(first_person_user_index))
		{
			effect->first_person_user_index = first_person_user_index;
		}

		SET_FLAG(effect->flags, _effect_potentially_first_person_bit, true);
		effect->scale_a_function_index = scale_a_function_index;
		effect->scale_b_function_index = scale_b_function_index;
		effect->change_color_index = change_color_index;
		effect->impulse_field.translational = NULL;
		effect->impulse_field.angular = NULL;

		if (effect->change_color_index == NONE)
		{
			effect->color = *global_real_rgb_white;
		}

		SET_FLAG(effect->flags, _effect_loop_bit, true);
		csmemset(effect->location_datum_indices, NONE, sizeof(effect->location_datum_indices));
		effect_build_locations(effect, object_get_markers_by_string_id);

		if (effect->first_person_user_index != NONE)
		{
			effect_build_locations(effect, first_person_weapon_get_markers_by_string_id);
		}

		effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

long effect_new_from_object(long definition_index, long owner_object_index, long object_index, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field)
{
	long effect_index;

	match_assert(THIS_FILE, 382, object_index!=NONE);
	match_vassert(THIS_FILE, 383, scale_a>=0.0f && scale_a<=1.0f, csprintf(temporary, "scale_a %f not in [0,1]", scale_a));
	match_vassert(THIS_FILE, 384, scale_b>=0.0f && scale_b<=1.0f, csprintf(temporary, "scale_b %f not in [0,1]", scale_b));
	effect_index = effect_allocate(definition_index, owner_object_index, true);

	if (effect_index != NONE)
	{
		effect_datum *effect = effect_get(effect_index);
		long first_person_user_index = first_person_weapon_get_user_index(object_index);

		impulse_effect_initialize(effect, scale_a, scale_b, color, impulse_field);
		effect->object_index = object_index;

		if (first_person_user_index != NONE && first_person_weapon_is_visible(first_person_user_index))
		{
			effect->first_person_user_index = first_person_user_index;
		}

		SET_FLAG(effect->flags, _effect_potentially_first_person_bit, true);

		if (effects_corpse_nonviolent && effects_object_is_corpse(effect->object_index))
		{
			SET_FLAG(effect->flags, _effect_nonviolent_bit, true);
		}

		if (debug_effects_nonviolent)
		{
			object_datum const *object = object_try_and_get(object_index);

			error(_error_silent, "created %sviolent %s on %s", TEST_FLAG(effect->flags, _effect_nonviolent_bit) ? "non" : "", tag_name_strip_path(tag_get_name(definition_index)), !object ? "<none>" : tag_name_strip_path(tag_get_name(object->definition_index)));
		}

		csmemset(effect->location_datum_indices, NONE, sizeof(effect->location_datum_indices));
		effect_build_locations(effect, object_get_markers_by_string_id);

		if (effect->first_person_user_index != NONE)
		{
			effect_build_locations(effect, first_person_weapon_get_markers_by_string_id);
		}

		effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

static bool effects_object_is_corpse(long object_index)
{
	bool corpse = false;
	biped_datum const *biped = biped_try_and_get(object_index);

	if (biped && TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
	{
		corpse = biped->unit.time_of_death != NONE && biped->unit.time_of_death + TICKS_PER_SECOND < game_time_get();
	}

	return corpse;
}

long effect_new_attached_from_markers(long definition_index, long owner_object_index, long object_index, short node_index, short marker_count, string_id const *marker_names, real_point3d const *marker_points, real_vector3d const *marker_forwards, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field)
{
	long effect_index;

	match_assert(THIS_FILE, 458, object_index!=NONE);
	match_assert(THIS_FILE, 460, marker_count>0);
	match_assert(THIS_FILE, 462, marker_points);
	match_assert(THIS_FILE, 463, marker_forwards);
	match_vassert(THIS_FILE, 464, scale_a>=0.0f && scale_a<=1.0f, csprintf(temporary, "scale_a %f not in [0,1]", scale_a));
	match_vassert(THIS_FILE, 465, scale_b>=0.0f && scale_b<=1.0f, csprintf(temporary, "scale_b %f not in [0,1]", scale_b));
	effect_index = effect_allocate(definition_index, owner_object_index, true);

	if (effect_index != NONE)
	{
		effect_marker_list marker_list;
		effect_datum *effect = effect_get(effect_index);

		impulse_effect_initialize(effect, scale_a, scale_b, color, impulse_field);
		effect->object_index = object_index;

		if (effects_corpse_nonviolent && effects_object_is_corpse(effect->object_index))
		{
			SET_FLAG(effect->flags, _effect_nonviolent_bit, true);
		}

		if (debug_effects_nonviolent)
		{
			object_datum const *object = object_try_and_get(object_index);

			error(_error_silent, "created %sviolent %s on %s", TEST_FLAG(effect->flags, _effect_nonviolent_bit) ? "non" : "", tag_name_strip_path(tag_get_name(definition_index)), !object ? "<none>" : tag_name_strip_path(tag_get_name(object->definition_index)));
		}

		marker_list.count = marker_count;
		marker_list.names = marker_names;
		marker_list.points = marker_points;
		marker_list.forwards = marker_forwards;
		marker_list.node_index = node_index == NONE ? 0 : node_index;
		marker_list.node_matrix = object_get_node_matrix(object_index, marker_list.node_index);
		global_effect_marker_list = &marker_list;
		csmemset(effect->location_datum_indices, NONE, sizeof(effect->location_datum_indices));
		effect_build_locations(effect, effect_marker_list_get_markers_by_string_id);
		effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

long effect_new_unattached_from_markers(long definition_index, long owner_object_index, real_vector3d const *translational_velocity, short marker_count, string_id const *marker_names, real_point3d const *marker_points, real_vector3d const *marker_forwards, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field, bool deterministic)
{
	long effect_index;

	match_assert(THIS_FILE, 533, !translational_velocity || valid_real_vector3d(translational_velocity));
	match_assert(THIS_FILE, 534, marker_count>0);
	match_assert(THIS_FILE, 536, marker_points);
	match_assert(THIS_FILE, 537, marker_forwards);
	match_vassert(THIS_FILE, 538, scale_a>=0.0f && scale_a<=1.0f, csprintf(temporary, "scale_a %f not in [0,1]", scale_a));
	match_vassert(THIS_FILE, 539, scale_b>=0.0f && scale_b<=1.0f, csprintf(temporary, "scale_b %f not in [0,1]", scale_b));
	effect_index = effect_allocate(definition_index, owner_object_index, deterministic);

	if (effect_index != NONE)
	{
		effect_marker_list marker_list;
		effect_datum *effect = effect_get(effect_index);

		impulse_effect_initialize(effect, scale_a, scale_b, color, impulse_field);
		marker_list.count = marker_count;
		marker_list.names = marker_names;
		marker_list.points = marker_points;
		marker_list.forwards = marker_forwards;
		marker_list.node_index = NONE;
		marker_list.node_matrix = NULL;
		scenario_location_from_point(&effect->location, marker_points);
		effect->velocity = translational_velocity ? *translational_velocity : *global_zero_vector3d;
		global_effect_marker_list = &marker_list;
		csmemset(effect->location_datum_indices, NONE, sizeof(effect->location_datum_indices));
		effect_build_locations(effect, effect_marker_list_get_markers_by_string_id);
		effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

void effects_update(real dt)
{
	static profile_section profile_section_effects_update = { "effects_update", NONE, true };

	long effect_index;

	csmemset(&c_particle::g_particle_information, 0, sizeof(c_particle::g_particle_information));
	profile_enter(profile_section_effects_update);

	for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_update(effect_index, dt);
	}

	profile_exit(profile_section_effects_update);
}

void effect_stop(long effect_index, bool and_delete)
{
	effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		effect_definition const *definition = effect_definition_get(effect->definition_index);

		if (TEST_FLAG(effect->flags, _effect_loop_bit))
		{
			SET_FLAG(effect->flags, _effect_delete_on_stop_bit, and_delete);

			if (definition->loop_stop_index >= 0 && definition->loop_stop_index + 1 < definition->events.count)
			{
				effect_set_event(effect_index, definition->loop_stop_index + 1);
				SET_FLAG(effect->flags, _effect_stopping_bit, true);
			}
			else
			{
				SET_FLAG(effect->flags, _effect_stopped_bit, true);
			}
		}
		else
		{
			effect_delete(effect_index);
		}
	}
}

bool effect_delete(long effect_index)
{
	effect_datum *effect = effect_try_and_get(effect_index);
	bool result = true;

	if (effect)
	{
		if (effect->first_particle_system_index == NONE)
		{
			effect_destroy(effect_index);
		}
		else
		{
			long particle_system_index = effect->last_particle_system_index;

			while (particle_system_index != NONE)
			{
				c_particle_system *particle_system = c_particle_system::get(particle_system_index);
				long previous_particle_system_index = particle_system->get_previous_sibling();

				if (particle_system->get_looping())
				{
					particle_system->disable();
				}

				particle_system_index = previous_particle_system_index;
			}

			SET_FLAG(effect->flags, _effect_deleted_bit, true);
			SET_FLAG(effect->flags, _effect_stopped_bit, true);
			result = false;
		}
	}

	return result;
}

static void effect_destroy(long effect_index)
{
	effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		effect_definition const *definition = effect_definition_get(effect->definition_index);

		for (short location_index = 0; location_index < definition->locations.count; location_index++)
		{
			long location_datum_index = effect->location_datum_indices[location_index];

			while (location_datum_index != NONE)
			{
				effect_location_datum *location = effect_location_get(location_datum_index);
				long next_instance_location_index = location->next_instance_location_index;

				datum_delete(effect_location_data, location_datum_index);
				location_datum_index = next_instance_location_index;
			}
		}

		{
			long particle_system_index = effect->last_particle_system_index;

			while (particle_system_index != NONE)
			{
				c_particle_system *particle_system = c_particle_system::get(particle_system_index);
				long previous_particle_system_index = particle_system->get_previous_sibling();

				c_particle_system::destroy(particle_system_index);
				particle_system_index = previous_particle_system_index;
			}
		}

		datum_delete(effect_data, effect_index);
	}
}

void effects_notify_first_person(long user_index, long object_index, bool first_person)
{
	match_assert(THIS_FILE, 716, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 717, object_index==first_person_weapon_get_weapon_index(user_index));

	for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_datum *effect = effect_get(effect_index);

		if (first_person)
		{
			if (effect->object_index == object_index && TEST_FLAG(effect->flags, _effect_potentially_first_person_bit))
			{
				match_assert(THIS_FILE, 729, effect->first_person_user_index==NONE);
				effect->first_person_user_index = user_index;
				effect_build_locations(effect, first_person_weapon_get_markers_by_string_id);
			}
		}
		else if (effect->first_person_user_index == user_index)
		{
			effect_definition const *definition = effect_definition_get(effect->definition_index);

			match_assert(THIS_FILE, 744, effect->object_index==object_index);

			for (short location_index = 0; location_index < definition->locations.count; location_index++)
			{
				long *location_datum_index = &effect->location_datum_indices[location_index];

				while (*location_datum_index != NONE)
				{
					effect_location_datum *location = effect_location_get(*location_datum_index);

					if (location->node_designator != NONE && TEST_FLAG(location->node_designator, _effect_location_first_person_bit))
					{
						long next_instance_location_index = location->next_instance_location_index;

						datum_delete(effect_location_data, *location_datum_index);
						*location_datum_index = next_instance_location_index;
					}
					else
					{
						location_datum_index = &location->next_instance_location_index;
					}
				}
			}

			effect->first_person_user_index = NONE;
			match_assert(THIS_FILE, 772, TEST_FLAG(effect->flags, _effect_potentially_first_person_bit));
		}
	}
}

void effects_information_get(effects_information *information)
{
	long effect_index;

	information->effect_count = effect_data->actual_count;
	information->location_count = effect_location_data->actual_count;
	information->active_effect_count = 0;

	for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_datum const *effect = effect_get(effect_index);

		if (!TEST_FLAG(effect->flags, _effect_stopped_bit) && !TEST_FLAG(effect->flags, _effect_invisible_bit))
		{
			information->active_effect_count++;
		}
	}
}

bool dangerous_effects_near_player(void)
{
	long effect_index;

	for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_datum *effect = effect_get(effect_index);
		effect_definition const *definition = effect_definition_get(effect->definition_index);

		if (!TEST_FLAG(effect->flags, _effect_stopped_bit) && definition->runtime_danger_radius != 0.0f)
		{
			c_data_iterator<player_datum> player_iterator;

			player_iterator.begin(player_data);

			while (player_iterator.next())
			{
				player_datum const *player = player_iterator.get_datum();

				if (player->unit_index != NONE)
				{
					effect_location_datum const *location;
					object_datum const *unit = object_get(player->unit_index);
					long location_datum_index = effect->location_datum_indices[0];

					while (location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent))
					{
						real_point3d world_point;

						if (location->node_designator != NONE)
						{
							real_matrix4x3 const *node_matrix = effect_get_node_matrix(effect, location->node_designator);

							matrix4x3_transform_point(node_matrix, &location->matrix.position, &world_point);
						}
						else
						{
							world_point = location->matrix.position;
						}

						if (point_in_sphere(&unit->object.bounding_sphere_center, &world_point, (unit->object.bounding_sphere_radius) + definition->runtime_danger_radius))
						{
							return true;
						}
					}
				}
			}
		}
	}

	return false;
}

static real effect_scale(effect_datum const *effect, real value, unsigned long a_scale_flags, unsigned long b_scale_flags, short bit_index)
{
	real scale = value;

	if (TEST_FLAG(a_scale_flags, bit_index))
	{
		scale *= effect->scale_a;
	}

	if (TEST_FLAG(b_scale_flags, bit_index))
	{
		scale *= effect->scale_b;
	}

	return scale;
}

static unsigned long *effect_get_random_seed(long effect_definition_index)
{
	if (TEST_FLAG(effect_definition_get(effect_definition_index)->flags, _effect_must_be_deterministic_bit))
	{
		return get_global_random_seed_address();
	}
	else
	{
		return get_global_local_random_seed_address();
	}
}

static real effect_real_random_range(unsigned long *seed, effect_datum const *effect, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags, short first_bit_index)
{
	real scaled_lower_bound = effect_scale(effect, lower_bound, a_scale_flags, b_scale_flags, first_bit_index);
	real scaled_range = effect_scale(effect, upper_bound - lower_bound, a_scale_flags, b_scale_flags, first_bit_index + 1);

	return _real_random_range(seed, THIS_FILE, 909, 0.0f, scaled_range) + scaled_lower_bound;
}

static void effect_random_translational_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d const *forward, real_vector3d *direction, real_vector3d *velocity, real lower_bound, real upper_bound, real cone_angle, unsigned long a_scale_flags, unsigned long b_scale_flags)
{
	real speed = effect_real_random_range(seed, effect, lower_bound, upper_bound, a_scale_flags, b_scale_flags, _effect_velocity_bit);

	cone_angle = effect_scale(effect, cone_angle, a_scale_flags, b_scale_flags, _effect_velocity_cone_bit) * _real_random(seed, THIS_FILE, 926);
	*direction = *forward;

	if (cone_angle != 0.0f)
	{
		real_vector3d random_axis;

		rotate_vector_about_axis(direction, _random_direction3d(seed, THIS_FILE, 935, &random_axis), sine(cone_angle), cosine(cone_angle));
	}

	velocity->i = speed * direction->i;
	velocity->j = speed * direction->j;
	velocity->k = speed * direction->k;
}

static void effect_random_angular_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d *result, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags)
{
	real magnitude = effect_real_random_range(seed, effect, lower_bound, upper_bound, a_scale_flags, b_scale_flags, _effect_angular_velocity_bit);

	if (magnitude != 0.0f)
	{
		_random_direction3d(seed, THIS_FILE, 958, result);
		result->i = magnitude * result->i;
		result->j = magnitude * result->j;
		result->k = magnitude * result->k;
	}
	else
	{
		*result = *global_zero_vector3d;
	}
}

static bool effect_allowed_by_environment(short environment, location const *location, real_point3d const *world_point)
{
	bool allowed;

	switch (environment)
	{
	case _effect_environment_anywhere:
		allowed = true;
		break;
	case _effect_environment_air:
		allowed = !scenario_location_underwater(location, world_point, NULL);
		break;
	case _effect_environment_water:
		allowed = scenario_location_underwater(location, world_point, NULL);
		break;
	case _effect_environment_vacuum:
		allowed = false;
		break;
	default:
		match_halt(THIS_FILE, 993);
		break;
	}

	return allowed;
}

static bool effect_part_allowed_by_disposition(bool effect_is_nonviolent, short part_disposition)
{
	if (effect_is_nonviolent)
	{
		return part_disposition != _effect_disposition_violent;
	}
	else
	{
		return part_disposition != _effect_disposition_nonviolent;
	}
}

static long effect_allocate(long definition_index, long owner_object_index, bool can_be_deterministic)
{
	long effect_index = NONE;

	if (definition_index != NONE)
	{
		effect_definition const *definition = effect_definition_get(definition_index);

		if (can_be_deterministic || !TEST_FLAG(definition->flags, _effect_must_be_deterministic_bit))
		{
			if (definition->events.count > 0)
			{
				effect_index = datum_new(effect_data);

				if (effect_index == NONE && TEST_FLAG(definition->flags, _effect_must_be_deterministic_bit))
				{
					for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
					{
						if (!TEST_FLAG(effect_definition_get(effect_get(effect_index)->definition_index)->flags, _effect_must_be_deterministic_bit))
						{
							datum_delete(effect_data, effect_index);
							effect_index = datum_new(effect_data);
							match_assert(THIS_FILE, 1046, effect_index!=NONE);
							break;
						}
					}
				}

				if (effect_index != NONE)
				{
					effect_datum *effect = effect_get(effect_index);

					effect->definition_index = definition_index;
					effect->owner_object_index = owner_object_index;
					effect->object_index = NONE;
					effect->first_person_user_index = NONE;
					effect->flags = 0;
					effect->first_particle_system_index = NONE;
					effect->last_particle_system_index = NONE;
					effect->last_event_index = NONE;
					effect_set_event(effect_index, 0);
				}
			}
		}
		else
		{
			error(_error_silent, "cannot create objects, lights, or damage from an effect created by particles.");
		}
	}

	return effect_index;
}

static void impulse_effect_initialize(effect_datum *effect, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field)
{
	real_rgb_color const *effect_color;

	effect->scale_a = scale_a;
	effect->scale_b = scale_b;
	effect_color = color ? color : global_real_rgb_white;
	effect->color = *effect_color;
	match_assert_valid_real_rgb_color(THIS_FILE, 1089, &effect->color);

	if (impulse_field)
	{
		effect->impulse_field = *impulse_field;
	}
	else
	{
		effect->impulse_field.translational = NULL;
		effect->impulse_field.angular = NULL;
	}
}

static void effect_set_event(long effect_index, short event_index)
{
	effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		effect_definition const *definition = effect_definition_get(effect->definition_index);

		if (event_index >= 0 && event_index < definition->events.count)
		{
			effect_event_definition const *event = TAG_BLOCK_GET_ELEMENT(&definition->events, event_index, effect_event_definition);

			SET_FLAG(effect->flags, _effect_in_duration_bit, false);

			if (event_index != effect->event_index)
			{
				effect_disable_particle_systems(effect);
			}

			effect->event_index = event_index;
			effect->event_time = 0.0f;
			effect->event_duration = _real_random_range(effect_get_random_seed(effect->definition_index), THIS_FILE, 1128, event->delay_lower_bound, event->delay_upper_bound);
		}
	}
}

static void effect_build_locations(effect_datum *effect, t_get_markers_by_string_id get_markers_by_string_id)
{
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

	for (short location_index = 0; location_index < effect_definition->locations.count; location_index++)
	{
		object_marker markers[MAXIMUM_EFFECT_OBJECT_MARKERS];
		short marker_index;
		effect_location_definition const *location_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->locations, location_index, effect_location_definition);
		short marker_count = get_markers_by_string_id(effect->object_index, location_definition->marker_name, markers, NUMBEROF(markers));

		for (marker_index = 0; marker_index < marker_count; marker_index++)
		{
			long location_datum_index = effect_build_location(effect, &markers[marker_index], location_index, get_markers_by_string_id == first_person_weapon_get_markers_by_string_id);

			if (location_datum_index == NONE)
			{
				break;
			}
		}
	}
}

static long effect_build_location(effect_datum *effect, object_marker const *marker, short location_index, bool first_person_weapon)
{
	long location_datum_index = datum_new(effect_location_data);

	if (location_datum_index != NONE)
	{
		effect_location_datum *location = effect_location_get(location_datum_index);

		location->node_designator = marker->node_index == NONE ? NONE : marker->node_index & MASK(_effect_location_first_person_bit) | (first_person_weapon ? FLAG(_effect_location_first_person_bit) : 0);
		location->matrix = marker->node_matrix;
		location->next_instance_location_index = effect->location_datum_indices[location_index];
		effect->location_datum_indices[location_index] = location_datum_index;
	}

	return location_datum_index;
}

static short effect_marker_list_get_markers_by_string_id(long object_index, string_id name, object_marker *results, short maximum_count)
{
	short count = 0;

	if (global_effect_marker_list->names && name != _string_id_invalid && name != _string_id_empty_string)
	{
		short marker_index;

		for (marker_index = 0; count < maximum_count && marker_index < global_effect_marker_list->count; marker_index++)
		{
			if (name == global_effect_marker_list->names[marker_index])
			{
				object_marker *result = &results[count++];

				effect_marker_list_get_marker(result, global_effect_marker_list, marker_index);
			}
		}
	}

	if (!count)
	{
		effect_marker_list_get_marker(results, global_effect_marker_list, 0);
		count = 1;
	}

	return count;
}

static void effect_marker_list_get_marker(object_marker *result, effect_marker_list const *marker_list, short effect_marker_index)
{
	real_point3d point;
	real_vector3d forward;
	real_vector3d up;

	match_assert(THIS_FILE, 1233, effect_marker_index>=0 && effect_marker_index<marker_list->count);
	match_assert_valid_real_normal3d(THIS_FILE, 1234, &marker_list->forwards[effect_marker_index]);
	result->node_index = marker_list->node_index;

	if (marker_list->node_matrix)
	{
		matrix4x3_inverse_transform_point(marker_list->node_matrix, &marker_list->points[effect_marker_index], &point);
		matrix4x3_inverse_transform_normal(marker_list->node_matrix, &marker_list->forwards[effect_marker_index], &forward);
	}
	else
	{
		point = marker_list->points[effect_marker_index];
		forward = marker_list->forwards[effect_marker_index];
	}

	match_assert_valid_real_normal3d(THIS_FILE, 1249, &forward);
	perpendicular3d(&forward, &up);
	normalize3d(&up);
	matrix4x3_from_point_and_vectors(&result->node_matrix, &point, &forward, &up);
}

static void effect_update(long effect_index, real dt)
{
	effect_datum *effect = effect_get(effect_index);
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);
	short event_count;

	if (effect->first_person_user_index != NONE)
	{
		match_assert(THIS_FILE, 1271, effect->first_person_user_index>=0 && effect->first_person_user_index<k_number_of_users);
		match_assert(THIS_FILE, 1272, TEST_FLAG(effect->flags, _effect_potentially_first_person_bit));
		match_assert(THIS_FILE, 1273, first_person_weapon_is_visible(effect->first_person_user_index));
		match_assert(THIS_FILE, 1274, effect->object_index==first_person_weapon_get_weapon_index(effect->first_person_user_index));
	}
	else if (effect->object_index != NONE)
	{
		if (TEST_FLAG(effect->flags, _effect_potentially_first_person_bit))
		{
			long first_person_user_index = first_person_weapon_get_user_index(effect->object_index);

			if (first_person_user_index != NONE)
			{
				match_assert(THIS_FILE, 1285, !first_person_weapon_is_visible(effect->first_person_user_index));
			}
		}
	}
	else if (!TEST_FLAG(effect->flags, _effect_deleted_bit))
	{
		match_assert(THIS_FILE, 1292, !TEST_FLAG(effect->flags, _effect_potentially_first_person_bit));
	}

	if (effect->object_index != NONE)
	{
		object_datum *object = object_try_and_get(effect->object_index);

		if (object)
		{
			long parent_object_index = object_get_ultimate_parent(effect->object_index);
			object_datum const *parent_object = object_get(parent_object_index);

			if (TEST_FLAG(parent_object->object.flags, _object_connected_to_map_bit))
			{
				effect->location = parent_object->object.location;
				effect->velocity = parent_object->object.translational_velocity;
			}
			else
			{
				effect->location.cluster_index = NONE;
			}

			if (TEST_FLAG(effect->flags, _effect_loop_bit))
			{
				if (!object_get_function_value(effect->object_index, effect->scale_a_function_index, &effect->scale_a))
				{
					if (TEST_FLAG(effect_definition->flags, _effect_deleted_when_inactive_bit))
					{
						object_definition const *object_definition = object_definition_get(object->definition_index);

						for (short attachment_index = 0; attachment_index < object_definition->object.attachments.count; attachment_index++)
						{
							if (object->object.attachment_indices[attachment_index] == effect_index)
							{
								object->object.attachment_indices[attachment_index] = NONE;
								break;
							}
						}

						if (effect_delete(effect_index))
						{
							return;
						}
					}
					else if (!TEST_FLAG(effect->flags, _effect_stopped_bit) && !TEST_FLAG(effect->flags, _effect_stopping_bit))
					{
						effect_stop(effect_index, false);
					}
				}
				else if (TEST_FLAG(effect->flags, _effect_stopped_bit))
				{
					if (TEST_FLAG(effect->flags, _effect_delete_on_stop_bit))
					{
						effect_delete(effect_index);
						return;
					}

					SET_FLAG(effect->flags, _effect_stopped_bit, false);
					effect_set_event(effect_index, 0);
				}

				object_get_function_value(effect->object_index, effect->scale_b_function_index, &effect->scale_b);

				if (effect->change_color_index != NONE)
				{
					effect->color = object->object.outgoing_change_colors[effect->change_color_index];
					match_assert_valid_real_rgb_color(THIS_FILE, 1372, &effect->color);
				}
			}
		}
		else
		{
			effect->object_index = NONE;

			if (effect_delete(effect_index))
			{
				return;
			}
		}
	}

	{
		bool visible = false;

		if (effect->location.cluster_index != NONE)
		{
			if (TEST_FLAG(effect_definition->flags, _effect_must_be_deterministic_bit))
			{
				visible = scenario_location_potentially_visible(&effect->location);
			}
			else
			{
				visible = scenario_location_potentially_visible_local(&effect->location);
			}
		}

		if (!visible && !TEST_FLAG(effect->flags, _effect_invisible_bit))
		{
			if (TEST_FLAG(effect->flags, _effect_loop_bit))
			{
				SET_FLAG(effect->flags, _effect_invisible_bit, true);
			}
			else
			{
				effect_delete(effect_index);
				return;
			}
		}

		if (visible && TEST_FLAG(effect->flags, _effect_invisible_bit))
		{
			SET_FLAG(effect->flags, _effect_invisible_bit, false);
		}
	}

#ifdef TAG_BUILD
	{
		effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);
		long particle_system_index = effect->first_particle_system_index;

		while (particle_system_index != NONE)
		{
			c_particle_system *particle_system = c_particle_system::get(particle_system_index);
			long next_particle_system_index = particle_system->get_next_sibling();

			if (!particle_system->get_is_orphaned() && particle_system->get_event_index() == effect->event_index)
			{
				if (particle_system->get_definition_index() < event_definition->particle_systems.count && event_definition->particle_systems.count == effect->particle_system_count)
				{
					c_particle_system_definition const *particle_system_definition = TAG_BLOCK_GET_ELEMENT(&event_definition->particle_systems, particle_system->get_definition_index(), c_particle_system_definition);
					c_particle_system_definition const *old_definition = particle_system->get_definition();

					if (!realcmp(particle_system_definition->get_emitter_offset().i, old_definition->get_emitter_offset().i) ||
						!realcmp(particle_system_definition->get_emitter_offset().j, old_definition->get_emitter_offset().j) ||
						!realcmp(particle_system_definition->get_emitter_offset().k, old_definition->get_emitter_offset().k) ||
						particle_system_definition->get_looping() != old_definition->get_looping() ||
						particle_system_definition->get_emitter_def() != old_definition->get_emitter_def() ||
						particle_system_definition->get_particle_def() != old_definition->get_particle_def() ||
						particle_system_definition->get_start_offset() != old_definition->get_start_offset() ||
						particle_system_definition->get_location_index() != old_definition->get_location_index())
					{
						particle_system->initialize(particle_system_definition);
					}
				}
				else
				{
					particle_system->disable();
				}
			}

			particle_system_index = next_particle_system_index;
		}

		effect->particle_system_count = event_definition->particle_systems.count;
	}
#endif

	{
		long particle_system_index = effect->first_particle_system_index;

		while (particle_system_index != NONE)
		{
			c_particle_system *particle_system = c_particle_system::get(particle_system_index);
			long next_particle_system_index;
			bool kill_system;
			real_matrix4x3 matrix;
			real_matrix4x3 const *matrix_pointer = NULL;

			if (!particle_system->get_is_orphaned())
			{
				long location_index = particle_system->get_location_index();

				if (location_index != NONE)
				{
					effect_location_datum const *location = effect_location_get(particle_system->get_location_index());

					if (location->node_designator != NONE)
					{
						if (effect->object_index != NONE)
						{
							real_matrix4x3 const *node_matrix = effect_get_node_matrix(effect, location->node_designator);

							matrix4x3_multiply(node_matrix, &location->matrix, &matrix);
							matrix_pointer = &matrix;
						}
						else
						{
							matrix_pointer = NULL;
						}
					}
					else
					{
						matrix_pointer = &location->matrix;
					}
				}
				else if (effect->object_index != NONE)
				{
					object_datum const *object = object_get(effect->object_index);

					matrix = *global_identity4x3;
					matrix.position = object->object.position;
					matrix_pointer = &matrix;
				}
				else
				{
					matrix_pointer = global_identity4x3;
				}
			}

			particle_system->set_location(&effect->location);
			kill_system = !particle_system->update(matrix_pointer, dt * 30.0f);
			next_particle_system_index = particle_system->get_next_sibling();

			if (kill_system)
			{
				particle_system->remove_from_list(&effect->first_particle_system_index, &effect->last_particle_system_index);
				c_particle_system::destroy(particle_system_index);
			}

			particle_system_index = next_particle_system_index;
		}
	}

	if (TEST_FLAG(effect->flags, _effect_deleted_bit) && effect->first_particle_system_index == NONE)
	{
		effect_destroy(effect_index);
		return;
	}

	for (event_count = 0; dt >= 0.0f && !TEST_FLAG(effect->flags, _effect_stopped_bit) && event_count < MAXIMUM_EFFECT_EVENTS_PER_UPDATE; event_count++)
	{
		real event_time_remaining = effect->event_duration - effect->event_time;
		bool change_states;

		if (event_time_remaining <= dt)
		{
			change_states = true;
			effect->event_time = effect->event_duration;
			dt -= event_time_remaining;
		}
		else
		{
			change_states = false;
			effect->event_time += dt;
			dt = -1.0f;
		}

		if (TEST_FLAG(effect->flags, _effect_in_duration_bit))
		{
			if (!TEST_FLAG(effect->flags, _effect_invisible_bit))
			{
				effect_generate_particles(effect);
			}

			if (change_states)
			{
				short next_event_index;

				if (TEST_FLAG(effect->flags, _effect_loop_bit) && effect->event_index == effect_definition->loop_stop_index && effect_definition->loop_start_index != NONE)
				{
					next_event_index = effect_definition->loop_start_index;
				}
				else
				{
					next_event_index = effect->event_index + 1;
				}

				while (next_event_index < effect_definition->events.count &&
					_real_random(effect_get_random_seed(effect->definition_index), THIS_FILE, 1588) < TAG_BLOCK_GET_ELEMENT(&effect_definition->events, next_event_index, effect_event_definition)->skip_fraction)
				{
					next_event_index++;
				}

				if (next_event_index < effect_definition->events.count)
				{
					effect_set_event(effect_index, next_event_index);
				}
				else
				{
					if (TEST_FLAG(effect->flags, _effect_loop_bit))
					{
						SET_FLAG(effect->flags, _effect_stopped_bit, true);
					}
					else
					{
						effect_delete(effect_index);
					}

					return;
				}
			}
		}
		else if (change_states)
		{
			short particles_index;
			effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);

			SET_FLAG(effect->flags, _effect_in_duration_bit, true);
			effect->event_time = 0.0f;
			effect->last_event_fraction = -1.0f;
			effect->event_duration = _real_random_range(effect_get_random_seed(effect->definition_index), THIS_FILE, 1628, event_definition->duration_lower_bound, event_definition->duration_upper_bound);

			for (particles_index = 0; particles_index < event_definition->particles.count; particles_index++)
			{
				effect_particles_definition const *particles = TAG_BLOCK_GET_ELEMENT(&event_definition->particles, particles_index, effect_particles_definition);

				effect->particles_counts[particles_index] = (byte)effect_real_random_range(
					get_global_local_random_seed_address(),
					effect,
					particles->count_lower_bound,
					particles->count_upper_bound,
					particles->a_scales,
					particles->b_scales,
					_effect_particle_count_bit);

				if (effect->particles_counts[particles_index] > MAXIMUM_SPLIT_SCREEN_PARTICLE_COUNT)
				{
					effect->particles_counts[particles_index] = (byte)(((real)effect->particles_counts[particles_index] - MAXIMUM_SPLIT_SCREEN_PARTICLE_COUNT) / MAX(players_user_active_count(), 1) + MAXIMUM_SPLIT_SCREEN_PARTICLE_COUNT);
				}
			}

			if (!TEST_FLAG(effect->flags, _effect_invisible_bit))
			{
				effect_generate_parts(effect);
			}

			effect_generate_particle_systems(effect_index);
			effect->last_event_index = effect->event_index;
		}
	}
}

static void effect_generate_particles(effect_datum *effect)
{
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);
	real old_event_fraction = effect->last_event_fraction;
	short particles_index;
	real new_event_fraction = effect->event_duration > 0.0f ? effect->event_time / effect->event_duration : 1.0f;

	for (particles_index = 0; particles_index < event_definition->particles.count; particles_index++)
	{
		effect_particles_definition const *particles = TAG_BLOCK_GET_ELEMENT(&event_definition->particles, particles_index, effect_particles_definition);

		if (particles->location_index >= 0 &&
			particles->location_index < effect_definition->locations.count &&
			effect_part_allowed_by_disposition(TEST_FLAG(effect->flags, _effect_nonviolent_bit), particles->disposition))
		{
			short last_particle_count = (short)(effect->particles_counts[particles_index] * effect_evaluate_function_integral(particles->distribution_function, old_event_fraction));
			short this_particle_count = (short)(effect->particles_counts[particles_index] * effect_evaluate_function_integral(particles->distribution_function, new_event_fraction));
			short count_delta = this_particle_count - last_particle_count;

			match_assert(THIS_FILE, 1683, count_delta>=0);

			if (count_delta > 0)
			{
				effect_location_datum const *location;
				long location_datum_index = effect->location_datum_indices[particles->location_index];

				while (location = effect_location_get_next_instance(effect, &location_datum_index, particles->camera_mode))
				{
					short count = count_delta;

					while (count-- > 0)
					{
						new_old_particle_data data;
						real_vector3d relative_offset;
						real_vector3d random_offset;
						real_point3d world_point;
						real_vector3d world_direction;
						real_vector3d world_velocity;
						real distribution_radius = effect_real_random_range(
							get_global_local_random_seed_address(),
							effect,
							particles->distribution_radius_lower_bound,
							particles->distribution_radius_upper_bound,
							particles->a_scales,
							particles->b_scales,
							_effect_particle_distribution_radius_bit);

						_random_direction3d(get_global_local_random_seed_address(), THIS_FILE, 1708, &random_offset);
						matrix4x3_transform_vector(&location->matrix, &particles->offset, &relative_offset);
						data.position.x = location->matrix.position.x + relative_offset.i + random_offset.i * distribution_radius;
						data.position.y = location->matrix.position.y + relative_offset.j + random_offset.j * distribution_radius;
						data.position.z = location->matrix.position.z + relative_offset.k + random_offset.k * distribution_radius;
						effect_random_translational_velocity(
							get_global_local_random_seed_address(),
							effect,
							&particles->runtime_direction,
							&data.direction,
							&data.velocity,
							particles->velocity_lower_bound,
							particles->velocity_upper_bound,
							particles->velocity_cone_angle,
							particles->a_scales,
							particles->b_scales);
						matrix4x3_transform_normal(&location->matrix, &data.direction, &data.direction);
						matrix4x3_transform_vector(&location->matrix, &data.velocity, &data.velocity);

						if (location->node_designator != NONE)
						{
							real_matrix4x3 const *node_matrix = effect_get_node_matrix(effect, location->node_designator);

							matrix4x3_transform_point(node_matrix, &data.position, &world_point);
							matrix4x3_transform_normal(node_matrix, &data.direction, &world_direction);
							matrix4x3_transform_vector(node_matrix, &data.velocity, &world_velocity);
						}
						else
						{
							world_point = data.position;
							world_direction = data.direction;
							world_velocity = data.velocity;
						}

						if (effect_allowed_by_environment(particles->environment, &effect->location, &world_point))
						{
							unsigned long interpolation_flags;
							real tint_scalar;

							data.definition_index = particles->particle.index;

							if (TEST_FLAG(particles->flags, _effect_particle_attached_bit))
							{
								data.object_index = effect->object_index;
								data.node_index = location->node_designator == NONE ? NONE : location->node_designator & MASK(_effect_location_first_person_bit);
								data.initial_impulse = *global_zero_vector3d;
							}
							else
							{
								if (effect->impulse_field.translational)
								{
									effect->impulse_field.translational(
										&data.initial_impulse,
										&world_point,
										effect->impulse_field.identifier);
								}
								else
								{
									data.initial_impulse = *global_zero_vector3d;
								}

								data.object_index = NONE;
								data.position = world_point;
								data.direction = world_direction;
								data.velocity.i = effect->velocity.i * TICKS_PER_SECOND + world_velocity.i;
								data.velocity.j = effect->velocity.j * TICKS_PER_SECOND + world_velocity.j;
								data.velocity.k = effect->velocity.k * TICKS_PER_SECOND + world_velocity.k;
							}

							data.radius = effect_real_random_range(
								get_global_local_random_seed_address(),
								effect,
								particles->radius_lower_bound,
								particles->radius_upper_bound,
								particles->a_scales,
								particles->b_scales,
								_effect_particle_radius_bit);
							data.angular_velocity = effect_real_random_range(
								get_global_local_random_seed_address(),
								effect,
								particles->angular_velocity_lower_bound,
								particles->angular_velocity_upper_bound,
								particles->a_scales,
								particles->b_scales,
								_effect_angular_velocity_bit);
							data.rotation = TEST_FLAG(particles->flags, _effect_particle_random_orientation_bit) ? _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 1773, 0.0f, 2.0f * _pi) : 0.0f;

							if (TEST_FLAG(particles->a_scales, _effect_particle_tint_bit) || TEST_FLAG(particles->b_scales, _effect_particle_tint_bit))
							{
								tint_scalar = effect_scale(
									effect,
									1.0f,
									particles->a_scales,
									particles->b_scales,
									_effect_particle_tint_bit);
							}
							else
							{
								tint_scalar = _real_random(get_global_local_random_seed_address(), THIS_FILE, 1782);
							}

							interpolation_flags = (particles->flags >> _effect_particle_tint_interpolate_hsv_bit) & MASK(2);
							rgb_colors_interpolate(&data.color.rgb, interpolation_flags, &particles->tint_lower_bound.rgb, &particles->tint_upper_bound.rgb, tint_scalar);
							data.color.alpha = (1.0f - tint_scalar) * particles->tint_lower_bound.alpha + tint_scalar * particles->tint_upper_bound.alpha;

							if (TEST_FLAG(particles->flags, _effect_particle_tint_from_change_color_bit))
							{
								data.color.red *= effect->color.red;
								data.color.green *= effect->color.green;
								data.color.blue *= effect->color.blue;
							}

							data.user_index = effect->first_person_user_index;
							data.attached_to_local_player = location->node_designator != NONE && TEST_FLAG(location->node_designator, _effect_location_first_person_bit);
							data.dont_draw_first_person = particles->camera_mode == _effect_camera_mode_third_person_only;
							data.dont_draw_third_person = particles->camera_mode == _effect_camera_mode_first_person_only;
							particle_new(&data);
						}
					}
				}
			}
		}
	}

	effect->last_event_fraction = new_event_fraction;
}

static void effect_generate_parts(effect_datum *effect)
{
	short part_index;
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);

	for (part_index = 0; part_index < event_definition->parts.count; part_index++)
	{
		effect_part_definition const *part_definition = TAG_BLOCK_GET_ELEMENT(&event_definition->parts, part_index, effect_part_definition);

		if (part_definition->location_index >= 0 &&
			part_definition->location_index < effect_definition->locations.count &&
			part_definition->reference.index != NONE &&
			effect_part_allowed_by_disposition(TEST_FLAG(effect->flags, _effect_nonviolent_bit), part_definition->disposition))
		{
			effect_location_datum *location;
			long location_datum_index = effect->location_datum_indices[part_definition->location_index];

			while (location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent))
			{
				real_point3d world_point;
				real_vector3d world_forward;
				real_vector3d world_up;
				bool force_unattached = TEST_FLAG(part_definition->flags, _effect_part_definition_unattached_bit);

				if (location->node_designator != NONE)
				{
					real_matrix4x3 const *node_matrix = effect_get_node_matrix(effect, location->node_designator);

					matrix4x3_transform_point(node_matrix, &location->matrix.position, &world_point);
					matrix4x3_transform_normal(node_matrix, &location->matrix.forward, &world_forward);
					matrix4x3_transform_normal(node_matrix, &location->matrix.up, &world_up);
				}
				else
				{
					world_point = location->matrix.position;
					world_forward = location->matrix.forward;
					world_up = location->matrix.up;
				}

				if (TEST_FLAG(part_definition->flags, _effect_part_definition_world_down_bit))
				{
					world_forward = *global_down3d;
					world_up = *global_forward3d;
				}

				if (TEST_FLAG(part_definition->flags, _effect_part_definition_offset_from_walls_bit))
				{
					real radius_modifier = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 1871, part_definition->radius_modifier_lower_bound, part_definition->radius_modifier_upper_bound);
					unsigned long collision_flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit) | FLAG(_collision_test_ignore_invisible_surfaces_bit) | FLAG(_collision_test_ignore_breakable_surfaces_bit) | FLAG(_collision_test_structure_bit);
					real obstructed_radius;

					collision_get_unobstructed_point(collision_flags, &world_point, radius_modifier, effect->object_index, &world_point, &obstructed_radius);
					force_unattached = true;
				}

				if (effect_allowed_by_environment(part_definition->environment, &effect->location, &world_point))
				{
					real scale = effect_scale(effect, 1.0f, part_definition->a_scales, part_definition->b_scales, _effect_part_type_scale_bit);

					effect_generate_part(effect, part_definition, location, force_unattached, &world_point, &world_forward, &world_up, scale);
				}
			}
		}
	}
}

static void effect_generate_part(effect_datum const *effect, effect_part_definition const *part_definition, effect_location_datum *location, bool unattached, real_point3d const *world_point, real_vector3d const *world_forward, real_vector3d const *world_up, real scale)
{
	switch (part_definition->runtime_tag_reference_base_class_tag)
	{
	case PARTICLE_SYSTEM_DEFINITION_TAG:
	{
		real_argb_color tint;
		real_vector3d direction;
		real_vector3d velocity;

		tint.alpha = 1.0f;
		tint.rgb = effect->color;
		effect_random_translational_velocity(
			get_global_local_random_seed_address(),
			effect,
			world_forward,
			&direction,
			&velocity,
			part_definition->velocity_lower_bound,
			part_definition->velocity_upper_bound,
			part_definition->velocity_cone_angle,
			part_definition->a_scales,
			part_definition->b_scales);
		velocity.i += effect->velocity.i;
		velocity.j += effect->velocity.j;
		velocity.k += effect->velocity.k;
		particle_system_new_unattached(part_definition->reference.index, world_point, &velocity, &tint, scale);
		break;
	}
	case DAMAGE_EFFECT_DEFINITION_TAG:
	{
		damage_data damage_data;
		object_datum const *owner = object_try_and_get(effect->owner_object_index);

		damage_data_new(&damage_data, part_definition->reference.index);

		if (owner)
		{
			damage_data.owner_player_index = owner->object.owner_player_index;
			damage_data.owner_object_index = effect->owner_object_index;
			damage_data.owner_team_index = owner->object.owner_team_index;
		}

		damage_data.scale = scale;
		damage_data.location = effect->location;
		damage_data.origin = damage_data.epicenter = *world_point;
		damage_data.direction = *world_forward;
		area_of_effect_cause_damage(&damage_data, NONE);
		break;
	}
	case OBJECT_DEFINITION_TAG:
	{
		object_placement_data data;
		real_vector3d direction;

		object_placement_data_new(&data, part_definition->reference.index, effect->owner_object_index);
		data.position = *world_point;
		data.forward = *world_forward;
		data.up = *world_up;
		effect_random_translational_velocity(
			get_global_random_seed_address(),
			effect,
			world_forward,
			&direction,
			&data.translational_velocity,
			part_definition->velocity_lower_bound,
			part_definition->velocity_upper_bound,
			part_definition->velocity_cone_angle,
			part_definition->a_scales,
			part_definition->b_scales);
		data.translational_velocity.i += effect->velocity.i;
		data.translational_velocity.j += effect->velocity.j;
		data.translational_velocity.k += effect->velocity.k;
		effect_random_angular_velocity(
			get_global_random_seed_address(),
			effect,
			&data.angular_velocity,
			part_definition->angular_velocity_lower_bound,
			part_definition->angular_velocity_upper_bound,
			part_definition->a_scales,
			part_definition->b_scales);
		object_new(&data);
		break;
	}
	case SOUND_DEFINITION_TAG:
		if (effect->object_index != NONE && !unattached)
		{
			object_impulse_sound_new(
				effect->object_index,
				part_definition->reference.index,
				location->node_designator == NONE ? NONE : location->node_designator & MASK(_effect_location_first_person_bit),
				&location->matrix.position,
				&location->matrix.forward,
				scale);
		}
		else
		{
			sound_location sound_location;

			sound_location.position = *world_point;
			sound_location.forward = *world_forward;
			sound_location.translational_velocity = *global_zero_vector3d;
			sound_location.game_location = effect->location;
			unattached_impulse_sound_new(part_definition->reference.index, &sound_location, scale);
		}

		break;
	case LIGHT_DEFINITION_TAG:
		if (effect->object_index != NONE && !unattached)
		{
			light_new_unattached(
				part_definition->reference.index,
				effect->object_index,
				location->node_designator == NONE ? NONE : location->node_designator & MASK(_effect_location_first_person_bit),
				&location->matrix.position,
				&location->matrix.forward,
				&location->matrix.up,
				scale);
		}
		else
		{
			light_new_unattached(part_definition->reference.index, NONE, NONE, world_point, world_forward, world_up, scale);
		}

		break;
	case DECAL_DEFINITION_TAG:
	{
		real_vector3d direction;
		real_vector3d cast_vector;

		effect_random_translational_velocity(
			get_global_local_random_seed_address(),
			effect,
			world_forward,
			&direction,
			&cast_vector,
			part_definition->velocity_lower_bound,
			part_definition->velocity_upper_bound,
			part_definition->velocity_cone_angle,
			part_definition->a_scales,
			part_definition->b_scales);
		decal_new(part_definition->reference.index, world_point, &cast_vector, _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 2033, part_definition->radius_modifier_lower_bound, part_definition->radius_modifier_upper_bound), false, NONE, NULL);
		break;
	}
	default:
		match_vassert(THIS_FILE, 2037, false, csprintf("effect %s has a bad part %s", tag_get_name(effect->definition_index), part_definition->reference.name));
		break;
	}
}

static void effect_generate_particle_systems(long effect_index)
{
	effect_datum *effect = effect_get(effect_index);
	bool event_changed = effect->last_event_index != effect->event_index;
	effect_definition const *definition = effect_definition_get(effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&definition->events, effect->event_index, effect_event_definition);

	for (long particle_system_definition_index = 0; particle_system_definition_index < event_definition->particle_systems.count; particle_system_definition_index++)
	{
		c_particle_system_definition const *particle_system_definition = TAG_BLOCK_GET_ELEMENT(&event_definition->particle_systems, particle_system_definition_index, c_particle_system_definition);

		if ((event_changed || !particle_system_definition->get_looping()) &&
			effect_part_allowed_by_disposition(TEST_FLAG(effect->flags, _effect_nonviolent_bit), particle_system_definition->get_disposition()))
		{
			effect_location_datum *location;
			long location_index = particle_system_definition->get_location_index();

			if (location_index != NONE)
			{
				long location_datum_index = effect->location_datum_indices[particle_system_definition->get_location_index()];
				long previous_location_datum_index = location_datum_index;

				while (location = effect_location_get_next_instance(effect, &location_datum_index, particle_system_definition->get_camera_mode()))
				{
					if (effect_allowed_by_environment(particle_system_definition->get_environment(), &effect->location, &location->matrix.position))
					{
						long particle_system_index = c_particle_system::create(particle_system_definition, effect_index, particle_system_definition_index, effect->event_index);

						if (particle_system_index != NONE)
						{
							c_particle_system *particle_system = c_particle_system::get(particle_system_index);
							real_matrix4x3 matrix;
							real_matrix4x3 const *matrix_pointer;

							particle_system->add_to_list(&effect->first_particle_system_index, &effect->last_particle_system_index);
							particle_system->set_location_index(previous_location_datum_index);

							if (location->node_designator != NONE)
							{
								if (effect->object_index != NONE)
								{
									real_matrix4x3 const *node_matrix = effect_get_node_matrix(effect, location->node_designator);

									matrix4x3_multiply(node_matrix, &location->matrix, &matrix);
									matrix_pointer = &matrix;
								}
								else
								{
									matrix_pointer = NULL;
								}
							}
							else
							{
								matrix_pointer = &location->matrix;
							}

							particle_system->update(matrix_pointer, 1.0f);
						}
					}

					previous_location_datum_index = location_datum_index;
				}
			}
			else if (effect_allowed_by_environment(particle_system_definition->get_environment(), &effect->location, &location->matrix.position))
			{
				long particle_system_index = c_particle_system::create(particle_system_definition, effect_index, particle_system_definition_index, effect->event_index);

				if (particle_system_index != NONE)
				{
					c_particle_system *particle_system = c_particle_system::get(particle_system_index);
					real_matrix4x3 matrix;

					particle_system->add_to_list(&effect->first_particle_system_index, &effect->last_particle_system_index);
					particle_system->set_location_index(NONE);
					matrix = *global_identity4x3;

					{
						object_datum const *object = object_try_and_get(effect->object_index);

						if (object)
						{
							matrix.position = object->object.position;
							particle_system->update(&matrix, 1.0f);
						}
						else
						{
							particle_system->update(NULL, 1.0f);
						}
					}
				}
			}
		}
	}
}

static void effect_disable_particle_systems(effect_datum *effect)
{
	long particle_system_index = effect->first_particle_system_index;

	while (particle_system_index != NONE)
	{
		c_particle_system *particle_system = c_particle_system::get(particle_system_index);

		if (particle_system->get_looping())
		{
			particle_system->disable();
		}

		particle_system_index = particle_system->get_next_sibling();
	}
}

static effect_location_datum *effect_location_get_next_instance(effect_datum const *effect, long *location_datum_index, short camera_mode)
{
	effect_location_datum *location = NULL;

	match_assert(THIS_FILE, 2177, effect);
	match_assert(THIS_FILE, 2178, location_datum_index);

	if (*location_datum_index != NONE)
	{
		bool want_first_person = false;
		bool first_person;

		switch (camera_mode)
		{
		case _effect_camera_mode_first_person_only:
			want_first_person = true;
			break;
		case _effect_camera_mode_both:
			if (players_user_active_count() > 1)
			{
				break;
			}

			want_first_person = effect->first_person_user_index != NONE;
			break;
		}

		location = effect_location_get(*location_datum_index);
		*location_datum_index = location->next_instance_location_index;
		first_person = location->node_designator != NONE && TEST_FLAG(location->node_designator, _effect_location_first_person_bit);

		if (first_person != want_first_person)
		{
			location = effect_location_get_next_instance(effect, location_datum_index, camera_mode);
		}
	}

	return location;
}

static real_matrix4x3 *effect_get_node_matrix(effect_datum *effect, short node_designator)
{
	if (node_designator != NONE && TEST_FLAG(node_designator, _effect_location_first_person_bit) && effect->first_person_user_index != NONE)
	{
		return first_person_weapon_get_node_matrix(effect->first_person_user_index, node_designator == NONE ? NONE : node_designator & MASK(_effect_location_first_person_bit));
	}
	else
	{
		return object_get_node_matrix(effect->object_index, node_designator == NONE ? NONE : node_designator & MASK(_effect_location_first_person_bit));
	}
}

static real effect_evaluate_function_integral(short function, real fraction)
{
	real sum;

	if (fraction == -1.0f)
	{
		return 0.0f;
	}
	else
	{
		switch (function)
		{
		case _effect_particle_distribution_function_start:
			sum = 1.0f;
			break;
		case _effect_particle_distribution_function_end:
			sum = fraction < 1.0f ? 0.0f : 1.0f;
			break;
		case _effect_particle_distribution_function_constant:
			sum = fraction;
			break;
		case _effect_particle_distribution_function_buildup:
			sum = fraction * fraction;
			break;
		case _effect_particle_distribution_function_falloff:
			sum = (2.0f - fraction) * fraction;
			break;
		case _effect_particle_distribution_function_quadratic:
			sum = fraction * fraction * (3.0f - 2.0f * fraction);
			break;
		default:
			match_halt(THIS_FILE, 2308);
			break;
		}
	}

	return sum;
}

void effect_add_particle_system(long effect_index, long particle_system_index)
{
	effect_datum *effect = effect_get(effect_index);
	c_particle_system *particle_system = c_particle_system::get(particle_system_index);

	particle_system->add_to_list(&effect->first_particle_system_index, &effect->last_particle_system_index);
}

real effect_get_scale_a(long effect_index)
{
	effect_datum const *effect = effect_get(effect_index);

	return effect->scale_a;
}

real effect_get_scale_b(long effect_index)
{
	effect_datum const *effect = effect_get(effect_index);

	return effect->scale_b;
}
