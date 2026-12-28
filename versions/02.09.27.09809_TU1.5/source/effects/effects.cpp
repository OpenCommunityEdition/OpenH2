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
#ifdef OPENH2_NATIVE
/* port: validate effect references in the active map. */
#include "cache/cache_file_tag_blocks.h"
#endif
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\effects\\effects.cpp"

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
	_effect_nonviolent_bit,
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
	c_static_array<long, MAXIMUM_EFFECT_LOCATIONS> location_datum_indices;
	long first_particle_system_index;
	long last_particle_system_index;
	unsigned long lightmap_color;
	unsigned long diffuse_texture_color;
	byte unknown10c[0x4];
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
static bool effects_object_is_corpse(long object_index);
static void verify_creation_data(s_effect_creation_data const *creation_data);
static bool effect_in_player_range(s_effect_creation_data const *creation_data);
static void effect_update_render(long effect_index, real dt);
static long effect_update_particle_system(long effect_index, long particle_system_index, real dt);
static void effect_stop_looping_sound(effect_datum *effect);
static void effect_stop_attached_liquids(effect_datum *effect);
static void effect_start(long effect_index);
static void effect_destroy(long effect_index);
static void effect_delete_locations(long effect_index);
static void effect_delete_particle_systems(effect_datum *effect);
static void effect_detach(long effect_index);
static long effect_allocate(long definition_index, s_damage_owner const *damage_owner, bool deterministic);
static bool delete_one_non_deterministic_effect(void);
static void impulse_effect_initialize(effect_datum *effect, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field);
static void effect_set_event(long effect_index, short event_index);
static unsigned long *effect_get_random_seed(long effect_definition_index);
static void effect_build_locations(long effect_index, long object_index, long first_person_user_index, s_effect_vector const *effect_vectors, long effect_vector_count, long node_index);
static long find_string_id_from_effect_vector_list(string_id string, long count, s_effect_vector const *list);
static long effect_build_location(effect_datum *effect, object_marker const *marker, short location_index, bool first_person_weapon);
static void effect_marker_list_get_marker(object_marker *result, effect_marker_list const *marker_list, short effect_marker_index);
static bool effect_compute_scenario_location(effect_datum *effect);
static void effect_render(long effect_index, long user_index);
static void effect_particle_system_cache_initialize(effect_datum *effect);
static c_particle_system *effect_particle_system_cache_query(effect_datum *effect, c_particle_system_definition const *particle_system_definition);
static real_matrix4x3 const *effect_get_transformed_location_world_or_local(effect_datum *effect, effect_location_datum *location, real_matrix4x3 *storage, bool local);
static void effect_update(long effect_index, real dt);
#ifdef DEBUG
static void verify_effect(effect_datum *effect);
#else
#define verify_effect(effect) ((void)0)
#endif
static bool effect_update_time(long effect_index, real dt);
static void effect_pulse_particle_systems(long effect_index, real last_event_time, real dt);
static void effect_pulse_particle_system(effect_datum *effect, c_particle_system *particle_system, c_particle_system_definition const *particle_system_definition, real last_event_time, real dt, bool local_space);
static bool effect_allowed_by_environment(short environment, location const *location, real_point3d const *world_point);
static c_particle_system *effect_create_particle_system(long effect_index, long particle_system_index);
static long effect_get_next_event_index(effect_datum const *effect);
static bool effect_update_object(long effect_index);
static bool object_should_create_effects(long object_index, long parent_object_index);
static bool effect_update_visibility(long effect_index);
static bool effect_update_destruction(long effect_index);
static void effect_generate_lens_flares(effect_datum *effect, long effect_index);
static void effect_generate_beams(effect_datum *effect);
static void effect_generate_accelerations(effect_datum *effect);
static void effect_generate_parts(effect_datum *effect);
static real effect_scale(effect_datum const *effect, real value, unsigned long a_scale_flags, unsigned long b_scale_flags, short bit_index);
static bool effect_part_allowed_by_disposition(bool effect_is_nonviolent, short part_disposition);
static void effect_generate_part(effect_datum const *effect, effect_part_definition const *part_definition, effect_location_datum *location, bool never_attached, real_point3d const *world_point, real_vector3d const *world_forward, real_vector3d const *world_up, real scale);
static void effect_random_translational_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d const *forward, real_vector3d *direction, real_vector3d *velocity, real lower_bound, real upper_bound, real cone_angle, unsigned long a_scale_flags, unsigned long b_scale_flags);
static real effect_real_random_range(unsigned long *seed, effect_datum const *effect, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags, short first_bit_index);
static void effect_random_angular_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d *angular_velocity, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags);
static void effect_restart_particle_systems(effect_datum *effect);
static effect_location_datum *effect_location_get_next_instance(effect_datum const *effect, long *location_datum_index, short camera_mode);
static void effect_get_node_matrix(effect_datum *effect, short node_designator, real_matrix4x3 *node_matrix);
static void effect_get_node_matrix_world_or_local(effect_datum *effect, short node_designator, real_matrix4x3 *node_matrix, bool local_space);
static e_effect_first_person effect_get_first_person(effect_datum const *effect);
static bool effect_particle_system_allowed(effect_datum const *effect, c_particle_system_definition const *particle_system_definition, e_effect_first_person first_person);
static real_matrix4x3 const *effect_get_transformed_location(effect_datum *effect, effect_location_datum *location, real_matrix4x3 *storage);
static bool effect_handle_deleted_object(long effect_index);
static bool visible_sky_effect(effect_datum *effect);
static void effect_update_lighting_samples(effect_datum *effect, long object_index, s_effect_creation_data *creation_data, bool force_sample);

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

