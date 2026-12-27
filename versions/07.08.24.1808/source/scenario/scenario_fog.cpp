/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "cache/cache_files.h"
#endif
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "scenario/scenario_interpolators.h"
#include "scenario/sky_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <ctype.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\scenario\\scenario_fog.cpp"

enum
{
	MAXIMUM_FOG_CLUSTERS = 512,
	MAXIMUM_REMIXED_FOGS = 24,
	MAXIMUM_ATMOSPHERIC_FOG_MIXERS = 2,
	k_maximum_fog_reports = 512
};

static real const k_maximum_fog_blend_distance = 10.0f; /* fog_build_atmospheric_fog, fog_build_cluster_queue */
static real const k_default_fog_blend_distance = 1.0f;
static real const k_fog_override_interpolation_time = 1.5f;

static real k_fog_override_interpolation_rate = 1.0f / k_fog_override_interpolation_time;
static real global_fog_blend_distance = k_default_fog_blend_distance; /* fog_build_atmospheric_fog */

/* ---------- macros */

#define MIXER_CONTROL(member) \
	{ offsetof(s_scenario_atmospheric_fog_palette_entry, member), sizeof(((s_scenario_atmospheric_fog_palette_entry *)NULL)->member) }

/* ---------- types */

/* Where the atmospheric fog of a cluster comes from. */
enum e_fog_source_type
{
	_fog_source_none = 0,
	_fog_source_empty_space,
	_fog_source_scenario,
	_fog_source_sky,
	k_fog_source_type_count
};

struct s_fog_cluster_queue_entry
{
	long cluster_index;
	real distance;
	long source_type;
	/* into the scenario's atmospheric fogs or its skies */
	long source_index;
	real weight;
	long remixed_fog_index;
};

struct s_mixer_offset_and_size
{
	long offset;
	long size;
};

/* Weighted sums of the fog of several clusters. remaining_weight is what the fogs added so far leave uncovered. */
struct s_fog_accumulator
{
	real_rgb_color color;
	real maximum_density;
	real minimum_distance;
	real maximum_distance;
	real total_weight;
	real remaining_weight;
};

/* Patchy fog. */
struct s_fog_accumulator2
{
	real_rgb_color colors[2];
	real minimum_density;
	real maximum_density;
	real minimum_distance;
	real maximum_distance;
	real total_weight;
	real remaining_weight;
};

/* Bloom override. */
struct s_fog_accumulator3
{
	real bloom_override_amount;
	real bloom_override_threshold;
	real bloom_override_brightness;
	real bloom_override_gamma_power;
	real total_weight;
	real remaining_weight;
};

/* The fog that the console commands can override. Bits of override_flags. */
enum e_fog_override
{
	_fog_override_mode = 0,
	_fog_override_atmospheric_fog,
	_fog_override_secondary_fog,
	_fog_override_sky_fog,
	_fog_override_planar_fog,
	_fog_override_planar_fog_plane,
	_fog_override_planar_max_atmospheric_depth,
	_fog_override_planar_eye_density,
	_fog_override_atmospheric_secondary_blend,
	_fog_override_atmospheric_planar_blend,
	k_number_of_fog_overrides
};

struct s_scenario_fog_globals
{
	bool report;
	bool report_summary;
	bool report_verbose;
	real_point3d camera_position;
	unsigned long override_flags;
	real override_times[k_number_of_fog_overrides];
	s_render_fog override_fog;
	s_render_fog override_fog_interpolated;

	/* scenario_fog_mode_control */
	bool promote_none_to_sky_only;
	bool promote_all_to_planar;
	bool promote_sky_only_to_atmospheric;
	bool promote_immersed_to_planar;

	real bloom_override_amount;
	real bloom_override_gamma_power;
};

/* ---------- prototypes */

static void fog_build_atmospheric_fog(long cluster_index, real_point3d const *camera_position, real_vector3d const *camera_forward, s_render_fog *result);
static long fog_build_cluster_queue(long cluster_index, real_point3d const *camera_position, long cluster_queue_length, s_fog_cluster_queue_entry *cluster_queue);
static long fog_build_remixed_fog_array(s_fog_cluster_queue_entry *cluster_queue, long cluster_count, s_scenario_atmospheric_fog_palette_entry *remixed_fog_array, long maximum_fog_mixers);
static void fog_mix_real_values(byte const *source_a_ptr, real source_a_weight, byte const *source_b_ptr, real source_b_weight, byte *destination_ptr, s_mixer_offset_and_size const *in_mixer_controls, long mixer_control_count, long structure_size);
static real fog_override_amount_get(long fog_override);
static bool fog_build_planar_fog(long cluster_index, real_point3d const *camera_position, real_vector3d const *camera_forward, s_render_fog *result);
static void fog_build_adjust_parameters(s_render_fog *result);
static void fog_build_camera_dependent_planar_fog_parameters(long cluster_index, real_point3d const *camera_position, bool immersed, s_render_fog *result);
static real PIN_snap_0_to_1(real value);
static void fog_build_adjust_patchy_fog_parameters(s_render_fog *result);
static long fog_compute_render_fog_mode(s_render_fog *result);
static long fog_get_cluster_sky_definition_index(structure_cluster const *cluster, long *scenario_sky_palette_index);
static void fog_accumulator_new(s_fog_accumulator *result);
static void fog_accumulator_add(real_rgb_color const *color, real maximum_density, real minimum_distance, real maximum_distance, real weight, s_fog_accumulator *result);
static void fog_accumulator_add_accumulator(s_fog_accumulator const *fog, real weight, s_fog_accumulator *result);
static void fog_build_sky_accumulators(long sky_definition_index, real_vector3d const *view_direction, s_fog_accumulator *accum_atmospheric_fog, s_fog_accumulator *accum_atmospheric_secondary_fog, s_fog_accumulator *accum_sky_fog);
static void fog_accumulator2_new(s_fog_accumulator2 *result);
static void fog_accumulator2_add(real_rgb_color const *color0, real_rgb_color const *color1, real minimum_density, real maximum_density, real minimum_distance, real maximum_distance, real weight, s_fog_accumulator2 *result);
static void fog_accumulator3_new(s_fog_accumulator3 *result);
static void fog_accumulator3_add(real bloom_override_amount, real bloom_override_threshold, real bloom_override_brightness, real bloom_override_gamma_power, real weight, s_fog_accumulator3 *result);
static void fog_report_begin(long cluster_index);
static void fog_report_atmospheric_fog_sources(s_fog_cluster_queue_entry const *cluster_queue, long cluster_count, s_scenario_atmospheric_fog_palette_entry const *remixed_fog_array, long remixed_fog_count, bool override_active);
static void fog_report_summary(s_render_fog const *result);
static char const *fog_report_mode_get_string(long mode);
static bool compare_fog_reports_by_weight(void const *a, void const *b, void const *compare_data);
static void fog_override_update_fraction(real *value, real target_value);
static void fog_override_stop(long fog_override);
static real fog_override_time_get(void);
static void fog_override_start(long fog_override);
static bool fog_get_color_from_string(char const *color_string, real_argb_color *result);
static bool fog_get_value_from_string(char const *value_string, real *result);
static s_scenario_atmospheric_fog_palette_entry const *scenario_get_atmospheric_fog(long atmospheric_fog_index);
static s_scenario_atmospheric_fog_palette_entry const *scenario_get_remixed_atmospheric_fog(long atmospheric_fog_index, long remixed_fog_index, s_scenario_atmospheric_fog_palette_entry const *remixed_fog_array, long remixed_fog_count);
static s_scenario_planar_fog_palette_entry const *scenario_get_planar_fog(long planar_fog_index);

/* ---------- globals */

static s_scenario_fog_globals scenario_fog_globals;

/* ---------- code */

void scenario_fog_report(void)
{
	scenario_fog_globals.report = true;
	scenario_fog_globals.report_summary = false;
	scenario_fog_globals.report_verbose = false;
}

void scenario_fog_report_summary(void)
{
	scenario_fog_globals.report = false;
	scenario_fog_globals.report_summary = true;
	scenario_fog_globals.report_verbose = false;
}

void scenario_fog_report_verbose(void)
{
	scenario_fog_globals.report = true;
	scenario_fog_globals.report_summary = true;
	scenario_fog_globals.report_verbose = true;
}

real scenario_get_fog_at_point(location const *location, real_point3d const *camera_position, real_point3d const *point)
{
	return 0.0f;
}

void scenario_get_fog_vision_mode_hack(real maximum_distance, s_render_fog *result)
{
	match_assert(THIS_FILE, 273, result);

	if (maximum_distance > 0.0f)
	{
		csmemset(result, 0, sizeof(*result));
		result->mode = _render_fog_mode_atmospheric;
		result->atmospheric_max_distance = maximum_distance;
		result->atmospheric_max_density = 1.0f;
		result->atmospheric_planar_blend = 1.0f;
		result->patchy_fog_definition_index = NONE;
		result->planar_fog_definition_index = NONE;
	}
}

void scenario_get_fog(long cluster_index, real_point3d const *camera_position, real_vector3d const *camera_forward, bool draw_sky, bool enabled, s_render_fog *result)
{
	match_assert(THIS_FILE, 299, camera_position);
	match_assert(THIS_FILE, 300, camera_forward);
	match_assert(THIS_FILE, 301, result);

	csmemset(result, 0, sizeof(*result));
	result->patchy_fog_definition_index = NONE;
	result->planar_fog_definition_index = NONE;
	result->draw_sky = draw_sky;

	if (global_structure_bsp && global_scenario && cluster_index != NONE && enabled)
	{
		bool immersed = false;

		scenario_fog_globals.camera_position = *camera_position;

		fog_report_begin(cluster_index);
		fog_build_atmospheric_fog(cluster_index, camera_position, camera_forward, result);
		immersed = fog_build_planar_fog(cluster_index, camera_position, camera_forward, result);
		fog_build_adjust_parameters(result);
		fog_build_camera_dependent_planar_fog_parameters(cluster_index, camera_position, immersed, result);
		fog_build_adjust_patchy_fog_parameters(result);
		result->mode = fog_compute_render_fog_mode(result);

		if (draw_sky)
		{
			if (result->sky_fog_alpha < 1.0f)
			{
				result->draw_sky = true;
				result->draw_sky_fog = result->sky_fog_alpha > 0.0f;
			}
			else
			{
				result->draw_sky = false;
				result->clear_color = result->sky_fog_color_adjusted;
				result->sky_fog_max_density = 1.0f;
			}
		}
		else if (result->planar_max_density == 0.0f)
		{
			if (result->atmospheric_max_density == 1.0f &&
				(result->atmospheric_secondary_max_density == 0.0f || result->atmospheric_secondary_blend == 1.0f))
			{
				result->clear_color = result->atmospheric_color;
				result->view_max_distance = result->atmospheric_max_distance;
				result->view_max_distance_valid = true;
			}
			else if (result->atmospheric_secondary_max_density == 1.0f &&
				(result->atmospheric_max_density == 0.0f || result->atmospheric_secondary_blend == 0.0f))
			{
				result->clear_color = result->secondary_color;
				result->view_max_distance = result->secondary_max_distance;
				result->view_max_distance_valid = true;
			}
			else if (result->atmospheric_max_density == 1.0f || result->atmospheric_secondary_max_density == 1.0f)
			{
				real_rgb_color const *atmospheric_color = &result->atmospheric_color;
				real_rgb_color const *secondary_color = &result->secondary_color;
				real atmospheric_maximum_density = result->atmospheric_max_density;
				real secondary_maximum_density = result->atmospheric_secondary_max_density;
				real atmospheric_contribution = (1.0f - (1.0f - result->atmospheric_secondary_blend) * secondary_maximum_density) * atmospheric_maximum_density;
				real secondary_contribution = (1.0f - (0.0f + result->atmospheric_secondary_blend) * atmospheric_maximum_density) * secondary_maximum_density;

				result->clear_color.red = PIN(atmospheric_contribution * atmospheric_color->red + secondary_contribution * secondary_color->red, 0.0f, 1.0f);
				result->clear_color.green = PIN(atmospheric_contribution * atmospheric_color->green + secondary_contribution * secondary_color->green, 0.0f, 1.0f);
				result->clear_color.blue = PIN(atmospheric_contribution * atmospheric_color->blue + secondary_contribution * secondary_color->blue, 0.0f, 1.0f);
				result->view_max_distance = MAX(result->atmospheric_max_distance, result->secondary_max_distance);
				result->view_max_distance_valid = true;
			}
		}

		if (result->mode == _render_fog_mode_planar &&
			result->planar_fog_definition_index != NONE &&
			result->planar_eye_density == 0.0f &&
			result->atmospheric_planar_blend == 0.0f)
		{
			s_planar_fog_definition const *planar_fog = (s_planar_fog_definition const *)tag_get(PLANAR_FOG_DEFINITION_TAG, result->planar_fog_definition_index);

			if (TEST_FLAG(planar_fog->flags, _planar_fog_render_only_submerged_geometry_bit) && rasterizer_debug_options.fog_planar_separate_enabled)
			{
				result->planar_separate_mode = true;
			}
		}

		if (result->patchy_fog_definition_index != NONE)
		{
			s_patchy_fog_definition const *patchy_fog = (s_patchy_fog_definition const *)tag_get(PATCHY_FOG_DEFINITION_TAG, result->patchy_fog_definition_index);

			result->patchy_fog_sort_behind_transparents = TEST_FLAG(patchy_fog->flags, _patchy_fog_sort_behind_transparents_bit);
		}

		fog_report_summary(result);

		scenario_fog_globals.bloom_override_amount = result->bloom_override_amount;
		scenario_fog_globals.bloom_override_gamma_power = result->bloom_override_gamma_power;
	}

	scenario_fog_globals.report = false;
	scenario_fog_globals.report_summary = false;
	scenario_fog_globals.report_verbose = false;
}

