#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_flocks.h"
#include "ai/ai_scenario_definitions.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_flocks.cpp"

enum
{
	k_maximum_flocks_per_map = 10,
	k_flock_danger_duration_seconds = 3,
	k_flock_inactive_erase_seconds = 3
};

/* ---------- macros */

#define FLOCK_GET(flock_index) (DATUM_GET(flocks_data, (flock_index), flock_datum))
#define BOID_STATE_GET(creature_index, creature_ptr) \
	(((creature_ptr)->creature.ai_state_type == _ai_creature_state_flock) \
		? (::boid_state *)OBJECT_HEADER_BLOCK_GET((creature_index), (creature_ptr), &(creature_ptr)->creature.ai_state_storage) \
		: NULL)

/* ---------- types */

struct boid_state
{
	long flock_index;
	short sink_index;
	long next_boid_index;
	bool erase;
	bool moving;
	bool active;
	short inactive_ticks;
	short danger_ticks;
	long danger_object;
	s_perlin_state perlin;
};

struct flock_iterator
{
	c_data_iterator<flock_datum> iterator;
	long index;
};

struct flock_boid_iterator
{
	long next_boid_index;
	long boid_index;
};

/* ---------- prototypes */

static long flock_new(long flock_definition_index);
void flock_update(long flock_index);
long flock_create_creature(long flock_index);
static void boid_state_initialize(long flock_index, boid_state *state);
static bool flock_add_creature(long flock_index, long creature_index);
bool flock_update_activation_status(long flock_index);
static void flock_update_danger(long flock_index);
void boundary_force_bounding_volume(flock_definition *flock_definition, real_point3d *position, real *environment_total_ref, real_vector3d *normal_ref, bool ground_based, bool *modified_position);
void accumulate_danger_vector(flock_datum *flock, flock_definition *flock_definition, real_point3d *position, real *danger_total_ref, real_vector3d *normal_ref, bool ground_based, real *danger_throttle_scale);
void boid_update(long flock_index, long creature_index);
bool flock_remove_creature(long flock_index, long creature_index);
bool flock_volume_test_point(long flock_index, real_point3d *position, real radius);
void flock_iterator_new(flock_iterator *iterator);
flock_datum *flock_iterator_next(flock_iterator *iterator);
void flock_boid_iterator_new(long flock_index, flock_boid_iterator *iterator);
creature_datum *flock_boid_iterator_next(flock_boid_iterator *iterator);

/* ---------- globals */

s_data_array *flocks_data;

static real const k_max_accumulation = 3.0f;
static real debug_flock_radius_scale = 1.0f;

/* ---------- code */

void flocks_initialize(void)
{
	flocks_data = data_new("flocks", k_maximum_flocks_per_map, sizeof(flock_datum), 0, THIS_FILE, 228, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 229, flocks_data);
}

void flocks_dispose_from_old_map(void)
{
	flock_iterator iterator;
	flock_datum *flock;
	flock_iterator_new(&iterator);
	while ((flock = flock_iterator_next(&iterator)) != NULL)
	{
		flock_boid_iterator boid_iterator;
		creature_datum *creature;
		flock_boid_iterator_new(iterator.index, &boid_iterator);
		while ((creature = flock_boid_iterator_next(&boid_iterator)) != NULL)
		{
			struct boid_state *boid_state = BOID_STATE_GET(boid_iterator.boid_index, creature);
			if (boid_state != NULL)
			{
				boid_state->flock_index = NONE;
			}
			object_delete(boid_iterator.boid_index);
		}
	}
	data_make_invalid(flocks_data);
}

void flocks_initialize_for_new_structure_bsp(void)
{
	struct scenario *scenario = global_scenario_get();
	for (short flock_index = 0; flock_index < scenario->ai_flocks.count; flock_index++)
	{
		struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_flocks, flock_index, struct flock_definition);
		if (flock_definition->bsp_index == global_structure_bsp_index)
		{
			flock_place(flock_index);
		}
	}
}

