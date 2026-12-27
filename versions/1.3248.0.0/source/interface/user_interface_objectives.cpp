#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/user_interface_objectives.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_objectives.cpp"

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