void scenario_get_fog_bloom_override_gamma_settings(real *bloom_override_amount, real *bloom_override_gamma_power)
{
	match_assert(THIS_FILE, 456, bloom_override_amount);
	match_assert(THIS_FILE, 457, bloom_override_gamma_power);

	*bloom_override_amount = scenario_fog_globals.bloom_override_amount;
	*bloom_override_gamma_power = scenario_fog_globals.bloom_override_gamma_power;
}

static void fog_build_atmospheric_fog(long cluster_index, real_point3d const *camera_position, real_vector3d const *camera_forward, s_render_fog *result)
{
	s_fog_accumulator accum_atmospheric_fog;
	s_fog_accumulator accum_atmospheric_secondary_fog;
	s_fog_accumulator accum_atmospheric_planar_override;
	s_fog_accumulator accum_sky_fog;
	s_fog_accumulator2 accum_patchy_fog;
	s_fog_accumulator3 accum_bloom;
	s_fog_cluster_queue_entry cluster_queue[MAXIMUM_FOG_CLUSTERS];
	long cluster_queue_index;
	long cluster_queue_count = 0;
	long patchy_fog_definition_index = NONE;
	real highest_patchy_fog_weight = 0.0f;
	bool fog_override_active = false;
	long const maximum_fog_mixers = MAXIMUM_REMIXED_FOGS;
	s_scenario_atmospheric_fog_palette_entry remixed_fog_array[maximum_fog_mixers];
	long remixed_fog_count = 0;

	match_assert(THIS_FILE, 812, camera_position);
	match_assert(THIS_FILE, 813, camera_forward);
	match_assert(THIS_FILE, 814, result);

	cluster_queue_count = fog_build_cluster_queue(cluster_index, camera_position, NUMBEROF(cluster_queue), cluster_queue);
	remixed_fog_count = fog_build_remixed_fog_array(cluster_queue, cluster_queue_count, remixed_fog_array, maximum_fog_mixers);

	fog_accumulator_new(&accum_atmospheric_fog);
	fog_accumulator_new(&accum_atmospheric_secondary_fog);
	fog_accumulator_new(&accum_atmospheric_planar_override);
	fog_accumulator_new(&accum_sky_fog);
	fog_accumulator2_new(&accum_patchy_fog);
	fog_accumulator3_new(&accum_bloom);

	for (cluster_queue_index = 0; cluster_queue_index < cluster_queue_count; cluster_queue_index++)
	{
		s_fog_cluster_queue_entry *entry = &cluster_queue[cluster_queue_index];
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 837, global_structure_bsp)->clusters, entry->cluster_index, structure_cluster const);
		long scenario_sky_palette_index = NONE;
		long sky_definition_index = fog_get_cluster_sky_definition_index(cluster, &scenario_sky_palette_index);
		bool fog_used = false;
		bool patchy_fog_used = false;

		entry->source_type = _fog_source_none;
		entry->source_index = NONE;
		entry->weight = 0.0f;

		if (cluster->scenario_atmospheric_fog_index != NONE)
		{
			s_scenario_atmospheric_fog_palette_entry const *scenario_atmospheric_fog = scenario_get_remixed_atmospheric_fog(
				cluster->scenario_atmospheric_fog_index,
				entry->remixed_fog_index,
				remixed_fog_array,
				remixed_fog_count);

			if (scenario_atmospheric_fog)
			{
				real spread_distance = scenario_atmospheric_fog->spread_distance > 0.0f ? MIN(k_maximum_fog_blend_distance, scenario_atmospheric_fog->spread_distance) : global_fog_blend_distance;
				real weight = PIN(1.0f - entry->distance / spread_distance, 0.0f, 1.0f);

				if (entry->cluster_index == cluster_index)
				{
					result->camera_immersion_flags = scenario_atmospheric_fog->camera_immersion_flags;
				}

				if (weight > 0.0f)
				{
					fog_accumulator_add(&scenario_atmospheric_fog->color, scenario_atmospheric_fog->maximum_density, scenario_atmospheric_fog->start_distance, scenario_atmospheric_fog->opaque_distance, weight, &accum_atmospheric_fog);
					fog_accumulator_add(&scenario_atmospheric_fog->secondary_color, scenario_atmospheric_fog->secondary_maximum_density, scenario_atmospheric_fog->secondary_start_distance, scenario_atmospheric_fog->secondary_opaque_distance, weight, &accum_atmospheric_secondary_fog);
					fog_accumulator_add(&scenario_atmospheric_fog->planar_color, scenario_atmospheric_fog->planar_maximum_density, scenario_atmospheric_fog->planar_minimum_distance_bias, scenario_atmospheric_fog->planar_override_amount, weight, &accum_atmospheric_planar_override);

					if (scenario_atmospheric_fog->patchy_fog.maximum_density > 0.0f)
					{
						s_scenario_patchy_fog const *patchy_fog = &match_assert_return(THIS_FILE, 892, scenario_atmospheric_fog)->patchy_fog;

						if (patchy_fog->patchy_fog.index != NONE && patchy_fog->maximum_density > 0.0f)
						{
							fog_accumulator2_add(
								&patchy_fog->colors[0],
								&patchy_fog->colors[1],
								patchy_fog->minimum_density,
								patchy_fog->maximum_density,
								patchy_fog->minimum_distance,
								patchy_fog->maximum_distance,
								weight,
								&accum_patchy_fog);

							if (entry->cluster_index == cluster_index || weight > highest_patchy_fog_weight)
							{
								patchy_fog_definition_index = patchy_fog->patchy_fog.index;
								highest_patchy_fog_weight = weight;
							}

							patchy_fog_used = true;
						}
					}

					if (scenario_atmospheric_fog->bloom_override_amount > 0.0f)
					{
						fog_accumulator3_add(
							scenario_atmospheric_fog->bloom_override_amount,
							scenario_atmospheric_fog->bloom_override_threshold,
							scenario_atmospheric_fog->bloom_override_brightness,
							scenario_atmospheric_fog->bloom_override_gamma_power,
							weight,
							&accum_bloom);
					}

					entry->source_type = _fog_source_scenario;
					entry->source_index = cluster->scenario_atmospheric_fog_index;
					entry->weight = weight;
				}

				fog_used = true;
			}
		}
		else if (sky_definition_index != NONE)
		{
			s_sky_definition const *sky = (s_sky_definition const *)tag_get(SKY_DEFINITION_TAG, sky_definition_index);
			real spread_distance = sky->maximum_fog_distance > 0.0f ? MIN(k_maximum_fog_blend_distance, sky->maximum_fog_distance) : global_fog_blend_distance;
			real weight = PIN(1.0f - entry->distance / spread_distance, 0.0f, 1.0f);

			if (weight > 0.0f)
			{
				s_fog_accumulator accum_sky_atmospheric_fog;
				s_fog_accumulator accum_sky_atmospheric_secondary_fog;
				s_fog_accumulator accum_sky_sky_fog;

				fog_build_sky_accumulators(sky_definition_index, camera_forward, &accum_sky_atmospheric_fog, &accum_sky_atmospheric_secondary_fog, &accum_sky_sky_fog);
				fog_accumulator_add_accumulator(&accum_sky_atmospheric_fog, weight, &accum_atmospheric_fog);
				fog_accumulator_add_accumulator(&accum_sky_atmospheric_secondary_fog, weight, &accum_atmospheric_secondary_fog);
				fog_accumulator_add_accumulator(&accum_sky_sky_fog, weight, &accum_sky_fog);
				accum_atmospheric_planar_override.total_weight += weight;

				if (sky->patchy_fog.count > 0)
				{
					s_scenario_patchy_fog const *patchy_fog = TAG_BLOCK_GET_ELEMENT(&sky->patchy_fog, 0, s_scenario_patchy_fog const);

					if (patchy_fog->patchy_fog.index != NONE && patchy_fog->maximum_density > 0.0f)
					{
						fog_accumulator2_add(
							&patchy_fog->colors[0],
							&patchy_fog->colors[1],
							patchy_fog->minimum_density,
							patchy_fog->maximum_density,
							patchy_fog->minimum_distance,
							patchy_fog->maximum_distance,
							weight,
							&accum_patchy_fog);

						if (entry->cluster_index == cluster_index || weight > highest_patchy_fog_weight)
						{
							patchy_fog_definition_index = patchy_fog->patchy_fog.index;
							highest_patchy_fog_weight = weight;
						}

						patchy_fog_used = true;
					}
				}

				if (sky->bloom_override_amount > 0.0f)
				{
					fog_accumulator3_add(
						sky->bloom_override_amount,
						sky->bloom_override_threshold,
						sky->bloom_override_brightness,
						sky->bloom_override_gamma_power,
						weight,
						&accum_bloom);
				}

				entry->source_type = _fog_source_sky;
				entry->source_index = scenario_sky_palette_index;
				entry->weight = weight;
			}

			fog_used = true;
		}

		if (!fog_used)
		{
			real weight = MAX(0.0f, 1.0f - entry->distance / global_fog_blend_distance);

			accum_atmospheric_fog.total_weight += weight;
			accum_atmospheric_secondary_fog.total_weight += weight;
			accum_atmospheric_planar_override.total_weight += weight;
			accum_sky_fog.total_weight += weight;
			accum_patchy_fog.total_weight += weight;

			entry->source_type = _fog_source_empty_space;
			entry->source_index = NONE;
			entry->weight = weight;
		}

		if (!patchy_fog_used)
		{
			real weight = MAX(0.0f, 1.0f - entry->distance / global_fog_blend_distance);

			accum_patchy_fog.total_weight += weight;
		}
	}

	if (accum_atmospheric_fog.total_weight > 0.0f && accum_atmospheric_fog.maximum_density > 0.0f)
	{
		real scale = 1.0f / accum_atmospheric_fog.total_weight;

		result->atmospheric_color.red = scale * accum_atmospheric_fog.color.red;
		result->atmospheric_color.green = scale * accum_atmospheric_fog.color.green;
		result->atmospheric_color.blue = scale * accum_atmospheric_fog.color.blue;
		result->atmospheric_max_density = scale * accum_atmospheric_fog.maximum_density;
		result->atmospheric_min_distance = scale * accum_atmospheric_fog.minimum_distance;
		result->atmospheric_max_distance = scale * accum_atmospheric_fog.maximum_distance;
	}

	{
		real amount = fog_override_amount_get(_fog_override_atmospheric_fog);

		if (amount > 0.0f)
		{
			result->atmospheric_max_density += (scenario_fog_globals.override_fog_interpolated.atmospheric_max_density - result->atmospheric_max_density) * amount;
			result->atmospheric_color.red += (scenario_fog_globals.override_fog_interpolated.atmospheric_color.red - result->atmospheric_color.red) * amount;
			result->atmospheric_color.green += (scenario_fog_globals.override_fog_interpolated.atmospheric_color.green - result->atmospheric_color.green) * amount;
			result->atmospheric_color.blue += (scenario_fog_globals.override_fog_interpolated.atmospheric_color.blue - result->atmospheric_color.blue) * amount;
			result->atmospheric_min_distance += (scenario_fog_globals.override_fog_interpolated.atmospheric_min_distance - result->atmospheric_min_distance) * amount;
			result->atmospheric_max_distance += (scenario_fog_globals.override_fog_interpolated.atmospheric_max_distance - result->atmospheric_max_distance) * amount;
			fog_override_active = true;
		}
	}

	if (accum_atmospheric_secondary_fog.total_weight > 0.0f && accum_atmospheric_secondary_fog.maximum_density > 0.0f)
	{
		real scale = 1.0f / accum_atmospheric_secondary_fog.total_weight;

		result->secondary_color.red = scale * accum_atmospheric_secondary_fog.color.red;
		result->secondary_color.green = scale * accum_atmospheric_secondary_fog.color.green;
		result->secondary_color.blue = scale * accum_atmospheric_secondary_fog.color.blue;
		result->atmospheric_secondary_max_density = scale * accum_atmospheric_secondary_fog.maximum_density;
		result->secondary_min_distance = scale * accum_atmospheric_secondary_fog.minimum_distance;
		result->secondary_max_distance = scale * accum_atmospheric_secondary_fog.maximum_distance;
	}

	{
		real amount = fog_override_amount_get(_fog_override_secondary_fog);

		if (amount > 0.0f)
		{
			result->atmospheric_secondary_max_density += (scenario_fog_globals.override_fog_interpolated.atmospheric_secondary_max_density - result->atmospheric_secondary_max_density) * amount;
			result->secondary_color.red += (scenario_fog_globals.override_fog_interpolated.secondary_color.red - result->secondary_color.red) * amount;
			result->secondary_color.green += (scenario_fog_globals.override_fog_interpolated.secondary_color.green - result->secondary_color.green) * amount;
			result->secondary_color.blue += (scenario_fog_globals.override_fog_interpolated.secondary_color.blue - result->secondary_color.blue) * amount;
			result->secondary_min_distance += (scenario_fog_globals.override_fog_interpolated.secondary_min_distance - result->secondary_min_distance) * amount;
			result->secondary_max_distance += (scenario_fog_globals.override_fog_interpolated.secondary_max_distance - result->secondary_max_distance) * amount;
			fog_override_active = true;
		}
	}

	if (accum_atmospheric_planar_override.total_weight > 0.0f && accum_atmospheric_planar_override.maximum_density > 0.0f)
	{
		real scale = 1.0f / accum_atmospheric_planar_override.total_weight;

		result->planar_override_color.red = scale * accum_atmospheric_planar_override.color.red;
		result->planar_override_color.green = scale * accum_atmospheric_planar_override.color.green;
		result->planar_override_color.blue = scale * accum_atmospheric_planar_override.color.blue;
		result->planar_override_max_density = scale * accum_atmospheric_planar_override.maximum_density;
		result->planar_override_min_distance_bias = scale * accum_atmospheric_planar_override.minimum_distance;
		result->planar_override_amount = scale * accum_atmospheric_planar_override.maximum_distance;
	}

	if (accum_sky_fog.total_weight > 0.0f && accum_sky_fog.maximum_density > 0.0f)
	{
		real scale = 1.0f / accum_sky_fog.total_weight;

		result->sky_fog_color.red = scale * accum_sky_fog.color.red;
		result->sky_fog_color.green = scale * accum_sky_fog.color.green;
		result->sky_fog_color.blue = scale * accum_sky_fog.color.blue;
		result->sky_fog_max_density = scale * accum_sky_fog.maximum_density;
	}

	{
		real amount = fog_override_amount_get(_fog_override_sky_fog);

		if (amount > 0.0f)
		{
			result->sky_fog_max_density += (scenario_fog_globals.override_fog_interpolated.sky_fog_max_density - result->sky_fog_max_density) * amount;
			result->sky_fog_color.red += (scenario_fog_globals.override_fog_interpolated.sky_fog_color.red - result->sky_fog_color.red) * amount;
			result->sky_fog_color.green += (scenario_fog_globals.override_fog_interpolated.sky_fog_color.green - result->sky_fog_color.green) * amount;
			result->sky_fog_color.blue += (scenario_fog_globals.override_fog_interpolated.sky_fog_color.blue - result->sky_fog_color.blue) * amount;
			fog_override_active = true;
		}
	}

	if (patchy_fog_definition_index != NONE && accum_patchy_fog.total_weight > 0.0f && accum_patchy_fog.maximum_density > 0.0f)
	{
		real scale = 1.0f / accum_patchy_fog.total_weight;

		result->patchy_fog_definition_index = patchy_fog_definition_index;
		result->patchy_color0.red = scale * accum_patchy_fog.colors[0].red;
		result->patchy_color0.green = scale * accum_patchy_fog.colors[0].green;
		result->patchy_color0.blue = scale * accum_patchy_fog.colors[0].blue;
		result->patchy_color1.red = scale * accum_patchy_fog.colors[1].red;
		result->patchy_color1.green = scale * accum_patchy_fog.colors[1].green;
		result->patchy_color1.blue = scale * accum_patchy_fog.colors[1].blue;
		result->patchy_min_density = scale * accum_patchy_fog.minimum_density;
		result->patchy_max_density = scale * accum_patchy_fog.maximum_density;
		result->patchy_min_distance = scale * accum_patchy_fog.minimum_distance;
		result->patchy_max_distance = scale * accum_patchy_fog.maximum_distance;
	}

	if (accum_bloom.total_weight > 0.0f)
	{
		real scale = 1.0f / accum_bloom.total_weight;

		result->bloom_override_amount = PIN(scale * accum_bloom.bloom_override_amount * (1.0f - accum_bloom.remaining_weight), 0.0f, 1.0f);
		result->bloom_override_threshold = PIN(scale * accum_bloom.bloom_override_threshold, 0.0f, 1.0f);
		result->bloom_override_brightness = PIN(scale * accum_bloom.bloom_override_brightness, 0.0f, 1.0f);
		result->bloom_override_gamma_power = scale * accum_bloom.bloom_override_gamma_power;
	}

	fog_report_atmospheric_fog_sources(cluster_queue, cluster_queue_count, remixed_fog_array, remixed_fog_count, fog_override_active);
}