void flocks_dispose_from_old_structure_bsp(void)
{
	flock_iterator iterator;
	flock_datum *flock;
	flock_iterator_new(&iterator);
	while ((flock = flock_iterator_next(&iterator)) != NULL)
	{
		flock_boid_iterator boid_iterator;
		creature_datum *creature;
		flock_boid_iterator_new(iterator.index, &boid_iterator);
		while ((creature = flock_boid_iterator_next(&boid_iterator)) != NULL)
		{
			struct boid_state *boid_state = BOID_STATE_GET(boid_iterator.boid_index, creature);
			if (boid_state != NULL)
			{
				boid_state->flock_index = NONE;
			}
			object_delete(boid_iterator.boid_index);
		}
		datum_delete(flocks_data, iterator.index);
	}
}

static long flock_new(long flock_definition_index)
{
	long flock_index = datum_new(flocks_data);
	if (flock_index != NONE)
	{
		flock_datum *flock = FLOCK_GET(flock_index);
		flock->boid_count = 0;
		flock->first_boid_index = NONE;
		flock->boid_creation_delay_ticks = NONE;
		flock->definition_index = (short)flock_definition_index;
		flock->danger_ticks = 0;
		flock->active = false;
		flock->emitting = true;
	}
	return flock_index;
}

long flock_create_creature(long flock_index)
{
	flock_datum *flock = FLOCK_GET(flock_index);
	struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 392, global_scenario_get())->ai_flocks, flock->definition_index, struct flock_definition);
	object_placement_data placement_data;
	long creature_index = NONE;
	short source_index = NONE;
	flock_source *source = NULL;
	bool ground_based = false;

	if (match_assert_return(THIS_FILE, 399, flock_definition)->creature.index != NONE)
	{
		if (flock_definition->sources.count > 0 && flock->active_sources > 0)
		{
			real weight_total = 0.0f;
			real source_weight_total = 0.0f;
			short num_active_sources = 0;
			real chance;
			for (short index = 0; index < flock_definition->sources.count; index++)
			{
				if (TEST_BIT(flock->active_sources, index))
				{
					flock_source *temp_source = TAG_BLOCK_GET_ELEMENT(&flock_definition->sources, index, flock_source);
					source_weight_total += temp_source->weight;
					num_active_sources++;
				}
			}

			if (source_weight_total > 0.0f)
			{
				chance = _real_random_range(get_random_seed_address(), "flock-source-selection", THIS_FILE, 424, 0.0f, source_weight_total);
				for (short index = 0; index < flock_definition->sources.count; index++)
				{
					if (TEST_BIT(flock->active_sources, index))
					{
						flock_source *temp_source = TAG_BLOCK_GET_ELEMENT(&flock_definition->sources, index, flock_source);
						weight_total += temp_source->weight;
						if (chance <= weight_total)
						{
							source_index = index;
							break;
						}
					}
				}
			}
			else if (num_active_sources > 0)
			{
				short active_source_index = 0;
				short chosen_active_source_index = _random_range(get_random_seed_address(), "boid-choosing-source", THIS_FILE, 443, 0, num_active_sources);
				for (short index = 0; index < flock_definition->sources.count; index++)
				{
					if (TEST_BIT(flock->active_sources, index))
					{
						if (chosen_active_source_index == active_source_index)
						{
							source_index = index;
							break;
						}
						active_source_index++;
					}
				}
			}
		}

		if (source_index != NONE)
		{
			struct creature_definition *creature_definition = (struct creature_definition *)tag_get(CREATURE_DEFINITION_TAG, flock_definition->creature.index);
			source = TAG_BLOCK_GET_ELEMENT(&flock_definition->sources, source_index, flock_source);
			if (creature_definition->creature.physics.flags.test(s_character_physics_definition::_flying_bit))
			{
				ground_based = false;
			}
			else
			{
				ground_based = true;
			}

			object_placement_data_new(&placement_data, flock_definition->creature.index, NONE, NULL);
			placement_data.ai_state_type = _ai_creature_state_flock;
			placement_data.ai_state_size = sizeof(boid_state);

			if (flock_definition->scale_min > 0.0f && flock_definition->scale_max > 0.0f)
			{
				placement_data.scale = _real_random_range(get_random_seed_address(), "flock-boid-random-scale", THIS_FILE, 481, flock_definition->scale_min, flock_definition->scale_max);
			}

			placement_data.position.x = source->position.x + (_real_random_range(get_random_seed_address(), "flock-random-placement-x", THIS_FILE, 488, -source->radius, source->radius));
			placement_data.position.y = source->position.y + (_real_random_range(get_random_seed_address(), "flock-random-placement-y", THIS_FILE, 489, -source->radius, source->radius));
			if (ground_based)
			{
				placement_data.position.z = source->position.z;
			}
			else
			{
				placement_data.position.z = source->position.z + (_real_random_range(get_random_seed_address(), "flock-random-placement-z", THIS_FILE, 491, -source->radius, source->radius));
			}

			{
				real angle = source->angles.yaw;
				placement_data.forward = *global_forward3d;
				rotate_vector_about_axis(&placement_data.forward, global_up3d, sine(angle), cosine(angle));
			}

			creature_index = object_new(&placement_data);
			if (creature_index != NONE)
			{
				creature_datum *creature = creature_get(creature_index);
				struct boid_state *boid_state = BOID_STATE_GET(creature_index, creature);
				if (boid_state != NULL)
				{
					boid_state_initialize(flock_index, boid_state);
					flock_add_creature(flock_index, creature_index);
					if (flock_definition->sinks.count > 0)
					{
						boid_state->sink_index = _random_range(get_random_seed_address(), "boid-choosing-sink", THIS_FILE, 509, 0, (short)flock_definition->sinks.count);
					}
				}
				else
				{
					object_delete(creature_index);
					creature_index = NONE;
				}
			}
		}
	}

	return creature_index;
}

