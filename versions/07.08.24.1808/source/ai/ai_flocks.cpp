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

#define THIS_FILE "..\\ai\\ai_flocks.cpp"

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

void flock_render(flock_definition const *flock);
static long flock_new(long flock_definition_index);
static void flock_update(long flock_index);
static long flock_create_creature(long flock_index);
static void boid_state_initialize(long flock_index, boid_state *state);
static bool flock_add_creature(long flock_index, long creature_index);
static bool flock_update_activation_status(long flock_index);
static void flock_update_danger(long flock_index);
void boundary_force_bounding_volume(flock_definition *flock_definition, real_point3d *position, real *environment_total_ref, real_vector3d *normal_ref, bool ground_based, bool *modified_position);
void accumulate_danger_vector(flock_datum *flock, flock_definition *flock_definition, real_point3d *position, real *danger_total_ref, real_vector3d *normal_ref, bool ground_based, real *danger_throttle_scale);
static void boid_update(long flock_index, long creature_index);
static bool flock_remove_creature(long flock_index, long creature_index);
static bool flock_volume_test_point(long flock_index, real_point3d *position, real radius);
void flock_iterator_new(flock_iterator *iterator);
flock_datum *flock_iterator_next(flock_iterator *iterator);
void flock_boid_iterator_new(long flock_index, flock_boid_iterator *iterator);
creature_datum *flock_boid_iterator_next(flock_boid_iterator *iterator);

/* ---------- tag definitions */

#ifdef TAG_BUILD

extern tag_block_definition scenario_trigger_volume_block;
extern tag_block_definition scenario_structure_bsp_reference_block;

static bool flock_definition_postprocess(long tag_index, void *element, bool for_editing);

static TAG_REFERENCE_DEFINITION(flock_definition_creature_reference, CREATURE_DEFINITION_TAG);

TAG_BLOCK(flock_source_block, k_max_sources_per_flock, sizeof(struct flock_source), NULL, NULL, NULL)
{
	{ _field_real_vector3d, "position" },
	{ _field_real_euler_angles2d, "starting yaw, pitch:degrees" },
	{ _field_real, "radius" },
	{ _field_real, "weight#probability of producing at this source" },
	FIELD_TERMINATOR
};

TAG_BLOCK(flock_sink_block, k_max_sinks_per_flock, sizeof(struct flock_sink), NULL, NULL, NULL)
{
	{ _field_real_vector3d, "position" },
	{ _field_real, "radius" },
	FIELD_TERMINATOR
};

TAG_FLAGS(flock_definition_flags, k_flock_flags_count)
{
	"hard boundaries on volume",
	"flock initially stopped"
};

