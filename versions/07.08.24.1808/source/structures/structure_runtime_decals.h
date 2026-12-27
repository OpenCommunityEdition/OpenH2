#ifndef __STRUCTURE_RUNTIME_DECALS_H__
#define __STRUCTURE_RUNTIME_DECALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

#define DECAL_YAW_SCALE (3.1415927f / 127.f)
#define DECAL_PITCH_SCALE (3.1415927f / 2.f / 127.f)

/* ---------- structures */

#ifdef TAG_BUILD
struct scenario_decal
{
	short palette_index;                          /* scenario_decal_palette_entry */
	char yaw;
	char pitch;
	real_point3d position;
};

/* ---------- globals */

struct tag_block_definition;

extern tag_block_definition scenario_decals_block;
#endif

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