static void boid_state_initialize(long flock_index, boid_state *state)
{
	state->flock_index = NONE;
	state->sink_index = NONE;
	state->erase = false;
	state->moving = false;
	state->danger_ticks = NONE;
	state->danger_object = NONE;
	state->active = true;
	state->inactive_ticks = 0;
	perlin_state_reset(&state->perlin);
}

static bool flock_add_creature(long flock_index, long creature_index)
{
	creature_datum *creature;
	boid_state *boid_state;
	bool result = false;
	flock_datum *flock = FLOCK_GET(flock_index);
	creature = creature_get(creature_index);
	boid_state = BOID_STATE_GET(creature_index, creature);
	if (boid_state != NULL)
	{
		boid_state->next_boid_index = flock->first_boid_index;
		boid_state->flock_index = flock_index;
		flock->first_boid_index = creature_index;
		flock->boid_count++;
		result = true;
	}
	return result;
}

bool flock_remove_creature(long flock_index, long creature_index)
{
	bool result = false;
	flock_datum *flock = FLOCK_GET(flock_index);
	long *current_index = &flock->first_boid_index;
	while (*current_index != NONE)
	{
		creature_datum *creature = creature_get(*current_index);
		struct boid_state *boid_state = BOID_STATE_GET(*current_index, creature);
		match_assert(THIS_FILE, 560, boid_state);
		if (*current_index == creature_index)
		{
			*current_index = boid_state->next_boid_index;
			boid_state->flock_index = NONE;
			flock->boid_count--;
			result = true;
			break;
		}
		current_index = &boid_state->next_boid_index;
	}
	return result;
}

void flock_handle_creature_death(long creature_index, long damage_owner_object_index, short damage_category)
{
	creature_datum *creature = creature_get(creature_index);
	struct boid_state *boid_state = BOID_STATE_GET(creature_index, creature);
	if (boid_state != NULL && boid_state->flock_index != NONE)
	{
		long flock_index = boid_state->flock_index;
		real_point3d position;
		object_get_origin(creature_index, &position);
		if (flock_remove_creature(flock_index, creature_index))
		{
			flock_datum *flock = FLOCK_GET(flock_index);
			if (flock->danger_ticks <= 0)
			{
				flock->danger_ticks = (short)game_seconds_to_ticks_round(k_flock_danger_duration_seconds);
				flock->danger_point = position;
				flock->danger_scale = 1.0f;
			}
		}
	}
}

