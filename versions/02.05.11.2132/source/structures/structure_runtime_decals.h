#ifndef __STRUCTURE_RUNTIME_DECALS_H__
#define __STRUCTURE_RUNTIME_DECALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* a yaw and a pitch are in 127ths */
#define DECAL_YAW_SCALE (3.1415927f / 127.f)
#define DECAL_PITCH_SCALE (3.1415927f / 2.f / 127.f)

/* ---------- prototypes */

void structure_decals_initialize(void);
void structure_decals_dispose(void);
void structure_decals_initialize_for_new_map(void);
void structure_decals_dispose_from_old_map(void);
void structure_decals_initialize_for_new_structure_bsp(void);
void structure_decals_dispose_from_old_structure_bsp(void);
void structure_decals_update(unsigned long *old_combined_pvs, unsigned long *new_combined_pvs, short cluster_count);

#endif // __STRUCTURE_RUNTIME_DECALS_H__
