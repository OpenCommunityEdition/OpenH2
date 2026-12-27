/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_interpolators.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\scenario\\scenario_interpolators.cpp"

enum
{
	_scenario_interpolator_state_active_bit = 0,
	_scenario_interpolator_state_smooth_bit,
	_scenario_interpolator_state_periodic_bit,
	k_scenario_interpolator_state_flag_count
};

enum
{
	MAXIMUM_INTERPOLATORS_PER_SCENARIO = 16
};

/* ---------- types */

struct s_scenario_interpolator_state
{
	real value_current;
	real value_bounds[2];
	real time_current;
	real time_bounds[2];
	real phase;
	byte flags;
	byte pad[3];
};

struct s_scenario_interpolator_globals
{
	string_id last_interpolator_name_id;
	s_scenario_interpolator_state states[MAXIMUM_INTERPOLATORS_PER_SCENARIO];
};

/* ---------- prototypes */

static real scenario_interpolator_time_fraction_smooth(real time_fraction);
static s_scenario_interpolator_state *scenario_get_interpolator_state(string_id name_id, long *interpolator_index);

/* ---------- globals */

s_scenario_interpolator_globals *scenario_interpolator_globals;

/* ---------- code */

void scenario_interpolators_initialize(void)
{
	scenario_interpolator_globals = (s_scenario_interpolator_globals *)game_state_malloc("scenario interpolator globals", NULL, sizeof(s_scenario_interpolator_globals));

	match_assert(THIS_FILE, 134, scenario_interpolator_globals);
}

void scenario_interpolators_dispose(void)
{
	scenario_interpolator_globals = NULL;
}

void scenario_interpolators_initialize_for_new_map(void)
{
	if (scenario_interpolator_globals != NULL)
	{
		csmemset(scenario_interpolator_globals, 0, sizeof(s_scenario_interpolator_globals));
	}
}

void scenario_interpolators_dispose_from_old_map(void)
{
}

void scenario_interpolators_frame_update(real dt)
{
	if (scenario_interpolator_globals != NULL && global_scenario != NULL && global_scenario->interpolators.count > 0)
	{
		real time = game_time_get_safe_in_seconds();
		long i;

		for (i = 0; i < global_scenario->interpolators.count; i++)
		{
			s_scenario_interpolator_state *state = &scenario_interpolator_globals->states[i];
			s_scenario_interpolator const *interpolator = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 177, global_scenario)->interpolators, i, s_scenario_interpolator);

			if (TEST_BIT(state->flags, _scenario_interpolator_state_active_bit))
			{
				real value = 0.0f;

				if (state->time_bounds[1] > state->time_bounds[0])
				{
					real time_fraction = MAX(0.0f, (time - state->time_bounds[0]) / (state->time_bounds[1] - state->time_bounds[0]));

					if (TEST_BIT(state->flags, _scenario_interpolator_state_smooth_bit))
					{
						time_fraction = scenario_interpolator_time_fraction_smooth(time_fraction);
					}
					else
					{
						time_fraction = CLAMP(time_fraction, 0.0f, 1.0f);
					}

					value = (1.0f - time_fraction) * state->value_bounds[0] + state->value_bounds[1] * time_fraction;
				}

				state->time_current = time;
				state->value_current = value;
			}

			SET_BIT(state->flags, _scenario_interpolator_state_periodic_bit, interpolator->function.get_function_type() == c_function_definition::_function_type_periodic);
		}

		for (i = 0; i < global_scenario->interpolators.count; i++)
		{
			s_scenario_interpolator_state *state = &scenario_interpolator_globals->states[i];
			s_scenario_interpolator const *interpolator = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 211, global_scenario)->interpolators, i, s_scenario_interpolator);

			if (TEST_BIT(state->flags, _scenario_interpolator_state_active_bit) && IN_RANGE(interpolator->runtime_accelerator_interpolator_index, 0, global_scenario->interpolators.count - 1))
			{
				s_scenario_interpolator_state const *accelerator_state = &scenario_interpolator_globals->states[interpolator->runtime_accelerator_interpolator_index];
				s_scenario_interpolator const *accelerator = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 217, global_scenario)->interpolators, interpolator->runtime_accelerator_interpolator_index, s_scenario_interpolator);

				if (accelerator->runtime_accelerator_interpolator_index == NONE && accelerator->runtime_multiplier_interpolator_index == NONE)
				{
					state->phase += dt * accelerator_state->value_current;
				}
			}
		}
	}
}