void effects_initialize(void)
{
	effect_data = data_new("effect", MAXIMUM_EFFECTS_PER_MAP, sizeof(effect_datum), 0, THIS_FILE, 306, g_gamestate_allocation);
	effect_location_data = data_new("effect location", MAXIMUM_EFFECT_LOCATIONS_PER_MAP, sizeof(effect_location_datum), 0, THIS_FILE, 307, g_gamestate_allocation);

	if (effect_data && effect_location_data)
	{
	}
	else
	{
		match_vassert(THIS_FILE, 315, false, "couldn't allocate effect globals");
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

#ifdef OPENH2_NATIVE
/* port: every event shares the fixed location array in effect_datum. */
bool effect_locations_valid(effect_definition const *definition, long size)
{
	if (!definition || size < (long)sizeof(*definition) || (unsigned long)definition % alignof(effect_definition) ||
		definition->locations.count > MAXIMUM_EFFECT_LOCATIONS ||
		!cache_file_tag_block_valid<effect_location_definition>(definition->locations) ||
		definition->events.count > SHORT_MAX || !cache_file_tag_block_valid<effect_event_definition>(definition->events))
		return false;

	long count = definition->locations.count;
	if (definition->looping_sound.index != NONE && definition->looping_sound_location_index != NONE &&
		!VALID_INDEX(definition->looping_sound_location_index, count))
		return false;

	for (long i = 0; i < definition->events.count; i++)
	{
		effect_event_definition const *event = TAG_BLOCK_GET_ELEMENT(&definition->events, i, effect_event_definition const);
		if (!cache_file_tag_block_valid<effect_part_definition>(event->parts) ||
			!cache_file_tag_block_valid<effect_acceleration_definition>(event->accelerations) ||
			!cache_file_tag_block_valid<c_beam_definition>(event->beams) ||
			!cache_file_tag_block_valid<c_particle_system_definition>(event->particle_systems))
			return false;
		for (long j = 0; j < event->parts.count; j++)
		{
			long index = TAG_BLOCK_GET_ELEMENT(&event->parts, j, effect_part_definition const)->location_index;
			if (index != NONE && !VALID_INDEX(index, count))
				return false;
		}
		for (long j = 0; j < event->accelerations.count; j++)
		{
			long index = TAG_BLOCK_GET_ELEMENT(&event->accelerations, j, effect_acceleration_definition const)->location_index;
			if (index != NONE && !VALID_INDEX(index, count))
				return false;
		}
		for (long j = 0; j < event->beams.count; j++)
		{
			long index = TAG_BLOCK_GET_ELEMENT(&event->beams, j, c_beam_definition const)->get_location_index();
			if (!VALID_INDEX(index, count))
				return false;
		}
		for (long j = 0; j < event->particle_systems.count; j++)
		{
			long index = TAG_BLOCK_GET_ELEMENT(&event->particle_systems, j, c_particle_system_definition const)->get_location_index();
			if (index != NONE && !VALID_INDEX(index, count))
				return false;
		}
	}
	return true;
}
#endif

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

void effect_creation_data_initialize(s_effect_creation_data *effect_creation_data)
{
	csmemset(effect_creation_data, 0, sizeof(s_effect_creation_data));

	effect_creation_data->definition_index = NONE;
	effect_creation_data->node_index = NONE;
	effect_creation_data->object_index = NONE;
	effect_creation_data->scale_a_function_reference = _string_id_empty_string;
	effect_creation_data->scale_b_function_reference = _string_id_empty_string;
	effect_creation_data->scale_a = 1.0f;
	effect_creation_data->scale_b = 1.0f;
	effect_creation_data->change_color_reference = 0;
	effect_creation_data->damage_owner.damage_owner_object_index = NONE;
	effect_creation_data->damage_owner.damage_owner_player_index = NONE;
	effect_creation_data->damage_owner.damage_owner_team_index = NONE;
	effect_creation_data->input_marker_name = _string_id_empty_string;
	effect_creation_data->lightmap_color = 0xFF808080;
	effect_creation_data->diffuse_texture_color = 0xFF808080;
	effect_creation_data->collision = NULL;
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

void effects_dispose_from_old_structure_bsp(void)
{
}

long effect_new_from_creation_data(s_effect_creation_data *creation_data)
{
	long effect_index = NONE;

	verify_creation_data(creation_data);

	if (effects_enable)
	{
		bool deterministic = creation_data->flags.test(_effect_creation_create_deterministic_bit);

		if (deterministic || effect_in_player_range(creation_data))
		{
			effect_index = effect_allocate(creation_data->definition_index, &creation_data->damage_owner, deterministic);

			if (effect_index != NONE)
			{
				effect_datum *effect = effect_get(effect_index);
				effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

				effect->input_marker_name = creation_data->input_marker_name;

				if (game_is_multiplayer() && game_engine_restricts_object_creation_from_effects() && creation_data->object_index != NONE)
				{
					object_datum const *object = object_get(creation_data->object_index);
					_object_definition const *object_definition = &object_definition_get(object->definition_index)->object;

					effect->flags.set(_effect_cannot_create_objects_bit, object_definition->flags.test(_object_effects_do_not_spawn_objects_in_multiplayer_bit));
				}

				if (creation_data->flags.test(_effect_creation_create_attached_bit))
				{
					match_assert(THIS_FILE, 579, creation_data->object_index!=NONE);

					long user_index = first_person_weapon_get_user_index(creation_data->object_index);

					if (object_try_and_get(creation_data->object_index))
					{
						effect->object_index = creation_data->object_index;
					}

					if (user_index != NONE && first_person_weapon_validate_weapon_index(user_index, creation_data->object_index))
					{
						effect->first_person_user_index = user_index;
					}

					effect->flags.set(_effect_potentially_first_person_bit, true);
				}
				else
				{
					effect->object_index = NONE;
					effect->velocity = creation_data->translational_velocity;
				}

				if (creation_data->flags.test(_effect_creation_create_looping_bit))
				{
					match_assert(THIS_FILE, 605, creation_data->object_index!=NONE);

					effect->flags.set(_effect_loop_bit, true);
					effect->scale_a_function_reference = creation_data->scale_a_function_reference;
					effect->scale_b_function_reference = creation_data->scale_b_function_reference;
					effect->change_color_reference = creation_data->change_color_reference;
					effect->impulse_field.translational = NULL;
					effect->impulse_field.angular = NULL;
				}
				else
				{
					match_vassert(THIS_FILE, 615, creation_data->scale_a >= 0.0f && creation_data->scale_a <= 1.0f, csnzprintf(temporary, sizeof(temporary), "scale_a %f not in [0,1]", creation_data->scale_a));
					match_vassert(THIS_FILE, 616, creation_data->scale_b >= 0.0f && creation_data->scale_b <= 1.0f, csnzprintf(temporary, sizeof(temporary), "scale_b %f not in [0,1]", creation_data->scale_b));

					impulse_effect_initialize(effect, creation_data->scale_a, creation_data->scale_b, creation_data->color, creation_data->impulse_field);
				}

				if (effect->object_index != NONE)
				{
					if (effects_corpse_nonviolent && effects_object_is_corpse(effect->object_index))
					{
						effect->flags.set(_effect_nonviolent_bit, true);
					}

					if (debug_effects_nonviolent)
					{
						object_datum const *object = object_try_and_get(effect->object_index);

						error(_error_silent, "created %sviolent %s on %s",
							effect->flags.test(_effect_nonviolent_bit) ? "non" : "",
							tag_name_strip_path(tag_get_name(creation_data->definition_index)),
							!object ? "<none>" : tag_name_strip_path(tag_get_name(object->definition_index)));
					}
				}

				effect->location_datum_indices.set_all(NONE);
				effect_build_locations(effect_index, effect->object_index, effect->first_person_user_index, creation_data->effect_vectors, creation_data->effect_vector_count, creation_data->node_index);

				if (!creation_data->flags.test(_effect_creation_create_attached_bit))
				{
					effect_compute_scenario_location(effect);
				}

				if (effect_definition->flags.test(_effect_samples_lightmap_bit) || effect_definition->flags.test(_effect_samples_diffuse_texture_bit))
				{
					effect_update_lighting_samples(effect, creation_data->object_index, creation_data, true);
				}

				if (creation_data->impact_size)
				{
					effect->impact_size = *creation_data->impact_size;
				}

				effect_start(effect_index);

				g_effect_creation_collision = creation_data->collision;

				if (effect_definition->flags.test(_effect_instant_bit) && !effect_is_looping(effect))
				{
					effect_update(effect_index, 1.0f);
				}
				else
				{
					effect_update(effect_index, 0.0f);
				}

				g_effect_creation_collision = NULL;

				if (!effect_try_and_get(effect_index))
				{
					effect_index = NONE;
				}

				goto done;
			}
		}
	}

done:
	return effect_index;
}

static bool effect_is_looping(effect_datum const *effect)
{
	bool is_looping = effect->flags.test(_effect_loop_bit) || effect->flags.test(_effect_dynamic_loop_bit);

	return is_looping;
}

static bool effects_object_is_corpse(long object_index)
{
	bool corpse = false;
	unit_datum const *biped = (unit_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_biped);

	if (biped && biped->object.damage_flags.test(_object_dead_bit))
	{
		corpse = biped->unit.time_of_death != NONE && biped->unit.time_of_death + game_seconds_integer_to_ticks(1) < game_time_get();
	}

	return corpse;
}

static void verify_creation_data(s_effect_creation_data const *creation_data)
{
	match_assert(THIS_FILE, 514, creation_data);

	if (creation_data->effect_vector_count == 0)
	{
		match_assert(THIS_FILE, 518, creation_data->effect_vectors == NULL);
	}
	else
	{
		match_assert(THIS_FILE, 522, creation_data->effect_vectors != NULL);
	}

	for (long effect_vector_index = 0; effect_vector_index < creation_data->effect_vector_count; effect_vector_index++)
	{
		match_assert(THIS_FILE, 527, creation_data->effect_vectors[effect_vector_index].name != _string_id_empty_string);
		match_assert(THIS_FILE, 528, creation_data->effect_vectors[effect_vector_index].name != _string_id_replace);

		for (long effect_vector_index_b = effect_vector_index + 1; effect_vector_index_b < creation_data->effect_vector_count; effect_vector_index_b++)
		{
			match_assert(THIS_FILE, 533, creation_data->effect_vectors[effect_vector_index].name != creation_data->effect_vectors[effect_vector_index_b].name);
		}
	}

	match_assert_valid_real_vector3d(THIS_FILE, 537, &creation_data->translational_velocity);
	match_assert(THIS_FILE, 538, string_id_get_string_const(creation_data->scale_a_function_reference) != NULL);
	match_assert(THIS_FILE, 539, string_id_get_string_const(creation_data->scale_b_function_reference) != NULL);
}

static bool effect_in_player_range(s_effect_creation_data const *creation_data)
{
	bool play = true;

	match_assert(THIS_FILE, 708, creation_data!=NULL);

	if (creation_data->definition_index != NONE && creation_data->collision && creation_data->collision->location.cluster_index != NONE && !cinematic_in_progress())
	{
		effect_definition const *definition = effect_definition_get(creation_data->definition_index);
		real always_play_distance = definition->always_play_distance;
		real never_play_distance = definition->never_play_distance;

		if (always_play_distance != 0.0f && never_play_distance != 0.0f)
		{
			real best_distance_squared = k_real_max;

			for (long user_index = 0; user_index < k_number_of_users; user_index++)
			{
				s_observer_result const *result = observer_try_and_get_camera(user_index);

				if (result)
				{
					real distance_squared = distance_squared3d(&result->position, &creation_data->collision->point);

					if (best_distance_squared > distance_squared)
					{
						best_distance_squared = distance_squared;
					}
				}
			}

			if (always_play_distance * always_play_distance > best_distance_squared)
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

				match_assert(THIS_FILE, 751, clusters_bit_vector!=NULL);
				match_assert(THIS_FILE, 752, IN_RANGE(creation_data->collision->location.cluster_index, 0, MAXIMUM_CLUSTERS_PER_STRUCTURE));

				play = BIT_VECTOR_TEST_FLAG(clusters_bit_vector, creation_data->collision->location.cluster_index);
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
	match_assert_valid_real_normal3d(THIS_FILE, 793, forward);
	match_assert_valid_real_normal3d(THIS_FILE, 794, normal);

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
		match_assert_valid_real_normal3d(THIS_FILE, 830, &effect_vectors[effect_vector_index].forward);
	}
}

long effect_new_from_point_vector(long definition_index, real_point3d const *point, real_vector3d const *forward, real_vector3d const *normal, e_match_all_markers match_all_markers, e_effect_deterministic deterministic)
{
	long effect_index = NONE;

	if (definition_index != NONE && point)
	{
		long effect_vector_count = k_common_effect_vector_count;
		s_effect_vector effect_vectors[k_common_effect_vector_count + 1];

		build_common_effect_vectors(point, forward, normal, effect_vectors);

		if (match_all_markers == _match_all_markers)
		{
			effect_vectors[k_common_effect_vector_count].position = *point;
			effect_vectors[k_common_effect_vector_count].forward = *forward;
			effect_vectors[k_common_effect_vector_count].name = _string_id_any;
			effect_vector_count++;
		}

		/* The index of the new effect is not returned. */
		effect_new_unattached_from_markers_lite(definition_index, NULL, effect_vector_count, effect_vectors, deterministic);
	}

	return effect_index;
}

long effect_new_looping(long definition_index, long object_index, string_id scale_a_function_reference, string_id scale_b_function_reference, short change_color_reference)
{
	s_effect_creation_data creation_data;
	s_effect_vector effect_vectors[k_gravity_effect_vector_count];

	if (object_index != NONE)
	{
		match_assert(THIS_FILE, 886, change_color_reference>=0 && change_color_reference<NUMBER_OF_CHANGE_COLOR_REFERENCES);
	}

	effect_creation_data_initialize(&creation_data);

	creation_data.definition_index = definition_index;
	creation_data.object_index = object_index;
	creation_data.flags.set(_effect_creation_create_looping_bit, true);
	creation_data.flags.set(_effect_creation_create_deterministic_bit, true);
	creation_data.flags.set(_effect_creation_create_attached_bit, true);
	creation_data.scale_a_function_reference = scale_a_function_reference;
	creation_data.scale_b_function_reference = scale_b_function_reference;
	creation_data.change_color_reference = change_color_reference;

	{
		real_point3d object_position;

		object_get_origin(object_index, &object_position);
		build_gravity_effect_vectors(&object_position, effect_vectors);
	}

	creation_data.effect_vectors = effect_vectors;
	creation_data.effect_vector_count = k_gravity_effect_vector_count;

	return effect_new_from_creation_data(&creation_data);
}

long effect_new_from_object(long definition_index, s_damage_owner const *damage_owner, long object_index, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field)
{
	s_effect_creation_data creation_data;
	s_effect_vector effect_vectors[k_gravity_effect_vector_count];

	effect_creation_data_initialize(&creation_data);

	creation_data.definition_index = definition_index;
	creation_data.object_index = object_index;
	creation_data.flags.set(_effect_creation_create_deterministic_bit, true);
	creation_data.flags.set(_effect_creation_create_attached_bit, true);
	creation_data.scale_a = scale_a;
	creation_data.scale_b = scale_b;
	creation_data.color = color;
	creation_data.impulse_field = impulse_field;

	{
		real_point3d object_position;

		object_get_origin(object_index, &object_position);
		build_gravity_effect_vectors(&object_position, effect_vectors);
	}

	creation_data.effect_vectors = effect_vectors;
	creation_data.effect_vector_count = k_gravity_effect_vector_count;

	if (damage_owner)
	{
		creation_data.damage_owner = *damage_owner;
	}

	return effect_new_from_creation_data(&creation_data);
}

long effect_new_attached_from_marker_name(long definition_index, s_damage_owner const *damage_owner, long object_index, short node_index, string_id marker_name, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field)
{
	s_effect_creation_data creation_data;
	s_effect_vector effect_vectors[k_gravity_effect_vector_count];

	effect_creation_data_initialize(&creation_data);

	creation_data.flags.set(_effect_creation_create_attached_bit, true);
	creation_data.flags.set(_effect_creation_create_deterministic_bit, true);
	creation_data.definition_index = definition_index;

	if (damage_owner)
	{
		creation_data.damage_owner = *damage_owner;
	}

	creation_data.object_index = object_index;
	creation_data.node_index = node_index;
	creation_data.input_marker_name = marker_name;
	creation_data.scale_a = scale_a;
	creation_data.scale_b = scale_b;
	creation_data.color = color;
	creation_data.impulse_field = impulse_field;

	{
		object_marker marker;

		object_get_markers_by_string_id(object_index, marker_name, &marker, 1);
		build_gravity_effect_vectors(&marker.matrix.position, effect_vectors);
	}

	creation_data.effect_vectors = effect_vectors;
	creation_data.effect_vector_count = k_gravity_effect_vector_count;

	return effect_new_from_creation_data(&creation_data);
}

long effect_new_attached_from_markers(long definition_index, s_damage_owner const *damage_owner, long object_index, short node_index, short marker_count, s_effect_vector const *effect_vectors, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field, bool looping)
{
	s_effect_creation_data creation_data;

	effect_creation_data_initialize(&creation_data);

	creation_data.flags.clear();
	creation_data.flags.set(_effect_creation_create_attached_bit, true);
	creation_data.flags.set(_effect_creation_create_deterministic_bit, true);
	creation_data.definition_index = definition_index;

	if (damage_owner)
	{
		creation_data.damage_owner = *damage_owner;
	}

	creation_data.object_index = object_index;
	creation_data.node_index = node_index;
	creation_data.scale_a = scale_a;
	creation_data.scale_b = scale_b;
	creation_data.color = color;
	creation_data.impulse_field = impulse_field;
	creation_data.effect_vector_count = marker_count;
	creation_data.effect_vectors = effect_vectors;

	if (looping)
	{
		creation_data.flags.set(_effect_creation_create_looping_bit, true);
	}

	return effect_new_from_creation_data(&creation_data);
}

void effect_creation_data_initialize_from_markers(s_effect_creation_data *creation_data, long definition_index, long marker_count, s_effect_vector const *effect_vectors, e_effect_deterministic deterministic)
{
	effect_creation_data_initialize(creation_data);

	creation_data->flags.clear();
	creation_data->definition_index = definition_index;
	creation_data->effect_vector_count = marker_count;
	creation_data->effect_vectors = effect_vectors;

	if (deterministic == _effect_deterministic)
	{
		creation_data->flags.set(_effect_creation_create_deterministic_bit, true);
	}
}

long effect_new_unattached_from_markers_ex(long definition_index, s_damage_owner const *damage_owner, string_id marker_name, real_vector3d const *translational_velocity, long marker_count, s_effect_vector const *effect_vectors, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field, e_effect_deterministic deterministic)
{
	s_effect_creation_data creation_data;

	effect_creation_data_initialize_from_markers(&creation_data, definition_index, marker_count, effect_vectors, deterministic);

	if (damage_owner)
	{
		creation_data.damage_owner = *damage_owner;
	}

	if (translational_velocity)
	{
		creation_data.translational_velocity = *translational_velocity;
	}

	creation_data.scale_a = scale_a;
	creation_data.scale_b = scale_b;
	creation_data.color = color;
	creation_data.impulse_field = impulse_field;
	creation_data.input_marker_name = marker_name;

	return effect_new_from_creation_data(&creation_data);
}

long effect_new_unattached_from_markers(long definition_index, s_damage_owner const *damage_owner, real_vector3d const *translational_velocity, long marker_count, s_effect_vector const *effect_vectors, real scale, e_effect_deterministic deterministic)
{
	s_effect_creation_data creation_data;

	effect_creation_data_initialize_from_markers(&creation_data, definition_index, marker_count, effect_vectors, deterministic);

	if (damage_owner)
	{
		creation_data.damage_owner = *damage_owner;
	}

	if (translational_velocity)
	{
		creation_data.translational_velocity = *translational_velocity;
	}

	creation_data.scale_a = scale;
	creation_data.scale_b = scale;

	return effect_new_from_creation_data(&creation_data);
}

long effect_new_unattached_from_markers_lite(long definition_index, s_damage_owner const *damage_owner, long marker_count, s_effect_vector const *effect_vectors, e_effect_deterministic deterministic)
{
	s_effect_creation_data creation_data;

	effect_creation_data_initialize_from_markers(&creation_data, definition_index, marker_count, effect_vectors, deterministic);

	if (damage_owner)
	{
		creation_data.damage_owner = *damage_owner;
	}

	return effect_new_from_creation_data(&creation_data);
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

void effects_update(void)
{
	real dt = game_tick_length();
	long effect_index;

	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_effects);

	for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_update(effect_index, dt);
	}

	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_effects);
}

void effects_update_render(real dt)
{
	csmemset(&c_particle::g_particle_information, 0, sizeof(c_particle::g_particle_information));

	for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_update_render(effect_index, dt);
	}

	c_particle_system::update_all(dt);
}

static void effect_update_render(long effect_index, real dt)
{
	effect_datum const *effect = effect_get(effect_index);
	long particle_system_index = effect->first_particle_system_index;

	while (particle_system_index != NONE)
	{
		particle_system_index = effect_update_particle_system(effect_index, particle_system_index, dt);
	}
}

/* Moves the locations of a particle system that lives in the space of its effect. Returns the next one of the effect. */
static long effect_update_particle_system(long effect_index, long particle_system_index, real dt)
{
	c_profile_section_scoped scoped_profile(&effect_update_particle_system_section);
	effect_datum *effect = effect_get(effect_index);
	c_particle_system *particle_system = c_particle_system::get(particle_system_index);
	long next_particle_system_index = particle_system->get_next_sibling();
	c_particle_system_definition const *particle_system_definition = particle_system->get_particle_system_definition();
#ifdef OPENH2_NATIVE
	/* port: skip an unattached system as in effect_create_particle_system. */
	if (particle_system_definition->get_location_index() == NONE)
		return next_particle_system_index;
#endif
	long location_datum_index = effect->location_datum_indices[particle_system_definition->get_location_index()];

	s_particle_system_pulse pulse;
	effect_location_datum *location;

	if (particle_system_definition->get_coordinate_system())
	{
		particle_system->pulse_start(0.0f, 0.0f, effect->lightmap_color, effect->diffuse_texture_color, &pulse);

		while ((location = effect_location_get_next_instance(effect, &location_datum_index, particle_system_definition->get_camera_mode())) != NULL)
		{
			real_matrix4x3 storage;
			real_matrix4x3 const *transformed_location = effect_get_transformed_location_world_or_local(effect, location, &storage, true);

			particle_system->pulse_location(&pulse, transformed_location, EFFECT_LOCATION_IS_FIRST_PERSON(location->node_designator));
		}

		particle_system->pulse_stop(&pulse);
	}

	return next_particle_system_index;
}

void effect_stop(long effect_index, bool and_delete)
{
	effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		effect_stop_looping_sound(effect);
		effect_stop_attached_liquids(effect);

		if (effect->flags.test(_effect_loop_bit))
		{
			effect->flags.set(_effect_delete_on_stop_bit, and_delete);
			effect->flags.set(_effect_stopped_bit, true);
		}
		else
		{
			effect_delete(effect_index);
		}
	}
}

