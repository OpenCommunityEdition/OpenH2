#ifndef __COLONIES_H__
#define __COLONIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point3d;

/* ---------- prototypes */

void colonies_initialize(void);
void colonies_dispose(void);
void colonies_initialize_for_new_map(void);
void colonies_dispose_from_old_map(void);
void colonies_initialize_for_new_structure_bsp(void);
void colonies_dispose_from_old_structure_bsp(void);
void colonies_update(real delta_time);
void colonies_render(long window_index);
long colony_new(long definition_index, real_point3d const *origin, real scale);
void colony_delete(long colony_index);

/* ---------- globals */

extern bool colonies_enable;
extern bool debug_colonies;
extern bool debug_colonies_cells;
extern bool debug_colonies_spores;
extern bool debug_colonies_spread;
extern bool debug_colonies_change;
extern bool debug_colonies_spore_pods;
extern long debug_colonies_spore_desires;
extern real colonies_time_scale;

#endif // __COLONIES_H__