void flock_handle_creature_delete(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);
	struct boid_state *boid_state = BOID_STATE_GET(creature_index, creature);
	if (boid_state != NULL && boid_state->flock_index != NONE)
	{
		flock_remove_creature(boid_state->flock_index, creature_index);
	}
}

bool flock_place(long flock_definition_index)
{
	bool result = false;
	struct scenario *scenario = global_scenario_get();
	if (flock_definition_index >= 0 && flock_definition_index < scenario->ai_flocks.count)
	{
		struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_flocks, flock_definition_index, struct flock_definition);
		if (flock_definition->creature.index != NONE)
		{
			long flock_index = flock_new(flock_definition_index);
			if (flock_index != NONE)
			{
				if (TEST_BIT(flock_definition->flags, _flock_initially_stopped_bit))
				{
					flock_datum *flock = FLOCK_GET(flock_index);
					flock->emitting = false;
				}
				result = true;
			}
		}
	}
	return result;
}

void flock_delete(long flock_index)
{
	flock_boid_iterator iterator;
	creature_datum *creature;
	flock_boid_iterator_new(flock_index, &iterator);
	while ((creature = flock_boid_iterator_next(&iterator)) != NULL)
	{
		struct boid_state *boid_state = BOID_STATE_GET(iterator.boid_index, creature);
		if (boid_state != NULL)
		{
			boid_state->flock_index = NONE;
		}
		object_delete(iterator.boid_index);
	}
	datum_delete(flocks_data, flock_index);
}

bool flock_update_activation_status(long flock_index)
{
	flock_datum *flock = FLOCK_GET(flock_index);
	struct scenario *scenario = global_scenario_get();
	bool active = false;
	flock_boid_iterator iterator;
	creature_datum *creature;

	flock_boid_iterator_new(flock_index, &iterator);
	while ((creature = flock_boid_iterator_next(&iterator)) != NULL)
	{
		object_header_datum *header = DATUM_GET(object_header_data, iterator.boid_index, object_header_datum);
		bool boid_active;
		boid_state *boid_state = BOID_STATE_GET(iterator.boid_index, creature);
		boid_active = TEST_BIT(header->flags, _object_header_active_bit);
		active |= boid_active;
		if (boid_state != NULL)
		{
			boid_state->active = boid_active;
		}
	}

	if (flock->emitting)
	{
		flock->active_sources = 0;
		if (flock->definition_index >= 0 && flock->definition_index < scenario->ai_flocks.count)
		{
			struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_flocks, flock->definition_index, struct flock_definition);
			unsigned long const *cluster_activation = game_get_cluster_activation();
			for (short source_index = 0; source_index < flock_definition->sources.count; source_index++)
			{
				flock_source *source = TAG_BLOCK_GET_ELEMENT(&flock_definition->sources, source_index, flock_source);
				long cluster_index = ai_scenario_find_cluster_index(global_structure_bsp_get(), &source->position);
				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 652, cluster_activation), cluster_index))
				{
					SET_BIT(flock->active_sources, source_index, true);
					active = true;
				}
			}
		}
	}

	flock->active = active;
	return active;
}

static void flock_update_danger(long flock_index)
{
	flock_datum *flock = FLOCK_GET(flock_index);
	struct scenario *scenario = global_scenario_get();
	if (flock->definition_index >= 0 && flock->definition_index < scenario->ai_flocks.count)
	{
		struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_flocks, flock->definition_index, struct flock_definition);
		short player_count = 0;
		real danger_radius = 3.0f;
		c_data_iterator<player_datum> player_iterator;

		if (flock_definition->danger_radius > 0.0f)
		{
			danger_radius = flock_definition->danger_radius + 0.2f;
		}

		flock->threatening_players = 0;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			if (player->unit_index != NONE)
			{
				real_point3d origin;
				object_get_origin(player->unit_index, &origin);
				if (flock_volume_test_point(flock_index, &origin, danger_radius))
				{
					SET_BIT(flock->threatening_players, player_count, true);
				}
			}
			player_count++;
		}

		if (flock->danger_ticks > 0)
		{
			flock->danger_ticks--;
		}
	}
}

