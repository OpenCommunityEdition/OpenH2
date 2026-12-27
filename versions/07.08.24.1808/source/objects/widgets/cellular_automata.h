#ifndef __CELLULAR_AUTOMATA_H__
#define __CELLULAR_AUTOMATA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void cellular_automata_initialize(void);
void cellular_automata_dispose(void);
void cellular_automata_initialize_for_new_map(void);
void cellular_automata_dispose_from_old_map(void);
long cellular_automata_new(long definition_index);
void cellular_automata_delete(long cellular_automata_index);
void cellular_automata_submit(long object_index, long widget_index);
void cellular_automata_update(real dt);

#endif // __CELLULAR_AUTOMATA_H__
