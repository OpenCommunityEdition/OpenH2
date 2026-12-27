/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "scenario/scenario_kill_trigger_volumes.h"
#include "tag_files/tag_groups.h"

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\scenario\\scenario_kill_trigger_volumes.cpp"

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
	match_assert(THIS_FILE, 29, g_scenario_kill_trigger_volumes_state==NULL);

	g_scenario_kill_trigger_volumes_state = (s_scenario_kill_trigger_volumes_state *)game_state_malloc("kill trigger volume state", NULL, sizeof(s_scenario_kill_trigger_volumes_state));
	g_scenario_kill_trigger_volumes_state->map_initialized = false;
}

void scenario_kill_trigger_volumes_dispose(void)
{
	match_assert(THIS_FILE, 41, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 42, !g_scenario_kill_trigger_volumes_state->map_initialized);

	g_scenario_kill_trigger_volumes_state = NULL;
}

void scenario_kill_trigger_volumes_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 52, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 53, !g_scenario_kill_trigger_volumes_state->map_initialized);

	csmemset(g_scenario_kill_trigger_volumes_state->inactive_volumes_bit_vector, 0, sizeof(g_scenario_kill_trigger_volumes_state->inactive_volumes_bit_vector));
	g_scenario_kill_trigger_volumes_state->map_initialized = true;
}

void scenario_kill_trigger_volumes_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 64, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 65, g_scenario_kill_trigger_volumes_state->map_initialized);

	g_scenario_kill_trigger_volumes_state->map_initialized = false;
}

void scenario_kill_trigger_volume_enable(long trigger_volume_index)
{
	match_assert(THIS_FILE, 75, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 76, g_scenario_kill_trigger_volumes_state->map_initialized);

	if (trigger_volume_index != NONE)
	{
		scenario const *scenario = global_scenario_get();
		scenario_trigger_volume const *trigger = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 81, scenario)->trigger_volumes, trigger_volume_index, scenario_trigger_volume const);

		match_assert(THIS_FILE, 82, trigger);

		if (trigger->kill_trigger_volume_index != NONE)
		{
			match_assert(THIS_FILE, 86, IN_RANGE(trigger->kill_trigger_volume_index, 0, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO-1));

			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 88, g_scenario_kill_trigger_volumes_state->inactive_volumes_bit_vector), trigger->kill_trigger_volume_index, false);
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2798).c_str(), c_string_converter(string_id_get_string_const(trigger->name)).get_wide());
#else
			error(_error_silent, "trigger %s is not a kill trigger, you can't enable it", string_id_get_string_const(trigger->name));
#endif
		}
	}
}

void scenario_kill_trigger_volume_disable(long trigger_volume_index)
{
	match_assert(THIS_FILE, 106, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 107, g_scenario_kill_trigger_volumes_state->map_initialized);

	if (trigger_volume_index != NONE)
	{
		scenario const *scenario = global_scenario_get();
		scenario_trigger_volume const *trigger = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 112, scenario)->trigger_volumes, trigger_volume_index, scenario_trigger_volume const);

		match_assert(THIS_FILE, 113, trigger);

		if (trigger->kill_trigger_volume_index != NONE)
		{
			match_assert(THIS_FILE, 117, IN_RANGE(trigger->kill_trigger_volume_index, 0, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO-1));

			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 119, g_scenario_kill_trigger_volumes_state->inactive_volumes_bit_vector), trigger->kill_trigger_volume_index, true);
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2799).c_str(), c_string_converter(string_id_get_string_const(trigger->name)).get_wide());
#else
			error(_error_silent, "trigger %s is not a kill trigger, you can't disable it", string_id_get_string_const(trigger->name));
#endif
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

		match_assert(THIS_FILE, 145, IN_RANGE(kill_trigger_index, 0, MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO-1));

		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 147, g_scenario_kill_trigger_volumes_state->inactive_volumes_bit_vector), kill_trigger_index))
		{
			s_scenario_kill_trigger_volume const *scenario_kill_trigger_volume = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 149, scenario)->kill_trigger_volumes, kill_trigger_index, s_scenario_kill_trigger_volume const);

			if (scenario_kill_trigger_volume->trigger_volume_index != NONE)
			{
				result = scenario_trigger_volume_test_object(scenario_kill_trigger_volume->trigger_volume_index, object_index);
			}
		}
	}

	return result;
}