static long fog_build_cluster_queue(long cluster_index, real_point3d const *camera_position, long cluster_queue_length, s_fog_cluster_queue_entry *cluster_queue)
{
	unsigned long visited_cluster_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_FOG_CLUSTERS)];
	short cluster_to_queue_indices[MAXIMUM_FOG_CLUSTERS];
	long cluster_read_index = 0;
	long cluster_write_index = 0;

	csmemset(visited_cluster_bitvector, 0, sizeof(visited_cluster_bitvector));

	cluster_queue[cluster_write_index].cluster_index = cluster_index;
	cluster_queue[cluster_write_index].distance = 0.0f;
	cluster_queue[cluster_write_index].remixed_fog_index = NONE;
	cluster_to_queue_indices[cluster_index] = (short)cluster_write_index;
	cluster_write_index++;
	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 486, visited_cluster_bitvector), cluster_index, true);

	while (cluster_read_index < cluster_write_index)
	{
		s_fog_cluster_queue_entry *entry = &cluster_queue[cluster_read_index++];
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 491, global_structure_bsp)->clusters, entry->cluster_index, structure_cluster const);
		long index;

		for (index = 0; index < cluster->portal_indices.count; index++)
		{
			long portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 496, cluster)->portal_indices, index, short const);
			cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 497, global_structure_bsp)->cluster_portals, portal_index, cluster_portal const);
			long neighbor_cluster_index = NONE;

			if (portal->cluster_indices[0] != entry->cluster_index)
			{
				neighbor_cluster_index = portal->cluster_indices[0];
			}
			else
			{
				neighbor_cluster_index = portal->cluster_indices[1];
			}

			if (neighbor_cluster_index != NONE)
			{
				real distance = structure_distance_to_portal(global_structure_bsp, portal, camera_position);

				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 516, visited_cluster_bitvector), neighbor_cluster_index))
				{
					long queue_index = cluster_to_queue_indices[neighbor_cluster_index];
					s_fog_cluster_queue_entry *queue_entry = &cluster_queue[queue_index];

					queue_entry->distance = MIN(distance, queue_entry->distance);
				}
				else if (distance < k_maximum_fog_blend_distance)
				{
					match_assert(THIS_FILE, 526, cluster_write_index>=0 && cluster_write_index<cluster_queue_length);
					match_assert(THIS_FILE, 527, neighbor_cluster_index>=0 && neighbor_cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

					cluster_queue[cluster_write_index].cluster_index = neighbor_cluster_index;
					cluster_queue[cluster_write_index].distance = distance;
					cluster_queue[cluster_write_index].remixed_fog_index = NONE;
					cluster_to_queue_indices[neighbor_cluster_index] = (short)cluster_write_index;
					cluster_write_index++;
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 533, visited_cluster_bitvector), neighbor_cluster_index, true);
				}
			}
		}
	}

	return cluster_write_index;
}

static long fog_build_remixed_fog_array(s_fog_cluster_queue_entry *cluster_queue, long cluster_count, s_scenario_atmospheric_fog_palette_entry *remixed_fog_array, long maximum_fog_mixers)
{
	long remixed_fog_count = 0;
	s_mixer_offset_and_size const k_atmospheric_fog_mixer_control[] =
	{
		MIXER_CONTROL(color),
		MIXER_CONTROL(spread_distance),
		MIXER_CONTROL(maximum_density),
		MIXER_CONTROL(start_distance),
		MIXER_CONTROL(opaque_distance),
		MIXER_CONTROL(secondary_color),
		MIXER_CONTROL(secondary_maximum_density),
		MIXER_CONTROL(secondary_start_distance),
		MIXER_CONTROL(secondary_opaque_distance),
		MIXER_CONTROL(planar_color),
		MIXER_CONTROL(planar_maximum_density),
		MIXER_CONTROL(planar_override_amount),
		MIXER_CONTROL(planar_minimum_distance_bias),
		MIXER_CONTROL(patchy_fog.colors),
		MIXER_CONTROL(patchy_fog.minimum_density),
		MIXER_CONTROL(patchy_fog.maximum_density),
		MIXER_CONTROL(patchy_fog.minimum_distance),
		MIXER_CONTROL(patchy_fog.maximum_distance)
	};

	match_assert(THIS_FILE, 631, cluster_queue);
	match_assert(THIS_FILE, 632, remixed_fog_array);

	if (global_scenario)
	{
		for (long cluster_queue_index = 0; cluster_queue_index < cluster_count; cluster_queue_index++)
		{
			s_fog_cluster_queue_entry *entry = &cluster_queue[cluster_queue_index];
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 641, global_structure_bsp)->clusters, entry->cluster_index, structure_cluster const);

			match_assert(THIS_FILE, 642, cluster);

			if (cluster->scenario_atmospheric_fog_index != NONE)
			{
				s_scenario_atmospheric_fog_palette_entry const *scenario_atmospheric_fog = scenario_get_atmospheric_fog(cluster->scenario_atmospheric_fog_index);

				if (scenario_atmospheric_fog && scenario_atmospheric_fog->mixers.count > 0)
				{
					real mixer_amounts[MAXIMUM_ATMOSPHERIC_FOG_MIXERS];
					real total_weight = 0.0f;
					real remaining_weight = 1.0f;
					long mixer_index;

					csmemset(mixer_amounts, 0, sizeof(mixer_amounts));

					for (mixer_index = 0; mixer_index < scenario_atmospheric_fog->mixers.count; mixer_index++)
					{
						s_scenario_atmospheric_fog_mixer const *mixer = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 661, scenario_atmospheric_fog)->mixers, mixer_index, s_scenario_atmospheric_fog_mixer const);

						if (IN_RANGE(mixer->runtime_atmospheric_fog_source_index, 0, global_scenario->atmospheric_fog_palette.count - 1) &&
							IN_RANGE(mixer->runtime_interpolator_index, 0, global_scenario->interpolators.count - 1))
						{
							real value = scenario_interpolator_get_current_value(mixer->runtime_interpolator_index);

							value = PIN(value, 0.0f, 1.0f);
							mixer_amounts[mixer_index] = value;
							total_weight += value;
							remaining_weight *= 1.0f - value;
						}
#ifdef DEBUG
						else
						{
							static bool warned = false;

							if (!warned)
							{
#ifdef TAG_BUILD
								error(_error_silent, c_string_resource(2733).c_str());
#else
								error(_error_silent, "### WARNING tried to access scenario fog or interpolator outside of palette - postprocess fucked up?!");
#endif
								warned = true;
							}
						}
#endif
					}

					if (total_weight > 0.0f)
					{
						s_scenario_atmospheric_fog_palette_entry temp_fog;
						real scale = 1.0f / total_weight;

						csmemset(&temp_fog, 0, sizeof(temp_fog));

						for (mixer_index = 0; mixer_index < scenario_atmospheric_fog->mixers.count; mixer_index++)
						{
							real weight = mixer_amounts[mixer_index];

							if (weight > 0.0f)
							{
								s_scenario_atmospheric_fog_mixer const *mixer = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 705, scenario_atmospheric_fog)->mixers, mixer_index, s_scenario_atmospheric_fog_mixer const);
								s_scenario_atmospheric_fog_palette_entry const *source_fog = scenario_get_atmospheric_fog(mixer->runtime_atmospheric_fog_source_index);

								match_assert(THIS_FILE, 708, source_fog);

								fog_mix_real_values(
									(byte const *)source_fog,
									scale * weight,
									(byte const *)&temp_fog,
									1.0f,
									(byte *)&temp_fog,
									k_atmospheric_fog_mixer_control,
									NUMBEROF(k_atmospheric_fog_mixer_control),
									sizeof(temp_fog));
							}
						}

						match_assert(THIS_FILE, 723, entry->remixed_fog_index==NONE);

						entry->remixed_fog_index = remixed_fog_count;
						remixed_fog_array[remixed_fog_count] = *scenario_atmospheric_fog;

						fog_mix_real_values(
							(byte const *)&temp_fog,
							1.0f - remaining_weight,
							(byte const *)scenario_atmospheric_fog,
							remaining_weight,
							(byte *)&remixed_fog_array[remixed_fog_count],
							k_atmospheric_fog_mixer_control,
							NUMBEROF(k_atmospheric_fog_mixer_control),
							sizeof(*scenario_atmospheric_fog));

						match_vassert(THIS_FILE, 740, remixed_fog_count<maximum_fog_mixers, "### ERROR too many fog mixers - tell Bernie to increase the count or don't use so many");

						remixed_fog_count++;
					}
				}
			}
		}
	}

	return remixed_fog_count;
}

static void fog_mix_real_values(byte const *source_a_ptr, real source_a_weight, byte const *source_b_ptr, real source_b_weight, byte *destination_ptr, s_mixer_offset_and_size const *in_mixer_controls, long mixer_control_count, long structure_size)
{
	match_assert(THIS_FILE, 563, source_a_ptr);
	match_assert(THIS_FILE, 564, source_b_ptr);
	match_assert(THIS_FILE, 565, destination_ptr);
	match_assert(THIS_FILE, 566, in_mixer_controls);
	match_assert(THIS_FILE, 567, mixer_control_count>=0);

	for (long mixer_control_index = 0; mixer_control_index < mixer_control_count; mixer_control_index++)
	{
		s_mixer_offset_and_size const *mixer_control = &in_mixer_controls[mixer_control_index];

		match_assert(THIS_FILE, 572, mixer_control->size%sizeof(real)==0);

		for (long offset = 0; offset < mixer_control->size; offset += sizeof(real))
		{
			long value_offset = offset + mixer_control->offset;
			real source_a = *(real const *)(source_a_ptr + value_offset);
			real source_b = *(real const *)(source_b_ptr + value_offset);

			real *destination = (real *)(destination_ptr + value_offset);

			*destination = source_a * source_a_weight + source_b * source_b_weight;
		}
	}
}

static real fog_override_amount_get(long fog_override)
{
	real amount = 0.0f;

	amount = TEST_FLAG(scenario_fog_globals.override_flags, fog_override) ? 1.0f : 0.0f;

	return amount * amount;
}