GLOBAL_TAG_BLOCK(flock_definition_block, k_max_flock_definitions_per_map, sizeof(struct flock_definition), flock_definition_postprocess, NULL, NULL)
{
	{ _field_short_block_index, "bsp", &scenario_structure_bsp_reference_block },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(32),
	{ _field_short_block_index, "bounding volume", &scenario_trigger_volume_block },
	{ _field_word_flags, "flags", &flock_definition_flags },
	{ _field_real, "ecology margin:wus#distance from ecology boundary that creature begins to be repulsed" },
	FIELD_USELESS_PAD(16),
	{ _field_block, "sources", &flock_source_block },
	{ _field_block, "sinks", &flock_sink_block },
	{ _field_real, "production frequency:boids/sec#How frequently boids are produced at one of the sources (limited by the max boid count)" },
	{ _field_real_bounds, "scale" },
	FIELD_USELESS_PAD(12),
	{ _field_tag_reference, "creature^", &flock_definition_creature_reference, 'sort' },
	{ _field_short_integer_bounds, "boid count" },
	FIELD_USELESS_PAD(24),
	FIELD_EXPLANATION("Flock parameters", 
		"Recommended initial values (for a sentinel-sized unit): \n"
		"\tneighborhood radius= 6.0 \n"
		"\tavoidance radius= 3 \n"
		" forward scale= 0.5 \n"
		" alignment scale= 0.5 \n"
		" avoidance scale= 1.0 \n"
		" leveling force scale= 0.1 \n"
		" perception angle= 120 \n"
		" average throttle= 0.75 \n"
		" maximum throttle= 1.0 \n"
		" position scale= 1.0 \n"
		" position min radius= 3 \n"
		" position max radius = 9"),
	FIELD_EXPLANATION("Let me give you a piece of free advice.", "Flocks with a neighborhood radius of 0 don't FLOCK, per se (in the creature-creature interaction kind of way), but they are much cheaper. The best thing is to have a non-zero radius for small flocks, and a zero radius for large flocks (or for 'flow-flocks', ones with sources and sinks that are intended to create a steady flow of something). Note also that for flocks with a 0 neighborhood radius, the parameters for avoidance, alignment, position and perception angle are ignored entirely."),
	{ _field_real, "neighborhood radius:world units#distance within which one boid is affected by another" },
	{ _field_real, "avoidance radius:world units#distance that a boid tries to maintain from another" },
	{ _field_real, "forward scale:[0..1]#weight given to boid's desire to fly straight ahead" },
	{ _field_real, "alignment scale:[0..1]#weight given to boid's desire to align itself with neighboring boids" },
	{ _field_real, "avoidance scale:[0..1]#weight given to boid's desire to avoid collisions with other boids, when within the avoidance radius" },
	{ _field_real, "leveling force scale:[0..1]#weight given to boids desire to fly level" },
	{ _field_real, "sink scale:[0..1]#weight given to boid's desire to fly towards its sinks" },
	{ _field_angle, "perception angle:degrees#angle-from-forward within which one boid can perceive and react to another" },
	{ _field_real, "average throttle:[0..1]#throttle at which boids will naturally fly" },
	{ _field_real, "maximum throttle:[0..1]#maximum throttle applicable" },
	{ _field_real, "position scale:[0..1]#weight given to boid's desire to be near flock center" },
	{ _field_real, "position min radius:wus#distance to flock center beyond which an attracting force is applied" },
	{ _field_real, "position max radius:wus#distance to flock center at which the maximum attracting force is applied" },
	{ _field_real, "movement weight threshold#The threshold of accumulated weight over which movement occurs" },
	{ _field_real, "danger radius:wus#distance within which boids will avoid a dangerous object (e.g. the player)" },
	{ _field_real, "danger scale#weight given to boid's desire to avoid danger" },
	FIELD_EXPLANATION("Perlin noise parameters", 
		"Recommended initial values: \n"
		"\trandom offset scale= 0.2 \n"
		"\toffset period bounds= 1, 3"),
	{ _field_real, "random offset scale:[0..1]#weight given to boid's random heading offset" },
	{ _field_real_bounds, "random offset period:seconds" },
	FIELD_USELESS_PAD(24),
	FIELD_USELESS_PAD(4),
	{ _field_string_id, "flock name" },
	FIELD_TERMINATOR
};

#endif

/* ---------- globals */

s_data_array *flocks_data;

static real const k_max_accumulation = 3.0f;
static real debug_flock_radius_scale = 1.0f;

/* ---------- code */

#ifdef TAG_BUILD

static bool flock_definition_postprocess(long tag_index, void *element, bool for_editing)
{
	return true;
}

#endif

void flocks_initialize(void)
{
	flocks_data = data_new("flocks", k_maximum_flocks_per_map, sizeof(flock_datum), 0, THIS_FILE, 228, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 229, flocks_data);
}

void flocks_initialize_for_new_map(void)
{
	data_make_valid(flocks_data);
}

