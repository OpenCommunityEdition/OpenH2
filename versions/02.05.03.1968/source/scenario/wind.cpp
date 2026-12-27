/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "scenario/wind.h"
#include "scenario/wind_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\scenario\\wind.cpp"

enum
{
	WIND_VARIANCE_BOX_RESOLUTION = 64,
	WIND_VARIANCE_BOX_SCALE = 8,
	NUMBER_OF_WIND_VARIANCE_BOX_CONTROL_POINTS = 8,
	WIND_VARIANCE_RESOLUTION_PER_CONTROL_POINT = 8
};

/* ---------- types */

struct wind_state
{
	bool valid;
	real velocity_variance;
	real_euler_angles2d angular_variance;
	real velocity;
	real_vector3d velocity3d;
};

/* ---------- prototypes */

static void wind_variance_initialize(void);
static void wind_variance_get(real_point3d const *position, real_vector3d *wind, real wind_local_variation_rate, real max_magnitude);

/* ---------- globals */

long global_environment_index = NONE;

struct
{
	bool initialized;
	real_vector3d variance[3][WIND_VARIANCE_BOX_RESOLUTION];
	short count;
	wind_state wind_states[MAXIMUM_WEATHER_PALETTE_ENTRIES_PER_STRUCTURE];
	long time;
} wind_globals;

/* ---------- public code */

void wind_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 65, !wind_globals.initialized);
	csmemset(&wind_globals, 0, sizeof(wind_globals));
	wind_globals.initialized = true;
	wind_variance_initialize();
}

void wind_dispose_from_old_map(void)
{
	wind_globals.initialized = false;
}

void wind_update(void)
{
	short i;
	structure_bsp *structure = global_structure_bsp_get();

	match_assert(THIS_FILE, 89, wind_globals.initialized);
	wind_globals.time++;

	for (i = 0; i < structure->weather_palette.count; i++)
	{
		structure_weather_palette_entry *weather = TAG_BLOCK_GET_ELEMENT(&structure->weather_palette, i, structure_weather_palette_entry);
		wind_state *wind = &wind_globals.wind_states[i];

		if (weather->wind.index != NONE)
		{
			real_euler_angles2d direction;
			wind_definition *wind_definition = (struct wind_definition *)tag_get(WIND_DEFINITION_TAG, weather->wind.index);
			real variance_change = 0.01f;

			wind->velocity_variance += _random_range(get_global_local_random_seed_address(), THIS_FILE, 105, 0, 2) ? variance_change : -variance_change;
			wind->velocity_variance = PIN(wind->velocity_variance, 0.0f, 1.0f);
			wind->angular_variance.pitch += _random_range(get_global_local_random_seed_address(), THIS_FILE, 107, 0, 2) ? variance_change : -variance_change;
			wind->angular_variance.pitch = PIN(wind->angular_variance.pitch, -1.0f, 1.0f);
			wind->angular_variance.yaw += _random_range(get_global_local_random_seed_address(), THIS_FILE, 109, 0, 2) ? variance_change : -variance_change;
			wind->angular_variance.yaw = PIN(wind->angular_variance.yaw, -1.0f, 1.0f);
			wind->velocity = wind_definition->velocity_lower_bound + (wind_definition->velocity_upper_bound - wind_definition->velocity_lower_bound) * wind->velocity_variance;
			euler_angles2d_from_vector3d(&direction, &weather->wind_direction);
			direction.pitch += 0.5f * wind_definition->variation_area.pitch * wind->angular_variance.pitch;
			direction.yaw += 0.5f * wind_definition->variation_area.yaw * wind->angular_variance.yaw;
			vector3d_from_euler_angles2d(&wind->velocity3d, &direction);
			scale_vector3d(&wind->velocity3d, weather->wind_magnitude * wind->velocity, &wind->velocity3d);
			wind->valid = true;
		}
		else
		{
			wind->valid = false;
		}
	}

	wind_globals.count = structure->weather_palette.count;
}

void scenario_get_wind(location const *location, real_point3d const *position, real_vector3d *wind_vector, unsigned long flags)
{
	scenario_get_current(location, position, wind_vector, flags | FLAG(_scenario_current_force_no_water_bit));
}

void scenario_get_water_current(location const *location, real_point3d const *position, real_vector3d *wind_vector, unsigned long flags)
{
	scenario_get_current(location, position, wind_vector, flags | FLAG(_scenario_current_force_water_bit));
}

bool scenario_get_current(location const *location, real_point3d const *position, real_vector3d *wind_vector, unsigned long flags)
{
	bool underwater = false;
	short weather_palette_index = NONE;

	if (location->cluster_index != NONE)
	{
		structure_bsp *structure = global_structure_bsp_get();
		short fog_region_index = scenario_get_fog_region_index(location, TEST_FLAG(flags, _scenario_current_force_water_bit) ? NULL : position);

		weather_palette_index = TAG_BLOCK_GET_ELEMENT(&structure->clusters, location->cluster_index, structure_cluster)->weather_palette_index;

		if (fog_region_index != NONE)
		{
			structure_fog_region *fog_region = TAG_BLOCK_GET_ELEMENT(&structure->fog_regions, fog_region_index, structure_fog_region);

			if (fog_region->fog_palette_index != NONE && fog_region->weather_palette_index != NONE)
			{
				structure_fog_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&structure->fog_palette, fog_region->fog_palette_index, structure_fog_palette_entry);

				if (entry->fog.index != NONE)
				{
					fog_definition *fog = fog_definition_get(entry->fog.index);

					if (TEST_FLAG(fog->flags, _fog_definition_is_water_bit))
					{
						if (!TEST_FLAG(flags, _scenario_current_force_no_water_bit))
						{
							weather_palette_index = fog_region->weather_palette_index;
							underwater = true;
						}
					}
					else if (!TEST_FLAG(flags, _scenario_current_force_water_bit))
					{
						weather_palette_index = fog_region->weather_palette_index;
					}
				}
			}
		}
	}

	scenario_get_current_from_weather_palette(position, wind_vector, flags, weather_palette_index);

	return underwater;
}