static bool fog_build_planar_fog(long cluster_index, real_point3d const *camera_position, real_vector3d const *camera_forward, s_render_fog *result)
{
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1208, global_structure_bsp)->clusters, cluster_index, structure_cluster);
	match_assert(THIS_FILE, 1209, cluster);

	long planar_fog_definition_index = NONE;
	bool immersed = false;

	plane3d_from_point_and_normal(&result->fog_plane, camera_position, camera_forward);

	if (cluster->visible_fog_plane_index != NONE)
	{
		s_structure_fog_plane const *fog_plane = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1219, global_structure_bsp)->fog_planes, cluster->visible_fog_plane_index, s_structure_fog_plane);

		match_assert(THIS_FILE, 1220, fog_plane);

		s_scenario_planar_fog_palette_entry const *planar_fog = scenario_get_planar_fog(fog_plane->scenario_planar_fog_index);

		if (planar_fog)
		{
			planar_fog_definition_index = planar_fog->planar_fog.index;
			result->fog_plane = fog_plane->plane;
			result->fog_plane_valid = true;

			if (scenario_fog_globals.report)
			{
				if (scenario_fog_globals.report_verbose)
				{
#ifdef TAG_BUILD
					error(_error_log, c_string_resource(2734).c_str(), c_string_converter(tag_get_name(planar_fog_definition_index)).get_wide(), fog_plane->scenario_planar_fog_index, cluster->visible_fog_plane_index);
#else
					error(_error_log, "    planar fog << \"%s\" scenario palette index #%d (structure fog plane #%d)", tag_get_name(planar_fog_definition_index), fog_plane->scenario_planar_fog_index, cluster->visible_fog_plane_index);
#endif
				}
				else
				{
#ifdef TAG_BUILD
					error(_error_log, c_string_resource(2735).c_str(), c_string_converter(tag_name_strip_path(tag_get_name(planar_fog_definition_index))).get_wide(), fog_plane->scenario_planar_fog_index);
#else
					error(_error_log, "    planar fog << \"%s\" #%d", tag_name_strip_path(tag_get_name(planar_fog_definition_index)), fog_plane->scenario_planar_fog_index);
#endif
				}
			}
		}
	}
	else if (cluster->planar_fog_designator != NONE)
	{
		if (!(cluster->planar_fog_designator & k_planar_fog_designator_fog_plane_flag))
		{
			long scenario_palette_index = cluster->planar_fog_designator & k_planar_fog_designator_index_mask;
			s_scenario_planar_fog_palette_entry const *planar_fog = scenario_get_planar_fog(scenario_palette_index);

			if (planar_fog)
			{
				planar_fog_definition_index = planar_fog->planar_fog.index;
				immersed = true;

				if (scenario_fog_globals.report)
				{
					if (scenario_fog_globals.report_verbose)
					{
#ifdef TAG_BUILD
						error(_error_log, c_string_resource(2736).c_str(), c_string_converter(tag_get_name(planar_fog_definition_index)).get_wide(), scenario_palette_index);
#else
						error(_error_log, "    immersed planar fog << \"%s\" scenario palette index #%d", tag_get_name(planar_fog_definition_index), scenario_palette_index);
#endif
					}
					else
					{
#ifdef TAG_BUILD
						error(_error_log, c_string_resource(2737).c_str(), c_string_converter(tag_name_strip_path(tag_get_name(planar_fog_definition_index))).get_wide(), scenario_palette_index);
#else
						error(_error_log, "    immersed planar fog << \"%s\" #%d", tag_name_strip_path(tag_get_name(planar_fog_definition_index)), scenario_palette_index);
#endif
					}
				}
			}
		}
#ifdef DEBUG
		else
		{
			static bool warned = false;

			if (!warned)
			{
#ifdef TAG_BUILD
				error(_error_silent, c_string_resource(2738).c_str());
#else
				error(_error_silent, "### WARNING something's fukt with planar fog (1) - tell Bernie");
#endif
				warned = true;
			}
		}
#endif
	}

	if (planar_fog_definition_index != NONE)
	{
		s_planar_fog_definition const *definition = (s_planar_fog_definition const *)tag_get(PLANAR_FOG_DEFINITION_TAG, planar_fog_definition_index);
		bool submerged = immersed;

		result->planar_atmospheric_depth_unlimited = true;

		if (result->fog_plane_valid && plane3d_distance_to_point(&result->fog_plane, camera_position) < 0.0f)
		{
			submerged = true;
		}

		if (!TEST_FLAG(definition->flags, _planar_fog_do_not_render_bit) &&
			(!TEST_FLAG(definition->flags, _planar_fog_do_not_render_unless_submerged_bit) || submerged))
		{
			result->planar_fog_definition_index = planar_fog_definition_index;
			result->planar_color = definition->color;
			result->planar_max_distance = definition->max_distance;
			result->planar_max_depth = definition->max_depth;
			result->planar_max_density = definition->max_density;
			result->planar_min_atmospheric_depth = definition->min_atmospheric_depth;
			result->planar_max_atmospheric_depth = definition->max_atmospheric_depth;
			result->planar_eye_offset_scale = PIN(definition->eye_offset_scale, -1.0f, 1.0f);

			if (!result->fog_plane_valid)
			{
				result->fog_plane.n = *camera_forward;
				result->fog_plane.d = MAX(result->planar_max_distance, result->planar_max_depth);
				result->fog_plane_valid = true;
			}

			if (definition->max_atmospheric_depth > definition->min_atmospheric_depth)
			{
				result->planar_atmospheric_depth_unlimited = false;
			}
		}
	}

	{
		real amount = fog_override_amount_get(_fog_override_planar_fog);

		if (amount > 0.0f)
		{
			result->planar_max_density += (scenario_fog_globals.override_fog_interpolated.planar_max_density - result->planar_max_density) * amount;
			result->planar_color.red += (scenario_fog_globals.override_fog_interpolated.planar_color.red - result->planar_color.red) * amount;
			result->planar_color.green += (scenario_fog_globals.override_fog_interpolated.planar_color.green - result->planar_color.green) * amount;
			result->planar_color.blue += (scenario_fog_globals.override_fog_interpolated.planar_color.blue - result->planar_color.blue) * amount;
			result->planar_eye_offset_scale += (scenario_fog_globals.override_fog_interpolated.planar_eye_offset_scale - result->planar_eye_offset_scale) * amount;
			result->planar_max_distance += (scenario_fog_globals.override_fog_interpolated.planar_max_distance - result->planar_max_distance) * amount;
			result->planar_max_depth += (scenario_fog_globals.override_fog_interpolated.planar_max_depth - result->planar_max_depth) * amount;

			if (!result->fog_plane_valid)
			{
				match_assert(THIS_FILE, 1381, valid_real_plane3d(&scenario_fog_globals.override_fog_interpolated.fog_plane));
				result->fog_plane = scenario_fog_globals.override_fog_interpolated.fog_plane;
				result->fog_plane_valid = true;
			}
		}
	}

	{
		real amount = fog_override_amount_get(_fog_override_planar_fog_plane);

		if (amount > 0.0f && result->fog_plane_valid)
		{
			match_assert(THIS_FILE, 1396, valid_real_plane3d(&scenario_fog_globals.override_fog_interpolated.fog_plane));
			match_assert(THIS_FILE, 1397, valid_real_plane3d(&result->fog_plane));
			normals_interpolate(&result->fog_plane.n, &scenario_fog_globals.override_fog_interpolated.fog_plane.n, amount, &result->fog_plane.n);
			result->fog_plane.d += (scenario_fog_globals.override_fog_interpolated.fog_plane.d - result->fog_plane.d) * amount;
		}
	}

	if (result->planar_override_amount > 0.0f)
	{
		real amount = result->planar_override_amount;

		result->planar_color.red += (result->planar_override_color.red - result->planar_color.red) * amount;
		result->planar_color.green += (result->planar_override_color.green - result->planar_color.green) * amount;
		result->planar_color.blue += (result->planar_override_color.blue - result->planar_color.blue) * amount;
		result->planar_max_density += (result->planar_override_max_density - result->planar_max_density) * amount;
		result->fog_plane_valid = true;
	}

	return immersed;
}

static void fog_build_adjust_parameters(s_render_fog *result)
{
	match_assert(THIS_FILE, 1428, result);

	if (TEST_FLAG(result->camera_immersion_flags, _scenario_atmospheric_fog_camera_immersion_disable_atmospheric_fog_bit))
	{
		result->atmospheric_max_density = 0.0f;
	}
	if (TEST_FLAG(result->camera_immersion_flags, _scenario_atmospheric_fog_camera_immersion_disable_secondary_fog_bit))
	{
		result->atmospheric_secondary_max_density = 0.0f;
	}
	if (TEST_FLAG(result->camera_immersion_flags, _scenario_atmospheric_fog_camera_immersion_disable_planar_fog_bit))
	{
		result->planar_max_density = 0.0f;
	}

	if (result->atmospheric_max_density > 0.0001f)
	{
		result->atmospheric_color.red = PIN(result->atmospheric_color.red, 0.0f, 1.0f);
		result->atmospheric_color.green = PIN(result->atmospheric_color.green, 0.0f, 1.0f);
		result->atmospheric_color.blue = PIN(result->atmospheric_color.blue, 0.0f, 1.0f);
		result->atmospheric_max_distance = MAX(result->atmospheric_min_distance + 0.0001f, result->atmospheric_max_distance);

		if (result->atmospheric_max_density > 0.9999f)
		{
			result->atmospheric_max_density = 1.0f;
		}
	}
	else
	{
		result->atmospheric_max_density = 0.0f;
	}
	if (result->atmospheric_max_density == 0.0f)
	{
		result->atmospheric_color = global_real_argb_black->rgb;
		result->atmospheric_min_distance = 0.0f;
		result->atmospheric_max_distance = 0.0f;
	}

	if (result->atmospheric_secondary_max_density > 0.0001f)
	{
		result->secondary_color.red = PIN(result->secondary_color.red, 0.0f, 1.0f);
		result->secondary_color.green = PIN(result->secondary_color.green, 0.0f, 1.0f);
		result->secondary_color.blue = PIN(result->secondary_color.blue, 0.0f, 1.0f);
		result->secondary_max_distance = MAX(result->secondary_min_distance + 0.0001f, result->secondary_max_distance);

		if (result->atmospheric_secondary_max_density > 0.9999f)
		{
			result->atmospheric_secondary_max_density = 1.0f;
		}
	}
	else
	{
		result->atmospheric_secondary_max_density = 0.0f;
	}
	if (result->atmospheric_secondary_max_density == 0.0f)
	{
		result->secondary_color = global_real_argb_black->rgb;
		result->secondary_min_distance = 0.0f;
		result->secondary_max_distance = 0.0f;
	}

	if (result->planar_max_density > 0.0001f)
	{
		result->planar_color.red = PIN(result->planar_color.red, 0.0f, 1.0f);
		result->planar_color.green = PIN(result->planar_color.green, 0.0f, 1.0f);
		result->planar_color.blue = PIN(result->planar_color.blue, 0.0f, 1.0f);
		result->planar_max_distance = MAX(0.0001f, result->planar_max_distance);
		result->planar_max_depth = MAX(0.0001f, result->planar_max_depth);

		if (!result->planar_atmospheric_depth_unlimited)
		{
			result->planar_max_atmospheric_depth = MAX(0.0001f, result->planar_max_atmospheric_depth);
			result->planar_min_atmospheric_depth = result->planar_max_atmospheric_depth / 8.0f;
		}

		if (result->planar_max_density > 0.9999f)
		{
			result->planar_max_density = 1.0f;
		}
	}
	else
	{
		result->planar_max_density = 0.0f;
	}
	if (result->planar_max_density == 0.0f)
	{
		result->planar_color = global_real_argb_black->rgb;
		result->planar_max_distance = 0.0f;
		result->planar_max_depth = 0.0f;
		result->planar_min_atmospheric_depth = 0.0f;
		result->planar_max_atmospheric_depth = 0.0f;
	}

	if (result->sky_fog_max_density > 0.0001f)
	{
		result->sky_fog_color.red = PIN(result->sky_fog_color.red, 0.0f, 1.0f);
		result->sky_fog_color.green = PIN(result->sky_fog_color.green, 0.0f, 1.0f);
		result->sky_fog_color.blue = PIN(result->sky_fog_color.blue, 0.0f, 1.0f);

		if (result->sky_fog_max_density > 0.9999f)
		{
			result->sky_fog_max_density = 1.0f;
		}
	}
	else
	{
		result->sky_fog_max_density = 0.0f;
	}
	if (result->sky_fog_max_density == 0.0f)
	{
		result->sky_fog_color = global_real_argb_black->rgb;
	}

	return;
}

