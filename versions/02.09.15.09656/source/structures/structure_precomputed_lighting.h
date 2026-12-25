#ifndef __STRUCTURE_PRECOMPUTED_LIGHTING_H__
#define __STRUCTURE_PRECOMPUTED_LIGHTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void precomputed_lighting_initialize(void);
void precomputed_lighting_dispose(void);
void precomputed_lighting_initialize_for_new_map(void);
void precomputed_lighting_dispose_from_old_map(void);
void precomputed_lighting_initialize_for_new_structure_bsp(void);
void precomputed_lighting_dispose_from_old_structure_bsp(void);

#endif // __STRUCTURE_PRECOMPUTED_LIGHTING_H__
