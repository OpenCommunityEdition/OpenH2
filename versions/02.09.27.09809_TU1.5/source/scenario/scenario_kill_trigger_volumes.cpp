/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "scenario/scenario_kill_trigger_volumes.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\scenario\\scenario_kill_trigger_volumes.cpp"

/* ---------- types */

struct s_scenario_kill_trigger_volumes_state
{
	long inactive_volumes_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO)];
	bool map_initialized;
};

/* ---------- globals */

static s_scenario_kill_trigger_volumes_state *g_scenario_kill_trigger_volumes_state;

/* ---------- public code */

void scenario_kill_trigger_volumes_initialize(void)
{
	match_assert(THIS_FILE, 26, g_scenario_kill_trigger_volumes_state==NULL);

	g_scenario_kill_trigger_volumes_state = (s_scenario_kill_trigger_volumes_state *)game_state_malloc("kill trigger volume state", NULL, sizeof(s_scenario_kill_trigger_volumes_state));
	g_scenario_kill_trigger_volumes_state->map_initialized = false;
}

void scenario_kill_trigger_volumes_dispose(void)
{
	match_assert(THIS_FILE, 37, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 38, !g_scenario_kill_trigger_volumes_state->map_initialized);

	g_scenario_kill_trigger_volumes_state = NULL;
}

void scenario_kill_trigger_volumes_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 48, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 49, !g_scenario_kill_trigger_volumes_state->map_initialized);

	csmemset(g_scenario_kill_trigger_volumes_state->inactive_volumes_bit_vector, 0, sizeof(g_scenario_kill_trigger_volumes_state->inactive_volumes_bit_vector));
	g_scenario_kill_trigger_volumes_state->map_initialized = true;
}

void scenario_kill_trigger_volumes_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 60, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 61, g_scenario_kill_trigger_volumes_state->map_initialized);

	g_scenario_kill_trigger_volumes_state->map_initialized = false;
}

void scenario_kill_trigger_volume_enable(long trigger_volume_index)
{
	match_assert(THIS_FILE, 71, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 72, g_scenario_kill_trigger_volumes_state->map_initialized);

	if (trigger_volume_index != NONE)
	{
		scenario const *scenario = global_scenario_get();
		scenario_trigger_volume const *trigger = TAG_BLOCK_GET_ELEMENT(&scenario->trigger_volumes, trigger_volume_index, scenario_trigger_volume const);

		if (trigger->kill_trigger_volume_index != NONE)
		{
			match_assert(THIS_FILE, 81, IN_RANGE(trigger->kill_trigger_volume_index, 0, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO-1));

			BIT_VECTOR_SET_FLAG(g_scenario_kill_trigger_volumes_state->inactive_volumes_bit_vector, trigger->kill_trigger_volume_index, false);
		}
		else
		{
			error(_error_silent, "trigger %s is not a kill trigger, you can't enable it", string_id_get_string_const(trigger->name));
		}
	}
}

void scenario_kill_trigger_volume_disable(long trigger_volume_index)
{
	match_assert(THIS_FILE, 97, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 98, g_scenario_kill_trigger_volumes_state->map_initialized);

	if (trigger_volume_index != NONE)
	{
		scenario const *scenario = global_scenario_get();
		scenario_trigger_volume const *trigger = TAG_BLOCK_GET_ELEMENT(&scenario->trigger_volumes, trigger_volume_index, scenario_trigger_volume const);

		if (trigger->kill_trigger_volume_index != NONE)
		{
			match_assert(THIS_FILE, 107, IN_RANGE(trigger->kill_trigger_volume_index, 0, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO-1));

			BIT_VECTOR_SET_FLAG(g_scenario_kill_trigger_volumes_state->inactive_volumes_bit_vector, trigger->kill_trigger_volume_index, true);
		}
		else
		{
			error(_error_silent, "trigger %s is not a kill trigger, you can't disable it", string_id_get_string_const(trigger->name));
		}
	}
}

bool scenario_kill_trigger_volume_test_object(long object_index)
{
	scenario const *scenario = global_scenario_get();
	bool result = false;

	if (scenario->kill_trigger_volumes.count > 0)
	{
		long key = object_index & UNSIGNED_SHORT_MAX;
		long kill_trigger_index = (game_time_get() + key) % scenario->kill_trigger_volumes.count;

		match_assert(THIS_FILE, 131, IN_RANGE(kill_trigger_index, 0, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO-1));

		if (!BIT_VECTOR_TEST_FLAG(g_scenario_kill_trigger_volumes_state->inactive_volumes_bit_vector, kill_trigger_index))
		{
			s_scenario_kill_trigger_volume const *scenario_kill_trigger_volume = TAG_BLOCK_GET_ELEMENT(&scenario->kill_trigger_volumes, kill_trigger_index, s_scenario_kill_trigger_volume const);

			if (scenario_kill_trigger_volume->trigger_volume_index != NONE)
			{
				result = scenario_trigger_volume_test_object(scenario_kill_trigger_volume->trigger_volume_index, object_index);
			}
		}
	}

	return result;
}