static void fog_build_camera_dependent_planar_fog_parameters(long cluster_index, real_point3d const *camera_position, bool immersed, s_render_fog *result)
{
	match_assert(THIS_FILE, 1571, camera_position);
	match_assert(THIS_FILE, 1572, result);

	if (result->planar_max_density > 0.0f)
	{
		if (immersed)
		{
			result->planar_eye_distance_to_plane = -result->planar_max_depth;
			result->planar_eye_density = 1.0f;
		}
		else
		{
			match_assert(THIS_FILE, 1583, result->fog_plane_valid);
			match_assert_valid_real_plane3d(THIS_FILE, 1584, &result->fog_plane);
			match_assert(THIS_FILE, 1585, result->planar_max_distance>0.0f);
			match_assert(THIS_FILE, 1586, result->planar_max_depth>0.0f);

			result->planar_eye_distance_to_plane = plane3d_distance_to_point(&result->fog_plane, camera_position);
			result->planar_eye_density = PIN_snap_0_to_1(-result->planar_eye_distance_to_plane / result->planar_max_depth);
			result->planar_min_distance = -result->planar_eye_offset_scale * MAX(0.0f, result->planar_eye_distance_to_plane) / result->planar_max_distance;

			if (result->planar_eye_distance_to_plane < 0.0f && !structure_bsp_cluster_has_planar_fog(cluster_index, result->planar_fog_definition_index))
			{
				result->planar_eye_distance_to_plane = 0.0f;
				result->planar_eye_density = 0.0f;
				result->planar_min_distance = 0.0f;
			}
		}

		if (result->planar_fog_definition_index != NONE)
		{
			s_planar_fog_definition const *definition = (s_planar_fog_definition const *)tag_get(PLANAR_FOG_DEFINITION_TAG, result->planar_fog_definition_index);

			match_assert(THIS_FILE, 1605, definition);

			if (definition->patchy_fog.count > 0)
			{
				s_planar_fog_patchy_fog const *patchy_fog = TAG_BLOCK_GET_ELEMENT(&definition->patchy_fog, 0, s_planar_fog_patchy_fog);
				real min_depth_fraction = PIN(patchy_fog->min_depth_fraction, 0.0f, 0.9999f);
				real amount = PIN((result->planar_eye_density - min_depth_fraction) / (1.0f - min_depth_fraction), 0.0f, 1.0f);

				if (rasterizer_debug_options.patchy_fog_force_100_percent)
				{
					amount = 1.0f;
				}

				if (amount > 0.0f)
				{
					result->patchy_color0.red += (patchy_fog->color0.red - result->patchy_color0.red) * amount;
					result->patchy_color0.green += (patchy_fog->color0.green - result->patchy_color0.green) * amount;
					result->patchy_color0.blue += (patchy_fog->color0.blue - result->patchy_color0.blue) * amount;
					result->patchy_color1.red += (patchy_fog->color1.red - result->patchy_color1.red) * amount;
					result->patchy_color1.green += (patchy_fog->color1.green - result->patchy_color1.green) * amount;
					result->patchy_color1.blue += (patchy_fog->color1.blue - result->patchy_color1.blue) * amount;
					result->patchy_min_density += (patchy_fog->min_density - result->patchy_min_density) * amount;
					result->patchy_max_density += (patchy_fog->max_density - result->patchy_max_density) * amount;
					result->patchy_min_distance += (patchy_fog->min_distance - result->patchy_min_distance) * amount;
					result->patchy_max_distance += (patchy_fog->max_distance - result->patchy_max_distance) * amount;

					if (result->patchy_fog_definition_index == NONE)
					{
						result->patchy_fog_definition_index = patchy_fog->patchy_fog.index;
					}
				}
			}
		}

		result->planar_min_distance += result->planar_override_min_distance_bias * result->planar_override_amount;

		if (result->planar_atmospheric_depth_unlimited)
		{
			result->planar_max_atmospheric_depth = 1024.0f;
			result->planar_min_atmospheric_depth = 1023.0f;
		}
		result->planar_min_atmospheric_depth = MAX(result->planar_min_atmospheric_depth, 0.0f);
		result->planar_max_atmospheric_depth = MAX(result->planar_max_atmospheric_depth, result->planar_min_atmospheric_depth + 0.0001f);

		if (result->atmospheric_max_density > 0.0f ||
			result->atmospheric_secondary_max_density > 0.0f ||
			fog_override_amount_get(_fog_override_atmospheric_planar_blend) > 0.0f)
		{
			match_assert(THIS_FILE, 1666, result->planar_min_atmospheric_depth>=0.0f);
			match_assert(THIS_FILE, 1667, result->planar_max_atmospheric_depth>result->planar_min_atmospheric_depth);

			result->atmospheric_planar_blend = PIN_snap_0_to_1((result->planar_eye_distance_to_plane - result->planar_min_atmospheric_depth) / (result->planar_max_atmospheric_depth - result->planar_min_atmospheric_depth));
		}
		else
		{
			result->atmospheric_planar_blend = 0.0f;
		}
	}
	else
	{
		result->atmospheric_planar_blend = 1.0f;
	}

	{
		real amount = fog_override_amount_get(_fog_override_planar_max_atmospheric_depth);

		if (amount > 0.0f)
		{
			result->planar_max_atmospheric_depth += (scenario_fog_globals.override_fog_interpolated.planar_max_atmospheric_depth - result->planar_max_atmospheric_depth) * amount;
		}
	}

	{
		real amount = fog_override_amount_get(_fog_override_planar_eye_density);

		if (amount > 0.0f)
		{
			result->planar_eye_density += (scenario_fog_globals.override_fog_interpolated.planar_eye_density - result->planar_eye_density) * amount;
		}
	}

	{
		real amount = fog_override_amount_get(_fog_override_atmospheric_planar_blend);

		if (amount > 0.0f)
		{
			result->atmospheric_planar_blend += (scenario_fog_globals.override_fog_interpolated.atmospheric_planar_blend - result->atmospheric_planar_blend) * amount;
		}
	}

	{
		real amount = fog_override_amount_get(_fog_override_atmospheric_secondary_blend);

		if (amount > 0.0f)
		{
			result->atmospheric_secondary_blend += (scenario_fog_globals.override_fog_interpolated.atmospheric_secondary_blend - result->atmospheric_secondary_blend) * amount;
		}
	}

	{
		real planar_alpha = PIN(result->planar_eye_density * result->planar_max_density, 0.0f, 1.0f);

		if (result->planar_eye_density > 0.0f)
		{
			real sky_alpha = PIN(result->sky_fog_max_density, 0.0f, 1.0f) * PIN(1.0f - planar_alpha, 0.0f, 1.0f);

			result->sky_fog_color_adjusted.red = PIN(sky_alpha * result->sky_fog_color.red + planar_alpha * result->planar_color.red, 0.0f, 1.0f);
			result->sky_fog_color_adjusted.green = PIN(sky_alpha * result->sky_fog_color.green + planar_alpha * result->planar_color.green, 0.0f, 1.0f);
			result->sky_fog_color_adjusted.blue = PIN(sky_alpha * result->sky_fog_color.blue + planar_alpha * result->planar_color.blue, 0.0f, 1.0f);
			result->sky_fog_alpha = PIN_snap_0_to_1(1.0f - PIN(1.0f - result->sky_fog_max_density, 0.0f, 1.0f) * PIN(1.0f - planar_alpha, 0.0f, 1.0f));
		}
		else
		{
			real sky_alpha = PIN(result->sky_fog_max_density, 0.0f, 1.0f);

			result->sky_fog_color_adjusted.red = PIN(sky_alpha * result->sky_fog_color.red, 0.0f, 1.0f);
			result->sky_fog_color_adjusted.green = PIN(sky_alpha * result->sky_fog_color.green, 0.0f, 1.0f);
			result->sky_fog_color_adjusted.blue = PIN(sky_alpha * result->sky_fog_color.blue, 0.0f, 1.0f);
			result->sky_fog_alpha = PIN_snap_0_to_1(result->sky_fog_max_density);
		}
	}

	return;
}

static real PIN_snap_0_to_1(real value)
{
	value = PIN(value, 0.0f, 1.0f);

	if (value < 0.0001f)
	{
		value = 0.0f;
	}
	else if (value > 0.9999f)
	{
		value = 1.0f;
	}

	return value;
}

static void fog_build_adjust_patchy_fog_parameters(s_render_fog *result)
{
	match_assert(THIS_FILE, 1756, result);

	if (result->patchy_fog_definition_index != NONE && result->patchy_max_density > 0.0001f && result->patchy_max_distance > 0.0001f)
	{
		result->patchy_color0.red = PIN(result->patchy_color0.red, 0.0f, 1.0f);
		result->patchy_color0.green = PIN(result->patchy_color0.green, 0.0f, 1.0f);
		result->patchy_color0.blue = PIN(result->patchy_color0.blue, 0.0f, 1.0f);
		result->patchy_color1.red = PIN(result->patchy_color1.red, 0.0f, 1.0f);
		result->patchy_color1.green = PIN(result->patchy_color1.green, 0.0f, 1.0f);
		result->patchy_color1.blue = PIN(result->patchy_color1.blue, 0.0f, 1.0f);
		result->patchy_min_density = PIN(result->patchy_min_density, 0.0f, 1.0f);
		result->patchy_max_density = PIN(result->patchy_max_density, result->patchy_min_density, 1.0f);
		result->patchy_max_distance = MAX(result->patchy_min_distance + 0.0001f, result->patchy_max_distance);

		if (result->patchy_max_density > 0.9999f)
		{
			result->patchy_max_density = 1.0f;
		}
	}
	else
	{
		result->patchy_max_density = 0.0f;
	}

	if (result->patchy_max_density == 0.0f)
	{
		result->patchy_color0 = global_real_argb_black->rgb;
		result->patchy_color1 = global_real_argb_black->rgb;
		result->patchy_min_density = 0.0f;
		result->patchy_max_density = 0.0f;
		result->patchy_min_distance = 0.0f;
		result->patchy_max_distance = 0.0f;
	}

	return;
}

static long fog_compute_render_fog_mode(s_render_fog *result)
{
	long mode = NONE;

	if (result->planar_max_density > 0.0f)
	{
		mode = _render_fog_mode_planar;
	}
	else if (result->atmospheric_max_density > 0.0f || result->atmospheric_secondary_max_density > 0.0f)
	{
		mode = _render_fog_mode_atmospheric;
	}
	else if (result->sky_fog_max_density > 0.0f)
	{
		mode = _render_fog_mode_sky_only;
	}
	else
	{
		mode = _render_fog_mode_none;
	}

	if (mode == _render_fog_mode_planar && result->planar_eye_density == 1.0f && result->atmospheric_planar_blend == 0.0f)
	{
		if (result->atmospheric_max_density == 0.0f)
		{
			mode = _render_fog_mode_planar_immersed;
		}
		else if (result->atmospheric_secondary_max_density == 0.0f)
		{
			mode = _render_fog_mode_planar_immersed_secondary;
		}
		else if (result->planar_max_density == 1.0f)
		{
			real planar_opaque_distance = MAX(result->planar_max_distance, result->planar_max_depth);

			if (result->atmospheric_min_distance >= planar_opaque_distance)
			{
				mode = _render_fog_mode_planar_immersed;
			}
			else if (result->secondary_min_distance >= planar_opaque_distance)
			{
				mode = _render_fog_mode_planar_immersed_secondary;
			}
		}
	}

	if (scenario_fog_globals.promote_none_to_sky_only && mode == _render_fog_mode_none)
	{
		mode = _render_fog_mode_sky_only;
	}

	if (scenario_fog_globals.promote_all_to_planar &&
		(mode == _render_fog_mode_atmospheric ||
		mode == _render_fog_mode_sky_only ||
		mode == _render_fog_mode_planar_immersed ||
		mode == _render_fog_mode_planar_immersed_secondary))
	{
		mode = _render_fog_mode_planar;
	}

	if (scenario_fog_globals.promote_sky_only_to_atmospheric && mode == _render_fog_mode_sky_only)
	{
		mode = _render_fog_mode_atmospheric;
	}

	if (scenario_fog_globals.promote_immersed_to_planar &&
		(mode == _render_fog_mode_planar_immersed || mode == _render_fog_mode_planar_immersed_secondary))
	{
		mode = _render_fog_mode_planar;
	}

	if (mode == _render_fog_mode_planar_immersed || mode == _render_fog_mode_planar_immersed_secondary)
	{
		if (mode == _render_fog_mode_planar_immersed)
		{
			result->atmospheric_color = result->planar_color;
			result->atmospheric_max_density = result->planar_max_density;
			result->atmospheric_min_distance = result->planar_min_distance;
			result->atmospheric_max_distance = result->planar_max_distance;
		}
		else if (mode == _render_fog_mode_planar_immersed_secondary)
		{
			result->secondary_color = result->planar_color;
			result->atmospheric_secondary_max_density = result->planar_max_density;
			result->secondary_min_distance = result->planar_min_distance;
			result->secondary_max_distance = result->planar_max_distance;
		}

		result->planar_max_density = 0.0f;
		result->planar_eye_density = 0.0f;
		result->atmospheric_planar_blend = 1.0f;
	}

	match_assert(THIS_FILE, 1926, mode>=0 && mode<k_render_fog_mode_count);

	if ((scenario_fog_globals.override_flags & FLAG(_fog_override_mode)) &&
		scenario_fog_globals.override_fog.mode >= 0 && scenario_fog_globals.override_fog.mode < k_render_fog_mode_count)
	{
		mode = scenario_fog_globals.override_fog.mode;
	}

	return mode;
}

static long fog_get_cluster_sky_definition_index(structure_cluster const *cluster, long *scenario_sky_palette_index)
{
	long sky_definition_index = NONE;
	bool found = false;
	bool out_of_range = false;

	match_assert(THIS_FILE, 1948, global_scenario);
	match_assert(THIS_FILE, 1949, cluster);
	match_assert(THIS_FILE, 1950, scenario_sky_palette_index);

	*scenario_sky_palette_index = NONE;

	if (cluster->scenario_sky_palette_index != NONE)
	{
		if (cluster->scenario_sky_palette_index >= 0 && cluster->scenario_sky_palette_index < global_scenario->sky_references.count)
		{
			tag_reference const *sky_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1960, global_scenario)->sky_references, cluster->scenario_sky_palette_index, tag_reference);

			*scenario_sky_palette_index = cluster->scenario_sky_palette_index;
			sky_definition_index = sky_reference->index;
			found = true;
		}
		else
		{
			out_of_range = true;
		}
	}
	else if (cluster->scenario_visible_sky_index != NONE)
	{
		if (cluster->scenario_visible_sky_index >= 0 && cluster->scenario_visible_sky_index < global_scenario->sky_references.count)
		{
			tag_reference const *sky_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1977, global_scenario)->sky_references, cluster->scenario_visible_sky_index, tag_reference);

			if (sky_reference->index != NONE)
			{
				s_sky_definition const *visible_sky = (s_sky_definition const *)tag_get(SKY_DEFINITION_TAG, sky_reference->index);

				match_assert(THIS_FILE, 1982, visible_sky);

				if (!TEST_FLAG(visible_sky->flags, _sky_no_fog_when_only_visible_bit))
				{
					*scenario_sky_palette_index = cluster->scenario_visible_sky_index;
					sky_definition_index = sky_reference->index;
					found = true;
				}
			}
		}
		else
		{
			out_of_range = true;
		}
	}

	if (!found)
	{
		scenario_structure_bsp_reference const *bsp_reference =
			TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2001, global_scenario)->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference);

		match_assert(THIS_FILE, 2002, bsp_reference);

		if (TEST_FLAG(bsp_reference->flags, _scenario_structure_bsp_default_sky_enabled_bit) &&
			bsp_reference->default_sky_index != NONE)
		{
			if (bsp_reference->default_sky_index >= 0 && bsp_reference->default_sky_index < global_scenario->sky_references.count)
			{
				tag_reference const *sky_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2011, global_scenario)->sky_references, bsp_reference->default_sky_index, tag_reference);

				if (sky_reference->index != NONE)
				{
					*scenario_sky_palette_index = bsp_reference->default_sky_index;
					sky_definition_index = sky_reference->index;
					found = true;
				}
			}
			else
			{
				out_of_range = true;
			}
		}
	}