void flocks_create_for_new_map(void)
{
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

void flock_render(flock_definition const *flock)
{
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

static long flock_create_creature(long flock_index)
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

static bool flock_remove_creature(long flock_index, long creature_index)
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

static bool flock_update_activation_status(long flock_index)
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

static void flock_update(long flock_index)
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

static void boid_update(long flock_index, long creature_index)
{
	flock_datum *flock = FLOCK_GET(flock_index);
	struct flock_definition *flock_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 981, global_scenario_get())->ai_flocks, flock->definition_index, struct flock_definition);
	creature_datum *creature = creature_get(creature_index);
	bool ground_based = false;
	struct boid_state *boid_state = BOID_STATE_GET(creature_index, creature);

	if (creature->object.parent_object_index == NONE && boid_state != NULL)
	{
		real total_accumulation = 0.0f;
		real_point3d position;
		real_vector3d throttle;
		struct creature_definition *creature_definition;
		s_creature_control_data control_data;
		real_vector3d facing_vector;

		object_get_origin(creature_index, &position);
		throttle = *global_zero_vector3d;
		creature_definition = (struct creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);
		if (match_assert_return(THIS_FILE, 1000, creature_definition)->creature.physics.flags.test(s_character_physics_definition::_flying_bit))
		{
			ground_based = false;
		}
		else
		{
			ground_based = true;
		}

		{
			real throttle_distance = flock_definition->neighborhood_radius / 2.0f;
			short neighbor_count = 0;
			real throttle_total;
			{
				real alignment_total;
				real nearest_distance;
				real_point3d nearest_neighbor_position;
				real danger_throttle_total;
				real_point3d average_position = *global_origin3d;
				real_vector3d alignment_vector = *global_zero_vector3d;
				real_vector3d avoidance_vector = *global_zero_vector3d;
				real avoidance_total;
				flock_boid_iterator neighbor_iterator;
				creature_datum *neighbor;

				nearest_distance = k_real_max;
				alignment_total = 0.0f;
				avoidance_total = 0.0f;
				throttle_total = flock_definition->ave_throttle;
				danger_throttle_total = 0.0f;

				scale_vector3d(&creature->object.forward, flock_definition->forward_scale, &facing_vector);
				throttle.i = 0.0f;
				throttle.j = 0.0f;
				throttle.k = 0.0f;

				if (flock_definition->neighborhood_radius > 0.0f)
				{
					flock_boid_iterator_new(flock_index, &neighbor_iterator);
					while ((neighbor = flock_boid_iterator_next(&neighbor_iterator)) != NULL)
					{
						if (neighbor != creature)
						{
							long neighbor_creature_index = neighbor_iterator.boid_index;
							real_point3d neighbor_position;
							real_vector3d vector_to_neighbor;
							real distance;
							real dot;

							object_get_origin(neighbor_creature_index, &neighbor_position);
							vector_from_points3d(&position, &neighbor_position, &vector_to_neighbor);
							distance = normalize3d(&vector_to_neighbor);
							dot = dot_product3d(&creature->object.forward, &vector_to_neighbor);
							if (dot > cosine(flock_definition->perception_angle))
							{
								if (distance < flock_definition->neighborhood_radius && distance > 0.0f)
								{
									real distance_squared = distance * distance;
									{
										real alignment_scale = flock_definition->alignment_scale / distance_squared;

										point_from_line3d((real_point3d *)&alignment_vector, &neighbor->object.forward, alignment_scale, (real_point3d *)&alignment_vector);
										alignment_total += alignment_scale;
									}

									if (distance_squared < SQR(flock_definition->avoidance_radius))
									{
										real avoidance_scale = (1.0f / distance_squared - 1.0f / SQR(flock_definition->avoidance_radius)) * flock_definition->avoidance_scale;
										point_from_line3d((real_point3d *)&avoidance_vector, &vector_to_neighbor, -avoidance_scale, (real_point3d *)&avoidance_vector);
										avoidance_total += avoidance_scale;
									}

									add_vectors3d((real_vector3d const *)&average_position, (real_vector3d const *)&neighbor_position, (real_vector3d *)&average_position);
									neighbor_count++;
								}
								else if (distance < nearest_distance)
								{
									nearest_distance = distance;
									nearest_neighbor_position = neighbor_position;
								}
							}
						}
					}
				}

				{
					real_vector3d random_offset;
					perlin_state_update(&boid_state->perlin, flock_definition->random_offset_scale, flock_definition->random_offset_period_min, flock_definition->random_offset_period_max, ground_based, (real_point3d *)&random_offset);
					if (ground_based)
					{
						real random_total = normalize3d(&random_offset);
						if (random_total > 0.0f && total_accumulation < k_max_accumulation)
						{
							if (total_accumulation + random_total > k_max_accumulation)
							{
								random_total = k_max_accumulation - total_accumulation;
							}
							normalize3d(&random_offset);
							point_from_line3d((real_point3d *)&facing_vector, &random_offset, random_total, (real_point3d *)&facing_vector);
							total_accumulation += random_total;
						}
					}
					else
					{
						point_from_line3d((real_point3d *)&facing_vector, &random_offset, 1.0f, (real_point3d *)&facing_vector);
					}
				}

				{
					bool modified_position = false;
					real_vector3d environment_vector;
					real environment_total;

					boundary_force_bounding_volume(flock_definition, &position, &environment_total, &environment_vector, ground_based, &modified_position);
					point_from_line3d((real_point3d *)&facing_vector, &environment_vector, environment_total, (real_point3d *)&facing_vector);
					total_accumulation += environment_total;
					if (modified_position)
					{
						object_set_position(creature_index, &position, NULL, NULL, NULL);
					}

					if (environment_total > 0.0f)
					{
						if (dot_product3d((real_vector3d const *)&boid_state->perlin.random_offset, &environment_vector) < 0.0f)
						{
							boid_state->perlin.random_offset = *global_origin3d;
						}
						if (dot_product3d((real_vector3d const *)&boid_state->perlin.previous_random_offset, &environment_vector) < 0.0f)
						{
							boid_state->perlin.previous_random_offset = *global_origin3d;
						}
					}
					else if (!ground_based)
					{
						match_assert(THIS_FILE, 1149, environment_total == 0.0f);
						facing_vector.k += -flock_definition->leveling_force_scale * creature->object.forward.k;
					}
				}

				{
					real danger_total = 0.0f;
					real_vector3d danger_vector;

					accumulate_danger_vector(flock, flock_definition, &position, &danger_total, &danger_vector, ground_based, &danger_throttle_total);
					if (danger_total > 0.0f)
					{
						point_from_line3d((real_point3d *)&facing_vector, &danger_vector, danger_total, (real_point3d *)&facing_vector);
						total_accumulation += danger_total;
						if (dot_product3d((real_vector3d const *)&boid_state->perlin.random_offset, &danger_vector) < 0.0f)
						{
							boid_state->perlin.random_offset = *global_origin3d;
						}
						if (dot_product3d((real_vector3d const *)&boid_state->perlin.previous_random_offset, &danger_vector) < 0.0f)
						{
							boid_state->perlin.previous_random_offset = *global_origin3d;
						}
					}
				}

				if (neighbor_count > 0 && total_accumulation < k_max_accumulation)
				{
					if (total_accumulation + avoidance_total > k_max_accumulation)
					{
						avoidance_total = k_max_accumulation - total_accumulation;
					}
					normalize3d(&avoidance_vector);
					point_from_line3d((real_point3d *)&facing_vector, &avoidance_vector, avoidance_total, (real_point3d *)&facing_vector);
					total_accumulation += avoidance_total;
				}

				if (neighbor_count > 0)
				{
					if (total_accumulation < k_max_accumulation)
					{
						if (total_accumulation + alignment_total > k_max_accumulation)
						{
							alignment_total = k_max_accumulation - total_accumulation;
						}
						normalize3d(&alignment_vector);
						point_from_line3d((real_point3d *)&facing_vector, &alignment_vector, alignment_total, (real_point3d *)&facing_vector);
						total_accumulation += alignment_total;
					}

					if (total_accumulation < k_max_accumulation)
					{
						real position_total = (k_max_accumulation - total_accumulation) * flock_definition->position_scale;
						real_vector3d position_vector;
						real distance;

						scale_vector3d((real_vector3d const *)&average_position, 1.0f / (real)neighbor_count, (real_vector3d *)&average_position);
						vector_from_points3d(&position, &average_position, &position_vector);
						distance = normalize3d(&position_vector);
						if (distance > flock_definition->position_min_radius)
						{
							if (distance < flock_definition->position_max_radius)
							{
								position_total *= (distance - flock_definition->position_min_radius) / (flock_definition->position_max_radius - flock_definition->position_min_radius);
							}
							if (total_accumulation < k_max_accumulation)
							{
								if (total_accumulation + position_total > k_max_accumulation)
								{
									position_total = k_max_accumulation - total_accumulation;
								}
								normalize3d(&position_vector);
								point_from_line3d((real_point3d *)&facing_vector, &position_vector, position_total, (real_point3d *)&facing_vector);
								total_accumulation += position_total;
							}
						}

						if (distance > flock_definition->neighborhood_radius)
						{
							throttle_total = flock_definition->max_throttle;
						}
						else if (distance > throttle_distance)
						{
							throttle_total += (flock_definition->max_throttle - throttle_total) * (distance - throttle_distance) / (flock_definition->neighborhood_radius - throttle_distance);
						}
					}
				}
				else if (nearest_distance < k_real_max)
				{
					real_vector3d position_vector;
					vector_from_points3d(&position, &nearest_neighbor_position, &position_vector);
					normalize3d(&position_vector);
					point_from_line3d((real_point3d *)&facing_vector, &position_vector, (flock_definition->position_scale), (real_point3d *)&facing_vector);
					throttle_total = flock_definition->max_throttle;
				}
				else
				{
					throttle_total = flock_definition->ave_throttle;
				}

				if (boid_state->sink_index >= 0 && boid_state->sink_index < flock_definition->sinks.count)
				{
					flock_sink *sink = TAG_BLOCK_GET_ELEMENT(&flock_definition->sinks, boid_state->sink_index, flock_sink);
					real_vector3d sink_vector;
					real distance;

					vector_from_points3d(&position, &sink->position, &sink_vector);
					distance = normalize3d(&sink_vector);
					if (distance > 0.0f)
					{
						real sink_radius = 1.0f;
						if (sink->radius > 0.0f)
						{
							sink_radius = sink->radius;
						}
						if (distance < sink_radius)
						{
							boid_state->erase = true;
						}
						else
						{
							real sink_scale = flock_definition->sink_scale;
							if (total_accumulation < k_max_accumulation)
							{
								if (total_accumulation + sink_scale > k_max_accumulation)
								{
									sink_scale = k_max_accumulation - total_accumulation;
								}
								normalize3d(&sink_vector);
								point_from_line3d((real_point3d *)&facing_vector, &sink_vector, sink_scale, (real_point3d *)&facing_vector);
								total_accumulation += sink_scale;
							}
						}
					}
				}

				throttle_total = MAX(throttle_total, danger_throttle_total);
				throttle.i = throttle_total;
			}
		}

		if (ground_based)
		{
			throttle.k = 0.0f;
			facing_vector.k = 0.0f;
		}

		{
			bool desire_movement = false;
			if (boid_state->moving)
			{
				desire_movement = total_accumulation >= 0.7f * flock_definition->weight_movement_threshold;
			}
			else
			{
				desire_movement = total_accumulation >= flock_definition->weight_movement_threshold;
			}

			if (desire_movement)
			{
				if (normalize3d(&facing_vector) == 0.0f)
				{
					object_get_orientation(creature_index, &facing_vector, NULL);
				}
				boid_state->moving = true;
			}
			else
			{
				throttle = *global_zero_vector3d;
				object_get_orientation(creature_index, &facing_vector, NULL);
				boid_state->moving = false;
			}
		}

		creature_control_clear(&control_data);
		control_data.throttle = throttle;
		control_data.forward = facing_vector;
		generate_up_vector3d(&facing_vector, &control_data.up);
		match_assert_valid_real_normal3d(THIS_FILE, 1317, &control_data.forward);
		match_assert_valid_real_vector3d_axes2(THIS_FILE, 1318, &control_data.forward, &control_data.up);
		match_assert(THIS_FILE, 1319, (fabs(control_data.throttle.i) <= 1.0f) && (fabs(control_data.throttle.j) <= 1.0f) && (fabs(control_data.throttle.k) <= 1.0f));
		creature_set_actively_controlled(creature_index, true);
		creature_control(creature_index, &control_data);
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

static bool flock_volume_test_point(long flock_index, real_point3d *position, real radius)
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
