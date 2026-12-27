/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/gravemind.h"
#include "ai/props.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_dialogue.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\gravemind.cpp"

enum
{
	k_maximum_gravemind_ticks = 5000,
	k_gravemind_death_threshold = 3,
	k_gravemind_scream_slot_count = 3
};

static real const k_gravemind_death_reset_time = 10.0f;

/* ---------- types */

struct s_gravemind
{
	short state;
	short state_ticks;
	short time_since_retreating_target;
	short actor_count;
	short death_count;
	long last_death_time;
	bool retreating_target_visible;
	short scream_delays[k_gravemind_scream_slot_count];
	long scream_actors[k_gravemind_scream_slot_count];
};

/* ---------- prototypes */

static void gravemind_handle_group_dialogue(bool retreat);

/* ---------- globals */

s_gravemind *g_gravemind;

/* ---------- code */

void gravemind_initialize(void)
{
	g_gravemind = (s_gravemind *)game_state_malloc("grave mind", NULL, sizeof(s_gravemind));
	match_assert(THIS_FILE, 36, g_gravemind);
}

void gravemind_initialize_for_new_map(void)
{
	g_gravemind->state = _gravemind_state_normal;
	g_gravemind->state_ticks = 0;
	g_gravemind->death_count = 0;
	g_gravemind->actor_count = 0;
	g_gravemind->last_death_time = NONE;
	for (short i = 0; i < k_gravemind_scream_slot_count; i++)
	{
		g_gravemind->scream_delays[i] = 0;
		g_gravemind->scream_actors[i] = NONE;
	}
}

void gravemind_update(void)
{
	long game_time = game_time_get();
	s_game_globals *game_globals = scenario_get_game_globals();
	if (game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *ai_globals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		if (ai_globals->gravemind.count > 0)
		{
			s_ai_globals_gravemind_definition *gravemind_properties = TAG_BLOCK_GET_ELEMENT(&ai_globals->gravemind, 0, s_ai_globals_gravemind_definition);
			short i;
			actor_datum *actor;

			g_gravemind->state_ticks++;
			if (g_gravemind->state_ticks > k_maximum_gravemind_ticks)
			{
				g_gravemind->state_ticks = k_maximum_gravemind_ticks;
			}

			if (g_gravemind->last_death_time != NONE &&
				game_time - g_gravemind->last_death_time > game_seconds_to_ticks_round(k_gravemind_death_reset_time))
			{
				g_gravemind->last_death_time = NONE;
				g_gravemind->death_count = 0;
			}

			for (i = 0; i < k_gravemind_scream_slot_count; i++)
			{
				if (g_gravemind->scream_delays[i] > 0)
				{
					g_gravemind->scream_delays[i]--;
					if (g_gravemind->scream_delays[i] == 0)
					{
						actor = actor_get(g_gravemind->scream_actors[i]);
						if (actor->meta.unit_index != NONE)
						{
							if (g_gravemind->state == _gravemind_state_normal)
							{
								unit_scream(actor->meta.unit_index, _vocalization_roar_berserk, NONE, _dialogue_priority_scripted, NULL);
							}
							else
							{
								unit_scream(actor->meta.unit_index, _vocalization_postcombat, NONE, _dialogue_priority_scripted, NULL);
							}
						}
					}
				}
			}

			short next_state = NONE;
			switch (g_gravemind->state)
			{
			case _gravemind_state_normal:
				if (g_gravemind->death_count >= k_gravemind_death_threshold)
				{
					next_state = _gravemind_state_retreating;
					gravemind_handle_group_dialogue(false);
				}
				break;
			case _gravemind_state_retreating:
				if (g_gravemind->state_ticks > game_seconds_to_ticks_round(gravemind_properties->max_retreat_time) ||
					g_gravemind->time_since_retreating_target > game_seconds_to_ticks_round(gravemind_properties->ideal_retreat_time) ||
					(g_gravemind->retreating_target_visible &&
					 g_gravemind->time_since_retreating_target > game_seconds_to_ticks_round(gravemind_properties->min_retreat_time)))
				{
					next_state = _gravemind_state_normal;
					gravemind_handle_group_dialogue(true);
				}
				break;
			}

			if (next_state != NONE)
			{
				g_gravemind->state = next_state;
				g_gravemind->state_ticks = 0;
				g_gravemind->death_count = 0;
				g_gravemind->time_since_retreating_target = 0;
			}

			if (g_gravemind->retreating_target_visible)
			{
				g_gravemind->time_since_retreating_target = 0;
			}
			else
			{
				g_gravemind->time_since_retreating_target++;
				if (g_gravemind->time_since_retreating_target > k_maximum_gravemind_ticks)
				{
					g_gravemind->time_since_retreating_target = k_maximum_gravemind_ticks;
				}
			}
			g_gravemind->retreating_target_visible = false;
		}
	}
}

