#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "effects/beam_definitions.h"
#include "effects/colonies.h"
#include "effects/colony_definitions.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "effects/lens_flare_definitions.h"
#include "effects/light_volume_definitions.h"
#include "effects/particle.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "interface/user_interface.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "objects/widgets/liquid.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "render/render_sky.h"
#include "render/render_submit.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "sound/game_sound.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\effects.cpp"

enum
{
	MAXIMUM_EFFECTS_PER_MAP = 256,
	MAXIMUM_EFFECT_LOCATIONS_PER_MAP = 512,
	MAXIMUM_EFFECT_OBJECT_MARKERS = 16,
	MAXIMUM_EFFECT_EVENTS_PER_UPDATE = 8,
	MAXIMUM_EFFECT_PARTICLE_SYSTEMS = 16
};

enum e_effect_flags
{
	_effect_in_duration_bit = 0,
	_effect_loop_bit,
	_effect_stopped_bit,
	_effect_invisible_bit,
	_effect_delete_on_stop_bit,
	_effect_nonviolent_bit = 6,
	/* Lives on until the particle systems are gone. */
	_effect_deleted_bit,
	_effect_potentially_first_person_bit,
	_effect_cannot_apply_damage_bit,
	/* Loops for as long as something pings it. */
	_effect_dynamic_loop_bit,
	_effect_cannot_create_objects_bit,
	k_effect_flags_count
};

enum e_effect_first_person
{
	_effect_not_first_person = 0,
	_effect_first_person
};

/* effect_location_datum.node_designator */
enum
{
	_effect_location_first_person_bit = 15,
	EFFECT_LOCATION_NODE_INDEX_MASK = 0x7FFF
};

enum
{
	SECONDS_BETWEEN_EFFECT_LOCATION_ERRORS = 60
};

enum
{
	k_maximum_lens_flares_per_effect = 64
};

/* ---------- macros */

#define effect_get(index) (DATUM_GET(effect_data, index, effect_datum))
#define effect_try_and_get(index) ((effect_datum *)datum_try_and_get(effect_data, index))
#define effect_location_get(index) (DATUM_GET(effect_location_data, index, effect_location_datum))

#define EFFECT_LOCATION_IS_FIRST_PERSON(node_designator) ((node_designator) != NONE && TEST_BIT(node_designator, _effect_location_first_person_bit))

#define EFFECT_LOCATION_NODE_INDEX(node_designator) ((node_designator) == NONE ? NONE : (node_designator) & EFFECT_LOCATION_NODE_INDEX_MASK)

/* ---------- types */

struct effect_location_datum
{
	short identifier;
	short node_designator;
	long next_instance_location_index;
	real_matrix4x3 matrix;
};

struct s_effect_particle_system_cache_entry
{
	c_particle_system_definition const *particle_system_definition;
	long particle_system_index;
};

struct effect_datum
{
	short identifier;
	c_flags_no_init<e_effect_flags, word, k_effect_flags_count> flags;
	long definition_index;
	long looping_sound_index;
	string_id input_marker_name;
	string_id scale_a_function_reference;
	string_id scale_b_function_reference;
	short change_color_reference;
	location location;
	real_rgb_color color;
	real_vector3d velocity;
	effect_vector_field impulse_field;
	long object_index;
	s_damage_owner damage_owner;
	long first_person_user_index;
	short event_index;
	short last_event_index;
	real event_time;
	real event_duration;
	real last_event_fraction;
	real scale_a;
	real scale_b;
	real_point2d impact_size;
	c_static_array<long, k_maximum_effect_locations_count> location_datum_indices;
	long first_particle_system_index;
	long last_particle_system_index;
	unsigned long lightmap_color;
	unsigned long diffuse_texture_color;
	byte unknown11C[0xc];
	s_effect_particle_system_cache_entry particle_system_cache[MAXIMUM_EFFECT_PARTICLE_SYSTEMS];
};

struct effect_marker_list
{
	short node_index;
	real_matrix4x3 const *node_matrix;
	long count;
	s_effect_vector const *effect_vectors;
};

/* ---------- prototypes */

static bool effect_is_looping(effect_datum const *effect);
bool effect_in_player_range(s_effect_creation_data const *creation_data);
static void effect_stop_looping_sound(effect_datum *effect);
void effect_stop_attached_liquids(effect_datum *effect);
void effect_destroy(long effect_index);
void effect_delete_locations(long effect_index);
static void effect_delete_particle_systems(effect_datum *effect);
void effect_detach(long effect_index);
void effect_set_event(long effect_index, short event_index);
unsigned long *effect_get_random_seed(long effect_definition_index);
void effect_build_locations(long effect_index, long object_index, long first_person_user_index, s_effect_vector const *effect_vectors, long effect_vector_count, long node_index);
void effect_marker_list_get_marker(object_marker *result, effect_marker_list const *marker_list, short effect_marker_index);
bool effect_compute_scenario_location(effect_datum *effect);
static void effect_render(long effect_index, long user_index);
void effect_particle_system_cache_initialize(effect_datum *effect);
static c_particle_system *effect_particle_system_cache_query(effect_datum *effect, c_particle_system_definition const *particle_system_definition);
#ifdef DEBUG
void verify_effect(effect_datum *effect);
#else
#define verify_effect(effect) ((void)0)
#endif
void effect_pulse_particle_system(effect_datum *effect, c_particle_system *particle_system, c_particle_system_definition const *particle_system_definition, real last_event_time, real dt, bool local_space);
bool effect_allowed_by_environment(short environment, location const *location, real_point3d const *world_point);
c_particle_system *effect_create_particle_system(long effect_index, long particle_system_index);
long effect_get_next_event_index(effect_datum const *effect);
void effect_generate_lens_flares(effect_datum *effect, long effect_index);
void effect_generate_beams(effect_datum *effect);
static bool effect_part_allowed_by_disposition(bool effect_is_nonviolent, short part_disposition);
void effect_generate_part(effect_datum const *effect, effect_part_definition const *part_definition, effect_location_datum *location, bool never_attached, real_point3d const *world_point, real_vector3d const *world_forward, real_vector3d const *world_up, real scale);
void effect_random_translational_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d const *forward, real_vector3d *direction, real_vector3d *velocity, real lower_bound, real upper_bound, real cone_angle, unsigned long a_scale_flags, unsigned long b_scale_flags);
real effect_real_random_range(unsigned long *seed, effect_datum const *effect, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags, short first_bit_index);
static void effect_random_angular_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d *angular_velocity, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags);
void effect_restart_particle_systems(effect_datum *effect);
effect_location_datum *effect_location_get_next_instance(effect_datum const *effect, long *location_datum_index, short camera_mode);
e_effect_first_person effect_get_first_person(effect_datum const *effect);
bool effect_particle_system_allowed(effect_datum const *effect, c_particle_system_definition const *particle_system_definition, e_effect_first_person first_person);