void scenario_get_current_from_weather_palette(real_point3d const *position, real_vector3d *current_vector, unsigned long flags, short weather_palette_index)
{
	if (weather_palette_index >= 0 && weather_palette_index < wind_globals.count)
	{
		wind_state *wind = &wind_globals.wind_states[weather_palette_index];

		if (wind->valid)
		{
			real_vector3d wind_variance;
			structure_weather_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->weather_palette, weather_palette_index, structure_weather_palette_entry);
			wind_definition *wind_definition = (struct wind_definition *)tag_get(WIND_DEFINITION_TAG, palette_entry->wind.index);
			real local_variation_weight = TEST_FLAG(flags, _scenario_current_simple_bit) ? 0.0f : wind_definition->local_variation_weight;

			wind_variance_get(position, &wind_variance, wind_definition->local_variation_rate, wind->velocity * wind_definition->local_variation_weight);
			current_vector->i = (1.0f - local_variation_weight) * wind->velocity3d.i + wind_variance.i;
			current_vector->j = (1.0f - local_variation_weight) * wind->velocity3d.j + wind_variance.j;
			current_vector->k = (1.0f - local_variation_weight) * wind->velocity3d.k + wind_variance.k;

			if (TEST_FLAG(flags, _scenario_current_damped_bit))
			{
				current_vector->i *= 1.0f - wind_definition->damping;
				current_vector->j *= 1.0f - wind_definition->damping;
				current_vector->k *= 1.0f - wind_definition->damping;
			}
		}
		else
		{
			*current_vector = *global_zero_vector3d;
		}
	}
	else
	{
		*current_vector = *global_zero_vector3d;
	}
}

/* ---------- private code */

static void wind_variance_initialize(void)
{
	short i;
	short j;
	short k;
	real const h = 1.0f;
	real const sample_step = 1.0f / WIND_VARIANCE_RESOLUTION_PER_CONTROL_POINT;

	for (i = 0; i < NUMBER_OF_WIND_VARIANCE_BOX_CONTROL_POINTS; i++)
	{
		for (k = 0; k < 3; k++)
		{
			_random_direction3d(get_global_random_seed_address(), THIS_FILE, 269, &wind_globals.variance[k][i * WIND_VARIANCE_RESOLUTION_PER_CONTROL_POINT]);
		}
	}

	for (i = 0; i < NUMBER_OF_WIND_VARIANCE_BOX_CONTROL_POINTS; i++)
	{
		for (j = 1; j < WIND_VARIANCE_RESOLUTION_PER_CONTROL_POINT; j++)
		{
			for (k = 0; k < 3; k++)
			{
				word control_point_indices[4];
				real t = i * h + j * sample_step;

				control_point_indices[0] = (i - 1) & (NUMBER_OF_WIND_VARIANCE_BOX_CONTROL_POINTS - 1);
				control_point_indices[1] = i;
				control_point_indices[2] = (i + 1) & (NUMBER_OF_WIND_VARIANCE_BOX_CONTROL_POINTS - 1);
				control_point_indices[3] = (i + 2) & (NUMBER_OF_WIND_VARIANCE_BOX_CONTROL_POINTS - 1);
				uniform_cubic_spline_vector3d(
					&wind_globals.variance[k][i * WIND_VARIANCE_RESOLUTION_PER_CONTROL_POINT + j],
					&wind_globals.variance[k][control_point_indices[0] * WIND_VARIANCE_RESOLUTION_PER_CONTROL_POINT],
					&wind_globals.variance[k][control_point_indices[1] * WIND_VARIANCE_RESOLUTION_PER_CONTROL_POINT],
					&wind_globals.variance[k][control_point_indices[2] * WIND_VARIANCE_RESOLUTION_PER_CONTROL_POINT],
					&wind_globals.variance[k][control_point_indices[3] * WIND_VARIANCE_RESOLUTION_PER_CONTROL_POINT],
					(control_point_indices[1] - 1) * h,
					h,
					t);
			}
		}
	}
}

static void wind_variance_get(real_point3d const *position, real_vector3d *wind, real wind_local_variation_rate, real max_magnitude)
{
	short i;
	real const slope[3] = {0.1f, 0.2f, 0.07f};
	real scale = max_magnitude / 3.0f;

	*wind = *global_zero_vector3d;

	for (i = 0; i < 3; i++)
	{
		short index;
		real time_adjusted_position = (position->n[i] + wind_local_variation_rate * slope[i] * wind_globals.time) * WIND_VARIANCE_BOX_SCALE;

		*(long *)&time_adjusted_position &= LONG_MAX;
		time_adjusted_position += 8388608.0f;
		index = *(long *)&time_adjusted_position & (WIND_VARIANCE_BOX_RESOLUTION - 1);
		wind->i += wind_globals.variance[i][index].i;
		wind->j += wind_globals.variance[i][index].j;
		wind->k += wind_globals.variance[i][index].k;
	}

	wind->i *= scale;
	wind->j *= scale;
	wind->k *= scale;
}
