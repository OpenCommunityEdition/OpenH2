#ifndef __SCENARIO_KILL_TRIGGER_VOLUMES_H__
#define __SCENARIO_KILL_TRIGGER_VOLUMES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct s_scenario_kill_trigger_volume
{
	short trigger_volume_index;
};

/* ---------- prototypes */

void scenario_kill_trigger_volumes_initialize(void);
void scenario_kill_trigger_volumes_dispose(void);
void scenario_kill_trigger_volumes_initialize_for_new_map(void);
void scenario_kill_trigger_volumes_dispose_from_old_map(void);
void scenario_kill_trigger_volume_enable(long trigger_volume_index);
void scenario_kill_trigger_volume_disable(long trigger_volume_index);
bool scenario_kill_trigger_volume_test_object(long object_index);

#endif // __SCENARIO_KILL_TRIGGER_VOLUMES_H__