/* ---------- globals */

bool effects_enable = true;

s_data_array *effect_location_data;
s_data_array *effect_data;
bool debug_effects_play_distances;
/* what the effect that is being created hit, for its decals */
static collision_result const *g_effect_creation_collision;
bool effects_corpse_nonviolent;
bool debug_effects_nonviolent;
bool debug_effects_locations;
bool debug_effects_allocation;

static profile_section effect_update_particle_system_section = { "effect_update_particle_system", NONE, true };

static profile_section profile_section_effect_update = { "effect_update", NONE, true };
static profile_section profile_section_effect_update_time = { "effect_update_time", NONE, true };
static profile_section profile_section_effect_pulse_particle_systems = { "effect_pulse_particle_systems", NONE, true };
static profile_section profile_section_effect_update_object = { "effect_update_object", NONE, true };
static profile_section profile_section_effect_update_visibility = { "effect_update_visibility", NONE, true };

static real const effect_decal_maximum_distance = 20.0f;
static real const effect_distant_decal_chance = 0.25f;

static profile_section effect_update_lighting_sample_section = { "effect_update_lighting_sample", NONE, true };
static profile_section effect_update_lighting_section = { "effect_update_lighting", NONE, true };

/* ---------- code */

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

void effects_dispose_from_old_map(void)
{
	c_particle_system::dispose_from_map();

	data_make_invalid(effect_data);
	data_make_invalid(effect_location_data);
}

void effects_reset(void)
{
	c_data_iterator<effect_datum> effect_iterator;

	effect_iterator.begin(effect_data);
	while (effect_iterator.next())
	{
		effect_destroy(effect_iterator.get_index());
	}

	c_particle_system::dispose_from_map();
	c_particle_system::initialize_for_map();
}

void effects_initialize_for_new_structure_bsp(void)
{
	for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_datum *effect = effect_get(effect_index);

		if (effect->object_index != NONE)
		{
			object_datum const *object = object_try_and_get(effect->object_index);

			if (!object)
			{
				effect->object_index = NONE;
				scenario_location_clear(&effect->location);
				effect_destroy(effect_index);
				effect = NULL;
			}
			else
			{
				effect->location = object->object.location;
			}
		}
		else
		{
			bool valid_location = effect_compute_scenario_location(effect);

			if (!valid_location)
			{
				effect_destroy(effect_index);
				effect = NULL;
			}
		}

		if (effect)
		{
			long particle_system_index = effect->first_particle_system_index;

			while (particle_system_index != NONE)
			{
				c_particle_system *particle_system = c_particle_system::get(particle_system_index);
				long next_particle_system_index = particle_system->get_next_sibling();

				particle_system->set_location(&effect->location);
				particle_system_index = next_particle_system_index;
			}
		}
	}

	c_particle_system::initialize_for_new_structure_bsp();
}

c_particle_system *effect_get_system(long effect_index)
{
	effect_datum const *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		long particle_system_index = effect->first_particle_system_index;

		if (particle_system_index != NONE)
		{
			return c_particle_system::get(particle_system_index);
		}
	}

	return NULL;
}

c_particle_system *effect_get_next_system(c_particle_system *particle_system)
{
	if (particle_system)
	{
		long next_particle_system_index = particle_system->get_next_sibling();

		return c_particle_system::get(next_particle_system_index);
	}

	return NULL;
}

static bool effect_is_looping(effect_datum const *effect)
{
	bool is_looping = effect->flags.test(_effect_loop_bit) || effect->flags.test(_effect_dynamic_loop_bit);

	return is_looping;
}

bool effect_in_player_range(s_effect_creation_data const *creation_data)
{
	bool play = true;

	match_assert(THIS_FILE, 642, creation_data!=NULL);

	if (creation_data->definition_index != NONE && creation_data->collision && creation_data->collision->location.cluster_index != NONE && !cinematic_in_progress())
	{
		effect_definition const *definition = effect_definition_get(creation_data->definition_index);

		match_assert(THIS_FILE, 650, definition);

		real const always_play_distance = definition->always_play_distance;
		real const never_play_distance = definition->never_play_distance;

		if (always_play_distance != 0.0f && never_play_distance != 0.0f)
		{
			real best_distance_squared = k_real_max;

			for (long user_index = 0; user_index < k_number_of_users; user_index++)
			{
				s_observer_result const *result = observer_try_and_get_camera(user_index);

				if (result)
				{
					real distance_squared = distance_squared3d(&result->position, &creation_data->collision->point);

					if (distance_squared < best_distance_squared)
					{
						best_distance_squared = distance_squared;
					}
				}
			}

			if (best_distance_squared < always_play_distance * always_play_distance)
			{
				/* somebody is close enough to play it in any case */
			}
			else if (best_distance_squared > never_play_distance * never_play_distance)
			{
				play = false;
			}
			else
			{
				unsigned long const *clusters_bit_vector = render_visibility_get_visible_clusters_bitvector_frame();

				match_assert(THIS_FILE, 687, clusters_bit_vector!=NULL);
				match_assert(THIS_FILE, 688, IN_RANGE(creation_data->collision->location.cluster_index, 0, MAXIMUM_CLUSTERS_PER_STRUCTURE));

				play = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 690, clusters_bit_vector), creation_data->collision->location.cluster_index);
			}
		}
		else if (debug_effects_play_distances)
		{
			error(_error_silent, "effect (%s) does not have play distances set", tag_get_name(creation_data->definition_index));
		}
	}

	return play;
}