static void effect_stop_looping_sound(effect_datum *effect)
{
	if (effect->looping_sound_index != NONE)
	{
		effect_looping_sound_stop(effect->looping_sound_index);
		effect->looping_sound_index = NONE;
	}
}

static void effect_stop_attached_liquids(effect_datum *effect)
{
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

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

static void effect_start(long effect_index)
{
	effect_datum *effect = effect_get(effect_index);
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

	effect->flags.set(_effect_stopped_bit, false);
	effect_set_event(effect_index, 0);

	if (effect_definition->looping_sound.index != NONE && effect_definition->looping_sound_location_index != NONE && effect->looping_sound_index == NONE)
	{
		long location_datum_index = effect->location_datum_indices[effect_definition->looping_sound_location_index];
		effect_location_datum *location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_both);

		if (location)
		{
			effect->looping_sound_index = effect_looping_sound_new(effect_definition->looping_sound.index, effect_index);
		}
	}
}

static void effect_destroy(long effect_index)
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

static void effect_delete_locations(long effect_index)
{
	effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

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

static void effect_detach(long effect_index)
{
	effect_datum const *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		object_datum const *object = object_try_and_get(effect->object_index);

		if (object)
		{
			long attachment_count;
			s_object_attachment *attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(effect->object_index, object, &object->object.attachments, sizeof(s_object_attachment), &attachment_count);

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
bool effect_delete(long effect_index)
{
	effect_datum *effect = effect_try_and_get(effect_index);
	bool result = true;

	if (effect)
	{
		effect_detach(effect_index);
		effect_stop_looping_sound(effect);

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

				particle_system->disable();
				particle_system_index = previous_particle_system_index;
			}

			effect->flags.set(_effect_deleted_bit, true);
			effect->flags.set(_effect_stopped_bit, true);
			result = false;
		}
	}

	return result;
}

void effects_notify_first_person(long user_index, long object_index, bool first_person)
{
	match_assert(THIS_FILE, 1533, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 1534, first_person_weapon_validate_weapon_index(user_index, object_index));

	for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_datum *effect = effect_get(effect_index);

		if (first_person)
		{
			if (effect->object_index == object_index && effect->flags.test(_effect_potentially_first_person_bit))
			{
				match_assert(THIS_FILE, 1546, effect->first_person_user_index==NONE);

				effect->first_person_user_index = user_index;
				effect_build_locations(effect_index, effect->object_index, effect->first_person_user_index, NULL, 0, NONE);
			}
		}
		else if (effect->first_person_user_index == user_index && effect->object_index == object_index)
		{
			effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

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

			match_assert(THIS_FILE, 1587, effect->flags.test(_effect_potentially_first_person_bit));
		}
	}
}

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

