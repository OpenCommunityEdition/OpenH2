/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/user_interface_objectives.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\user_interface_objectives.cpp"

enum
{
	k_maximum_number_of_objectives = 5
};

/* ---------- types */

struct s_current_objective_state
{
	e_objective_state state;
};

/* ---------- globals */

s_current_objective_state *g_objectives;

/* ---------- public code */

void user_interface_objectives_initialize(void)
{
	g_objectives = (s_current_objective_state *)game_state_malloc(
		"pause screen objectives",
		NULL,
		k_maximum_number_of_objectives * sizeof(s_current_objective_state));
	match_assert(THIS_FILE, 34, g_objectives);
}

void user_interface_objectives_initialize_for_new_map(void)
{
	user_interface_objectives_clear();
}

void user_interface_objectives_dispose_from_old_map(void)
{
}

void user_interface_objectives_dispose(void)
{
}

void user_interface_objectives_clear(void)
{
	csmemset(g_objectives, 0, k_maximum_number_of_objectives * sizeof(s_current_objective_state));
}

void user_interface_objectives_show_up_to(long objective_index)
{
	if (PIN(objective_index, 0, k_maximum_number_of_objectives - 1) == objective_index)
	{
		for (long i = 0; i <= objective_index; i++)
		{
			if (g_objectives[i].state == _objective_state_hidden)
			{
				g_objectives[i].state = _objective_state_shown;
			}
		}
	}
	else
	{
		error(_error_log, "user_interface_objectives_show_up_to(): index out of range.");
	}
}

void user_interface_objectives_finish_up_to(long objective_index)
{
	if (PIN(objective_index, 0, k_maximum_number_of_objectives - 1) == objective_index)
	{
		for (long i = 0; i <= objective_index; i++)
		{
			g_objectives[i].state = _objective_state_completed;
		}
	}
	else
	{
		error(_error_log, "user_interface_objectives_finish_up_to(): index out of range.");
	}
}

e_objective_state user_interface_objectives_get_state(long objective_index)
{
	e_objective_state state = _objective_state_hidden;

	if (PIN(objective_index, 0, k_maximum_number_of_objectives - 1) == objective_index)
	{
		state = g_objectives[objective_index].state;
	}
	else
	{
		error(_error_log, "user_interface_objectives_get_state(): index out of range.");
	}

	return state;
}