void build_gravity_effect_vectors(real_point3d const *point, s_effect_vector *const effect_vectors)
{
	effect_vectors[_gravity_effect_vector_gravity].forward = *global_down3d;
	effect_vectors[_gravity_effect_vector_gravity].position = *point;
	effect_vectors[_gravity_effect_vector_gravity].name = _string_id_gravity;

	effect_vectors[_gravity_effect_vector_up].forward = *global_up3d;
	effect_vectors[_gravity_effect_vector_up].position = *point;
	effect_vectors[_gravity_effect_vector_up].name = _string_id_up;
}

void build_common_effect_vectors(real_point3d const *point, real_vector3d const *forward, real_vector3d const *normal, s_effect_vector *effect_vectors)
{
	match_assert_valid_real_normal3d(THIS_FILE, 729, forward);
	match_assert_valid_real_normal3d(THIS_FILE, 730, normal);

	string_id effect_vector_names[k_common_effect_vector_count] =
	{
		_string_id_normal,
		_string_id_forward,
		_string_id_backward,
		_string_id_reflection,
		_string_id_gravity,
		_string_id_up
	};

	for (long effect_vector_index = 0; effect_vector_index < k_common_effect_vector_count; effect_vector_index++)
	{
		effect_vectors[effect_vector_index].position = *point;
		effect_vectors[effect_vector_index].name = effect_vector_names[effect_vector_index];
	}

	effect_vectors[_common_effect_vector_normal].forward = *normal;
	effect_vectors[_common_effect_vector_forward].forward = *forward;
	scale_vector3d(forward, -1.0f, &effect_vectors[_common_effect_vector_backward].forward);
	reflect_vector3d(&effect_vectors[_common_effect_vector_forward].forward, &effect_vectors[_common_effect_vector_normal].forward, &effect_vectors[_common_effect_vector_reflection].forward);
	normalize3d(&effect_vectors[_common_effect_vector_forward].forward);
	effect_vectors[_common_effect_vector_normal].forward = *normal;
	effect_vectors[_common_effect_vector_gravity].forward = *global_down3d;
	effect_vectors[_common_effect_vector_up].forward = *global_up3d;

	for (long effect_vector_index = 0; effect_vector_index < k_common_effect_vector_count; effect_vector_index++)
	{
		match_assert_valid_real_normal3d(THIS_FILE, 766, &effect_vectors[effect_vector_index].forward);
	}
}

void effects_render(long user_index)
{
	for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_render(effect_index, user_index);
	}
}

void effects_ui_render(long user_index)
{
	if (user_interface_should_render_fancy())
	{
		for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
		{
			effect_datum const *effect = effect_get(effect_index);
			long particle_system_index = effect->first_particle_system_index;

			effect_render(effect_index, user_index);

			while (particle_system_index != NONE)
			{
				c_particle_system *particle_system = c_particle_system::get(particle_system_index);

				c_particle_system::submit(particle_system_index, false, false, true);
				particle_system_index = particle_system->get_next_sibling();
			}
		}
	}
}

/* Moves the locations of a particle system that lives in the space of its effect. Returns the next one of the effect. */

static void effect_stop_looping_sound(effect_datum *effect)
{
	if (effect->looping_sound_index != NONE)
	{
		effect_looping_sound_stop(effect->looping_sound_index);
		effect->looping_sound_index = NONE;
	}
}

__declspec(noinline) void effect_stop_attached_liquids(effect_datum *effect)
{
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

	match_assert(THIS_FILE, 1276, effect_definition);

	if (effect_definition->flags.test(_effect_has_attached_liquids_bit))
	{
		for (long event_index = 0; event_index < effect_definition->events.count; event_index++)
		{
			effect_event_definition const *event = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, event_index, effect_event_definition);
			long part_index;

			for (part_index = 0; part_index < event->parts.count; part_index++)
			{
				effect_part_definition const *part_definition = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, effect_part_definition);

				if (part_definition->reference.group_tag == LIQUID_DEFINITION_TAG && part_definition->reference.index != NONE)
				{
					liquid_update_scale_for_effect(part_definition->reference.index, effect->object_index, 0.0f);
				}
			}
		}
	}
}

void effect_destroy(long effect_index)
{
	effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		effect_detach(effect_index);
		effect_stop_looping_sound(effect);
		effect_stop_attached_liquids(effect);
		effect_delete_locations(effect_index);
		effect_delete_particle_systems(effect);
		datum_delete(effect_data, effect_index);
	}
}

__declspec(noinline) void effect_delete_locations(long effect_index)
{
	effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

		match_assert(THIS_FILE, 1379, effect_definition);

		for (long location_index = 0; location_index < effect_definition->locations.count; location_index++)
		{
			long location_datum_index = effect->location_datum_indices[location_index];

			while (location_datum_index != NONE)
			{
				effect_location_datum const *location_datum = effect_location_get(location_datum_index);
				long next_instance_location_index = location_datum->next_instance_location_index;

				datum_delete(effect_location_data, location_datum_index);
				location_datum_index = next_instance_location_index;
			}

			effect->location_datum_indices[location_index] = NONE;
		}
	}
}