bool dangerous_effects_near_player(void)
{
	bool result = false;

	for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_datum *effect = effect_get(effect_index);
		effect_definition const *definition = effect_definition_get(effect->definition_index);

		if (!effect->flags.test(_effect_stopped_bit) && definition->runtime_danger_radius != 0.0f)
		{
			c_data_iterator<player_datum> player_iterator;

			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				player_datum const *player = player_iterator.get_datum();

				if (player->unit_index != NONE)
				{
					object_datum const *object = object_get(player->unit_index);
					long location_datum_index = effect->location_datum_indices[0];
					effect_location_datum const *location;

					while ((location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent)) != NULL)
					{
						real_point3d world_point;

						if (location->node_designator != NONE)
						{
							real_matrix4x3 node_matrix;

							effect_get_node_matrix(effect, location->node_designator, &node_matrix);
							matrix4x3_transform_point(&node_matrix, &location->matrix.position, &world_point);
						}
						else
						{
							world_point = location->matrix.position;
						}

						if (point_in_sphere(&object->object.bounding_sphere_center, &world_point, (object->object.bounding_sphere_radius) + definition->runtime_danger_radius))
						{
							result = true;
							goto done;
						}
					}
				}
			}
		}
	}

done:
	return result;
}

static long effect_allocate(long definition_index, s_damage_owner const *damage_owner, bool deterministic)
{
	long effect_index = NONE;

	if (definition_index != NONE)
	{
		effect_definition const *effect_definition = effect_definition_get(definition_index);

		if (deterministic || !effect_definition->flags.test(_effect_must_be_deterministic_bit))
		{
			if (effect_definition->events.count > 0)
			{
				effect_index = datum_new(effect_data);
				if (effect_index == NONE && effect_definition->flags.test(_effect_must_be_deterministic_bit))
				{
					if (delete_one_non_deterministic_effect())
					{
						effect_index = datum_new(effect_data);
					}
				}

				if (debug_effects_allocation && effect_index == NONE && damage_owner && damage_owner->damage_owner_object_index != NONE)
				{
					real_point3d position;

					object_get_origin(damage_owner->damage_owner_object_index, &position);
					render_debug_string_at_point(&position, "BLAM!", global_real_argb_red);
				}

				if (effect_index != NONE)
				{
					effect_datum *effect = effect_get(effect_index);

					effect->definition_index = definition_index;
					if (damage_owner)
					{
						effect->damage_owner = *damage_owner;
					}
					else
					{
						effect->flags.set(_effect_cannot_apply_damage_bit, true);
						effect->damage_owner.damage_owner_object_index = NONE;
						effect->damage_owner.damage_owner_player_index = NONE;
						effect->damage_owner.damage_owner_team_index = NONE;
					}
					effect_particle_system_cache_initialize(effect);
					effect->looping_sound_index = NONE;
					effect->object_index = NONE;
					effect->first_person_user_index = NONE;
					effect->flags.clear();
					effect->first_particle_system_index = NONE;
					effect->last_particle_system_index = NONE;
					effect->lightmap_color = 0xff808080;
					effect->diffuse_texture_color = 0xff808080;
					effect->last_event_index = NONE;
					set_real_point2d(&effect->impact_size, 0.0f, 0.0f);
					effect_set_event(effect_index, 0);
				}
			}
		}
		else
		{
			error(_error_silent, "effect %s was created deterministicly but was not deterministic (cannot create objects, lights, or damage from an effect created by particles/material effects).",
				tag_name_strip_path(tag_get_name(definition_index)));
		}
	}

	return effect_index;
}

static bool delete_one_non_deterministic_effect(void)
{
	bool result = false;

	for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		if (!effect_definition_get(effect_get(effect_index)->definition_index)->flags.test(_effect_must_be_deterministic_bit))
		{
			effect_destroy(effect_index);
			result = true;
			break;
		}
	}

	return result;
}

static void impulse_effect_initialize(effect_datum *effect, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field)
{
	real_rgb_color const *actual_color;

	effect->scale_a = scale_a;
	effect->scale_b = scale_b;
	actual_color = color ? color : global_real_rgb_white;
	effect->color = *actual_color;
	match_assert_valid_real_rgb_color(THIS_FILE, 1952, &effect->color);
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
		effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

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
				effect->event_duration = _real_random_range(effect_get_random_seed(effect->definition_index), NULL, THIS_FILE, 1991,
					event->delay_lower_bound, event->delay_upper_bound);
			}
			effect_restart_particle_systems(effect);
		}
	}
}

static unsigned long *effect_get_random_seed(long effect_definition_index)
{
	if (effect_definition_get(effect_definition_index)->flags.test(_effect_must_be_deterministic_bit))
	{
		return get_random_seed_address();
	}
	else
	{
		return get_local_random_seed_address();
	}
}

static void effect_build_locations(long effect_index, long object_index, long first_person_user_index, s_effect_vector const *effect_vectors, long effect_vector_count, long node_index)
{
	effect_datum *effect = effect_get(effect_index);
	effect_marker_list marker_list;
	long any_marker_index = find_string_id_from_effect_vector_list(_string_id_any, effect_vector_count, effect_vectors);
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

	effect_delete_locations(effect_index);

	marker_list.count = effect_vector_count;
	marker_list.effect_vectors = effect_vectors;
	if (object_index != NONE)
	{
		marker_list.node_index = (short)(node_index == NONE ? 0 : node_index);
		marker_list.node_matrix = object_get_node_matrix(object_index, marker_list.node_index);
	}
	else
	{
		marker_list.node_index = NONE;
		marker_list.node_matrix = NULL;
	}

	match_assert(THIS_FILE, 2049, effect->input_marker_name!=_string_id_invalid);

	for (long location_index = 0; location_index < effect_definition->locations.count; location_index++)
	{
		effect_location_definition const *location_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->locations, location_index, effect_location_definition);
		object_marker markers[MAXIMUM_EFFECT_OBJECT_MARKERS];
		long marker_is_first_person_flags = 0;
		string_id location_marker_name = location_definition->marker_name;
		long marker_count = 0;

		if (location_marker_name == _string_id_replace)
		{
			location_marker_name = effect->input_marker_name;
		}

		if (location_marker_name != _string_id_empty_string)
		{
			if (effect_vector_count > 0)
			{
				long effect_marker_index = find_string_id_from_effect_vector_list(location_marker_name, effect_vector_count, effect_vectors);

				if (effect_marker_index != NONE)
				{
					effect_marker_list_get_marker(&markers[marker_count], &marker_list, (short)effect_marker_index);
					marker_count++;
				}
			}

			if (marker_count == 0 && object_index != NONE)
			{
				marker_count = object_get_markers_by_string_id(object_index, location_marker_name, markers, NUMBEROF(markers));
				if (marker_count == 0 && location_marker_name == _string_id_root)
				{
					marker_count = 1;
				}

				if (first_person_user_index != NONE)
				{
					long first_person_marker_count = first_person_weapon_get_markers_by_string_id(object_index, location_marker_name, &markers[marker_count], (short)(NUMBEROF(markers) - marker_count));

					for (long first_person_marker_index = 0; first_person_marker_index < first_person_marker_count; first_person_marker_index++)
					{
						SET_FLAG(marker_is_first_person_flags, first_person_marker_index + marker_count, true);
					}
					marker_count += first_person_marker_count;
				}
			}

			if (marker_count == 0 && any_marker_index != NONE)
			{
				effect_marker_list_get_marker(&markers[marker_count], &marker_list, (short)any_marker_index);
				marker_count++;
			}
		}

#ifdef DEBUG
		if (marker_count == 0 && debug_effects_locations)
		{
			if (object_index != NONE)
			{
				error(_error_category_effects, _error_silent, "effect [%s] couldn't create location at marker [%s] on object [%s]",
					tag_get_name(effect->definition_index),
					string_id_get_string_const(location_marker_name),
					tag_get_name(object_get(object_index)->definition_index));
			}
			else
			{
				error(_error_category_effects, _error_silent, "effect [%s] couldn't create location at marker [%s]",
					tag_get_name(effect->definition_index),
					string_id_get_string_const(location_marker_name));
			}
		}
#endif

		for (long marker_index = 0; marker_index < marker_count; marker_index++)
		{
			bool first_person_weapon = TEST_FLAG(marker_is_first_person_flags, marker_index);
			long location_datum_index = effect_build_location(effect, &markers[marker_index], (short)location_index, first_person_weapon);

			if (location_datum_index == NONE)
			{
				break;
			}
		}
	}
}

static long find_string_id_from_effect_vector_list(string_id string, long count, s_effect_vector const *list)
{
	long result = NONE;

	for (long index = 0; index < count; index++)
	{
		if (list[index].name == string)
		{
			result = index;
			break;
		}
	}

	return result;
}

static long effect_build_location(effect_datum *effect, object_marker const *marker, short location_index, bool first_person_weapon)
{
	long location_datum_index = datum_new(effect_location_data);

	if (location_datum_index != NONE)
	{
		effect_location_datum *location = effect_location_get(location_datum_index);

		location->node_designator = (short)(marker->node_index == NONE ? NONE : (marker->node_index & EFFECT_LOCATION_NODE_INDEX_MASK) | (first_person_weapon ? FLAG(_effect_location_first_person_bit) : 0));
		location->matrix = marker->node_matrix;
		if (visible_sky_effect(effect))
		{
			object_datum const *object = object_get(effect->object_index);
			real_vector3d offset;

			vector_from_points3d(&object->object.relative_position, global_origin3d, &offset);
			render_sky_modify_node_matrices(&offset, &location->matrix, &location->matrix, 1);
		}
		location->next_instance_location_index = effect->location_datum_indices[location_index];
		effect->location_datum_indices[location_index] = location_datum_index;
	}
	else
	{
		static long last_error_time = -1000;

		if (game_time_get() - last_error_time > game_seconds_integer_to_ticks(SECONDS_BETWEEN_EFFECT_LOCATION_ERRORS))
		{
			error(_error_category_effects, _error_silent, "failed to build effect location");
			last_error_time = game_time_get();
		}
	}

	return location_datum_index;
}

