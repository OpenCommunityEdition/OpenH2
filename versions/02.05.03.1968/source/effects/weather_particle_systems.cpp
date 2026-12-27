/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "effects/weather_particle_definitions.h"
#include "effects/weather_particle_systems.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\weather_particle_systems.cpp"

enum
{
	MAXIMUM_NUMBER_OF_WEATHER_PARTICLES_PER_MAP = 512
};

/* ---------- types */

struct weather_particle_type_datum
{
	real density;
	real box_width;
	short particle_count;
	word pad;
	long first_particle_index;
};

struct weather_particle_system_datum
{
	long definition_index;
	real time;
	real time_delta_sec;
	real scale;
	location location;
	short weather_palette_index;
	bool under_water;
	byte pad;
	weather_particle_type_datum types[MAXIMUM_NUMBER_OF_WEATHER_PARTICLE_TYPES];
};

struct weather_particle_datum
{
	short identifier;
	word pad1;
	real_point3d position;
	real_vector3d velocity;
	real_vector3d acceleration;
	short sequence_index;
	word pad2;
	real sprite_index;
	real rotation;
	real_argb_color color;
	real radius;
	real rotation_rate;
	real animation_rate;
	long next_particle_index;
};

/* ---------- prototypes */

static weather_particle_system_datum *weather_particle_system_get(long user_index);
static weather_particle_type_datum *weather_particle_system_get_type(weather_particle_system_datum *system, short type_index);

/* ---------- globals */

s_data_array *weather_particle_data;

static struct
{
	short active_system_count;
	weather_particle_system_datum systems[k_number_of_users];
} weather_particle_system_globals;

/* ---------- code */

void weather_particle_systems_initialize(void)
{
	weather_particle_data = data_new("weather particles", MAXIMUM_NUMBER_OF_WEATHER_PARTICLES_PER_MAP, sizeof(weather_particle_datum));
	if (!weather_particle_data)
	{
		error(_error_immediate, "couldn't allocate weather particle system globals.");
	}
}

void weather_particle_systems_initialize_for_new_map(void)
{
	long user_index;

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		weather_particle_system_get(user_index)->definition_index = NONE;
	}

	weather_particle_system_globals.active_system_count = 0;
	data_make_valid(weather_particle_data);
}

static weather_particle_system_datum *weather_particle_system_get(long user_index)
{
	match_assert(THIS_FILE, 92, user_index>=0 && user_index<k_number_of_users);

	return &weather_particle_system_globals.systems[user_index];
}

void weather_particle_system_new(short system_index, long definition_index, real scale)
{
	weather_particle_system_datum *system = weather_particle_system_get(system_index);
	weather_particle_system_definition const *system_definition = weather_particle_system_definition_get(definition_index);
	short type_index;

	match_assert(THIS_FILE, 178, system->definition_index==NONE);

	system->definition_index = definition_index;
	system->scale = scale;
	system->time = 0.0f;
	system->time_delta_sec = 0.0f;
	weather_particle_system_globals.active_system_count++;

	for (type_index = 0; type_index < system_definition->particle_types.count; type_index++)
	{
		weather_particle_type_datum *type = weather_particle_system_get_type(system, type_index);
		weather_particle_type_definition const *type_definition = TAG_BLOCK_GET_ELEMENT(&system_definition->particle_types, type_index, weather_particle_type_definition);

		type->first_particle_index = NONE;
		type->particle_count = 0;
		type->density = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 194, type_definition->particle_count_lower_bound, type_definition->particle_count_upper_bound);
		type->box_width = type_definition->distance_fadeout_end;
	}
}

static weather_particle_type_datum *weather_particle_system_get_type(weather_particle_system_datum *system, short type_index)
{
	weather_particle_system_definition const *definition = weather_particle_system_definition_get(system->definition_index);

	match_assert(THIS_FILE, 103, type_index>=0 && type_index<definition->particle_types.count);

	return &system->types[type_index];
}

void weather_particle_system_delete(short system_index)
{
	weather_particle_system_datum *system = weather_particle_system_get(system_index);
	weather_particle_system_definition const *system_definition = weather_particle_system_definition_get(system->definition_index);
	short type_index;

	for (type_index = 0; type_index < system_definition->particle_types.count; type_index++)
	{
		weather_particle_type_datum *type = weather_particle_system_get_type(system, type_index);

		while (type->first_particle_index != NONE)
		{
		}
	}

	weather_particle_system_globals.active_system_count--;
	system->definition_index = NONE;
}

void weather_particle_systems_dispose_from_old_map(void)
{
	if (weather_particle_data->valid)
	{
		data_make_invalid(weather_particle_data);
	}
}

void weather_particle_systems_dispose(void)
{
	if (weather_particle_data)
	{
		data_dispose(weather_particle_data);
		weather_particle_data = NULL;
	}
}

void weather_particle_systems_render(void)
{
}