static void effect_delete_particle_systems(effect_datum *effect)
{
	long particle_system_index = effect->last_particle_system_index;

	while (particle_system_index != NONE)
	{
		c_particle_system *particle_system = c_particle_system::get(particle_system_index);
		long previous_particle_system_index = particle_system->get_previous_sibling();

		particle_system->remove_from_list(&effect->first_particle_system_index, &effect->last_particle_system_index);
		c_particle_system::destroy(particle_system_index);
		particle_system_index = previous_particle_system_index;
	}

	effect->first_particle_system_index = NONE;
	effect->last_particle_system_index = NONE;
	effect_particle_system_cache_initialize(effect);
}

__declspec(noinline) void effect_detach(long effect_index)
{
	effect_datum const *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		object_datum *object = object_try_and_get(effect->object_index);

		if (object)
		{
			long attachment_count;
			s_object_attachment *attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(effect->object_index, object, &match_assert_return(THIS_FILE, 1498, object)->object.attachments, sizeof(s_object_attachment), &attachment_count);

			for (long attachment_index = 0; attachment_index < attachment_count; attachment_index++)
			{
				if (attachments[attachment_index].attachment_index == effect_index && attachments[attachment_index].attachment_type == _object_attachment_type_effect)
				{
					attachments[attachment_index].attachment_index = NONE;
					break;
				}
			}
		}
	}
}

/* Returns false while the effect has to wait for its particle systems. */

void effects_information_get(effects_information *information)
{
	information->effect_count = effect_data->actual_count;
	information->location_count = effect_location_data->actual_count;
	information->active_effect_count = 0;

	for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_datum const *effect = effect_get(effect_index);

		if (!effect->flags.test(_effect_stopped_bit) && !effect->flags.test(_effect_invisible_bit))
		{
			information->active_effect_count++;
		}
	}
}


unsigned long *effect_get_random_seed(long effect_definition_index)
{
	/* the checked pointer is one to const */
	if (_assert_return<effect_definition const>(effect_definition_get(effect_definition_index), "effect_definition_get(effect_definition_index)", THIS_FILE, 1797)->flags.test(_effect_must_be_deterministic_bit))
	{
		return get_random_seed_address();
	}
	else
	{
		return get_local_random_seed_address();
	}
}

void effect_marker_list_get_marker(object_marker *result, effect_marker_list const *marker_list, short effect_marker_index)
{
	real_point3d point;
	real_vector3d forward;
	real_vector3d up;

	match_assert(THIS_FILE, 2308, effect_marker_index>=0 && effect_marker_index<marker_list->count);
	match_assert_valid_real_normal3d(THIS_FILE, 2309, &marker_list->effect_vectors[effect_marker_index].forward);

	result->node_index = marker_list->node_index;
	if (marker_list->node_matrix)
	{
		matrix4x3_inverse_transform_point(marker_list->node_matrix, &marker_list->effect_vectors[effect_marker_index].position, &point);
		matrix4x3_inverse_transform_normal(marker_list->node_matrix, &marker_list->effect_vectors[effect_marker_index].forward, &forward);
	}
	else
	{
		point = marker_list->effect_vectors[effect_marker_index].position;
		forward = marker_list->effect_vectors[effect_marker_index].forward;
	}

	match_assert_valid_real_normal3d(THIS_FILE, 2324, &forward);
	perpendicular3d(&forward, &up);
	normalize3d(&up);
	matrix4x3_from_point_and_vectors(&result->node_matrix, &point, &forward, &up);
}

bool effect_compute_scenario_location(effect_datum *effect)
{
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

	match_assert(THIS_FILE, 2338, effect_definition);
	effect_location_datum const *location = NULL;

	for (long location_index = 0; location_index < effect_definition->locations.count; location_index++)
	{
		long location_datum_index = effect->location_datum_indices[location_index];

		if (location_datum_index != NONE)
		{
			location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent);
			break;
		}
	}

	if (location)
	{
		scenario_location_from_point(&effect->location, &location->matrix.position);
	}
	else
	{
		scenario_location_clear(&effect->location);
	}
	match_assert(THIS_FILE, 2362, (effect->location.cluster_index!=NONE)==(effect->location.leaf_index!=NONE));

	return effect->location.cluster_index != NONE;
}

static void effect_render(long effect_index, long user_index)
{
	effect_datum *effect = effect_get(effect_index);

	if (effect->flags.test(_effect_in_duration_bit)
		&& !effect->flags.test(_effect_stopped_bit)
		&& !effect->flags.test(_effect_invisible_bit)
		&& !effect->flags.test(_effect_deleted_bit))
	{
		effect_generate_lens_flares(effect, effect_index);
		effect_generate_beams(effect);
	}
}

__declspec(noinline) void effect_particle_system_cache_initialize(effect_datum *effect)
{
	for (long index = 0; index < NUMBEROF(effect->particle_system_cache); index++)
	{
		s_effect_particle_system_cache_entry *entry = &effect->particle_system_cache[index];

		entry->particle_system_definition = NULL;
		entry->particle_system_index = NONE;
	}
}

bool effect_particle_system_cache_free_space(long effect_index)
{
	effect_datum *effect = effect_get(effect_index);
	bool success = false;

	for (long index = 0; index < NUMBEROF(effect->particle_system_cache); index++)
	{
		s_effect_particle_system_cache_entry *entry = &effect->particle_system_cache[index];

		if (entry->particle_system_index == NONE && entry->particle_system_definition == NULL)
		{
			success = true;
			break;
		}
	}

	if (!success)
	{
		error(_error_category_effects, _error_silent, "effect %s is out of particle system cache space", tag_get_name(effect->definition_index));
	}

	return success;
}