static void effect_marker_list_get_marker(object_marker *result, effect_marker_list const *marker_list, short effect_marker_index)
{
	real_point3d point;
	real_vector3d forward;
	real_vector3d up;

	match_assert(THIS_FILE, 2206, effect_marker_index>=0 && effect_marker_index<marker_list->count);
	match_assert_valid_real_normal3d(THIS_FILE, 2207, &marker_list->effect_vectors[effect_marker_index].forward);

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

	match_assert_valid_real_normal3d(THIS_FILE, 2222, &forward);
	perpendicular3d(&forward, &up);
	normalize3d(&up);
	matrix4x3_from_point_and_vectors(&result->node_matrix, &point, &forward, &up);
}

static bool effect_compute_scenario_location(effect_datum *effect)
{
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);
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
	match_assert(THIS_FILE, 2258, (effect->location.cluster_index!=NONE)==(effect->location.leaf_index!=NONE));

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

static void effect_particle_system_cache_initialize(effect_datum *effect)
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

	match_assert(THIS_FILE, 2366, effect_particle_system_cache_query(effect, particle_system_definition) == NULL);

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

	match_vassert(THIS_FILE, 2381, success, "failed to add a particle system to the effects cache, fatal");
}

void effect_particle_system_cache_remove(long effect_index, long particle_system_index)
{
	effect_datum *effect = effect_get(effect_index);
	bool success = false;

	for (long index = 0; index < NUMBEROF(effect->particle_system_cache); index++)
	{
		s_effect_particle_system_cache_entry *entry = &effect->particle_system_cache[index];

		if (entry->particle_system_index == particle_system_index)
		{
			entry->particle_system_index = NONE;
			entry->particle_system_definition = NULL;
			success = true;
			break;
		}
	}

	match_vassert(THIS_FILE, 2406, success, "failed to remove a particle system to the effects cache, fatal");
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

static real_matrix4x3 const *effect_get_transformed_location_world_or_local(effect_datum *effect, effect_location_datum *location, real_matrix4x3 *storage, bool local)
{
	real_matrix4x3 const *result = NULL;

	if (location->node_designator != NONE && effect->object_index != NONE)
	{
		real_matrix4x3 node_matrix;

		effect_get_node_matrix_world_or_local(effect, location->node_designator, &node_matrix, local);
		matrix4x3_multiply(&node_matrix, &location->matrix, storage);
		if (visible_sky_effect(effect))
		{
			object_datum const *object = object_get(effect->object_index);
			real_vector3d offset;

			vector_from_points3d(&object->object.relative_position, global_origin3d, &offset);
			render_sky_modify_node_matrices(&offset, storage, storage, 1);
		}
		result = storage;
	}
	else
	{
		result = &location->matrix;
	}

	return result;
}

static void effect_update(long effect_index, real dt)
{
	c_profile_section_scoped profile_scope_effect_update(&profile_section_effect_update);
	effect_datum *effect = effect_get(effect_index);
	bool destroyed = false;

	verify_effect(effect);
	if (!destroyed)
	{
		destroyed = effect_update_object(effect_index);
	}
	if (!destroyed)
	{
		destroyed = effect_update_visibility(effect_index);
	}
	if (!destroyed)
	{
		destroyed = effect_update_destruction(effect_index);
	}
	if (!destroyed)
	{
		destroyed = effect_update_time(effect_index, dt);
	}
}

#ifdef DEBUG
static void verify_effect(effect_datum *effect)
{
	if (effect->first_person_user_index != NONE)
	{
		match_assert(THIS_FILE, 2291, effect->first_person_user_index>=0 && effect->first_person_user_index<k_number_of_users);
		match_assert(THIS_FILE, 2292, effect->flags.test(_effect_potentially_first_person_bit));
		match_assert(THIS_FILE, 2293, first_person_weapon_validate_weapon_index(effect->first_person_user_index, effect->object_index));
	}
	else if (effect->object_index != NONE)
	{
		if (effect->flags.test(_effect_potentially_first_person_bit))
		{
			long user_index = first_person_weapon_get_user_index(effect->object_index);

			if (user_index != NONE)
			{
				match_assert(THIS_FILE, 2305, !first_person_weapon_validate_weapon_index(effect->first_person_user_index, effect->object_index));
			}
		}
	}
	else if (!effect->flags.test(_effect_deleted_bit))
	{
		match_assert(THIS_FILE, 2312, !effect->flags.test(_effect_potentially_first_person_bit));
	}
}
#endif

static bool effect_update_time(long effect_index, real dt)
{
	effect_datum *effect = effect_get(effect_index);
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);
	c_profile_section_scoped profile_scope_effect_update_time(&profile_section_effect_update_time);

	if (effect->flags.test(_effect_deleted_bit))
	{
		goto done;
	}

	for (long iteration = 0; dt >= 0.0f && !effect->flags.test(_effect_stopped_bit) && iteration < MAXIMUM_EFFECT_EVENTS_PER_UPDATE; iteration++)
	{
		real event_time_remaining = effect->event_duration - effect->event_time;
		real original_event_time = effect->event_time;
		real time_this_iteration = MIN(event_time_remaining, dt);
		bool change_states;

		if (dt >= event_time_remaining)
		{
			change_states = true;
			effect->event_time = effect->event_duration;
			dt = dt - event_time_remaining;
		}
		else
		{
			change_states = false;
			effect->event_time = effect->event_time + dt;
			dt = -1.0f;
		}

		if (effect->flags.test(_effect_in_duration_bit))
		{
			if (!effect->flags.test(_effect_invisible_bit) && effect)
			{
				effect_pulse_particle_systems(effect_index, original_event_time, time_this_iteration);
			}
			if (!effect->flags.test(_effect_invisible_bit))
			{
				effect_generate_accelerations(effect);
			}
			if (change_states)
			{
				long event_datum_index = effect_get_next_event_index(effect);

				if (event_datum_index < effect_definition->events.count)
				{
					effect_set_event(effect_index, (short)event_datum_index);
				}
				else
				{
					if (effect_delete(effect_index))
					{
						effect = NULL;
						goto done;
					}
					break;
				}
			}
		}
		else if (change_states)
		{
			effect_event_definition const *event = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);

			effect->flags.set(_effect_in_duration_bit, true);
			effect->event_time = 0.0f;
			effect->last_event_fraction = -1.0f;
			if (event->duration_lower_bound == event->duration_upper_bound)
			{
				effect->event_duration = event->duration_lower_bound;
			}
			else
			{
				effect->event_duration = _real_random_range(effect_get_random_seed(effect->definition_index), NULL, THIS_FILE, 2755,
					event->duration_lower_bound, event->duration_upper_bound);
			}
			if (!effect->flags.test(_effect_invisible_bit))
			{
				effect_generate_parts(effect);
			}
			effect_restart_particle_systems(effect);
			effect->last_event_index = effect->event_index;
		}
	}

	effect->flags.set(_effect_dynamic_loop_bit, false);

done:
	return effect == NULL;
}

static void effect_pulse_particle_systems(long effect_index, real last_event_time, real dt)
{
	effect_datum *effect = effect_get(effect_index);
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);
	e_effect_first_person first_person = effect_get_first_person(effect);
	c_profile_section_scoped profile_scope_effect_pulse_particle_systems(&profile_section_effect_pulse_particle_systems);

	for (long particle_system_index = 0; particle_system_index < event_definition->particle_systems.count; particle_system_index++)
	{
		c_particle_system_definition const *particle_system_definition = TAG_BLOCK_GET_ELEMENT(&event_definition->particle_systems, particle_system_index, c_particle_system_definition);
		bool local = particle_system_definition->get_coordinate_system() != 0;

		if (effect_particle_system_allowed(effect, particle_system_definition, first_person))
		{
			c_particle_system *particle_system = effect_particle_system_cache_query(effect, particle_system_definition);

			if (!particle_system)
			{
				particle_system = effect_create_particle_system(effect_index, particle_system_index);
			}
			if (particle_system && particle_system_definition->get_location_index() != NONE)
			{
				effect_pulse_particle_system(effect, particle_system, particle_system_definition, last_event_time, dt, local);
			}
		}
	}
}

static void effect_pulse_particle_system(effect_datum *effect, c_particle_system *particle_system, c_particle_system_definition const *particle_system_definition, real last_event_time, real dt, bool local_space)
{
	long location_datum_index = effect->location_datum_indices[particle_system_definition->get_location_index()];
	s_particle_system_pulse pulse;
	effect_location_datum *location;

	if (effect->location.cluster_index != NONE)
	{
		particle_system->set_location(&effect->location);
	}
	particle_system->pulse_start(last_event_time, dt, effect->lightmap_color, effect->diffuse_texture_color, &pulse);
	while ((location = effect_location_get_next_instance(effect, &location_datum_index, particle_system_definition->get_camera_mode())) != NULL)
	{
		if (effect_allowed_by_environment(particle_system_definition->get_environment(), &effect->location, &location->matrix.position))
		{
			real_matrix4x3 storage;
			real_matrix4x3 const *transformed_location = effect_get_transformed_location_world_or_local(effect, location, &storage, local_space);

			particle_system->pulse(&pulse, transformed_location, location->node_designator != NONE && TEST_FLAG(location->node_designator, _effect_location_first_person_bit) ? true : false);
		}
	}
	particle_system->pulse_stop(&pulse);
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
		match_unreachable(THIS_FILE, 1811);
		break;
	}

	return allowed;
}

