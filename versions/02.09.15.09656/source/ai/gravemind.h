#ifndef __GRAVEMIND_H__
#define __GRAVEMIND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_gravemind_state
{
	_gravemind_state_normal = 0,
	_gravemind_state_retreating,
	k_gravemind_state_count
};

/* ---------- prototypes */

short gravemind_get_state(void);
void gravemind_handle_retreating_visible_target(long actor_index);
void gravemind_register_actor(long actor_index);
void gravemind_handle_death(long actor_index, bool killed_by_enemy);
void gravemind_update(void);
void gravemind_initialize(void);
void gravemind_initialize_for_new_map(void);

#endif // __GRAVEMIND_H__