void effect_particle_system_cache_add(long effect_index, c_particle_system_definition const *particle_system_definition, long particle_system_index)
{
	effect_datum *effect = effect_get(effect_index);
	bool success = false;

	match_assert(THIS_FILE, 2477, effect_particle_system_cache_query(effect, particle_system_definition) == NULL);

	for (long index = 0; index < NUMBEROF(effect->particle_system_cache); index++)
	{
		s_effect_particle_system_cache_entry *entry = &effect->particle_system_cache[index];

		if (entry->particle_system_index == NONE && entry->particle_system_definition == NULL)
		{
			entry->particle_system_index = particle_system_index;
			entry->particle_system_definition = particle_system_definition;
			success = true;
			break;
		}
	}

	match_vassert(THIS_FILE, 2492, success, "failed to add a particle system to the effects cache, fatal");
}

static c_particle_system *effect_particle_system_cache_query(effect_datum *effect, c_particle_system_definition const *particle_system_definition)
{
	c_particle_system *particle_system = NULL;

	for (long index = 0; index < NUMBEROF(effect->particle_system_cache); index++)
	{
		s_effect_particle_system_cache_entry *entry = &effect->particle_system_cache[index];

		if (entry->particle_system_definition == particle_system_definition)
		{
			particle_system = c_particle_system::get(entry->particle_system_index);
			break;
		}
	}

	return particle_system;
}

__declspec(noinline) bool effect_allowed_by_environment(short environment, location const *location, real_point3d const *world_point)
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
		match_unreachable(THIS_FILE, 1904);
		break;
	}

	return allowed;
}

c_particle_system *effect_create_particle_system(long effect_index, long particle_system_index)
{
	effect_datum *effect = effect_get(effect_index);
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);
	c_particle_system_definition const *particle_system_definition = TAG_BLOCK_GET_ELEMENT(&event_definition->particle_systems, particle_system_index, c_particle_system_definition);
	e_effect_first_person first_person = effect_get_first_person(effect);
	c_particle_system *result = NULL;

	match_assert(THIS_FILE, 2646, particle_system_definition);

	if (effect_particle_system_allowed(effect, particle_system_definition, first_person))
	{
		effect_location_datum const *location;
		long location_index = particle_system_definition->get_location_index();

		if (location_index != NONE)
		{
			long location_datum_index = effect->location_datum_indices[location_index];

			location = effect_location_get_next_instance(effect, &location_datum_index, particle_system_definition->get_camera_mode());
			if (location && effect_allowed_by_environment(particle_system_definition->get_environment(), &effect->location, &location->matrix.position))
			{
				long particle_system_datum_index = c_particle_system::create(particle_system_definition, effect_index, effect->definition_index, particle_system_index, effect->event_index);

				if (particle_system_datum_index != NONE)
				{
					result = c_particle_system::get(particle_system_datum_index);
					result->restart(effect->event_duration);
					result->add_to_list(&effect->first_particle_system_index, &effect->last_particle_system_index);
					result->set_location_index(location_index);
					effect_pulse_particle_system(effect, result, particle_system_definition, 0.0f, 0.0f, particle_system_definition->get_coordinate_system() ? true : false);
				}
			}
		}
	}

	return result;
}

long effect_get_next_event_index(effect_datum const *effect)
{
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

	match_assert(THIS_FILE, 2730, effect_definition);

	long loop_start_index = effect_definition->loop_start_index;
	long loop_stop_index = effect_definition->events.count - 1;
	long next_event_index = effect->event_index;
	bool done = false;

	if (effect_is_looping(effect) && loop_start_index == NONE)
	{
		loop_start_index = 0;
	}

	while (!done)
	{
		done = true;
		if (effect_is_looping(effect) && next_event_index == loop_stop_index && loop_start_index != NONE)
		{
			next_event_index = loop_start_index;
		}
		else
		{
			next_event_index++;
		}

		if (next_event_index < effect_definition->events.count)
		{
			effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, next_event_index, effect_event_definition);

			if (event_definition->skip_fraction > 0.0f
				&& _real_random(effect_get_random_seed(effect->definition_index), NULL, THIS_FILE, 2768) < TAG_BLOCK_GET_ELEMENT(&effect_definition->events, next_event_index, effect_event_definition)->skip_fraction)
			{
				done = false;
			}
		}
	}

	return next_event_index;
}

static bool effect_part_allowed_by_disposition(bool effect_is_nonviolent, short part_disposition)
{
	bool result;

	if (effect_is_nonviolent)
	{
		result = part_disposition != _effect_disposition_violent;
	}
	else
	{
		result = part_disposition != _effect_disposition_nonviolent;
	}

	return result;
}

