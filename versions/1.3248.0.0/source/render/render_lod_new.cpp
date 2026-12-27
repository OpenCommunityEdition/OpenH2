#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#ifndef TAG_BUILD
#include <math.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "render/render_lod_new.h"

#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "models/model_definitions.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "render/render.h"
#include "render/render_objects.h"
#include "render/render_prt.h"
#include "render/shader_extern_info.h"
#include "units/units.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_lod_new.cpp"

enum
{
	k_render_frame_designator_window_shift = 30,
	k_render_frame_designator_frame_mask = MASK(k_render_frame_designator_window_shift),

	k_missing_geometry_warning_delay_in_frames = 256
};

/* What render_object_get_render_model_from_index says about a model. */
enum
{
	_render_model_first_person_scale_hack_bit = 0,
	_render_model_use_model_object_permutations_bit
};

/* ---------- prototypes */

short render_object_get_object_render_info(long object_index, real lod_distance, render_lod_info *info, long collection_type, bool *first_person, bool ignore_first_person, char *desired_object_lod);
void render_lod_new_get_region_zsort_offsets(long object_index, long render_model_count, long model_definition_index, render_lod_info *info);
static short render_lod_new_find_lightmap_object_index(long object_index);
static bool render_lod_new_find_geometry(long object_index, render_lod_info const *info, long model_flags, long model_object_index, long render_model_index, short *desired_level_of_detail, char last_level_of_detail, byte *section_indices, long *region_count, bool *using_old_permutation);
bool render_lod_new_geometry_in_cache(long render_model_index, char const *region_permutation_indices, char *last_region_permutation_indices, long level_of_detail, bool load, byte *section_indices, bool *using_old_permutation);
long render_lod_new_compute_level_of_detail(long object_index, s_model_level_of_detail const *lod, real lod_distance, real *level_of_detail_fraction);
bool render_lod_distances_valid(real const *max_distances);
static bool frame_is_current_frame(unsigned long frame_designator);
static unsigned long get_current_frame_designator(void);
char render_lod_new_get_last_level_of_detail_rendered(long object_index);
void render_lod_new_set_last_level_of_detail_rendered(long object_index, char level_of_detail);

/* ---------- globals */

static bool g_warn_about_missing_geometry = true;
static long g_missing_geometry_warning_delay = 0;

/* ---------- public code */

long render_lod_new_get_section_shader_override(
	render_lod_info *info,
	short index)
{
	match_assert(THIS_FILE, 406, index>=0 && index<k_number_of_render_object_effects);

	return info->effect_shader_indices[index];
}

