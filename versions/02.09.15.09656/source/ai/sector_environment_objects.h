#ifndef __SECTOR_ENVIRONMENT_OBJECTS_H__
#define __SECTOR_ENVIRONMENT_OBJECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "scenario/scenario.h"

/* ---------- prototypes */

void environment_objects_fix_runtime_references(scenario *scenario, short bsp_index);
short environment_object_get_object_ref_index(long runtime_object_index);
long find_runtime_environment_objects(scenario *scenario, long *out_runtime_object_indices, long maximum_object_count);

#endif // __SECTOR_ENVIRONMENT_OBJECTS_H__
