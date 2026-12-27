#ifndef __STRUCTURE_RUNTIME_DECALS_H__
#define __STRUCTURE_RUNTIME_DECALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void structure_decals_initialize(void);
void structure_decals_dispose(void);
void structure_decals_initialize_for_new_map(void);
void structure_decals_dispose_from_old_map(void);
void structure_decals_initialize_for_new_structure_bsp(void);
void structure_decals_dispose_from_old_structure_bsp(void);
void structure_decals_change_pvs(unsigned long const *old_cluster_pvs, unsigned long const *new_cluster_pvs, long cluster_count);
void structure_decals_reset(void);

#endif // __STRUCTURE_RUNTIME_DECALS_H__