#ifdef DEBUG
	if (out_of_range)
	{
		static bool warned = false;

		if (!warned)
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2739).c_str());
#else
			error(_error_silent, "### WARNING tried to access scenario fog outside of palette - try reimporting the structure BSP");
#endif
			warned = true;
		}
	}
#endif

	return sky_definition_index;
}

static void fog_accumulator_new(s_fog_accumulator *result)
{
	match_assert(THIS_FILE, 2053, result);

	csmemset(result, 0, sizeof(*result));
	result->remaining_weight = 1.0f;
}

static void fog_accumulator_add(real_rgb_color const *color, real maximum_density, real minimum_distance, real maximum_distance, real weight, s_fog_accumulator *result)
{
	match_assert(THIS_FILE, 2069, color);
	match_assert(THIS_FILE, 2070, result);

	weight = PIN(weight, 0.0f, 1.0f);

	result->color.red += weight * color->red;
	result->color.green += weight * color->green;
	result->color.blue += weight * color->blue;
	result->maximum_density += weight * maximum_density;
	result->minimum_distance += weight * minimum_distance;
	result->maximum_distance += weight * maximum_distance;
	result->total_weight += weight;
	result->remaining_weight *= 1.0f - weight;
}

static void fog_accumulator_add_accumulator(s_fog_accumulator const *fog, real weight, s_fog_accumulator *result)
{
	match_assert(THIS_FILE, 2091, fog);
	match_assert(THIS_FILE, 2092, result);

	weight = PIN(weight, 0.0f, 1.0f);

	if (fog->total_weight > 0.0f)
	{
		real scale = weight / fog->total_weight;

		result->color.red += scale * fog->color.red;
		result->color.green += scale * fog->color.green;
		result->color.blue += scale * fog->color.blue;
		result->maximum_density += scale * fog->maximum_density;
		result->minimum_distance += scale * fog->minimum_distance;
		result->maximum_distance += scale * fog->maximum_distance;
	}

	result->total_weight += weight;
	result->remaining_weight *= 1.0f - weight;
}

static void fog_build_sky_accumulators(long sky_definition_index, real_vector3d const *view_direction, s_fog_accumulator *accum_atmospheric_fog, s_fog_accumulator *accum_atmospheric_secondary_fog, s_fog_accumulator *accum_sky_fog)
{
	s_sky_definition const *sky_definition = (s_sky_definition const *)tag_get(SKY_DEFINITION_TAG, sky_definition_index);
	long light_index;

	match_assert(THIS_FILE, 2124, accum_atmospheric_fog);
	match_assert(THIS_FILE, 2125, accum_atmospheric_secondary_fog);
	match_assert(THIS_FILE, 2126, accum_sky_fog);

	fog_accumulator_new(accum_atmospheric_fog);
	fog_accumulator_new(accum_atmospheric_secondary_fog);
	fog_accumulator_new(accum_sky_fog);

	for (light_index = 0; light_index < sky_definition->lights.count; light_index++)
	{
		s_sky_light const *light = TAG_BLOCK_GET_ELEMENT(&sky_definition->lights, light_index, s_sky_light);
		real_vector3d direction_vector = light->direction_vector;
		real_vector3d opposite_vector;

		if (direction_vector.i == 0.0f && direction_vector.j == 0.0f && direction_vector.k == 0.0f)
		{
			real_euler_angles2d opposite_direction = light->direction;

			opposite_direction.yaw += k_pi;
			opposite_direction.pitch = 0.0f;

			vector3d_from_euler_angles2d(&direction_vector, &light->direction);
			vector3d_from_euler_angles2d(&opposite_vector, &opposite_direction);
		}
		else
		{
			negate_vector3d(&direction_vector, &opposite_vector);
			opposite_vector.k = 0.0f;
			normalize3d(&opposite_vector);
		}

		if (dot_product3d(&direction_vector, &direction_vector) > 0.0f)
		{
			long fog_index = 0;

			for (fog_index = 0; fog_index < 2; fog_index++)
			{
				s_sky_light_fog const *light_fog = NULL;
				real angle = 0.0f;

				switch (fog_index)
				{
				case 0:
					light_fog = light->fog.count > 0 ? TAG_BLOCK_GET_ELEMENT(&light->fog, 0, s_sky_light_fog) : NULL;
					angle = angle_between_vectors3d(&direction_vector, view_direction);
					break;
				case 1:
					light_fog = light->opposite_fog.count > 0 ? TAG_BLOCK_GET_ELEMENT(&light->opposite_fog, 0, s_sky_light_fog) : NULL;
					angle = angle_between_vectors3d(&opposite_vector, view_direction);
					break;
				}

				if (light_fog && light_fog->inner_angle < light_fog->outer_angle)
				{
					real weight = PIN((angle - light_fog->outer_angle) / (light_fog->inner_angle - light_fog->outer_angle), 0.0f, 1.0f);

					fog_accumulator_add(
						&light_fog->fog.color,
						light_fog->fog.maximum_density,
						light_fog->fog.start_distance,
						light_fog->fog.opaque_distance,
						light_fog->atmospheric_fog_influence * weight,
						accum_atmospheric_fog);
					fog_accumulator_add(
						&light_fog->fog.color,
						light_fog->fog.maximum_density,
						light_fog->fog.start_distance,
						light_fog->fog.opaque_distance,
						light_fog->secondary_fog_influence * weight,
						accum_atmospheric_secondary_fog);
					fog_accumulator_add(
						&light_fog->fog.color,
						light_fog->fog.maximum_density,
						light_fog->fog.start_distance,
						light_fog->fog.opaque_distance,
						light_fog->sky_fog_influence * weight,
						accum_sky_fog);
				}
			}
		}
	}

	{
		real remaining_atmospheric_weight = accum_atmospheric_fog->remaining_weight * accum_atmospheric_secondary_fog->remaining_weight;
		real remaining_sky_weight = accum_sky_fog->remaining_weight;

		if (sky_definition->atmospheric_fog.count > 0)
		{
			s_sky_atmospheric_fog const *atmospheric_fog = TAG_BLOCK_GET_ELEMENT(&sky_definition->atmospheric_fog, 0, s_sky_atmospheric_fog);

			fog_accumulator_add(
				&atmospheric_fog->color,
				atmospheric_fog->maximum_density,
				atmospheric_fog->start_distance,
				atmospheric_fog->opaque_distance,
				remaining_atmospheric_weight,
				accum_atmospheric_fog);
		}
		else
		{
			accum_atmospheric_fog->total_weight += remaining_atmospheric_weight;
		}

		if (sky_definition->secondary_fog.count > 0)
		{
			s_sky_atmospheric_fog const *secondary_fog = TAG_BLOCK_GET_ELEMENT(&sky_definition->secondary_fog, 0, s_sky_atmospheric_fog);

			fog_accumulator_add(
				&secondary_fog->color,
				secondary_fog->maximum_density,
				secondary_fog->start_distance,
				secondary_fog->opaque_distance,
				remaining_atmospheric_weight,
				accum_atmospheric_secondary_fog);
		}
		else
		{
			accum_atmospheric_secondary_fog->total_weight += remaining_atmospheric_weight;
		}

		if (sky_definition->sky_fog.count > 0)
		{
			s_sky_fog const *sky_fog = TAG_BLOCK_GET_ELEMENT(&sky_definition->sky_fog, 0, s_sky_fog);

			fog_accumulator_add(&sky_fog->color, sky_fog->density, 0.0f, 1.0f, remaining_sky_weight, accum_sky_fog);
		}
		else
		{
			accum_sky_fog->total_weight += remaining_sky_weight;
		}
	}
}

static void fog_accumulator2_new(s_fog_accumulator2 *result)
{
	match_assert(THIS_FILE, 2274, result);

	csmemset(result, 0, sizeof(*result));
	result->remaining_weight = 1.0f;
}

static void fog_accumulator2_add(real_rgb_color const *color0, real_rgb_color const *color1, real minimum_density, real maximum_density, real minimum_distance, real maximum_distance, real weight, s_fog_accumulator2 *result)
{
	match_assert(THIS_FILE, 2292, color0);
	match_assert(THIS_FILE, 2293, color1);
	match_assert(THIS_FILE, 2294, result);

	weight = PIN(weight, 0.0f, 1.0f);

	result->colors[0].red += weight * color0->red;
	result->colors[0].green += weight * color0->green;
	result->colors[0].blue += weight * color0->blue;
	result->colors[1].red += weight * color1->red;
	result->colors[1].green += weight * color1->green;
	result->colors[1].blue += weight * color1->blue;
	result->minimum_density += weight * minimum_density;
	result->maximum_density += weight * maximum_density;
	result->minimum_distance += weight * minimum_distance;
	result->maximum_distance += weight * maximum_distance;
	result->total_weight += weight;
	result->remaining_weight *= 1.0f - weight;
}

static void fog_accumulator3_new(s_fog_accumulator3 *result)
{
	match_assert(THIS_FILE, 2317, result);

	csmemset(result, 0, sizeof(*result));
	result->remaining_weight = 1.0f;
}

static void fog_accumulator3_add(real bloom_override_amount, real bloom_override_threshold, real bloom_override_brightness, real bloom_override_gamma_power, real weight, s_fog_accumulator3 *result)
{
	match_assert(THIS_FILE, 2333, result);

	weight = PIN(weight, 0.0f, 1.0f);

	if (bloom_override_gamma_power == 0.0f)
	{
		bloom_override_gamma_power = 1.0f;
	}

	result->bloom_override_amount += weight * bloom_override_amount;
	result->bloom_override_threshold += weight * bloom_override_threshold;
	result->bloom_override_brightness += weight * bloom_override_brightness;
	result->bloom_override_gamma_power += weight * bloom_override_gamma_power;
	result->total_weight += weight;
	result->remaining_weight *= 1.0f - weight;
}

static void fog_report_begin(long cluster_index)
{
	if (scenario_fog_globals.report || scenario_fog_globals.report_summary)
	{
		if (scenario_fog_globals.report_verbose)
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2740).c_str(), cluster_index);
#else
			error(_error_log, ">>> fog report for cluster %d:", cluster_index);
#endif
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2741).c_str());
#else
			error(_error_log, ">>> fog report:");
#endif
		}
	}
}

static void fog_report_atmospheric_fog_sources(s_fog_cluster_queue_entry const *cluster_queue, long cluster_count, s_scenario_atmospheric_fog_palette_entry const *remixed_fog_array, long remixed_fog_count, bool override_active)
{
	match_assert(THIS_FILE, 2418, global_structure_bsp);
	match_assert(THIS_FILE, 2419, cluster_queue);
	match_assert(THIS_FILE, 2420, remixed_fog_array);

	if (scenario_fog_globals.report)
	{
		bool skip_report = false;

		if (override_active)
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2742).c_str());
#else
			error(_error_log, "    pre-summary fog report may not be accurate due to override");
#endif

			if (!scenario_fog_globals.report_verbose)
			{
				skip_report = true;
			}
		}

		if (!skip_report)
		{
			unsigned long visited_queue_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_fog_reports)];
			s_fog_cluster_queue_entry reports[k_maximum_fog_reports];
			real total_report_weight = 0.0f;
			long report_count = 0;
			long cluster_index;

			csmemset(visited_queue_bitvector, 0, sizeof(visited_queue_bitvector));

			for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
			{
				if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2453, visited_queue_bitvector), cluster_index))
				{
					s_fog_cluster_queue_entry const *entry = &cluster_queue[cluster_index];
					s_fog_cluster_queue_entry *report = &reports[report_count++];
					long compare_index;

					match_assert(THIS_FILE, 2459, report_count<=NUMBEROF(reports));

					report->cluster_index = NONE;
					report->distance = 0.0f;
					report->source_type = entry->source_type;
					report->source_index = entry->source_index;
					report->weight = 0.0f;
					report->remixed_fog_index = entry->remixed_fog_index;

					for (compare_index = cluster_index; compare_index < cluster_count; compare_index++)
					{
						s_fog_cluster_queue_entry const *compare_entry = &cluster_queue[compare_index];

						if (compare_entry->source_type == entry->source_type &&
							compare_entry->source_index == entry->source_index &&
							compare_entry->remixed_fog_index == entry->remixed_fog_index)
						{
							report->weight += compare_entry->weight;
							total_report_weight += compare_entry->weight;
							BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2479, visited_queue_bitvector), compare_index, true);
						}
					}
				}
			}

			qsort_elements(reports, report_count, sizeof(reports[0]), compare_fog_reports_by_weight, NULL);

			if (total_report_weight > 0.0f)
			{
				real scale = 1.0f / total_report_weight;
				long report_index;

				for (report_index = 0; report_index < report_count; report_index++)
				{
					s_fog_cluster_queue_entry *report = &reports[report_index];

					if (report->weight > 0.0f)
					{
						if (report->source_type == _fog_source_scenario)
						{
							s_scenario_atmospheric_fog_palette_entry const *atmospheric_fog =
								scenario_get_remixed_atmospheric_fog(report->source_index, report->remixed_fog_index, remixed_fog_array, remixed_fog_count);

							if (atmospheric_fog)
							{
#ifdef TAG_BUILD
								/* a parenthesis of the original is in the wrong place: the last three are not printed */
								error(_error_log, c_string_resource(2743).c_str(),
									atmospheric_fog->name == _string_id_empty_string ? L"" : c_string_resource(2802).c_str(),
									atmospheric_fog->name == _string_id_empty_string ? L"" : c_string_converter(string_id_get_string_const(atmospheric_fog->name)).get_wide()),
									atmospheric_fog->name == _string_id_empty_string ? L"" : c_string_resource(2803).c_str(),
									report->source_index,
									PIN(report->weight * scale * 100.0f, 0.0f, 100.0f);
#else
								error(_error_log, "    atmospheric fog << scenario %s%s%s #%d (%.1f%%)",
									atmospheric_fog->name == _string_id_empty_string ? "" : " '",
									atmospheric_fog->name == _string_id_empty_string ? "" : string_id_get_string_const(atmospheric_fog->name),
									atmospheric_fog->name == _string_id_empty_string ? "" : "'",
									report->source_index,
									PIN(report->weight * scale * 100.0f, 0.0f, 100.0f));
#endif
							}
						}
						else if (report->source_type == _fog_source_sky)
						{
							tag_reference const *sky_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2534, global_scenario)->sky_references, report->source_index, tag_reference);
							long sky_definition_index = sky_reference->index;

#ifdef TAG_BUILD
							error(_error_log, c_string_resource(2744).c_str(),
								c_string_converter(scenario_fog_globals.report_verbose ? tag_get_name(sky_definition_index) : tag_name_strip_path(tag_get_name(sky_definition_index))).get_wide(),
								report->source_index,
								PIN(report->weight * scale * 100.0f, 0.0f, 100.0f));
#else
							error(_error_log, "    atmospheric fog << sky \"%s\" #%d (%.1f%%)",
								scenario_fog_globals.report_verbose ? tag_get_name(sky_definition_index) : tag_name_strip_path(tag_get_name(sky_definition_index)),
								report->source_index,
								PIN(report->weight * scale * 100.0f, 0.0f, 100.0f));
#endif
						}
						else if (report->source_type == _fog_source_empty_space)
						{
#ifdef TAG_BUILD
							error(_error_log, c_string_resource(2745).c_str(), PIN(report->weight * scale * 100.0f, 0.0f, 100.0f));
#else
							error(_error_log, "    atmospheric fog << empty space (%.1f%%)", PIN(report->weight * scale * 100.0f, 0.0f, 100.0f));
#endif
						}
						else if (report->source_type == _fog_source_none)
						{
#ifdef TAG_BUILD
							error(_error_log, c_string_resource(2746).c_str(), PIN(report->weight * scale * 100.0f, 0.0f, 100.0f));
#else
							error(_error_log, "    atmospheric fog << NONE (%.1f%%)", PIN(report->weight * scale * 100.0f, 0.0f, 100.0f));
#endif
						}
					}
				}
			}
		}
	}
}