static c_particle_system *effect_create_particle_system(long effect_index, long particle_system_index)
{
	effect_datum *effect = effect_get(effect_index);
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);
	c_particle_system_definition const *particle_system_definition = TAG_BLOCK_GET_ELEMENT(&event_definition->particle_systems, particle_system_index, c_particle_system_definition);
	e_effect_first_person first_person = effect_get_first_person(effect);
	c_particle_system *result = NULL;

	if (effect_particle_system_allowed(effect, particle_system_definition, first_person))
	{
		long location_index = particle_system_definition->get_location_index();
		effect_location_datum const *location;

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

static long effect_get_next_event_index(effect_datum const *effect)
{
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);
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
				&& _real_random(effect_get_random_seed(effect->definition_index), NULL, THIS_FILE, 2651) < TAG_BLOCK_GET_ELEMENT(&effect_definition->events, next_event_index, effect_event_definition)->skip_fraction)
			{
				done = false;
			}
		}
	}

	return next_event_index;
}

static bool effect_update_object(long effect_index)
{
	c_profile_section_scoped profile_scope_effect_update_object(&profile_section_effect_update_object);
	effect_datum *effect = effect_get(effect_index);
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);

	if (effect->object_index != NONE && !object_try_and_get_and_verify_type(effect->object_index, _object_mask_all))
	{
		error(_error_silent, "found an effect with an object index, that we could not try and get");
		effect_destroy(effect_index);
		effect = NULL;
	}

	if (effect && effect->object_index != NONE)
	{
		long parent_object_index = object_get_ultimate_parent(effect->object_index);
		object_datum const *parent_object = object_get(parent_object_index);

		if (parent_object->object.flags.test(_object_connected_to_map_bit))
		{
			effect->velocity = parent_object->object.translational_velocity;
			effect->location = parent_object->object.location;
		}
		else
		{
			scenario_location_clear(&effect->location);
		}

		if (effect_is_looping(effect))
		{
			bool effect_active = false;

			if (object_should_create_effects(effect->object_index, parent_object_index))
			{
				effect_active = effect->scale_a_function_reference == _string_id_empty_string
					|| object_get_function_value(effect->object_index, effect->scale_a_function_reference, &effect->scale_a);
				object_get_function_value(effect->object_index, effect->scale_b_function_reference, &effect->scale_b);
				if (effect->change_color_reference)
				{
					object_get_change_color(effect->object_index, effect->change_color_reference, &effect->color);
				}
			}
			else
			{
				effect->scale_a = 0.0f;
				effect->scale_b = 0.0f;
				if (effect->change_color_reference)
				{
					effect->color = *global_real_rgb_white;
				}
			}

			if (!effect_active)
			{
				if (effect_definition->flags.test(_effect_deleted_when_inactive_bit))
				{
					if (effect_delete(effect_index))
					{
						effect = NULL;
					}
				}
				else if (!effect->flags.test(_effect_stopped_bit))
				{
					effect_stop(effect_index, false);
				}
			}
			else if (effect->flags.test(_effect_stopped_bit))
			{
				if (effect->flags.test(_effect_delete_on_stop_bit))
				{
					if (effect_delete(effect_index))
					{
						effect = NULL;
					}
				}
				else
				{
					effect_start(effect_index);
				}
			}
		}

		if (effect && (effect_definition->flags.test(_effect_samples_lightmap_bit) || effect_definition->flags.test(_effect_samples_diffuse_texture_bit)))
		{
			effect_update_lighting_samples(effect, effect->object_index, NULL, false);
		}
	}

	return effect == NULL;
}

static bool object_should_create_effects(long object_index, long parent_object_index)
{
	object_header_datum const *parent_object_header = DATUM_GET(object_header_data, parent_object_index, object_header_datum const);
	bool create_effects = false;

	if (TEST_FLAG(parent_object_header->flags, _object_header_active_bit) && !object_is_hidden(object_index))
	{
		create_effects = true;
	}

	return create_effects;
}

static bool effect_update_visibility(long effect_index)
{
	c_profile_section_scoped profile_scope_effect_update_visibility(&profile_section_effect_update_visibility);
	effect_datum *effect = effect_get(effect_index);
	effect_definition const *effect_definition = effect_definition_get(effect->definition_index);
	bool invisible = true;

	if (effect->location.cluster_index != NONE)
	{
		if (visible_sky_effect(effect))
		{
			invisible = false;
		}
		else if (!cinematic_in_progress())
		{
			if (effect_definition->flags.test(_effect_must_be_deterministic_bit))
			{
				invisible = !scenario_location_potentially_visible(&effect->location);
			}
			else
			{
				invisible = !scenario_location_potentially_visible_local(&effect->location);
			}
		}
		else
		{
			invisible = false;
		}
	}

	if (invisible != effect->flags.test(_effect_invisible_bit))
	{
		effect->flags.set(_effect_invisible_bit, invisible);
		if (invisible && !effect_is_looping(effect))
		{
			if (effect_delete(effect_index))
			{
				effect = NULL;
			}
		}
	}

	return effect == NULL;
}

static bool effect_update_destruction(long effect_index)
{
	effect_datum *effect = effect_get(effect_index);

	if (effect->flags.test(_effect_deleted_bit) && effect->first_particle_system_index == NONE)
	{
		effect_destroy(effect_index);
		effect = NULL;
	}

	return effect == NULL;
}

static void effect_generate_lens_flares(effect_datum *effect, long effect_index)
{
	effect_definition const *effect_definition = (::effect_definition *)tag_get(EFFECT_DEFINITION_TAG, effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);
	long lens_flare_count = 0;

	for (long part_index = 0; part_index < event_definition->parts.count; part_index++)
	{
		effect_part_definition const *part = TAG_BLOCK_GET_ELEMENT(&event_definition->parts, part_index, effect_part_definition);

		if ((part->reference.group_tag == LENS_FLARE_DEFINITION_TAG ||
			part->reference.group_tag == LIGHT_VOLUME_DEFINITION_TAG ||
			part->reference.group_tag == LIQUID_DEFINITION_TAG) &&
			part->reference.index != NONE &&
			part->location_index >= 0 &&
			part->location_index < effect_definition->locations.count)
		{
			long location_datum_index = effect->location_datum_indices[part->location_index];
			long camera_mode = _effect_camera_mode_both;
			effect_location_datum *location;
			bool is_first_person = effect->first_person_user_index != NONE &&
				render.user_index == effect->first_person_user_index &&
				user_is_first_person(effect->first_person_user_index);

			if (is_first_person)
			{
				camera_mode = _effect_camera_mode_first_person_only;
			}
			else
			{
				camera_mode = _effect_camera_mode_third_person_only;
			}

			while ((location = effect_location_get_next_instance(effect, &location_datum_index, (short)camera_mode)) != NULL)
			{
				real_point3d position = location->matrix.position;
				real_vector3d forward = location->matrix.forward;
				real_vector3d up = location->matrix.up;
				real scale = 1.0f;
				real_rgb_color color = global_real_argb_white->rgb;

				if (TEST_BIT(part->a_scales, _effect_part_type_scale_bit))
				{
					scale *= effect->scale_a;
				}
				if (TEST_BIT(part->b_scales, _effect_part_type_scale_bit))
				{
					scale *= effect->scale_b;
				}

				if (location->node_designator != NONE)
				{
					real_matrix4x3 node_matrix;

					effect_get_node_matrix(effect, location->node_designator, &node_matrix);
					matrix4x3_transform_point(&node_matrix, &position, &position);
					matrix4x3_transform_normal(&node_matrix, &forward, &forward);
					matrix4x3_transform_normal(&node_matrix, &up, &up);
				}

				if (part->reference.group_tag == LENS_FLARE_DEFINITION_TAG)
				{
					if (lens_flare_count < k_maximum_lens_flares_per_effect)
					{
						if (effect->event_duration != 0.0f)
						{
							lens_flare_definition const *lens_flare_definition = (::lens_flare_definition *)tag_get(LENS_FLARE_DEFINITION_TAG, part->reference.index);
							real brightness = PIN(1.0f - effect->event_time / effect->event_duration, 0.0f, 1.0f);

							scale *= 1.0f - transition_function_evaluate(lens_flare_definition->effect_falloff_function, 1.0f - brightness);
							color.red *= brightness;
							color.green *= brightness;
							color.blue *= brightness;
						}

						/* an original bug: the faded color is not passed on, so the lens flare fades only through its function input (scale) */
						rasterizer_lens_flare_submit(
							part->reference.index,
							render_object_is_first_person(effect->object_index),
							_rasterizer_occlusion_attachment_type_effect,
							DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index),
							lens_flare_count,
							&position,
							&forward,
							&effect->color,
							1.0f,
							scale,
							1.0f);
						lens_flare_count++;
					}
				}
				else if (part->reference.group_tag == LIGHT_VOLUME_DEFINITION_TAG)
				{
					if (effect->event_duration != 0.0f)
					{
						light_volume_definition const *light_volume_definition = (::light_volume_definition *)tag_get(LIGHT_VOLUME_DEFINITION_TAG, part->reference.index);

						if (light_volume_definition->volumes.count > 0)
						{
							s_light_volume const *volume = TAG_BLOCK_GET_ELEMENT(&light_volume_definition->volumes, 0, s_light_volume);

							if (!TEST_BIT(volume->flags, _light_volume_not_scaled_by_event_duration_bit))
							{
								real event_fraction_remaining = PIN(1.0f - effect->event_time / effect->event_duration, 0.0f, 1.0f);

								color.red *= event_fraction_remaining;
								color.green *= event_fraction_remaining;
								color.blue *= event_fraction_remaining;
							}
						}
					}

					render_submit_light_volume(effect->object_index, part->reference.index, &position, &forward, &up, 1.0f, scale, &color);
				}
				else if (part->reference.group_tag == LIQUID_DEFINITION_TAG)
				{
					real fraction_remaining = 1.0f;

					if (effect->event_duration > 0.0f)
					{
						fraction_remaining = PIN(1.0f - effect->event_time / effect->event_duration, 0.0f, 1.0f);
					}

					liquid_update_scale_for_effect(part->reference.index, effect->object_index, fraction_remaining);
				}
			}
		}
	}
}