void flock_update(long flock_index)
{
	struct scenario *scenario = global_scenario_get();
	flock_datum *flock = FLOCK_GET(flock_index);
	if (flock->definition_index >= 0 && flock->definition_index < scenario->ai_flocks.count)
	{
		struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_flocks, flock->definition_index, struct flock_definition);
		if (flock_definition->bsp_index == global_structure_bsp_index_get())
		{
			if (flock_update_activation_status(flock_index))
			{
				if (flock->boid_creation_delay_ticks > 0)
				{
					flock->boid_creation_delay_ticks--;
				}
				if (flock->active_sources > 0
					&& flock->boid_count < flock_definition->boid_count_max
					&& flock->boid_creation_delay_ticks <= 0
					&& flock->emitting)
				{
					real production_frequency_max = 1.0f;
					if (flock_definition->production_frequency > 0.0f)
					{
						production_frequency_max = flock_definition->production_frequency;
					}
					if (flock_create_creature(flock_index) != NONE)
					{
						long tick_delay_min = game_seconds_to_ticks_round(1.0f / production_frequency_max);
						flock->boid_creation_delay_ticks = _random_range(get_random_seed_address(), "flock-boid-replenishment", THIS_FILE, 746, (short)tick_delay_min, (short)((tick_delay_min * 3) / 2));
					}
				}
			}

			if (flock->boid_count > 0)
			{
				flock_boid_iterator iterator;
				creature_datum *creature;
				flock_update_danger(flock_index);
				flock_boid_iterator_new(flock_index, &iterator);
				while ((creature = flock_boid_iterator_next(&iterator)) != NULL)
				{
					struct boid_state *boid_state = BOID_STATE_GET(iterator.boid_index, creature);
					if (boid_state != NULL)
					{
						if (boid_state->erase)
						{
							object_delete(iterator.boid_index);
						}
						else if (boid_state->active)
						{
							boid_update(flock_index, iterator.boid_index);
							boid_state->inactive_ticks = 0;
						}
						else
						{
							boid_state->inactive_ticks++;
							if (boid_state->inactive_ticks > game_seconds_to_ticks_round(k_flock_inactive_erase_seconds))
							{
								boid_state->erase = true;
							}
						}
					}
				}
			}
		}
		else
		{
			flock->active = false;
		}
	}
}

void flocks_update(void)
{
	flock_iterator iterator;
	flock_datum *flock;
	flock_iterator_new(&iterator);
	while ((flock = flock_iterator_next(&iterator)) != NULL)
	{
		flock_update(iterator.index);
	}
}

void boundary_force_bounding_volume(
	flock_definition *flock_definition,
	real_point3d *position,
	real *environment_total_ref,
	real_vector3d *normal_ref,
	bool ground_based,
	bool *modified_position)
{
	struct scenario *scenario = global_scenario_get();
	real margin = 1.0f;
	bool hard_boundaries = TEST_BIT(flock_definition->flags, _flock_volume_solid_bit);

	*environment_total_ref = 0.0f;
	*normal_ref = *global_zero_vector3d;
	*modified_position = false;

	if (flock_definition->ecology_margin > 0.0f)
	{
		margin = flock_definition->ecology_margin;
	}

	if (flock_definition->bounding_volume_index >= 0 && flock_definition->bounding_volume_index < scenario->trigger_volumes.count)
	{
		real_matrix4x3 matrix;
		if (scenario_trigger_volume_get_matrix(flock_definition->bounding_volume_index, &matrix))
		{
			real_vector3d *extents = &TAG_BLOCK_GET_ELEMENT(&scenario->trigger_volumes, flock_definition->bounding_volume_index, scenario_trigger_volume)->extents;
			real max_accum = 0.0f;
			real_vector3d position_vector;

			vector_from_points3d(&matrix.position, position, &position_vector);

			for (short d = 0; d < (ground_based ? 2 : 3); d++)
			{
				real dot = dot_product3d(&matrix.basis[d], &position_vector);
				if (dot <= margin)
				{
					real accum = k_max_accumulation * CLAMP(margin - dot, 0.0f, margin) / margin;
					point_from_line3d((real_point3d *)normal_ref, &matrix.basis[d], accum, (real_point3d *)normal_ref);
					if (accum > max_accum)
					{
						max_accum = accum;
					}
					if (hard_boundaries && dot < 0.0f)
					{
						point_from_line3d(position, &matrix.basis[d], -dot, position);
						*modified_position = true;
					}
				}
				if (dot >= extents->n[d] - margin)
				{
					real accum = (1.0f - CLAMP(extents->n[d] - dot, 0.0f, margin) / margin) * k_max_accumulation;
					point_from_line3d((real_point3d *)normal_ref, &matrix.basis[d], -accum, (real_point3d *)normal_ref);
					if (accum > max_accum)
					{
						max_accum = accum;
					}
					if (hard_boundaries && dot > extents->n[d])
					{
						point_from_line3d(position, &matrix.basis[d], extents->n[d] - dot, position);
						*modified_position = true;
					}
				}
			}

			normalize3d(normal_ref);
			*environment_total_ref = max_accum;
		}
	}
}