void render_lod_new_compute_alpha_and_shadow_alpha(
	long object_index,
	real lod_distance,
	byte *desired_model_alpha,
	byte *desired_shadow_alpha)
{
	object_datum const *object = object_get(object_index);
	bool highest_level_of_detail = object->object.flags.test(_object_cinematic_lod_bit);

	highest_level_of_detail |= render.force_highest_level_of_detail;
	match_assert(THIS_FILE, 422, desired_model_alpha!=NULL && desired_shadow_alpha!=NULL);

	*desired_model_alpha = 0;
	*desired_shadow_alpha = 0;

	if (highest_level_of_detail)
	{
		*desired_model_alpha = BYTE_MAX;
		*desired_shadow_alpha = BYTE_MAX;
	}
	else
	{
		object_definition const *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 436, object_definition);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition const *model = model_definition_get(object_definition->object.model.index);
			s_model_level_of_detail const *level_of_detail = &model->level_of_detail;
			long ultimate_parent_object_index = object_get_ultimate_parent(object_index);
			real distance = lod_distance;

			if (ultimate_parent_object_index != object_index)
			{
				object_datum const *parent_object = object_get(ultimate_parent_object_index);
				::object_definition const *parent_object_definition = object_definition_get(parent_object->definition_index);

				if (parent_object_definition->object.model.index != NONE)
				{
					s_model_definition const *parent_model_definition = model_definition_get(parent_object_definition->object.model.index);

					level_of_detail = &parent_model_definition->level_of_detail;
				}
			}

			/* The original has an empty condition here, and never uses the distance. */
			if (ultimate_parent_object_index != object_index)
			{
			}

			{
				real shadow_alpha = 1.0f;
				real model_alpha = 1.0f;
				real minimum_shadow_alpha = 0.095f;
				real fade_range = object->object.bounding_sphere_radius * 7.0f;
				real transition_range = fade_range;
				real shadow_fade_begin_distance;
				long shadow_fade_level_of_detail = _geometry_detail_super_high - level_of_detail->shadow_fade_distance;

				if (shadow_fade_level_of_detail > 0)
				{
					shadow_fade_begin_distance = level_of_detail->cutoff_distances[PIN(shadow_fade_level_of_detail, 0, _geometry_detail_super_high)];
				}
				else
				{
					shadow_fade_begin_distance = k_real_max;
				}

				if (lod_distance >= shadow_fade_begin_distance + transition_range)
				{
					shadow_alpha = 0.0f;
				}
				else if (lod_distance > shadow_fade_begin_distance)
				{
					shadow_alpha = 1.0f - (lod_distance - shadow_fade_begin_distance) / transition_range;
					shadow_alpha = PIN(shadow_alpha, 0.0f, 1.0f);
				}

				if (shadow_alpha <= minimum_shadow_alpha)
				{
					shadow_alpha = 0.0f;
				}

				if (level_of_detail->disappear_distance > 0.0f)
				{
					if (lod_distance >= level_of_detail->disappear_distance)
					{
						model_alpha = 0.0f;
					}
					else if (lod_distance > level_of_detail->begin_fade_distance)
					{
						model_alpha = 1.0f - (lod_distance - level_of_detail->begin_fade_distance) / (level_of_detail->disappear_distance - level_of_detail->begin_fade_distance);
					}
				}

				*desired_model_alpha = (byte)(model_alpha * 255.0f);
				*desired_shadow_alpha = (byte)(shadow_alpha * 255.0f);
			}
		}
	}

	match_assert(THIS_FILE, 516, *desired_model_alpha>=0 && *desired_model_alpha<=BYTE_MAX);
	match_assert(THIS_FILE, 517, *desired_shadow_alpha>=0 && *desired_shadow_alpha<=BYTE_MAX);
}

/* ---------- private code */