static void fog_report_summary(s_render_fog const *result)
{
	match_assert(THIS_FILE, 2580, result);

	if ((scenario_fog_globals.report && scenario_fog_globals.report_verbose) || scenario_fog_globals.report_summary)
	{
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2747).c_str());
#else
		error(_error_log, "    === summary ===");
#endif
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2748).c_str(), c_string_converter(fog_report_mode_get_string(result->mode)).get_wide());
#else
		error(_error_log, "    fog mode= %s", fog_report_mode_get_string(result->mode));
#endif
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2749).c_str(), result->draw_sky ? c_string_resource(2750) : c_string_resource(2751));
#else
		error(_error_log, "    draw sky= %s", result->draw_sky ? "TRUE" : "FALSE");
#endif
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2752).c_str(), result->draw_sky_fog ? c_string_resource(2750) : c_string_resource(2751));
#else
		error(_error_log, "    draw sky fog= %s", result->draw_sky_fog ? "TRUE" : "FALSE");
#endif
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2753).c_str(),
			result->clear_color.red, result->clear_color.green, result->clear_color.blue);
#else
		error(_error_log, "    clear color RGB= (%.2f, %.2f, %.2f)",
			result->clear_color.red, result->clear_color.green, result->clear_color.blue);
#endif

		if (result->view_max_distance_valid)
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2754).c_str(), result->view_max_distance);
#else
			error(_error_log, "    view max distance= %.2f wu", result->view_max_distance);
#endif
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2755).c_str());
#else
			error(_error_log, "    view max distance= UNCHANGED");
#endif
		}

		if (result->atmospheric_max_density > 0.0f)
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2756).c_str(), 100.0f * result->atmospheric_max_density);
#else
			error(_error_log, "    atmospheric max density= %.1f%%", 100.0f * result->atmospheric_max_density);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2757).c_str(),
				result->atmospheric_color.red, result->atmospheric_color.green, result->atmospheric_color.blue);
#else
			error(_error_log, "    atmospheric color RGB= (%.2f, %.2f, %.2f)",
				result->atmospheric_color.red, result->atmospheric_color.green, result->atmospheric_color.blue);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2758).c_str(), result->atmospheric_min_distance);
#else
			error(_error_log, "    atmospheric min distance= %.2f wu", result->atmospheric_min_distance);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2759).c_str(), result->atmospheric_max_distance);
#else
			error(_error_log, "    atmospheric max distance= %.2f wu", result->atmospheric_max_distance);
#endif
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2760).c_str());
#else
			error(_error_log, "    atmospheric fog OFF");
#endif
		}

		if (result->atmospheric_secondary_max_density > 0.0f)
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2761).c_str(), 100.0f * result->atmospheric_secondary_max_density);
#else
			error(_error_log, "    secondary max density= %.1f%%", 100.0f * result->atmospheric_secondary_max_density);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2762).c_str(),
				result->secondary_color.red, result->secondary_color.green, result->secondary_color.blue);
#else
			error(_error_log, "    secondary color RGB= (%.2f, %.2f, %.2f)",
				result->secondary_color.red, result->secondary_color.green, result->secondary_color.blue);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2763).c_str(), result->secondary_min_distance);
#else
			error(_error_log, "    secondary min distance= %.2f wu", result->secondary_min_distance);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2764).c_str(), result->secondary_max_distance);
#else
			error(_error_log, "    secondary max distance= %.2f wu", result->secondary_max_distance);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2765).c_str(), 100.0f * result->atmospheric_secondary_blend);
#else
			error(_error_log, "    atmospheric-secondary blend= %.1f%%", 100.0f * result->atmospheric_secondary_blend);
#endif
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2766).c_str());
#else
			error(_error_log, "    secondary fog OFF");
#endif
		}

		if (result->sky_fog_max_density > 0.0f)
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2769).c_str(), 100.0f * result->sky_fog_alpha);
#else
			error(_error_log, "    sky fog alpha= %.1f%%", 100.0f * result->sky_fog_alpha);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2770).c_str(),
				result->sky_fog_color_adjusted.red, result->sky_fog_color_adjusted.green, result->sky_fog_color_adjusted.blue);
#else
			error(_error_log, "    sky fog color adjusted RGB= (%.2f, %.2f, %.2f)+",
				result->sky_fog_color_adjusted.red, result->sky_fog_color_adjusted.green, result->sky_fog_color_adjusted.blue);
#endif
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2771).c_str());
#else
			error(_error_log, "    sky fog OFF");
#endif
		}

		if (result->planar_max_density > 0.0f)
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2772).c_str(), 100.0f * result->planar_max_density);
#else
			error(_error_log, "    planar max density= %.1f%%", 100.0f * result->planar_max_density);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2773).c_str(),
				result->planar_color.red, result->planar_color.green, result->planar_color.blue);
#else
			error(_error_log, "    planar color RGB= (%.2f, %.2f, %.2f)",
				result->planar_color.red, result->planar_color.green, result->planar_color.blue);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2774).c_str(), result->planar_eye_offset_scale);
#else
			error(_error_log, "    planar eye offset scale= %.2f", result->planar_eye_offset_scale);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2775).c_str(), result->planar_min_distance);
#else
			error(_error_log, "    planar min distance= %.2f wu", result->planar_min_distance);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2776).c_str(), result->planar_max_distance);
#else
			error(_error_log, "    planar max distance= %.2f wu", result->planar_max_distance);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2777).c_str(), result->planar_max_depth);
#else
			error(_error_log, "    planar max depth= %.2f wu", result->planar_max_depth);
#endif

			if (!result->planar_atmospheric_depth_unlimited)
			{
#ifdef TAG_BUILD
				error(_error_log, c_string_resource(2778).c_str(), result->planar_max_atmospheric_depth);
#else
				error(_error_log, "    planar max atmospheric depth= %.2f wu", result->planar_max_atmospheric_depth);
#endif
			}

#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2779).c_str(), result->planar_eye_distance_to_plane);
#else
			error(_error_log, "    planar eye distance to plane= %.2f wu", result->planar_eye_distance_to_plane);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2780).c_str(), 100.0f * result->planar_eye_density);
#else
			error(_error_log, "    planar eye density= %.1f%%", 100.0f * result->planar_eye_density);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2781).c_str(), 100.0f * result->atmospheric_planar_blend);
#else
			error(_error_log, "    atmospheric-planar blend= %.1f%%", 100.0f * result->atmospheric_planar_blend);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2782).c_str(), result->planar_separate_mode ? c_string_resource(2783) : c_string_resource(2784));
#else
			error(_error_log, "    planar separate mode= %s", result->planar_separate_mode ? "ON" : "OFF");
#endif
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2785).c_str());
#else
			error(_error_log, "    planar fog OFF");
#endif
		}

		if (result->planar_override_amount > 0.0f)
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2786).c_str(), 100.0f * result->planar_override_amount);
#else
			error(_error_log, "    planar-override amount= %.1f%%", 100.0f * result->planar_override_amount);
#endif
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2787).c_str(), 100.0f * result->planar_override_max_density);
#else
			error(_error_log, "    planar-override density= %.1f%%", 100.0f * result->planar_override_max_density);
#endif

			if (result->planar_override_min_distance_bias != 0.0f)
			{
#ifdef TAG_BUILD
				error(_error_log, c_string_resource(2788).c_str(), result->planar_override_min_distance_bias);
#else
				error(_error_log, "    planar-override min distance bias= %.2f wu", result->planar_override_min_distance_bias);
#endif
			}

#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2789).c_str(),
				result->planar_override_color.red, result->planar_override_color.green, result->planar_override_color.blue);
#else
			error(_error_log, "    planar-override color RGB= (%.2f, %.2f, %.2f)",
				result->planar_override_color.red, result->planar_override_color.green, result->planar_override_color.blue);
#endif
		}
	}
}

static char const *fog_report_mode_get_string(long mode)
{
	switch (mode)
	{
	case _render_fog_mode_none:
		return "NONE";
	case _render_fog_mode_atmospheric:
		return "ATMOSPHERIC";
	case _render_fog_mode_sky_only:
		return "SKY ONLY";
	case _render_fog_mode_planar:
		return "PLANAR";
	case _render_fog_mode_planar_immersed:
		return "PLANAR IMMERSED";
	case _render_fog_mode_planar_immersed_secondary:
		return "PLANAR IMMERSED SECONDARY";
	default:
		return "UNKNOWN";
	}
}

static bool compare_fog_reports_by_weight(void const *a, void const *b, void const *compare_data)
{
	s_fog_cluster_queue_entry const *report_a = (s_fog_cluster_queue_entry const *)a;
	s_fog_cluster_queue_entry const *report_b = (s_fog_cluster_queue_entry const *)b;

	if (report_a->weight > report_b->weight)
	{
		return false;
	}

	if (report_a->weight < report_b->weight)
	{
		return true;
	}

	return false;
}

void scenario_fog_idle(real dt)
{
	fog_override_update_fraction(&scenario_fog_globals.override_fog_interpolated.atmospheric_max_density, scenario_fog_globals.override_fog.atmospheric_max_density);
	fog_override_update_fraction(&scenario_fog_globals.override_fog_interpolated.atmospheric_color.red, scenario_fog_globals.override_fog.atmospheric_color.red);
	fog_override_update_fraction(&scenario_fog_globals.override_fog_interpolated.atmospheric_color.green, scenario_fog_globals.override_fog.atmospheric_color.green);
	fog_override_update_fraction(&scenario_fog_globals.override_fog_interpolated.atmospheric_color.blue, scenario_fog_globals.override_fog.atmospheric_color.blue);
	fog_override_update_fraction(&scenario_fog_globals.override_fog_interpolated.atmospheric_min_distance, scenario_fog_globals.override_fog.atmospheric_min_distance);
	fog_override_update_fraction(&scenario_fog_globals.override_fog_interpolated.atmospheric_max_distance, scenario_fog_globals.override_fog.atmospheric_max_distance);

	scenario_fog_globals.override_fog_interpolated = scenario_fog_globals.override_fog;
}

static void fog_override_update_fraction(real *value, real target_value)
{
	match_assert(THIS_FILE, 2810, value);

	/* the original compares, too, and does nothing with it */
	if (*value < target_value)
	{
	}
}

void scenario_fog_override_off(void)
{
	for (long fog_override = 0; fog_override < k_number_of_fog_overrides; fog_override++)
	{
		fog_override_stop(fog_override);
	}
}

static void fog_override_stop(long fog_override)
{
	SET_FLAG(scenario_fog_globals.override_flags, fog_override, false);
	scenario_fog_globals.override_times[fog_override] = fog_override_time_get();
}

static real fog_override_time_get(void)
{
	return game_time_get_safe_in_seconds();
}

void scenario_fog_override_mode(long mode)
{
	if (mode >= 0 && mode < k_render_fog_mode_count)
	{
		fog_override_start(_fog_override_mode);
		scenario_fog_globals.override_fog.mode = mode;
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2791).c_str(), c_string_converter(fog_report_mode_get_string(mode)).get_wide());
#else
		error(_error_log, "fog mode= %s", fog_report_mode_get_string(mode));
#endif
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2792).c_str(), k_render_fog_mode_count - 1);
#else
		error(_error_log, "fog mode must be in range [0,%d]", k_render_fog_mode_count - 1);
#endif
	}
}

static void fog_override_start(long fog_override)
{
	if (!TEST_FLAG(scenario_fog_globals.override_flags, fog_override) || scenario_fog_globals.override_times[fog_override] == 0.0f)
	{
		SET_FLAG(scenario_fog_globals.override_flags, fog_override, true);
		scenario_fog_globals.override_times[fog_override] = fog_override_time_get();
	}
}

void scenario_fog_mode_control(bool promote_none_to_sky_only, bool promote_all_to_planar, bool promote_sky_only_to_atmospheric, bool promote_immersed_to_planar)
{
	scenario_fog_globals.promote_none_to_sky_only = promote_none_to_sky_only;
	scenario_fog_globals.promote_all_to_planar = promote_all_to_planar;
	scenario_fog_globals.promote_sky_only_to_atmospheric = promote_sky_only_to_atmospheric;
	scenario_fog_globals.promote_immersed_to_planar = promote_immersed_to_planar;
}