static void effect_generate_beams(effect_datum *effect)
{
	effect_definition const *effect_definition = (::effect_definition *)tag_get(EFFECT_DEFINITION_TAG, effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);

	for (long beam_index = 0; beam_index < event_definition->beams.count; beam_index++)
	{
		c_beam_definition const *beam_definition = TAG_BLOCK_GET_ELEMENT(&event_definition->beams, beam_index, c_beam_definition);
		real age = effect->event_duration > 0.0f ? effect->event_time / effect->event_duration : 0.0f;
		long location_datum_index = effect->location_datum_indices[beam_definition->get_location_index()];
		effect_location_datum *location;

		while ((location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_both)) != NULL)
		{
			if (location->node_designator != NONE)
			{
				real_matrix4x3 node_matrix;
				real_matrix4x3 xformed_matrix;

				effect_get_node_matrix(effect, location->node_designator, &node_matrix);
				matrix4x3_multiply(&node_matrix, &location->matrix, &xformed_matrix);
				beam_definition->render(age, &xformed_matrix);
			}
			else
			{
				beam_definition->render(age, &location->matrix);
			}
		}
	}
}

static void effect_generate_accelerations(effect_datum *effect)
{
	effect_definition const *effect_definition = (::effect_definition *)tag_get(EFFECT_DEFINITION_TAG, effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);

	if (!effect->flags.test(_effect_cannot_apply_damage_bit))
	{
		/* the test has no effect */
	}

	if (effect->object_index != NONE)
	{
		object_datum const *object = object_get(effect->object_index);
		object_definition const *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

		for (long acceleration_index = 0; acceleration_index < event_definition->accelerations.count; acceleration_index++)
		{
			effect_acceleration_definition const *acceleration_definition = TAG_BLOCK_GET_ELEMENT(&event_definition->accelerations, acceleration_index, effect_acceleration_definition);

			if (acceleration_definition->location_index != NONE)
			{
				long location_datum_index = effect->location_datum_indices[acceleration_definition->location_index];
				effect_location_datum *location;

				while ((location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent)) != NULL)
				{
					real_point3d world_point;
					real_vector3d world_forward;
					real_vector3d world_up;
					real_vector3d acceleration;

					if (location->node_designator != NONE)
					{
						real_matrix4x3 node_matrix;

						effect_get_node_matrix(effect, location->node_designator, &node_matrix);
						matrix4x3_transform_point(&node_matrix, &location->matrix.position, &world_point);
						matrix4x3_transform_normal(&node_matrix, &location->matrix.forward, &world_forward);
						matrix4x3_transform_normal(&node_matrix, &location->matrix.up, &world_up);
					}
					else
					{
						world_point = location->matrix.position;
						world_forward = location->matrix.forward;
						world_up = location->matrix.up;
					}

					_random_vector_in_cone3d(get_random_seed_address(), "effect-object-accelerate", THIS_FILE, 3265, &world_forward, acceleration_definition->inner_cone_angle, acceleration_definition->outer_cone_angle, &acceleration);
					normalize3d(&acceleration);
					scale_vector3d(&acceleration, object_definition->object.acceleration_scale * acceleration_definition->acceleration, &acceleration);
					object_set_damage_owner(effect->object_index, &effect->damage_owner);
					object_apply_acceleration(effect->object_index, NONE, &world_point, &acceleration, NULL);
				}
			}
		}
	}
}

static void effect_generate_parts(effect_datum *effect)
{
	short part_index;
	effect_definition const *effect_definition = (::effect_definition *)tag_get(EFFECT_DEFINITION_TAG, effect->definition_index);
	effect_event_definition const *event_definition = TAG_BLOCK_GET_ELEMENT(&effect_definition->events, effect->event_index, effect_event_definition);

	for (part_index = 0; part_index < event_definition->parts.count; part_index++)
	{
		effect_part_definition const *part_definition = TAG_BLOCK_GET_ELEMENT(&event_definition->parts, part_index, effect_part_definition);

		if (part_definition->location_index >= 0 &&
			part_definition->location_index < effect_definition->locations.count &&
			part_definition->reference.index != NONE &&
			part_definition->location_index != NONE &&
			effect_part_allowed_by_disposition(effect->flags.test(_effect_nonviolent_bit), part_definition->disposition))
		{
			effect_location_datum *location;
			long location_datum_index = effect->location_datum_indices[part_definition->location_index];

			while ((location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent)) != NULL)
			{
				real_point3d world_point;
				real_vector3d world_forward;
				real_vector3d world_up;
				bool force_unattached = part_definition->flags.test(_effect_part_definition_never_attached_bit);

				if (location->node_designator != NONE)
				{
					real_matrix4x3 node_matrix;

					effect_get_node_matrix(effect, location->node_designator, &node_matrix);
					matrix4x3_transform_point(&node_matrix, &location->matrix.position, &world_point);
					matrix4x3_transform_normal(&node_matrix, &location->matrix.forward, &world_forward);
					matrix4x3_transform_normal(&node_matrix, &location->matrix.up, &world_up);
				}
				else
				{
					world_point = location->matrix.position;
					world_forward = location->matrix.forward;
					world_up = location->matrix.up;
				}

				if (part_definition->flags.test(_effect_part_definition_world_down_bit))
				{
					world_forward = *global_down3d;
					world_up = *global_forward3d;
				}

				if (part_definition->flags.test(_effect_part_definition_offset_sphere_bit))
				{
					real obstructed_radius;
					real radius_modifier = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3339, part_definition->radius_modifier_lower_bound, part_definition->radius_modifier_upper_bound);
					unsigned long collision_flags =
						FLAG(_collision_test_structure_bit) |
						FLAG(_collision_test_instanced_geometry_bit) |
						FLAG(_collision_test_front_facing_surfaces_bit) |
						FLAG(_collision_test_back_facing_surfaces_bit) |
						FLAG(_collision_test_ignore_invisible_surfaces_bit) |
						FLAG(_collision_test_ignore_breakable_surfaces_bit);
					long ignore_object_index = effect->object_index;

					if (ignore_object_index != NONE)
					{
						ignore_object_index = object_get_root_object(ignore_object_index);
					}

					collision_get_unobstructed_point(collision_flags, &world_point, radius_modifier, ignore_object_index, NONE, &world_point, &obstructed_radius);
					force_unattached = true;
				}

				if (effect_allowed_by_environment(part_definition->environment, &effect->location, &world_point))
				{
					real scale = effect_scale(effect, 1.0f, part_definition->a_scales, part_definition->b_scales, _effect_part_type_scale_bit);

					if (!effect->flags.test(_effect_cannot_create_objects_bit) || part_definition->runtime_tag_reference_base_class_tag != OBJECT_DEFINITION_TAG)
					{
						effect_generate_part(effect, part_definition, location, force_unattached, &world_point, &world_forward, &world_up, scale);
					}
				}
			}
		}
	}
}

static real effect_scale(effect_datum const *effect, real value, unsigned long a_scale_flags, unsigned long b_scale_flags, short bit_index)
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

static void effect_generate_part(effect_datum const *effect, effect_part_definition const *part_definition, effect_location_datum *location, bool never_attached, real_point3d const *world_point, real_vector3d const *world_forward, real_vector3d const *world_up, real scale)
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
			_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 3533) < effect_distant_decal_chance)
		{
			real_vector3d direction;
			real_vector3d cast_vector;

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
			decal_new(part_definition->reference.index, world_point, &cast_vector, _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3544, part_definition->radius_modifier_lower_bound, part_definition->radius_modifier_upper_bound), false, NONE, NULL, g_effect_creation_collision);
		}
		break;
	case COLONY_DEFINITION_TAG:
		colony_new(part_definition->reference.index, world_point, _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3552, part_definition->radius_modifier_lower_bound, part_definition->radius_modifier_upper_bound));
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

static void effect_random_translational_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d const *forward, real_vector3d *direction, real_vector3d *velocity, real lower_bound, real upper_bound, real cone_angle, unsigned long a_scale_flags, unsigned long b_scale_flags)
{
	real speed = effect_real_random_range(seed, effect, lower_bound, upper_bound, a_scale_flags, b_scale_flags, _effect_velocity_bit);

	cone_angle = effect_scale(effect, cone_angle, a_scale_flags, b_scale_flags, _effect_velocity_cone_bit) * _real_random(seed, NULL, THIS_FILE, 1744);
	*direction = *forward;

	if (cone_angle != 0.0f)
	{
		real_vector3d random_axis;

		rotate_vector_about_axis(direction, _random_direction3d(seed, NULL, THIS_FILE, 1753, &random_axis), sine(cone_angle), cosine(cone_angle));
	}

	velocity->i = direction->i * speed;
	velocity->j = direction->j * speed;
	velocity->k = direction->k * speed;
}

static real effect_real_random_range(unsigned long *seed, effect_datum const *effect, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags, short first_bit_index)
{
	real scaled_lower_bound = effect_scale(effect, lower_bound, a_scale_flags, b_scale_flags, first_bit_index);
	real scaled_range = effect_scale(effect, upper_bound - lower_bound, a_scale_flags, b_scale_flags, first_bit_index + 1);

	return _real_random_range(seed, NULL, THIS_FILE, 1727, 0.0f, scaled_range) + scaled_lower_bound;
}

static void effect_random_angular_velocity(unsigned long *seed, effect_datum const *effect, real_vector3d *angular_velocity, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags)
{
	real magnitude = effect_real_random_range(seed, effect, lower_bound, upper_bound, a_scale_flags, b_scale_flags, _effect_angular_velocity_bit);

	if (magnitude != 0.0f)
	{
		_random_direction3d(seed, NULL, THIS_FILE, 1776, angular_velocity);
		angular_velocity->i *= magnitude;
		angular_velocity->j *= magnitude;
		angular_velocity->k *= magnitude;
	}
	else
	{
		*angular_velocity = *global_zero_vector3d;
	}
}

static void effect_restart_particle_systems(effect_datum *effect)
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