static real scenario_interpolator_time_fraction_smooth(real time_fraction)
{
	return CLAMP(0.5f - cosine(CLAMP(time_fraction, 0.0f, 1.0f) * k_pi) * 0.5f, 0.0f, 1.0f);
}

real scenario_interpolator_get_current_value(long interpolator_index)
{
	real value = 0.0f;
	s_scenario_interpolator_state const *state = &scenario_interpolator_globals->states[interpolator_index];

	if (state != NULL)
	{
		value = scenario_interpolator_evaluate_at(interpolator_index, state->value_current);
	}

	return value;
}

real scenario_interpolator_evaluate_at(long interpolator_index, real value_in)
{
	real value = 0.0f;
	s_scenario_interpolator_state const *state = &scenario_interpolator_globals->states[interpolator_index];

	if (state != NULL)
	{
		s_scenario_interpolator const *interpolator = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 262, global_scenario)->interpolators, interpolator_index, s_scenario_interpolator);

		value_in += state->phase;

		match_assert(THIS_FILE, 267, interpolator);

		if (IN_RANGE(interpolator->runtime_multiplier_interpolator_index, 0, global_scenario->interpolators.count - 1))
		{
			s_scenario_interpolator const *multiplier = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 270, global_scenario)->interpolators, interpolator->runtime_multiplier_interpolator_index, s_scenario_interpolator);

			if (multiplier->runtime_multiplier_interpolator_index == NONE)
			{
				value = interpolator->function.evaluate(value_in, 0.0f);
				value *= scenario_interpolator_get_current_value(interpolator->runtime_multiplier_interpolator_index);
				value = interpolator->function.map_to_output_range(value);
			}
			else
			{
				value = 0.0f;
			}
		}
		else
		{
			value = interpolator->function.evaluate_and_map_to_output_range(value_in, 0.0f);
		}
	}

	return value;
}

long hs_interpolator_start(string_id name_id, real final_value, real time_to_reach_final_value)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state *state = scenario_get_interpolator_state(name_id, &interpolator_index);

	if (state != NULL)
	{
		real time = game_time_get_safe_in_seconds();

		SET_BIT(state->flags, _scenario_interpolator_state_active_bit, true);
		SET_BIT(state->flags, _scenario_interpolator_state_smooth_bit, false);
		state->value_bounds[0] = state->value_current;
		state->value_bounds[1] = final_value;
		state->time_current = time;
		state->time_bounds[0] = time;
		state->time_bounds[1] = time + time_to_reach_final_value;
		state->phase = 0.0f;
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return interpolator_index;
}

static s_scenario_interpolator_state *scenario_get_interpolator_state(string_id name_id, long *interpolator_index)
{
	s_scenario_interpolator_state *state = NULL;
	long index = NONE;

	if (scenario_interpolator_globals != NULL && global_scenario_get() != NULL && name_id != _string_id_empty_string)
	{
		long i;

		for (i = 0; i < global_scenario->interpolators.count; i++)
		{
			s_scenario_interpolator const *interpolator = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 90, global_scenario_get())->interpolators, i, s_scenario_interpolator);

			if (interpolator->name != _string_id_empty_string && interpolator->name == name_id)
			{
				index = i;
				scenario_interpolator_globals->last_interpolator_name_id = name_id;
				break;
			}
		}
	}

	if (index != NONE)
	{
		if (interpolator_index != NULL)
		{
			*interpolator_index = index;
		}

		match_assert(THIS_FILE, 110, scenario_interpolator_globals);
		match_assert(THIS_FILE, 111, index<NUMBEROF(scenario_interpolator_globals->states));

		state = &scenario_interpolator_globals->states[index];
	}
	else
	{
		if (interpolator_index != NULL)
		{
			*interpolator_index = NONE;
		}
	}

	return state;
}

long hs_interpolator_start_smooth(string_id name_id, real final_value, real time_to_reach_final_value)
{
	long interpolator_index = hs_interpolator_start(name_id, final_value, time_to_reach_final_value);

	if (interpolator_index != NONE)
	{
		s_scenario_interpolator_state *state = scenario_get_interpolator_state(name_id, NULL);

		match_assert(THIS_FILE, 351, state);

		SET_BIT(state->flags, _scenario_interpolator_state_smooth_bit, true);
	}

	return interpolator_index;
}

long hs_interpolator_stop(string_id name_id)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state *state = scenario_get_interpolator_state(name_id, &interpolator_index);

	if (state != NULL)
	{
		SET_BIT(state->flags, _scenario_interpolator_state_active_bit, false);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return interpolator_index;
}