void scenario_fog_override_mode_off(void)
{
	fog_override_stop(_fog_override_mode);
	SET_FLAG(scenario_fog_globals.override_flags, _fog_override_mode, false);
}

void scenario_fog_override_atmospheric_fog(real maximum_density, char const *color_string, real minimum_distance, real maximum_distance)
{
	real_argb_color color;

	fog_get_color_from_string(color_string, &color);
	fog_override_start(_fog_override_atmospheric_fog);
	scenario_fog_globals.override_fog.atmospheric_max_density = PIN(maximum_density, 0.0f, 1.0f);
	scenario_fog_globals.override_fog.atmospheric_color = color.rgb;
	scenario_fog_globals.override_fog.atmospheric_min_distance = minimum_distance;
	scenario_fog_globals.override_fog.atmospheric_max_distance = MAX(minimum_distance + _real_epsilon, maximum_distance);
}

static bool fog_get_color_from_string(char const *color_string, real_argb_color *result)
{
	bool success = true;

	match_assert(THIS_FILE, 2888, color_string);
	match_assert(THIS_FILE, 2889, result);

	if (strcmp(color_string, "white") == 0)
	{
		*result = *global_real_argb_white;
	}
	else if (strcmp(color_string, "grey") == 0)
	{
		*result = *global_real_argb_grey;
	}
	else if (strcmp(color_string, "black") == 0)
	{
		*result = *global_real_argb_black;
	}
	else if (strcmp(color_string, "red") == 0)
	{
		*result = *global_real_argb_red;
	}
	else if (strcmp(color_string, "green") == 0)
	{
		*result = *global_real_argb_green;
	}
	else if (strcmp(color_string, "blue") == 0)
	{
		*result = *global_real_argb_blue;
	}
	else if (strcmp(color_string, "yellow") == 0)
	{
		*result = *global_real_argb_yellow;
	}
	else if (strcmp(color_string, "cyan") == 0)
	{
		*result = *global_real_argb_cyan;
	}
	else if (strcmp(color_string, "magenta") == 0)
	{
		*result = *global_real_argb_magenta;
	}
	else if (strcmp(color_string, "pink") == 0)
	{
		*result = *global_real_argb_pink;
	}
	else if (strcmp(color_string, "lightblue") == 0)
	{
		*result = *global_real_argb_lightblue;
	}
	else if (strcmp(color_string, "orange") == 0)
	{
		*result = *global_real_argb_orange;
	}
	else if (strcmp(color_string, "purple") == 0)
	{
		*result = *global_real_argb_purple;
	}
	else if (strcmp(color_string, "aqua") == 0)
	{
		*result = *global_real_argb_aqua;
	}
	else if (strcmp(color_string, "darkgreen") == 0)
	{
		*result = *global_real_argb_darkgreen;
	}
	else if (strcmp(color_string, "salmon") == 0)
	{
		*result = *global_real_argb_salmon;
	}
	else if (strcmp(color_string, "violet") == 0)
	{
		*result = *global_real_argb_violet;
	}
	else
	{
		real_rgb_color color;
		char const *s0;
		char const *s1;
		char const *s2;
		char const *s3;
		char value_string[4];

		color.red = 0.0f;
		color.green = 0.0f;
		color.blue = 0.0f;

		s0 = color_string;
		s1 = s0 ? strchr(s0 + 1, '.') : NULL;
		s2 = s1 ? strchr(s1 + 1, '.') : NULL;
		s3 = s2 ? s2 + strlen(s2) : NULL;

		if (s0 && s1 && s2 && s3 && s1 > s0 && s2 > s1 && s3 > s2)
		{
			if (success)
			{
				match_assert(THIS_FILE, 2924, (s1 - s0)<NUMBEROF(value_string));
				csstrnzcpy(value_string, s0, s1 - s0);
				success = fog_get_value_from_string(value_string, &color.red);
			}

			if (success)
			{
				match_assert(THIS_FILE, 2931, (s2 - s1)<NUMBEROF(value_string));
				csstrnzcpy(value_string, s1, s2 - s1);
				success = fog_get_value_from_string(value_string, &color.green);
			}

			if (success)
			{
				match_assert(THIS_FILE, 2938, (s3 - s2)<NUMBEROF(value_string));
				csstrnzcpy(value_string, s2, s3 - s2);
				success = fog_get_value_from_string(value_string, &color.blue);
			}
		}
		else
		{
			success = false;
		}

		if (success)
		{
			result->rgb = color;
			result->alpha = 1.0f;
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2790).c_str(), c_string_converter(color_string).get_wide());
#else
			error(_error_log, "can't parse color string \"%s\" - using 0,0,0 by default", color_string);
#endif
			result->rgb = global_real_argb_black->rgb;
			result->alpha = 0.0f;
		}
	}

	result->red = PIN(result->red, 0.0f, 1.0f);
	result->green = PIN(result->green, 0.0f, 1.0f);
	result->blue = PIN(result->blue, 0.0f, 1.0f);
	result->alpha = PIN(result->alpha, 0.0f, 1.0f);

	return success;
}

static bool fog_get_value_from_string(char const *value_string, real *result)
{
	bool success = true;
	char const *s;

	match_assert(THIS_FILE, 2851, value_string);
	match_assert(THIS_FILE, 2852, result);

	for (s = value_string; *s; s++)
	{
		if (!isdigit((byte)*s))
		{
			*result = 0.0f;
			success = false;
			break;
		}
	}

	if (success)
	{
		long value = (long)(real)atoi(value_string);

		if (value >= 0 && value < UNSIGNED_CHAR_MAX)
		{
			*result = value / 255.0f;
		}
		else
		{
			*result = 0.0f;
			success = false;
		}
	}

	return success;
}

void scenario_fog_override_atmospheric_fog_off(void)
{
	fog_override_stop(_fog_override_atmospheric_fog);
}

void scenario_fog_override_secondary_fog(real maximum_density, char const *color_string, real minimum_distance, real maximum_distance)
{
	real_argb_color color;

	fog_get_color_from_string(color_string, &color);
	fog_override_start(_fog_override_secondary_fog);
	scenario_fog_globals.override_fog.atmospheric_secondary_max_density = PIN(maximum_density, 0.0f, 1.0f);
	scenario_fog_globals.override_fog.secondary_color = color.rgb;
	scenario_fog_globals.override_fog.secondary_min_distance = minimum_distance;
	scenario_fog_globals.override_fog.secondary_max_distance = MAX(minimum_distance + _real_epsilon, maximum_distance);
}

void scenario_fog_override_secondary_fog_off(void)
{
	fog_override_stop(_fog_override_secondary_fog);
}

void scenario_fog_override_sky_fog(real density, char const *color_string)
{
	real_argb_color color;

	fog_get_color_from_string(color_string, &color);
	fog_override_start(_fog_override_sky_fog);
	scenario_fog_globals.override_fog.sky_fog_max_density = PIN(density, 0.0f, 1.0f);
	scenario_fog_globals.override_fog.sky_fog_color = color.rgb;
}

void scenario_fog_override_sky_fog_off(void)
{
	fog_override_stop(_fog_override_sky_fog);
}

void scenario_fog_override_planar_fog(real maximum_density, char const *color_string, real eye_offset_scale, real maximum_distance, real maximum_depth)
{
	real_argb_color color;

	fog_get_color_from_string(color_string, &color);
	fog_override_start(_fog_override_planar_fog);

	if (!TEST_FLAG(scenario_fog_globals.override_flags, _fog_override_planar_fog_plane))
	{
		fog_override_start(_fog_override_planar_fog_plane);
		plane3d_from_point_and_normal(&scenario_fog_globals.override_fog.fog_plane, &scenario_fog_globals.camera_position, global_up3d);
	}

	scenario_fog_globals.override_fog.planar_max_density = PIN(maximum_density, 0.0f, 1.0f);
	scenario_fog_globals.override_fog.planar_color = color.rgb;
	scenario_fog_globals.override_fog.planar_eye_offset_scale = PIN(eye_offset_scale, -1.0f, 1.0f);
	scenario_fog_globals.override_fog.planar_max_distance = MAX(_real_epsilon, maximum_distance);
	scenario_fog_globals.override_fog.planar_max_depth = MAX(_real_epsilon, maximum_depth);
}

void scenario_fog_override_planar_fog_off(void)
{
	fog_override_stop(_fog_override_planar_fog);
}

void scenario_fog_override_planar_fog_plane(real i, real j, real k)
{
	real_vector3d normal;

	normal.i = i;
	normal.j = j;
	normal.k = k;

	if (normalize3d(&normal) > 0.0f)
	{
		plane3d_from_point_and_normal(&scenario_fog_globals.override_fog.fog_plane, &scenario_fog_globals.camera_position, &normal);
		fog_override_start(_fog_override_planar_fog_plane);
	}
}

void scenario_fog_override_planar_fog_plane_off(void)
{
	fog_override_stop(_fog_override_planar_fog_plane);
}

void scenario_fog_override_planar_max_atmospheric_depth(real maximum_atmospheric_depth)
{
	fog_override_start(_fog_override_planar_max_atmospheric_depth);
	scenario_fog_globals.override_fog.planar_max_atmospheric_depth = PIN(maximum_atmospheric_depth, 0.0f, 1.0f);
}

void scenario_fog_override_planar_max_atmospheric_depth_off(void)
{
	fog_override_stop(_fog_override_planar_max_atmospheric_depth);
}

void scenario_fog_override_planar_eye_density(real eye_density)
{
	fog_override_start(_fog_override_planar_eye_density);
	scenario_fog_globals.override_fog.planar_eye_density = PIN(eye_density, 0.0f, 1.0f);
}

void scenario_fog_override_planar_eye_density_off(void)
{
	fog_override_stop(_fog_override_planar_eye_density);
}

void scenario_fog_override_atmospheric_secondary_blend(real blend)
{
	fog_override_start(_fog_override_atmospheric_secondary_blend);
	scenario_fog_globals.override_fog.atmospheric_secondary_blend = PIN(blend, 0.0f, 1.0f);
}

void scenario_fog_override_atmospheric_secondary_blend_off(void)
{
	fog_override_stop(_fog_override_atmospheric_secondary_blend);
}

void scenario_fog_override_atmospheric_planar_blend(real blend)
{
	fog_override_start(_fog_override_atmospheric_planar_blend);
	scenario_fog_globals.override_fog.atmospheric_planar_blend = PIN(blend, 0.0f, 1.0f);
}

void scenario_fog_override_atmospheric_planar_blend_off(void)
{
	fog_override_stop(_fog_override_atmospheric_planar_blend);
}

bool scenario_fog_override_is_active(bool planar_fog)
{
	if (planar_fog)
	{
		return TEST_FLAG(scenario_fog_globals.override_flags, _fog_override_planar_fog);
	}

	return scenario_fog_globals.override_flags != 0;
}

static s_scenario_atmospheric_fog_palette_entry const *scenario_get_atmospheric_fog(long atmospheric_fog_index)
{
	s_scenario_atmospheric_fog_palette_entry const *result = NULL;

	if (global_scenario)
	{
		if (atmospheric_fog_index >= 0 && atmospheric_fog_index < global_scenario->atmospheric_fog_palette.count)
		{
			result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3322, global_scenario)->atmospheric_fog_palette, atmospheric_fog_index, s_scenario_atmospheric_fog_palette_entry);
		}
#ifdef DEBUG
		else
		{
			static bool warned = false;

			if (!warned)
			{
#ifdef TAG_BUILD
				error(_error_silent, c_string_resource(2793).c_str());
#else
				error(_error_silent, "### WARNING tried to access atmospheric fog outside of palette");
#endif
				warned = true;
			}
		}
#endif
	}

	return result;
}

static s_scenario_atmospheric_fog_palette_entry const *scenario_get_remixed_atmospheric_fog(long atmospheric_fog_index, long remixed_fog_index, s_scenario_atmospheric_fog_palette_entry const *remixed_fog_array, long remixed_fog_count)
{
	s_scenario_atmospheric_fog_palette_entry const *result = NULL;

	if (remixed_fog_index != NONE)
	{
		match_assert(THIS_FILE, 3355, IN_RANGE(remixed_fog_index, 0, remixed_fog_count - 1));
		result = &remixed_fog_array[remixed_fog_index];
	}
	else
	{
		result = scenario_get_atmospheric_fog(atmospheric_fog_index);
	}

	return result;
}

static s_scenario_planar_fog_palette_entry const *scenario_get_planar_fog(long planar_fog_index)
{
	s_scenario_planar_fog_palette_entry const *result = NULL;

	if (global_scenario)
	{
		if (planar_fog_index >= 0 && planar_fog_index < global_scenario->planar_fog_palette.count)
		{
			result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3376, global_scenario)->planar_fog_palette, planar_fog_index, s_scenario_planar_fog_palette_entry);
		}
#ifdef DEBUG
		else
		{
			static bool warned = false;

			if (!warned)
			{
#ifdef TAG_BUILD
				error(_error_silent, c_string_resource(2794).c_str());
#else
				error(_error_silent, "### WARNING tried to access planar fog outside of palette");
#endif
				warned = true;
			}
		}
#endif
	}

	return result;
}

/* the pixel shaders of the fog; the names of the four functions are guesses */
void scenario_fog_initialize(void)
{
	rasterizer_fog_initialize();
}

void scenario_fog_dispose(void)
{
	rasterizer_fog_dispose();
}

/* five empty functions that nothing calls; their names are guesses from the usual order of such functions */
void scenario_fog_initialize_for_new_map(void)
{
}

void scenario_fog_dispose_from_old_map(void)
{
}

void scenario_fog_initialize_for_new_structure_bsp(void)
{
}

void scenario_fog_dispose_from_old_structure_bsp(void)
{
}

void scenario_fog_update(void)
{
}