static effect_location_datum *effect_location_get_next_instance(effect_datum const *effect, long *location_datum_index, short camera_mode)
{
	effect_location_datum *location = NULL;

	match_assert(THIS_FILE, 3639, effect);
	match_assert(THIS_FILE, 3640, location_datum_index);

	if (*location_datum_index != NONE)
	{
		location = DATUM_GET(effect_location_data, *location_datum_index, effect_location_datum);
		*location_datum_index = location->next_instance_location_index;

		bool first_person = EFFECT_LOCATION_IS_FIRST_PERSON(location->node_designator);
		bool want_first_person = false;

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

static void effect_get_node_matrix(effect_datum *effect, short node_designator, real_matrix4x3 *node_matrix)
{
	if (EFFECT_LOCATION_IS_FIRST_PERSON(node_designator) && effect->first_person_user_index != NONE)
	{
		first_person_weapon_get_worldspace_node_matrix(effect->first_person_user_index, effect->object_index, EFFECT_LOCATION_NODE_INDEX(node_designator), node_matrix);
	}
	else
	{
		match_assert(THIS_FILE, 3688, node_matrix);

		*node_matrix = *object_get_node_matrix(effect->object_index, EFFECT_LOCATION_NODE_INDEX(node_designator));
	}
}

static void effect_get_node_matrix_world_or_local(effect_datum *effect, short node_designator, real_matrix4x3 *node_matrix, bool local_space)
{
	if (local_space && EFFECT_LOCATION_IS_FIRST_PERSON(node_designator) && effect->first_person_user_index != NONE)
	{
		*node_matrix = *first_person_weapon_get_camera_relative_node_matrix(effect->first_person_user_index, effect->object_index, EFFECT_LOCATION_NODE_INDEX(node_designator));
	}
	else
	{
		effect_get_node_matrix(effect, node_designator, node_matrix);
	}
}

void effect_add_particle_system(long effect_index, long particle_system_index)
{
	effect_datum *effect = effect_get(effect_index);
	c_particle_system *particle_system = c_particle_system::get(particle_system_index);

	particle_system->add_to_list(&effect->first_particle_system_index, &effect->last_particle_system_index);
}

void effect_remove_particle_system(long effect_index, long particle_system_index)
{
	effect_datum *effect = effect_get(effect_index);
	c_particle_system *particle_system = c_particle_system::get(particle_system_index);

	particle_system->remove_from_list(&effect->first_particle_system_index, &effect->last_particle_system_index);
	effect_particle_system_cache_remove(effect_index, particle_system_index);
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

bool effect_ping_from_impact(long effect_index, real scale_a, real scale_b, real_matrix4x3 const *location_matrix, real_vector3d const *impact_velocity, real_point2d const *impact_size)
{
	effect_datum *effect = (effect_datum *)datum_try_and_get(effect_data, effect_index);
	bool still_there = false;

	if (effect != NULL)
	{
		effect_definition const *effect_definition = (::effect_definition *)tag_get(EFFECT_DEFINITION_TAG, effect->definition_index);

		effect->flags.set(_effect_dynamic_loop_bit, true);
		if (impact_velocity != NULL)
		{
			effect->velocity = *impact_velocity;
		}
		if (impact_size != NULL)
		{
			effect->impact_size = *impact_size;
		}
		effect->scale_a = scale_a;
		effect->scale_b = scale_b;

		if (location_matrix != NULL)
		{
			for (long location_index = 0; location_index < effect_definition->locations.count; location_index++)
			{
				long location_datum_index = effect->location_datum_indices[location_index];

				while (location_datum_index != NONE)
				{
					effect_location_datum *location_datum = DATUM_GET(effect_location_data, location_datum_index, effect_location_datum);

					location_datum->matrix = *location_matrix;
					location_datum->matrix.scale = 1.0f;
					location_datum_index = location_datum->next_instance_location_index;
				}
			}
		}

		still_there = true;
	}

	return still_there;
}

bool effect_ping(long effect_index, long effect_definition_index)
{
	effect_datum *effect = (effect_datum *)datum_try_and_get(effect_data, effect_index);
	bool still_there = false;

	if (effect != NULL && effect->definition_index == effect_definition_index)
	{
		still_there = true;
		effect->flags.set(_effect_deleted_bit, false);
		effect_start(effect_index);
	}

	return still_there;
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
	object_datum const *parent = object_get(object_index);
	long object_attachment_count;
	s_object_attachment const *object_attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, parent, &parent->object.attachments, sizeof(s_object_attachment), &object_attachment_count);

	for (long attachment_index = 0; attachment_index < object_attachment_count; attachment_index++)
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

static e_effect_first_person effect_get_first_person(effect_datum const *effect)
{
	e_effect_first_person first_person = _effect_not_first_person;

	if (effect->first_person_user_index != NONE && user_is_first_person(effect->first_person_user_index))
	{
		first_person = _effect_first_person;
	}

	return first_person;
}

static bool effect_particle_system_allowed(effect_datum const *effect, c_particle_system_definition const *particle_system_definition, e_effect_first_person first_person)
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

bool effect_update_attached_sound(long effect_index, real_point3d *out_position, real_vector3d *out_direction, real *out_scale)
{
	bool valid = false;
	effect_datum *effect = effect_get(effect_index);

	if (effect != NULL)
	{
		effect_definition const *effect_definition = (::effect_definition *)tag_get(EFFECT_DEFINITION_TAG, effect->definition_index);
#ifdef OPENH2_NATIVE
		/* port: effect_start skips a sound with no attached location. */
		if (!VALID_INDEX(effect_definition->looping_sound_location_index, effect_definition->locations.count))
			return false;
#endif
		long location_datum_index = effect->location_datum_indices[effect_definition->looping_sound_location_index];
		effect_location_datum *location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_both);

		if (location != NULL)
		{
			real_matrix4x3 storage;
			real_matrix4x3 const *matrix = effect_get_transformed_location(effect, location, &storage);

			*out_position = matrix->position;
			*out_direction = matrix->forward;
			*out_scale = effect->scale_a;
			valid = true;
		}
	}

	return valid;
}

static real_matrix4x3 const *effect_get_transformed_location(effect_datum *effect, effect_location_datum *location, real_matrix4x3 *storage)
{
	real_matrix4x3 const *result = NULL;

	if (location->node_designator != NONE)
	{
		real_matrix4x3 node_matrix;

		effect_get_node_matrix(effect, location->node_designator, &node_matrix);
		matrix4x3_multiply(&node_matrix, &location->matrix, storage);
		result = storage;
	}
	else
	{
		result = &location->matrix;
	}

	return result;
}

void effects_handle_deleted_object(long deleted_object_index)
{
	for (long effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		effect_datum const *effect = effect_get(effect_index);

		if (effect->object_index == deleted_object_index)
		{
			effect_handle_deleted_object(effect_index);
		}
	}
}

static bool effect_handle_deleted_object(long effect_index)
{
	effect_datum *effect = effect_get(effect_index);
	bool result = true;

	if (!effect_delete(effect_index))
	{
		effect_definition const *effect_definition = (::effect_definition *)tag_get(EFFECT_DEFINITION_TAG, effect->definition_index);
		effect_location_datum *location_datum = NULL;

		for (long location_index = 0; location_index < effect_definition->locations.count; location_index++)
		{
			long location_datum_index = effect->location_datum_indices[location_index];
			bool local_location = location_index < SHORT_BITS ?
				TEST_BIT(effect_definition->local_locations0, location_index) :
				TEST_BIT(effect_definition->local_locations1, location_index - SHORT_BITS);

			if (local_location)
			{
				while ((location_datum = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent)) != NULL)
				{
					effect_get_transformed_location(effect, location_datum, &location_datum->matrix);
					location_datum->node_designator = NONE;
				}
			}
		}

		effect->object_index = NONE;
		effect_compute_scenario_location(effect);
		result = false;
	}

	return result;
}

void effects_handle_tag_changes(void)
{
}

static bool visible_sky_effect(effect_datum *effect)
{
	bool visible = false;

	if (render_sky_cluster_is_visible_sky_cluster(effect->location.cluster_index) && effect->object_index != NONE)
	{
		visible = true;
	}

	return visible;
}

static void effect_update_lighting_samples(effect_datum *effect, long object_index, s_effect_creation_data *creation_data, bool force_sample)
{
	bool valid_sample_made = false;

	profile_enter(effect_update_lighting_section);

	if (creation_data != NULL && creation_data->flags.test(_effect_creation_lighting_sampled_bit))
	{
		effect->lightmap_color = creation_data->lightmap_color;
		effect->diffuse_texture_color = creation_data->diffuse_texture_color;
		valid_sample_made = true;
	}

	if (!valid_sample_made && object_try_and_get_and_verify_type(object_index, _object_mask_all) != NULL)
	{
		long ultimate_parent_index = object_get_ultimate_parent(object_index);
		long render_state_index = object_get_cached_render_state(ultimate_parent_index);

		if (render_state_index != NONE)
		{
			object_render_state const *render_state = DATUM_GET(cached_object_render_states, render_state_index, object_render_state);

			if (render_state->lighting_valid)
			{
				valid_sample_made = true;
				effect->lightmap_color = render_state->radiosity.lightmap_color;
				effect->diffuse_texture_color = render_state->radiosity.diffuse_color;
			}
		}
	}

	if (force_sample && !valid_sample_made)
	{
		long location_datum_index = effect->location_datum_indices[0];
		effect_location_datum *location;
		render_radiosity radiosity;

		profile_enter(effect_update_lighting_sample_section);

		radiosity.diffuse_color = 0xFF404040;
		radiosity.lightmap_color = 0xFF404040;
		set_real_vector3d(&radiosity.incident_radiosity_vector, 0.0f, 0.0f, -1.0f);

		if (creation_data != NULL && creation_data->collision != NULL)
		{
			if (lights_distant_lighting_from_collision(creation_data->collision, &radiosity) == 0)
			{
				valid_sample_made = true;
			}
		}

		if (!valid_sample_made)
		{
			location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_both);

			if (location != NULL)
			{
				real_matrix4x3 storage;
				real_matrix4x3 const *first_valid_location_matrix = effect_get_transformed_location_world_or_local(effect, location, &storage, false);

				if (lights_distant_lighting_at_point(0, NONE, false, &first_valid_location_matrix->position, &radiosity, NULL) == 0)
				{
					valid_sample_made = true;
				}
			}
		}

		if (valid_sample_made)
		{
			effect->lightmap_color = radiosity.lightmap_color;
			effect->diffuse_texture_color = radiosity.diffuse_color;
		}

		profile_exit(effect_update_lighting_sample_section);
	}

	if (creation_data != NULL && !creation_data->flags.test(_effect_creation_lighting_sampled_bit) && valid_sample_made)
	{
		creation_data->flags.set(_effect_creation_lighting_sampled_bit, true);
		creation_data->lightmap_color = effect->lightmap_color;
		creation_data->diffuse_texture_color = effect->diffuse_texture_color;
	}

	profile_exit(effect_update_lighting_section);
}