long hs_interpolator_restart(string_id name_id)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state *state = scenario_get_interpolator_state(name_id, &interpolator_index);

	if (state != NULL)
	{
		if (!TEST_BIT(state->flags, _scenario_interpolator_state_active_bit))
		{
			real time = game_time_get_safe_in_seconds();

			state->time_bounds[0] += time - state->time_current;
			state->time_bounds[1] += time - state->time_current;
			state->time_current = time;

			SET_BIT(state->flags, _scenario_interpolator_state_active_bit, true);
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2796).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
			error(_error_silent, "### interpolator \"%s\" is already active", string_id_get_string_const(name_id));
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return interpolator_index;
}

bool hs_interpolator_is_active(string_id name_id)
{
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, NULL);
	bool result = false;

	if (state != NULL)
	{
		result = TEST_BIT(state->flags, _scenario_interpolator_state_active_bit);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	/* not result: scripts always get false */
	return false;
}

bool hs_interpolator_is_finished(string_id name_id)
{
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, NULL);
	bool result = false;

	if (state != NULL)
	{
		result = state->time_current >= state->time_bounds[1];
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	/* not result: scripts always get false */
	return false;
}

long hs_interpolator_set_current_value(string_id name_id, real value)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state *state = scenario_get_interpolator_state(name_id, &interpolator_index);

	if (state != NULL)
	{
		state->value_current = value;
		SET_BIT(state->flags, _scenario_interpolator_state_active_bit, true);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return interpolator_index;
}

real hs_interpolator_get_current_value(string_id name_id, bool use_function)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, &interpolator_index);
	real value = 0.0f;

	if (state != NULL)
	{
		value = state->value_current;

		if (use_function)
		{
			value = scenario_interpolator_get_current_value(interpolator_index);
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return value;
}

real hs_interpolator_get_start_value(string_id name_id, bool use_function)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, &interpolator_index);
	real value = 0.0f;

	if (state != NULL)
	{
		value = state->value_bounds[0];

		if (use_function)
		{
			value = scenario_interpolator_evaluate_at(interpolator_index, value);
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return value;
}

real hs_interpolator_get_final_value(string_id name_id, bool use_function)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, &interpolator_index);
	real value = 0.0f;

	if (state != NULL)
	{
		value = state->value_bounds[1];

		if (use_function)
		{
			value = scenario_interpolator_evaluate_at(interpolator_index, value);
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return value;
}

real hs_interpolator_get_current_phase(string_id name_id)
{
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, NULL);
	real phase = 0.0f;

	if (state != NULL)
	{
		phase = state->phase;
	}

	return phase;
}

real hs_interpolator_get_current_time_fraction(string_id name_id)
{
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, NULL);
	real time_fraction = 0.0f;

	if (state != NULL)
	{
		if (state->time_bounds[1] > state->time_bounds[0])
		{
			time_fraction = MAX(0.0f, (state->time_current - state->time_bounds[0]) / (state->time_bounds[1] - state->time_bounds[0]));

			if (TEST_BIT(state->flags, _scenario_interpolator_state_smooth_bit))
			{
				time_fraction = scenario_interpolator_time_fraction_smooth(time_fraction);
			}
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2797).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
			error(_error_silent, "### interpolator \"%s\" has no time bounds", string_id_get_string_const(name_id));
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return time_fraction;
}

real hs_interpolator_get_start_time(string_id name_id)
{
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, NULL);
	real time = 0.0f;

	if (state != NULL)
	{
		time = state->time_bounds[0];
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return time;
}

real hs_interpolator_get_final_time(string_id name_id)
{
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, NULL);
	real time = 0.0f;

	if (state != NULL)
	{
		time = state->time_bounds[1];
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return time;
}