short render_object_get_object_render_info(
	long object_index,
	real lod_distance,
	render_lod_info *info,
	long collection_type,
	bool *first_person,
	bool ignore_first_person,
	char *desired_object_lod)
{
	short render_model_count = 0;

	match_assert(THIS_FILE, 545, info && first_person);

	info->effect_flags = 0;
	if (render_object_should_be_visible(object_index, first_person))
	{
		object_datum const *object = object_get(object_index);
		object_definition const *object_definition = object_definition_get(object->definition_index);

		if (ignore_first_person)
		{
			*first_person = false;
		}

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition const *model_definition = model_definition_get(object_definition->object.model.index);

			render_model_count = render_object_get_render_model_count(object_index, *first_person);
			if (render_model_count > 0)
			{
				if (collection_type == _visibility_collection_type_camera)
				{
					if (model_definition->render_model.index != NONE)
					{
						render_model_definition const *render_model = render_model_definition_get(model_definition->render_model.index);

						if (render_model->prt_info.count > 0)
						{
							prt_info *model_prt_info = TAG_BLOCK_GET_ELEMENT(&render_model->prt_info, 0, prt_info);

							if (geometry_cache_block_load(&model_prt_info->block_info))
							{
								SET_BIT(info->effect_flags, _render_object_effect_prt_bit, true);
							}
						}
					}
				}

				*desired_object_lod = *first_person ? _geometry_detail_super_high : NONE;

				if (!*first_person)
				{
					bool movie_star = object->object.flags.test(_object_cinematic_lod_bit);
					::object_definition const *lod_object_definition = object_definition_get(object->definition_index);
					s_model_definition const *lod_model = model_definition_get(lod_object_definition->object.model.index);

					if (render.force_highest_level_of_detail)
					{
						lod_distance *= 0.3f;
					}

					if (!movie_star)
					{
						real desired_level_of_detail_fraction;
						long maximum_level_of_detail;

						if (object->object.damage_flags.test(_object_dead_bit))
						{
							lod_distance *= 1.7f;
						}

						*desired_object_lod = (char)render_lod_new_compute_level_of_detail(object_index, &lod_model->level_of_detail, lod_distance, &desired_level_of_detail_fraction);
						maximum_level_of_detail = TEST_BIT(info->effect_flags, _render_object_effect_prt_bit) ? _geometry_detail_super_high : render.split_screen_lod.maximum_level_of_detail;
						*desired_object_lod = (char)PIN(*desired_object_lod, 0, maximum_level_of_detail);
					}
					else
					{
						*desired_object_lod = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - 1;
					}
				}

				if (*desired_object_lod != NONE)
				{
					match_assert(THIS_FILE, 623, *desired_object_lod>=0&&*desired_object_lod<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

					bool active_camouflage = false;

					if (TEST_BIT(model_definition->flags, _model_active_camo_always_on_bit))
					{
						match_assert(THIS_FILE, 632, global_rasterizer_data);
						SET_BIT(info->effect_flags, _render_object_effect_active_camouflage_bit, true);
						SET_BIT(info->effect_flags, _render_object_effect_sort_as_transparent_bit, true);
						info->effect_shader_indices[_render_object_effect_shader_active_camouflage] = global_rasterizer_data->default_shader.index;
						info->effect_amounts[_render_object_effect_shader_active_camouflage] = 0.99f;
						active_camouflage = true;
					}
					else if (TEST_MASK(FLAG(object_get(object_index)->object.object_identifier.get_type()), _object_mask_unit))
					{
						unit_datum const *unit = unit_get(object_index);

						if (unit->unit.active_camouflage > 0.0f)
						{
							match_assert(THIS_FILE, 645, global_rasterizer_data);
							SET_BIT(info->effect_flags, _render_object_effect_active_camouflage_bit, true);
							info->effect_shader_indices[_render_object_effect_shader_active_camouflage] = global_rasterizer_data->default_shader.index;
							info->effect_amounts[_render_object_effect_shader_active_camouflage] = unit->unit.active_camouflage;
							active_camouflage = true;
						}
					}

					if (active_camouflage)
					{
						bool never_merge = TEST_BIT(model_definition->flags, _model_active_camo_never_merge_bit);
						bool always_merge = TEST_BIT(model_definition->flags, _model_active_camo_always_merge_bit);

						if (*first_person)
						{
							never_merge = true;
							always_merge = false;
						}

						SET_BIT(info->effect_flags, _render_object_effect_merge_nothing_bit, never_merge);
						SET_BIT(info->effect_flags, _render_object_effect_merge_everything_bit, always_merge);
					}

					if (collection_type == _visibility_collection_type_camera)
					{
						if (object->object.current_shield_damage > 0.0f && model_definition->damage_info.count > 0)
						{
							s_model_damage_info const *damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info);
							long shield_shader_index = NONE;

							if (*first_person)
							{
								shield_shader_index = damage_info->shield_damaged_first_person_shader.index;
							}
							else
							{
								shield_shader_index = damage_info->shield_damaged_shader.index;
							}

							if (shield_shader_index != NONE)
							{
								SET_BIT(info->effect_flags, _render_object_effect_shield_damage_bit, true);
								info->effect_shader_indices[_render_object_effect_shader_shield_damage] = shield_shader_index;
								info->effect_amounts[_render_object_effect_shader_shield_damage] = object->object.shield_vitality;
							}
						}

						if (object->object.shield_vitality > 1.0f && model_definition->damage_info.count > 0)
						{
							s_model_damage_info const *damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info);
							long overshield_shader_index = NONE;

							if (*first_person)
							{
								overshield_shader_index = damage_info->overshield_first_person_shader.index;
							}
							else
							{
								overshield_shader_index = damage_info->overshield_shader.index;
							}

							if (overshield_shader_index != NONE)
							{
								SET_BIT(info->effect_flags, _render_object_effect_overshield_bit, true);
								info->effect_shader_indices[_render_object_effect_shader_overshield] = overshield_shader_index;
								info->effect_amounts[_render_object_effect_shader_overshield] = 1.0f - object->object.shield_vitality;
							}
						}

						if (model_definition->hologram_shader.index != NONE)
						{
							real hologram_amount = 0.0f;

							if (object_get_function_value(object_index, model_definition->hologram_control_function, &hologram_amount) && hologram_amount > 0.0f)
							{
								SET_BIT(info->effect_flags, _render_object_effect_hologram_bit, true);
								info->effect_shader_indices[_render_object_effect_shader_hologram] = model_definition->hologram_shader.index;
								info->effect_amounts[_render_object_effect_shader_hologram] = hologram_amount;
							}
						}
					}
				}
				else
				{
					render_model_count = 0;
				}
			}

			render_lod_new_get_region_zsort_offsets(object_index, render_model_count, object_definition->object.model.index, info);
		}
	}

	return render_model_count;
}