void effect_generate_part(effect_datum const *effect, effect_part_definition const *part_definition, effect_location_datum *location, bool never_attached, real_point3d const *world_point, real_vector3d const *world_forward, real_vector3d const *world_up, real scale)
{
	switch (part_definition->runtime_tag_reference_base_class_tag)
	{
	case DAMAGE_EFFECT_DEFINITION_TAG:
	{
		s_damage_data damage_data;

		damage_data_new(&damage_data, part_definition->reference.index);
		damage_data.damage_owner = effect->damage_owner;
		damage_data.scale = scale;
		damage_data.location = effect->location;
		damage_data.origin = damage_data.epicenter = *world_point;
		damage_data.direction = *world_forward;
		damage_data.area_of_effect_forward = *world_forward;

		if (!effect->flags.test(_effect_cannot_apply_damage_bit))
		{
			/* the test has no effect */
		}

		area_of_effect_cause_damage(&damage_data, NONE);
		break;
	}
	case OBJECT_DEFINITION_TAG:
	{
		object_placement_data data;

		object_placement_data_new(&data, part_definition->reference.index, effect->object_index, &effect->damage_owner);
		if (simulation_query_object_placement(&data))
		{
			real_vector3d direction;
			long object_index;

			data.position = *world_point;
			data.forward = *world_forward;
			data.up = *world_up;
			effect_random_translational_velocity(
				get_random_seed_address(),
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
				get_random_seed_address(),
				effect,
				&data.angular_velocity,
				part_definition->angular_velocity_lower_bound,
				part_definition->angular_velocity_upper_bound,
				part_definition->a_scales,
				part_definition->b_scales);

			object_index = object_new(&data);
			if (object_index != NONE)
			{
				object_set_garbage(object_index, true, 0);
				simulation_action_object_create(object_index);
			}
			else
			{
				error(_error_silent, "effect %s couldn't create object %s", tag_get_name(effect->definition_index), tag_get_name(part_definition->reference.index));
			}
		}
		break;
	}
	case SOUND_DEFINITION_TAG:
		if (effect->object_index != NONE && !never_attached)
		{
			object_impulse_sound_new(
				effect->object_index,
				part_definition->reference.index,
				EFFECT_LOCATION_NODE_INDEX(location->node_designator),
				&location->matrix.position,
				&location->matrix.forward,
				scale);
		}
		else
		{
			s_sound_location sound_location;

			sound_location.position = *world_point;
			sound_location.quantized_forward = game_sound_quantize_normal3d(world_forward);
			sound_location.translational_velocity = *global_zero_vector3d;
			sound_location.game_location = effect->location;
			unattached_impulse_sound_new(part_definition->reference.index, &sound_location, scale);
		}
		break;
	case LIGHT_DEFINITION_TAG:
		if (effect->object_index != NONE && !never_attached)
		{
			light_new_unattached(
				part_definition->reference.index,
				effect->object_index,
				EFFECT_LOCATION_NODE_INDEX(location->node_designator),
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
		if (part_definition->flags.test(_effect_part_definition_draw_regardless_of_distance_bit) ||
			active_user_close_to_point_not_deterministic(world_point, effect_decal_maximum_distance, _adjust_for_fov_scale) ||
			_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 3734) < effect_distant_decal_chance)
		{
			real_vector3d cast_vector;
			real_vector3d direction;

			effect_random_translational_velocity(
				get_local_random_seed_address(),
				effect,
				world_forward,
				&direction,
				&cast_vector,
				part_definition->velocity_lower_bound,
				part_definition->velocity_upper_bound,
				part_definition->velocity_cone_angle,
				part_definition->a_scales,
				part_definition->b_scales);
			decal_new(part_definition->reference.index, world_point, &cast_vector, _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3745, part_definition->radius_modifier_lower_bound, part_definition->radius_modifier_upper_bound), false, NONE, NULL, g_effect_creation_collision);
		}
		break;
	case COLONY_DEFINITION_TAG:
		colony_new(part_definition->reference.index, world_point, _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3753, part_definition->radius_modifier_lower_bound, part_definition->radius_modifier_upper_bound));
		break;
	case LENS_FLARE_DEFINITION_TAG:
	case LIGHT_VOLUME_DEFINITION_TAG:
	case LIQUID_DEFINITION_TAG:
		break;
	case CHARACTER_DEFINITION_TAG:
		if (part_definition->reference.index != NONE && !EFFECT_LOCATION_IS_FIRST_PERSON(location->node_designator))
		{
			ai_handle_effect_creation(
				part_definition->reference.index,
				(short)game_seconds_to_ticks_round(effect->event_duration),
				effect->object_index,
				EFFECT_LOCATION_NODE_INDEX(location->node_designator),
				part_definition->velocity_lower_bound,
				part_definition->velocity_upper_bound,
				&location->matrix);
		}
		break;
	default:
	{
		static bool warned = false;

		if (!warned)
		{
			error(_error_silent, "effect_generate_part called with unsupported tag type");
			warned = true;
		}
		break;
	}
	}
}

static void effect_random_angular_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d *angular_velocity, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags)
{
	real magnitude = effect_real_random_range(seed, effect, lower_bound, upper_bound, a_scale_flags, b_scale_flags, _effect_angular_velocity_bit);

	if (magnitude != 0.0f)
	{
		_random_direction3d(seed, NULL, THIS_FILE, 1869, angular_velocity);
		angular_velocity->i *= magnitude;
		angular_velocity->j *= magnitude;
		angular_velocity->k *= magnitude;
	}
	else
	{
		*angular_velocity = *global_zero_vector3d;
	}
}

__declspec(noinline) void effect_restart_particle_systems(effect_datum *effect)
{
	long particle_system_index = effect->first_particle_system_index;

	while (particle_system_index != NONE)
	{
		c_particle_system *particle_system = c_particle_system::get(particle_system_index);

		if (particle_system->get_event_index() == effect->event_index)
		{
			particle_system->restart(effect->event_duration);
		}
		else if (particle_system->get_event_index() == effect->last_event_index)
		{
			particle_system->disable();
		}

		particle_system_index = particle_system->get_next_sibling();
	}
}

effect_location_datum *effect_location_get_next_instance(effect_datum const *effect, long *location_datum_index, short camera_mode)
{
	effect_location_datum *location = NULL;

	match_assert(THIS_FILE, 3843, effect);
	match_assert(THIS_FILE, 3844, location_datum_index);

	if (*location_datum_index != NONE)
	{
		location = DATUM_GET(effect_location_data, *location_datum_index, effect_location_datum);
		*location_datum_index = location->next_instance_location_index;

		bool want_first_person;
		bool first_person = EFFECT_LOCATION_IS_FIRST_PERSON(location->node_designator);

		want_first_person = false;

		switch (camera_mode)
		{
		case _effect_camera_mode_first_person_only:
			want_first_person = true;
			break;
		case _effect_camera_mode_both:
			want_first_person = first_person;
			break;
		}

		if (first_person != want_first_person)
		{
			location = effect_location_get_next_instance(effect, location_datum_index, camera_mode);
		}
	}

	return location;
}