void accumulate_danger_vector(
	flock_datum *flock,
	flock_definition *flock_definition,
	real_point3d *position,
	real *danger_total_ref,
	real_vector3d *normal_ref,
	bool ground_based,
	real *danger_throttle_scale)
{
	real max_accum = 0.0f;
	real danger_radius = 3.0f;
	c_data_iterator<player_datum> player_iterator;

	*normal_ref = *global_zero_vector3d;
	if (flock_definition->danger_radius > 0.0f)
	{
		danger_radius = flock_definition->danger_radius;
	}

	if (flock->threatening_players > 0)
	{
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			if (player->unit_index != NONE)
			{
				real accum = 0.0f;
				real_point3d origin;
				real_vector3d boid_to_player;
				real distance;

				object_get_origin(player->unit_index, &origin);
				vector_from_points3d(position, &origin, &boid_to_player);
				distance = normalize3d(&boid_to_player);
				if (distance < danger_radius)
				{
					accum = 1.0f;
				}
				else if (distance < (2.0f * danger_radius))
				{
					accum = ((2.0f * danger_radius - distance) / danger_radius);
				}

				if (accum > 0.0f)
				{
					point_from_line3d((real_point3d *)normal_ref, &boid_to_player, -accum, (real_point3d *)normal_ref);
					if (accum > max_accum)
					{
						max_accum = accum;
					}
				}
			}
		}
	}

	if (flock->danger_ticks > 0)
	{
		real accum = 0.0f;
		real_vector3d boid_to_danger;
		real distance;

		vector_from_points3d(position, &flock->danger_point, &boid_to_danger);
		distance = normalize3d(&boid_to_danger);
		danger_radius *= flock->danger_scale;
		if (distance < danger_radius)
		{
			accum = 1.0f;
		}
		else if (distance < (2.0f * danger_radius))
		{
			accum = (2.0f * danger_radius - distance) / danger_radius;
		}

		if (accum > 0.0f)
		{
			accum *= flock->danger_scale;
			point_from_line3d((real_point3d *)normal_ref, &boid_to_danger, -accum, (real_point3d *)normal_ref);
			if (accum > max_accum)
			{
				max_accum = accum;
			}
		}
	}

	if (max_accum > 0.0f)
	{
		normalize3d(normal_ref);
		scale_vector3d(normal_ref, max_accum * flock_definition->danger_scale, normal_ref);
		*danger_total_ref = max_accum;
		*danger_throttle_scale = (flock_definition->max_throttle - flock_definition->ave_throttle) * (max_accum > 1.0f ? 1.0f : max_accum) + flock_definition->ave_throttle;
	}
}

void flocks_handle_weapon_detonation(real_point3d *position)
{
	flock_iterator iterator;
	flock_datum *flock;
	flock_iterator_new(&iterator);
	while ((flock = flock_iterator_next(&iterator)) != NULL)
	{
		if (flock->active)
		{
			struct scenario *scenario = global_scenario_get();
			if (flock->definition_index >= 0 && flock->definition_index < scenario->ai_flocks.count)
			{
				struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_flocks, flock->definition_index, struct flock_definition);
				real radius = 3.0f;
				if (flock_definition->danger_radius > 0.0f)
				{
					radius = flock_definition->danger_radius;
				}
				if (flock_volume_test_point(iterator.index, position, radius + 1.0f))
				{
					flock->danger_ticks = (short)game_seconds_to_ticks_round(k_flock_danger_duration_seconds);
					flock->danger_point = *position;
					flock->danger_scale = 2.0f;
				}
			}
		}
	}
}