void render_lod_new_get_region_zsort_offsets(
	long object_index,
	long render_model_count,
	long model_definition_index,
	render_lod_info *info)
{
	match_assert(THIS_FILE, 757, info);

	object_datum const *object = object_get(object_index);
	object_definition const *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 761, object_definition);
	s_model_definition const *model_definition = model_definition_get(object_definition->object.model.index);

	if (object->object.model_variant_index != NONE && render_model_count == 1)
	{
		for (long region_index = 0; region_index < model_definition->runtime_regions.count; region_index++)
		{
			s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model_definition->variants, object->object.model_variant_index, s_model_variant);
			match_assert(THIS_FILE, 772, variant);

			if (variant->runtime_variant_region_indices[region_index] != NONE)
			{
				s_model_variant_region const *variant_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, variant->runtime_variant_region_indices[region_index], s_model_variant_region);
				match_assert(THIS_FILE, 777, variant_region);

				info->region_zsort_offset_enums[0][region_index] = variant_region->sort_offset;
			}
			else
			{
				info->region_zsort_offset_enums[0][region_index] = 0;
			}
		}
	}
	else
	{
		memset(info->region_zsort_offset_enums, 0, sizeof(info->region_zsort_offset_enums));
	}
}

bool render_lod_new_geometry_in_cache(
	long render_model_index,
	char const *region_permutation_indices,
	char *last_region_permutation_indices,
	long level_of_detail,
	bool load,
	byte *section_indices,
	bool *using_old_permutation)
{
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
	match_assert(THIS_FILE, 912, render_model);
	word loaded_region_flags = 0;
	bool all_regions_in_cache = true;
	long region_index;

	*using_old_permutation = false;
	match_assert(THIS_FILE, 918, last_region_permutation_indices);
	match_assert(THIS_FILE, 919, region_permutation_indices);
	match_assert(THIS_FILE, 921, render_model->regions.count>=0 && render_model->regions.count<=MAXIMUM_REGIONS_PER_MODEL);
	match_assert(THIS_FILE, 922, level_of_detail>=0 && level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

	for (region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);
		byte permutation_index = region_permutation_indices[region_index];

		if (permutation_index != NONE && permutation_index >= 0 && permutation_index < region->permutations.count)
		{
			render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation);
			long section_index = permutation->section_indices[level_of_detail];
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

			if (load)
			{
				if (geometry_cache_block_load(&section->block_info))
				{
					SET_BIT(loaded_region_flags, region_index, true);
				}
			}
			else
			{
				if (geometry_cache_block_loaded(&section->block_info))
				{
					SET_BIT(loaded_region_flags, region_index, true);
				}
			}
		}
	}

	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);
		render_model_permutation const *permutation;

		if (TEST_BIT(loaded_region_flags, region_index))
		{
			match_assert(THIS_FILE, 960, region_permutation_indices[region_index]!=(char)NONE);
			permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, region_permutation_indices[region_index], render_model_permutation);
			section_indices[region_index] = (byte)permutation->section_indices[level_of_detail];
			match_assert(THIS_FILE, 964, section_indices[region_index]<render_model->sections.count);
			last_region_permutation_indices[region_index] = region_permutation_indices[region_index];
		}
		else if (region_permutation_indices[region_index] == NONE)
		{
			section_indices[region_index] = (byte)NONE;
		}
		else if (last_region_permutation_indices[region_index] != NONE)
		{
			render_model_section *section;

			permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, last_region_permutation_indices[region_index], render_model_permutation);
			match_assert(THIS_FILE, 978, permutation);
			section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, permutation->section_indices[level_of_detail], render_model_section);
			if (geometry_cache_block_loaded(&section->block_info))
			{
				section_indices[region_index] = (byte)permutation->section_indices[level_of_detail];
				match_assert(THIS_FILE, 986, section_indices[region_index]<render_model->sections.count);
				*using_old_permutation = true;
			}
			else
			{
				all_regions_in_cache = false;
			}
		}
		else
		{
			*using_old_permutation = true;
			section_indices[region_index] = (byte)NONE;
		}
	}

	return all_regions_in_cache;
}