real hs_interpolator_evaluate_at(string_id name_id, real value_in, bool use_function)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, &interpolator_index);
	real value = 0.0f;

	if (state != NULL)
	{
		value = value_in;

		if (use_function)
		{
			value = scenario_interpolator_evaluate_at(interpolator_index, value);
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return value;
}

real hs_interpolator_evaluate_at_time_fraction(string_id name_id, real time_fraction_in, bool use_function)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, &interpolator_index);
	real value = 0.0f;

	if (state != NULL)
	{
		real time_fraction = time_fraction_in;

		if (TEST_BIT(state->flags, _scenario_interpolator_state_smooth_bit))
		{
			time_fraction = scenario_interpolator_time_fraction_smooth(time_fraction);
		}
		else
		{
			time_fraction = CLAMP(time_fraction, 0.0f, 1.0f);
		}

		value = (1.0f - time_fraction) * state->value_bounds[0] + state->value_bounds[1] * time_fraction;

		if (use_function)
		{
			value = scenario_interpolator_evaluate_at(interpolator_index, value);
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return value;
}

real hs_interpolator_evaluate_at_time(string_id name_id, real time_in, bool use_function)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, &interpolator_index);
	real value = 0.0f;

	if (state != NULL)
	{
		if (state->time_bounds[1] > state->time_bounds[0])
		{
			real time_fraction = FLOOR((time_in - state->time_bounds[0]) / (state->time_bounds[1] - state->time_bounds[0]), 0.0f);

			if (TEST_BIT(state->flags, _scenario_interpolator_state_smooth_bit))
			{
				time_fraction = scenario_interpolator_time_fraction_smooth(time_fraction);
			}
			else
			{
				time_fraction = CLAMP(time_fraction, 0.0f, 1.0f);
			}

			value = (1.0f - time_fraction) * state->value_bounds[0] + state->value_bounds[1] * time_fraction;

			if (use_function)
			{
				value = scenario_interpolator_evaluate_at(interpolator_index, value);
			}
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2797).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
			error(_error_silent, "### interpolator \"%s\" has no time bounds", string_id_get_string_const(name_id));
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return value;
}

real hs_interpolator_evaluate_at_time_delta(string_id name_id, real time_delta, bool use_function)
{
	long interpolator_index = NONE;
	s_scenario_interpolator_state const *state = scenario_get_interpolator_state(name_id, &interpolator_index);
	real value = 0.0f;

	if (state != NULL)
	{
		if (state->time_bounds[1] > state->time_bounds[0])
		{
			real time_current = state->time_current + time_delta;
			real time_fraction = FLOOR((time_current - state->time_bounds[0]) / (state->time_bounds[1] - state->time_bounds[0]), 0.0f);

			if (TEST_BIT(state->flags, _scenario_interpolator_state_smooth_bit))
			{
				time_fraction = scenario_interpolator_time_fraction_smooth(time_fraction);
			}
			else
			{
				time_fraction = CLAMP(time_fraction, 0.0f, 1.0f);
			}

			value = (1.0f - time_fraction) * state->value_bounds[0] + state->value_bounds[1] * time_fraction;

			if (use_function)
			{
				value = scenario_interpolator_evaluate_at(interpolator_index, value);
			}
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2797).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
			error(_error_silent, "### interpolator \"%s\" has no time bounds", string_id_get_string_const(name_id));
#endif
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2795).c_str(), c_string_converter(string_id_get_string_const(name_id)).get_wide());
#else
		error(_error_silent, "### interpolator \"%s\" not found in scenario", string_id_get_string_const(name_id));
#endif
	}

	return value;
}

void hs_interpolator_stop_all(void)
{
	if (scenario_interpolator_globals != NULL && global_scenario != NULL)
	{
		long interpolator_index;

		for (interpolator_index = 0; interpolator_index < global_scenario->interpolators.count; interpolator_index++)
		{
			s_scenario_interpolator_state *state = &scenario_interpolator_globals->states[interpolator_index];

			SET_BIT(state->flags, _scenario_interpolator_state_active_bit, false);
		}
	}
}

void hs_interpolator_restart_all(void)
{
	if (scenario_interpolator_globals != NULL && global_scenario != NULL)
	{
		real time = game_time_get_safe_in_seconds();
		long interpolator_index;

		for (interpolator_index = 0; interpolator_index < global_scenario->interpolators.count; interpolator_index++)
		{
			s_scenario_interpolator_state *state = &scenario_interpolator_globals->states[interpolator_index];

			if (!TEST_BIT(state->flags, _scenario_interpolator_state_active_bit))
			{
				state->time_bounds[0] += time - state->time_current;
				state->time_bounds[1] += time - state->time_current;
				state->time_current = time;

				SET_BIT(state->flags, _scenario_interpolator_state_active_bit, true);
			}
		}
	}
}

void hs_interpolator_flip_last_interpolator(void)
{
	if (scenario_interpolator_globals != NULL && global_scenario != NULL && scenario_interpolator_globals->last_interpolator_name_id != _string_id_empty_string)
	{
		real const k_scenario_interpolator_flip_time = 2.0f;
		string_id name_id = scenario_interpolator_globals->last_interpolator_name_id;
		long interpolator_index = NONE;
		real value = hs_interpolator_get_current_value(name_id, false);

		if (value < 0.5f)
		{
			value = 1.0f;
		}
		else
		{
			value = 0.0f;
		}

		interpolator_index = hs_interpolator_start(name_id, value, k_scenario_interpolator_flip_time);
	}
}