bool flock_volume_test_point(long flock_index, real_point3d *position, real radius)
{
	flock_datum *flock = FLOCK_GET(flock_index);
	struct scenario *scenario = global_scenario_get();
	struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1407, scenario)->ai_flocks, flock->definition_index, struct flock_definition);
	bool result = false;
	if (match_assert_return(THIS_FILE, 1410, flock_definition)->bounding_volume_index >= 0 && flock_definition->bounding_volume_index < scenario->trigger_volumes.count)
	{
		real_matrix4x3 matrix;
		if (scenario_trigger_volume_get_matrix(flock_definition->bounding_volume_index, &matrix))
		{
			real_vector3d *extents = &TAG_BLOCK_GET_ELEMENT(&scenario->trigger_volumes, flock_definition->bounding_volume_index, scenario_trigger_volume)->extents;
			real_vector3d position_vector;
			vector_from_points3d(&matrix.position, position, &position_vector);
			result = true;
			for (short d = 0; d < 3; d++)
			{
				real dot = dot_product3d(&matrix.basis[d], &position_vector);
				if (dot < -radius || dot > (real)(extents->n[d] + radius))
				{
					result = false;
					break;
				}
			}
		}
	}
	return result;
}

void flock_iterator_new(flock_iterator *iterator)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(flocks_data);
	}
}

flock_datum *flock_iterator_next(flock_iterator *iterator)
{
	flock_datum *flock = NULL;
	if (ai_globals->ai_initialized_for_map)
	{
		if (iterator->iterator.next())
		{
			flock = iterator->iterator.get_datum();
		}
		iterator->index = iterator->iterator.get_index();
	}
	return flock;
}

void flock_boid_iterator_new(long flock_index, flock_boid_iterator *iterator)
{
	flock_datum *flock = FLOCK_GET(flock_index);
	iterator->boid_index = NONE;
	iterator->next_boid_index = flock->first_boid_index;
}

creature_datum *flock_boid_iterator_next(flock_boid_iterator *iterator)
{
	creature_datum *creature = NULL;
	iterator->boid_index = iterator->next_boid_index;
	if (iterator->next_boid_index != NONE)
	{
		struct boid_state *boid_state = NULL;
		creature = creature_get(iterator->next_boid_index);
		boid_state = BOID_STATE_GET(iterator->next_boid_index, creature);
		if (boid_state != NULL)
		{
			iterator->next_boid_index = boid_state->next_boid_index;
		}
		else
		{
			iterator->next_boid_index = NONE;
		}
	}
	return creature;
}

void perlin_state_reset(s_perlin_state *perlin)
{
	perlin->random_offset_ticks = 0;
	perlin->random_offset_total_ticks = NONE;
	perlin->previous_random_offset = *global_origin3d;
}