void effect_add_particle_system(long effect_index, long particle_system_index)
{
	effect_datum *effect = effect_get(effect_index);
	c_particle_system *particle_system = c_particle_system::get(particle_system_index);

	particle_system->add_to_list(&effect->first_particle_system_index, &effect->last_particle_system_index);
}

bool effect_get_first_person(long location_datum_index)
{
	effect_location_datum const *location = (effect_location_datum *)datum_try_and_get(effect_location_data, location_datum_index);

	return location != NULL && EFFECT_LOCATION_IS_FIRST_PERSON(location->node_designator);
}

long effect_get_first_person_user_index(long effect_index)
{
	effect_datum const *effect = effect_get(effect_index);

	return effect->first_person_user_index;
}

bool effect_attached_to_user(long effect_index, long user_index)
{
	bool result = false;
	effect_datum const *effect = effect_get(effect_index);
	long player_index = player_index_from_unit_index(effect->object_index);

	if (player_index != NONE)
	{
		result = player_get(player_index)->user_index == user_index;
	}

	return result;
}

bool effect_get_visible(long effect_index)
{
	effect_datum const *effect = effect_get(effect_index);

	return !effect->flags.test(_effect_invisible_bit);
}

bool effect_get_valid(long effect_index)
{
	return datum_try_and_get(effect_data, effect_index) != NULL;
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

real_point2d const *effect_get_impact_size(long effect_index)
{
	effect_datum const *effect = effect_get(effect_index);

	return &effect->impact_size;
}

real_vector3d const *effect_get_velocity(long effect_index)
{
	effect_datum const *effect = effect_get(effect_index);

	return &effect->velocity;
}

bool user_is_first_person(long user_index)
{
	bool is_first_person = false;

	if (user_index != NONE && director_get_perspective(user_index) == _director_perspective_first_person)
	{
		is_first_person = true;
	}

	return is_first_person;
}

c_particle_system_definition const *effect_get_particle_system_definition(long effect_index, long event_index, long particle_system_index)
{
	effect_datum const *effect = effect_get(effect_index);
	effect_definition const *effect_definition = (::effect_definition *)tag_get(EFFECT_DEFINITION_TAG, effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, event_index, effect_event_definition);

	return TAG_BLOCK_GET_ELEMENT(&event_definition->particle_systems, particle_system_index, c_particle_system_definition);
}

void effects_object_model_state_changed(long object_index)
{
	object_datum *object = object_get(object_index);
	long attachment_count;
	s_object_attachment const *object_attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 4269, object)->object.attachments, sizeof(s_object_attachment), &attachment_count);

	for (long attachment_index = 0; attachment_index < attachment_count; attachment_index++)
	{
		if (object_attachments[attachment_index].attachment_type == _object_attachment_type_effect)
		{
			long effect_index = object_attachments[attachment_index].attachment_index;
			effect_datum const *effect = (effect_datum *)datum_try_and_get(effect_data, effect_index);

			if (effect != NULL)
			{
				effect_build_locations(effect_index, effect->object_index, effect->first_person_user_index, NULL, 0, NONE);
			}
			break;
		}
	}
}

e_effect_first_person effect_get_first_person(effect_datum const *effect)
{
	e_effect_first_person first_person = _effect_not_first_person;

	if (effect->first_person_user_index != NONE && user_is_first_person(effect->first_person_user_index))
	{
		first_person = _effect_first_person;
	}

	return first_person;
}

__declspec(noinline) bool effect_particle_system_allowed(effect_datum const *effect, c_particle_system_definition const *particle_system_definition, e_effect_first_person first_person)
{
	bool allowed = true;

	allowed = allowed && effect_part_allowed_by_disposition(effect->flags.test(_effect_nonviolent_bit), particle_system_definition->get_disposition());
	if (players_user_active_count() == 1)
	{
		allowed = allowed && (particle_system_definition->get_camera_mode() != _effect_camera_mode_third_person_only || first_person == _effect_not_first_person);
		allowed = allowed && (particle_system_definition->get_camera_mode() != _effect_camera_mode_first_person_only || first_person == _effect_first_person);
	}

	return allowed;
}

void effect_build_locations(long effect_index, long object_index, long first_person_user_index, s_effect_vector const *effect_vectors, long effect_vector_count, long node_index);
real effect_scale(effect_datum const *effect, real value, unsigned long a_scale_flags, unsigned long b_scale_flags, short bit_index);


void verify_creation_data(s_effect_creation_data const *creation_data)
{
	match_assert(THIS_FILE, 432, creation_data);

	if (creation_data->effect_vector_count == 0)
	{
		match_assert(THIS_FILE, 436, creation_data->effect_vectors == NULL);
	}
	else
	{
		match_assert(THIS_FILE, 440, creation_data->effect_vectors != NULL);
	}

	for (long effect_vector_index = 0; effect_vector_index < creation_data->effect_vector_count; effect_vector_index++)
	{
		match_assert(THIS_FILE, 445, creation_data->effect_vectors[effect_vector_index].name != _string_id_empty_string);
		match_assert(THIS_FILE, 446, creation_data->effect_vectors[effect_vector_index].name != _string_id_replace);

		for (long effect_vector_index_b = effect_vector_index + 1; effect_vector_index_b < creation_data->effect_vector_count; effect_vector_index_b++)
		{
			match_assert(THIS_FILE, 451, creation_data->effect_vectors[effect_vector_index].name != creation_data->effect_vectors[effect_vector_index_b].name);
		}
	}

	match_assert_valid_real_vector3d(THIS_FILE, 455, &creation_data->translational_velocity);
	match_assert(THIS_FILE, 456, string_id_get_string_const(creation_data->scale_a_function_reference) != NULL);
	match_assert(THIS_FILE, 457, string_id_get_string_const(creation_data->scale_b_function_reference) != NULL);
}