void gravemind_register_actor(long actor_index)
{
	g_gravemind->actor_count++;
}

void gravemind_handle_death(long actor_index, bool killed_by_enemy)
{
	g_gravemind->actor_count--;
	if (killed_by_enemy)
	{
		g_gravemind->death_count++;
		g_gravemind->last_death_time = game_time_get();
	}
	for (short i = 0; i < k_gravemind_scream_slot_count; i++)
	{
		if (g_gravemind->scream_actors[i] == actor_index)
		{
			g_gravemind->scream_actors[i] = NONE;
			g_gravemind->scream_delays[i] = 0;
		}
	}
}

void gravemind_handle_retreating_visible_target(long actor_index)
{
	g_gravemind->retreating_target_visible = true;
}

static void gravemind_handle_group_dialogue(bool retreat)
{
	real max_range = 25.0f;
	real min_score = 0.0f;
	short num_candidates = 0;
	long screamers[k_gravemind_scream_slot_count];
	real scores[k_gravemind_scream_slot_count];

	for (short i = 0; i < k_gravemind_scream_slot_count; i++)
	{
		screamers[i] = NONE;
		scores[i] = 0.0f;
	}

	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor_uses_gravemind(iterator.index) && actor->meta.unit_index != NONE)
		{
			real score = 0.0f;
			if (actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *prop = PROP_REF_GET(actor->target.target_prop_index);
				if (prop->distance < max_range)
				{
					if (retreat && (prop->status < _prop_status_acknowledged || prop->status > _prop_status_becoming_orphaned))
					{
						score += 24.0f;
					}
					score += max_range - prop->distance;
				}
			}

			if (score > min_score)
			{
				short slot;
				if (num_candidates < k_gravemind_scream_slot_count)
				{
					slot = num_candidates;
				}
				else
				{
					slot = NONE;
					for (short i = 0; i < k_gravemind_scream_slot_count; i++)
					{
						if (scores[i] == min_score)
						{
							slot = i;
							break;
						}
					}
				}

				if (slot != NONE)
				{
					screamers[slot] = iterator.index;
					scores[slot] = score;
					if (num_candidates < k_gravemind_scream_slot_count)
					{
						num_candidates++;
					}
					if (num_candidates < k_gravemind_scream_slot_count)
					{
					}
					else
					{
						min_score = k_real_max;
						for (short i = 0; i < k_gravemind_scream_slot_count; i++)
						{
							if (scores[i] < min_score)
							{
								min_score = score;		/* not scores[i] */
							}
						}
					}
				}
			}
		}
	}

	for (short i = 0; i < k_gravemind_scream_slot_count; i++)
	{
		g_gravemind->scream_delays[i] = 0;
		g_gravemind->scream_actors[i] = NONE;
	}
	for (short i = 0; i < num_candidates; i++)
	{
		g_gravemind->scream_delays[i] = (short)game_seconds_to_ticks_round(
			_real_random_range(get_random_seed_address(), "scream-delay-gravemind", THIS_FILE, 305, 0.2f, 1.5f));
		g_gravemind->scream_actors[i] = screamers[i];
	}
}

short gravemind_get_state(void)
{
	return g_gravemind->state;
}
