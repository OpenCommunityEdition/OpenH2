#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\gravemind.cpp"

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

/* ---------- globals */

s_gravemind *g_gravemind;

/* ---------- code */

void gravemind_initialize(void)
{
	g_gravemind = (s_gravemind *)game_state_malloc("grave mind", NULL, sizeof(s_gravemind));
	match_assert(THIS_FILE, 36, g_gravemind);
}




void gravemind_handle_group_dialogue(bool retreat)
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
			_real_random_range(get_random_seed_address(), "scream-delay-gravemind", THIS_FILE, 307, 0.2f, 1.5f));
		g_gravemind->scream_actors[i] = screamers[i];
	}
}