void perlin_state_update(s_perlin_state *perlin, real offset_scale, real offset_period_min, real offset_period_max, bool ground_based, real_point3d *offset_ref)
{
	real t;
	real deltax;
	real deltay;
	real deltaz;

	match_assert(THIS_FILE, 1521, offset_ref);

	perlin->random_offset_ticks++;
	if (perlin->random_offset_ticks > perlin->random_offset_total_ticks)
	{
		perlin->previous_random_offset = perlin->random_offset;
		perlin->random_offset.x = _real_random_range(get_random_seed_address(), "flocking-random-offset-x", THIS_FILE, 1530, -offset_scale, offset_scale);
		perlin->random_offset.y = _real_random_range(get_random_seed_address(), "flocking-random-offset-y", THIS_FILE, 1531, -offset_scale, offset_scale);
		if (ground_based)
		{
			perlin->random_offset.z = 0.0f;
		}
		else
		{
			perlin->random_offset.z = _real_random_range(get_random_seed_address(), "flocking-random-offset-z", THIS_FILE, 1533, -offset_scale, offset_scale);
		}
		real offset_period = _real_random_range(get_random_seed_address(), "flocking-random-offset-period", THIS_FILE, 1535, offset_period_min, offset_period_max);
		perlin->random_offset_total_ticks = (short)_tmpl_FLOOR(game_seconds_to_ticks_round(offset_period), 1L);
		perlin->random_offset_ticks = 0;
	}

	if (perlin->random_offset_total_ticks > 0)
	{
		t = (cosine(_pi * ((real)perlin->random_offset_ticks / (real)perlin->random_offset_total_ticks)) * 0.5f) + 0.5f;
	}
	else
	{
		t = 0.0f;
	}

	deltax = perlin->random_offset.x - perlin->previous_random_offset.x;
	deltay = perlin->random_offset.y - perlin->previous_random_offset.y;
	offset_ref->x = perlin->previous_random_offset.x + deltax * (1.0f - t);
	offset_ref->y = perlin->previous_random_offset.y + deltay * (1.0f - t);
	if (ground_based)
	{
		offset_ref->z = 0.0f;
	}
	else
	{
		deltaz = perlin->random_offset.z - perlin->previous_random_offset.z;
		offset_ref->z = perlin->previous_random_offset.z + deltaz * (1.0f - t);
	}
}

short flock_definition_get_by_name(string_id flock_name)
{
	struct scenario *scenario = global_scenario_get();
	short result = NONE;
	for (short flock_index = 0; flock_index < scenario->ai_flocks.count; flock_index++)
	{
		struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_flocks, flock_index, struct flock_definition);
		if (flock_definition->name == flock_name)
		{
			result = flock_index;
			break;
		}
	}
	return result;
}

long flock_get_by_name(string_id flock_name)
{
	long result = NONE;
	flock_iterator iterator;
	flock_datum *flock;
	flock_iterator_new(&iterator);
	while ((flock = flock_iterator_next(&iterator)) != NULL)
	{
		struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1597, global_scenario_get())->ai_flocks, flock->definition_index, struct flock_definition);
		if (flock_definition->name == flock_name)
		{
			result = iterator.index;
			break;
		}
	}
	return result;
}

void debug_render_flocks(void)
{
	flock_iterator iterator;
	flock_datum *flock;
	flock_iterator_new(&iterator);
	while ((flock = flock_iterator_next(&iterator)) != NULL)
	{
		real_point3d mean_position = *global_origin3d;
		{
			short boid_count = 0;
			flock_boid_iterator boid_iterator;
			creature_datum *creature;

			flock_boid_iterator_new(iterator.index, &boid_iterator);
			while ((creature = flock_boid_iterator_next(&boid_iterator)) != NULL)
			{
				struct boid_state *boid_state = BOID_STATE_GET(boid_iterator.boid_index, creature);
				if (boid_state != NULL)
				{
					real_point3d *position = &creature->object.bounding_sphere_center;
					real radius = debug_flock_radius_scale * creature->object.bounding_sphere_radius;
					render_debug_sphere(true, position, radius, global_real_argb_yellow);
					render_debug_vector(true, position, (real_vector3d const *)&boid_state->perlin.random_offset, radius, global_real_argb_red);
					add_vectors3d((real_vector3d const *)position, (real_vector3d const *)&mean_position, (real_vector3d *)&mean_position);
					boid_count++;
				}
			}

			if (boid_count > 0)
			{
				scale_vector3d((real_vector3d const *)&mean_position, 1.0f / (real)boid_count, (real_vector3d *)&mean_position);
				flock_boid_iterator_new(iterator.index, &boid_iterator);
				while ((creature = flock_boid_iterator_next(&boid_iterator)) != NULL)
				{
					struct boid_state *boid_state = BOID_STATE_GET(boid_iterator.boid_index, creature);
					if (boid_state != NULL)
					{
						real_point3d *center = &creature->object.bounding_sphere_center;
						render_debug_line(true, center, &mean_position, global_real_argb_yellow);
					}
				}
			}
		}
	}
}