void effects_notify_first_person(long user_index, long object_index, bool first_person)
{
	match_assert(THIS_FILE, 1600, user_index>=0 && user_index<k_number_of_users);
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 1602, first_person_weapon_validate_weapon_index(user_index, object_index));
#endif

	for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_datum *effect = effect_get(effect_index);

		if (first_person)
		{
			if (effect->object_index == object_index && effect->flags.test(_effect_potentially_first_person_bit))
			{
				match_assert(THIS_FILE, 1638, effect->first_person_user_index==NONE);

				effect->first_person_user_index = user_index;
				effect_build_locations(effect_index, effect->object_index, effect->first_person_user_index, NULL, 0, NONE);
			}
		}
		else if (effect->first_person_user_index == user_index && effect->object_index == object_index)
		{
			effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

			match_assert(THIS_FILE, 1652, effect_definition);

			for (long location_index = 0; location_index < effect_definition->locations.count; location_index++)
			{
				long *location_datum_index = &effect->location_datum_indices[location_index];

				while (*location_datum_index != NONE)
				{
					effect_location_datum *location = effect_location_get(*location_datum_index);

					if (EFFECT_LOCATION_IS_FIRST_PERSON(location->node_designator))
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

			match_assert(THIS_FILE, 1680, effect->flags.test(_effect_potentially_first_person_bit));
		}
	}
}

void effect_set_event(long effect_index, short event_index)
{
	effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

		match_assert(THIS_FILE, 2055, effect_definition);

		if (event_index >= 0 && event_index < effect_definition->events.count)
		{
			effect_event_definition const *event = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, event_index, effect_event_definition);

			effect->flags.set(_effect_in_duration_bit, false);
			effect->event_index = event_index;
			effect->event_time = 0.0f;
			if (event->delay_lower_bound == event->delay_upper_bound)
			{
				effect->event_duration = event->delay_lower_bound;
			}
			else
			{
				effect->event_duration = _real_random_range(effect_get_random_seed(effect->definition_index), NULL, THIS_FILE, 2072,
					event->delay_lower_bound, event->delay_upper_bound);
			}
			effect_restart_particle_systems(effect);
		}
	}
}

void verify_effect(effect_datum *effect)
{
	if (effect->first_person_user_index != NONE)
	{
		match_assert(THIS_FILE, 2395, effect->first_person_user_index>=0 && effect->first_person_user_index<k_number_of_users);
		match_assert(THIS_FILE, 2396, effect->flags.test(_effect_potentially_first_person_bit));
#ifndef TAG_BUILD
		match_assert(THIS_FILE, 2398, first_person_weapon_validate_weapon_index(effect->first_person_user_index, effect->object_index));
#endif
	}
	else if (effect->object_index != NONE)
	{
#ifndef TAG_BUILD
		if (effect->flags.test(_effect_potentially_first_person_bit))
		{
			long user_index = first_person_weapon_get_user_index(effect->object_index);

			if (user_index != NONE)
			{
				match_assert(THIS_FILE, 2414, !first_person_weapon_validate_weapon_index(effect->first_person_user_index, effect->object_index));
			}
		}
#endif
	}
	else if (!effect->flags.test(_effect_deleted_bit))
	{
		match_assert(THIS_FILE, 2423, !effect->flags.test(_effect_potentially_first_person_bit));
	}
}

void effect_random_translational_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d const *forward, real_vector3d *direction, real_vector3d *velocity, real lower_bound, real upper_bound, real cone_angle, unsigned long a_scale_flags, unsigned long b_scale_flags)
{
	real speed = effect_real_random_range(seed, effect, lower_bound, upper_bound, a_scale_flags, b_scale_flags, _effect_velocity_bit);

	cone_angle = effect_scale(effect, cone_angle, a_scale_flags, b_scale_flags, _effect_velocity_cone_bit) * _real_random(seed, NULL, THIS_FILE, 1837);
	*direction = *forward;

	if (cone_angle != 0.0f)
	{
		real_vector3d random_axis;

		rotate_vector_about_axis(direction, _random_direction3d(seed, NULL, THIS_FILE, 1846, &random_axis), sine(cone_angle), cosine(cone_angle));
	}

	velocity->i = direction->i * speed;
	velocity->j = direction->j * speed;
	velocity->k = direction->k * speed;
}

real effect_real_random_range(unsigned long *seed, effect_datum const *effect, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags, short first_bit_index)
{
	real scaled_lower_bound = effect_scale(effect, lower_bound, a_scale_flags, b_scale_flags, first_bit_index);
	real scaled_range = effect_scale(effect, upper_bound - lower_bound, a_scale_flags, b_scale_flags, first_bit_index + 1);

	return _real_random_range(seed, NULL, THIS_FILE, 1820, 0.0f, scaled_range) + scaled_lower_bound;
}

real effect_scale(effect_datum const *effect, real value, unsigned long a_scale_flags, unsigned long b_scale_flags, short bit_index)
{
	real scale = value;

	if (TEST_BIT(a_scale_flags, bit_index))
	{
		scale *= effect->scale_a;
	}
	if (TEST_BIT(b_scale_flags, bit_index))
	{
		scale *= effect->scale_b;
	}

	return scale;
}
