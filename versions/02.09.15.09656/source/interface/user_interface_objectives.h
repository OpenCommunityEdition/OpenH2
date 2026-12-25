#ifndef __USER_INTERFACE_OBJECTIVES_H__
#define __USER_INTERFACE_OBJECTIVES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_objective_state
{
	_objective_state_hidden = 0,
	_objective_state_shown,
	_objective_state_completed,
	k_number_of_objective_states
};

/* ---------- prototypes */

void user_interface_objectives_clear(void);
void user_interface_objectives_show_up_to(long objective_index);
void user_interface_objectives_finish_up_to(long objective_index);
void user_interface_objectives_initialize(void);
void user_interface_objectives_initialize_for_new_map(void);
void user_interface_objectives_dispose_from_old_map(void);
void user_interface_objectives_dispose(void);
e_objective_state user_interface_objectives_get_state(long objective_index);

#endif // __USER_INTERFACE_OBJECTIVES_H__