long render_lod_new_compute_level_of_detail(
	long object_index,
	s_model_level_of_detail const *lod,
	real lod_distance,
	real *level_of_detail_fraction)
{
	real const maximum_lod_fraction = 0.9999f;
	long level_of_detail = 0;
	real g_render_lod_default_distance_cutoffs[NUMBER_OF_GEOMETRY_DETAIL_LEVELS] = { 10.0f, 8.0f, 6.0f, 4.0f, 2.0f, 0.0f };
	real distance_cutoffs[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
	real maximum_visible_distance;

	match_assert(THIS_FILE, 1042, level_of_detail_fraction);
	*level_of_detail_fraction = maximum_lod_fraction;

	if (lod && render_lod_distances_valid(lod->cutoff_distances))
	{
		memcpy(distance_cutoffs, lod->cutoff_distances, sizeof(distance_cutoffs));
		maximum_visible_distance = lod->disappear_distance;
	}
	else
	{
		memcpy(distance_cutoffs, g_render_lod_default_distance_cutoffs, sizeof(distance_cutoffs));
		maximum_visible_distance = 0.0f;
	}
	match_assert(THIS_FILE, 1061, render_lod_distances_valid(distance_cutoffs));
	match_assert(THIS_FILE, 1062, lod_distance>=0.0f);

	for (level_of_detail = 0; level_of_detail < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; level_of_detail++)
	{
		real cutoff_distance = distance_cutoffs[level_of_detail];

		if (lod_distance > cutoff_distance || cutoff_distance == 0.0f)
		{
			if (level_of_detail == 0)
			{
				if (maximum_visible_distance > cutoff_distance)
				{
					*level_of_detail_fraction = PIN((maximum_visible_distance - lod_distance) / (maximum_visible_distance - cutoff_distance), 0.0f, maximum_lod_fraction);
				}
				else
				{
					*level_of_detail_fraction = maximum_lod_fraction;
				}
			}
			else
			{
				real previous_cutoff_distance = distance_cutoffs[level_of_detail - 1];

				match_assert(THIS_FILE, 1090, previous_cutoff_distance>cutoff_distance);
				match_assert(THIS_FILE, 1091, lod_distance<=previous_cutoff_distance);
				*level_of_detail_fraction = PIN((previous_cutoff_distance - lod_distance) / (previous_cutoff_distance - cutoff_distance), 0.0f, maximum_lod_fraction);
			}
			break;
		}
	}
	match_assert(THIS_FILE, 1101, level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

	/* This is meant to stay at the last level of detail close to the border between two of them. */
	long old_level_of_detail = render_lod_new_get_last_level_of_detail_rendered(object_index);
	if (old_level_of_detail != NONE)
	{
		real upper_threshold = 0.8f;
		real lower_threshold = 0.2f;
		long lod_delta = old_level_of_detail - level_of_detail;

		if (abs(lod_delta) == 1)
		{
			/* an original bug: both comparisons are the wrong way round; the fraction is near 1 or 0 at the border that was crossed,
			   so the level changes there at once, and the old one is kept away from the border */
			if (lod_delta == 1 && *level_of_detail_fraction < upper_threshold)
			{
				level_of_detail++;
			}
			else if (lod_delta == -1 && *level_of_detail_fraction > lower_threshold)
			{
				level_of_detail--;
			}
		}
	}

	return level_of_detail;
}

bool render_lod_distances_valid(
	real const *max_distances)
{
	bool valid = false;

	match_assert(THIS_FILE, 1013, max_distances);
	if (max_distances[0] > 0.0f
		&& max_distances[1] <= max_distances[0]
		&& max_distances[2] <= max_distances[1]
		&& max_distances[3] <= max_distances[2]
		&& max_distances[4] <= max_distances[3]
		&& max_distances[5] == 0.0f)
	{
		valid = true;
	}

	return valid;
}

char render_lod_new_get_last_level_of_detail_rendered(
	long object_index)
{
	char level_of_detail = NONE;

	if (render_globals.player_window_index >= 0 && render_globals.player_window_index < MAXIMUM_PLAYER_WINDOWS)
	{
		level_of_detail = match_assert_return(THIS_FILE, 1150, render_object_get_render_state_last_level_of_detail(object_index))[render_globals.player_window_index];
	}

	return level_of_detail;
}

void render_lod_new_set_last_level_of_detail_rendered(
	long object_index,
	char level_of_detail)
{
	if (render_globals.player_window_index >= 0 && render_globals.player_window_index < MAXIMUM_PLAYER_WINDOWS)
	{
		match_assert_return(THIS_FILE, 1161, render_object_get_render_state_last_level_of_detail(object_index))[render_globals.player_window_index] = level_of_detail;
	}
}

void render_lod_new_get_model_info(
	long object_index,
	long collection_type,
	real lod_distance,
	real screen_pixels,
	render_lod_info *info,
	real_point3d const *object_center,
	bool ignore_first_person,
	bool sky)
{
	long render_model_count;
	long skipped_render_model_count = 0;
	char desired_object_lod = NONE;
	long source_render_model_index;

	render_model_count = render_object_get_object_render_info(object_index, lod_distance, info, collection_type, &info->first_person, ignore_first_person, &desired_object_lod);

	info->level_of_detail = desired_object_lod;
	match_assert(THIS_FILE, 82, render_model_count>=0 && render_model_count<MAXIMUM_RENDER_MODELS_PER_OBJECT);

	if (info->first_person && render.user_index != NONE && player_control_get_zoom_level(render.user_index) != NONE)
	{
		render_model_count = 0;
	}

	info->render_model_count = 0;
	info->lightmap_object_index = render_lod_new_find_lightmap_object_index(object_index);

	for (source_render_model_index = 0; source_render_model_index < render_model_count; source_render_model_index++)
	{
		real_matrix4x3 const *object_skinning_matrices;
		long object_skinning_matrix_count;
		real_matrix4x3 sky_object_skinning_matrices[MAXIMUM_NODES_PER_MODEL];
		long model_flags;
		bool geometry_available;
		bool already_rendered;
		char last_level_of_detail;
		long render_model_storage_index = source_render_model_index - skipped_render_model_count;
		bool using_previous_loaded_permutation;
		bool lod_changed = false;
		char *last_rendered_permutation_indices;
		bool success = true;

		render_object_get_render_model_from_index(
			object_index,
			info->first_person,
			(short)source_render_model_index,
			&model_flags,
			&info->object_index[render_model_storage_index],
			&info->render_model_index[render_model_storage_index],
			&object_skinning_matrices,
			&object_skinning_matrix_count);
		last_level_of_detail = render_lod_new_get_last_level_of_detail_rendered(info->object_index[render_model_storage_index]);
		last_rendered_permutation_indices = render_object_get_render_state_last_permutations(info->object_index[render_model_storage_index]);
		info->render_info[render_model_storage_index] = render_object_get_render_state_info(info->object_index[render_model_storage_index]);
		match_assert(THIS_FILE, 122, !info->render_info[render_model_storage_index] || info->render_info[render_model_storage_index]->context==info->object_index[render_model_storage_index]);
		byte first_person_scale_hack = (model_flags & FLAG(_render_model_first_person_scale_hack_bit));
		info->first_person_scale_hack[render_model_storage_index] = first_person_scale_hack;

		already_rendered = last_level_of_detail != NONE
			&& info->render_info[render_model_storage_index]
			&& info->render_info[render_model_storage_index]->skinning_memory_index != NONE
			&& frame_is_current_frame(info->render_info[render_model_storage_index]->render_frame_allocated);
#ifndef _XBOX
		/* The Windows programs do not use the skinning of an earlier pass again. */
		already_rendered = false;
#endif
		if (already_rendered)
		{
			info->level_of_detail = last_level_of_detail;
		}

		geometry_available = render_lod_new_find_geometry(
			object_index,
			info,
			model_flags,
			info->object_index[render_model_storage_index],
			info->render_model_index[render_model_storage_index],
			&info->level_of_detail,
			last_level_of_detail,
			info->region_section_indices[render_model_storage_index],
			&info->region_count[render_model_storage_index],
			&using_previous_loaded_permutation);
		already_rendered &= !using_previous_loaded_permutation;

		lod_changed = info->level_of_detail != desired_object_lod;
		if (already_rendered && lod_changed)
		{
			already_rendered = false;
		}
		if (source_render_model_index > 0 && info->level_of_detail != desired_object_lod)
		{
			geometry_available = false;
		}

		if (geometry_available)
		{
			long skinning_matrix_count = render_model_get_skinning_matrix_count(info->render_model_index[render_model_storage_index], info->level_of_detail, info->region_section_indices[render_model_storage_index]);

			info->skinning_matrix_count[render_model_storage_index] = (byte)skinning_matrix_count;
			info->skinning_memory_index[render_model_storage_index] = NONE;

			if (!already_rendered || info->first_person)
			{
				long skinning_size = render_model_get_skinning_size_in_bytes(skinning_matrix_count);

				info->skinning_memory_index[render_model_storage_index] = rasterizer_memory_allocate(_rasterizer_memory_pool_CPU, 1, skinning_size);
				if (info->skinning_memory_index[render_model_storage_index] != NONE)
				{
					if (info->render_info[render_model_storage_index]
						&& info->skinning_memory_index[render_model_storage_index] != NONE
						&& !info->first_person
						&& !using_previous_loaded_permutation
						&& !lod_changed)
					{
						info->render_info[render_model_storage_index]->render_frame_allocated = get_current_frame_designator();
						info->render_info[render_model_storage_index]->skinning_memory_index = info->skinning_memory_index[render_model_storage_index];
					}

					if (sky)
					{
						render_object_adjust_skinning_for_sky(object_index, object_skinning_matrix_count, object_skinning_matrices, sky_object_skinning_matrices);
						object_skinning_matrices = sky_object_skinning_matrices;
					}

					render_model_build_skinning(
						object_index,
						info->render_model_index[render_model_storage_index],
						object_skinning_matrices,
						info->region_section_indices[render_model_storage_index],
						info->level_of_detail,
						info->first_person,
						skinning_matrix_count,
						(s_model_skinning *)rasterizer_memory_get(info->skinning_memory_index[render_model_storage_index]));
				}
				else
				{
					success = false;
				}
			}

			if (!already_rendered && success)
			{
				if (TEST_BIT(info->effect_flags, _render_object_effect_prt_bit))
				{
					render_model_definition const *render_model = render_model_definition_get(info->render_model_index[render_model_storage_index]);
					prt_info *model_prt_info = TAG_BLOCK_GET_ELEMENT(&render_model->prt_info, 0, prt_info);

					success = c_prt_manager::precompute_pca_new(
						*object_center,
						model_prt_info,
						info->level_of_detail,
						info->object_index[render_model_storage_index],
						(s_model_skinning *)rasterizer_memory_get(info->skinning_memory_index[render_model_storage_index]),
						info->region_count[render_model_storage_index],
						info->region_section_indices[render_model_storage_index],
						info->render_model_index[render_model_storage_index]);
				}

				render_object_update_change_colors(info->object_index[render_model_storage_index], false);
				if (info->render_info[render_model_storage_index])
				{
					info->render_info[render_model_storage_index]->lighting = *object_update_cached_render_lighting(info->object_index[render_model_storage_index], screen_pixels);
				}
			}
			else if (success)
			{
				match_assert(THIS_FILE, 236, render_globals.player_window_index>=NONE && render_globals.player_window_index<MAXIMUM_PLAYER_WINDOWS);
				if (!info->first_person && render_globals.player_window_index != NONE)
				{
					match_assert(THIS_FILE, 239, render_globals.player_window_index==(long)(info->render_info[render_model_storage_index]->render_frame_allocated>>30));
					info->skinning_memory_index[render_model_storage_index] = info->render_info[render_model_storage_index]->skinning_memory_index;
				}
			}

			if (success)
			{
				info->render_model_count++;

				object_datum const *object = object_get(info->object_index[render_model_storage_index]);

				if (object->object.cached_render_state_index != NONE)
				{
					object_render_state *state = DATUM_GET(cached_object_render_states, object->object.cached_render_state_index, object_render_state);

					if (state->object_index == info->object_index[render_model_storage_index])
					{
						state->render_frame_index = render_globals.frame_index;
					}
				}
			}
			else
			{
				skipped_render_model_count++;
			}
		}
		else
		{
#ifdef DEBUG
			if (!info->first_person && render_globals.player_window_index >= 0 && render_globals.frame_index > 0)
			{
				if (info->render_info[render_model_storage_index]->render_frame_allocated == ((render_globals.player_window_index << k_render_frame_designator_window_shift) | ((render_globals.frame_index - 1) & k_render_frame_designator_frame_mask))
					|| info->render_info[render_model_storage_index]->render_frame_allocated == get_current_frame_designator())
				{
					if (g_warn_about_missing_geometry)
					{
						error(_error_silent, "Geometry not availble, but was rendered last frame %s lod %d, desird lod %d, valid %d, using previous %d",
							tag_get_name(info->render_model_index[render_model_storage_index]),
							info->level_of_detail,
							desired_object_lod,
							already_rendered,
							using_previous_loaded_permutation);
						g_warn_about_missing_geometry = false;
						g_missing_geometry_warning_delay = k_missing_geometry_warning_delay_in_frames;
					}

					if (g_missing_geometry_warning_delay > 0 && !--g_missing_geometry_warning_delay)
					{
						g_warn_about_missing_geometry = true;
					}
				}
			}
#endif

			skipped_render_model_count++;
		}
	}
}

static short render_lod_new_find_lightmap_object_index(
	long object_index)
{
	short lightmap_object_index = NONE;

	if (object_get_type(object_index) == _object_type_scenery)
	{
		scenery_datum const *scenery = scenery_get(object_index);

		lightmap_object_index = (short)scenery->scenery.lightmap_object_index;
	}

	return lightmap_object_index;
}

static bool render_lod_new_find_geometry(
	long object_index,
	render_lod_info const *info,
	long model_flags,
	long model_object_index,
	long render_model_index,
	short *desired_level_of_detail,
	char last_level_of_detail,
	byte *section_indices,
	long *region_count,
	bool *using_old_permutation)
{
	bool in_cache = false;
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
	match_assert(THIS_FILE, 821, render_model);

	match_assert(THIS_FILE, 823, desired_level_of_detail && section_indices && region_count && using_old_permutation);
	match_assert(THIS_FILE, 824, *desired_level_of_detail>=0 && *desired_level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

	{
		char *desired_permutation_indices;
		char *last_rendered_permutation_indices;
		char desired_first_person_permutations[MAXIMUM_REGIONS_PER_MODEL];

		long permutation_object_index = NONE;
		bool use_model_object_permutations = TEST_BIT(model_flags, _render_model_use_model_object_permutations_bit);
		if (use_model_object_permutations)
		{
			permutation_object_index = model_object_index;
		}
		else if (!info->first_person)
		{
			permutation_object_index = object_index;
		}

		if (permutation_object_index != NONE)
		{
			object_get_region_information(permutation_object_index, region_count, &desired_permutation_indices, &last_rendered_permutation_indices, NULL);
			match_assert(THIS_FILE, 851, *region_count==render_model->regions.count);
			last_rendered_permutation_indices = render_object_get_render_state_last_permutations(object_index);
		}
		else
		{
			memset(desired_first_person_permutations, 0, sizeof(desired_first_person_permutations));
			*region_count = render_model->regions.count;
			last_rendered_permutation_indices = desired_first_person_permutations;
			desired_permutation_indices = last_rendered_permutation_indices;
		}

		in_cache = render_lod_new_geometry_in_cache(render_model_index, desired_permutation_indices, last_rendered_permutation_indices, *desired_level_of_detail, true, section_indices, using_old_permutation);
		if (!in_cache && last_level_of_detail != NONE)
		{
			in_cache = render_lod_new_geometry_in_cache(render_model_index, desired_permutation_indices, last_rendered_permutation_indices, last_level_of_detail, false, section_indices, using_old_permutation);
			if (in_cache)
			{
				*desired_level_of_detail = last_level_of_detail;
			}
		}
		else
		{
			render_lod_new_set_last_level_of_detail_rendered(object_index, (char)*desired_level_of_detail);
		}

		if (!in_cache)
		{
			render_lod_new_set_last_level_of_detail_rendered(object_index, NONE);
		}

		return in_cache;
	}
}

static bool frame_is_current_frame(
	unsigned long frame_designator)
{
	return frame_designator == get_current_frame_designator();
}

static unsigned long get_current_frame_designator(void)
{
	unsigned long frame_designator = (render_globals.player_window_index << k_render_frame_designator_window_shift) | (render_globals.frame_index & k_render_frame_designator_frame_mask);

	return frame_designator;
}
