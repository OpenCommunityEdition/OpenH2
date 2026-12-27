#ifndef __ANTENNA_H__
#define __ANTENNA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_data_array;

/* ---------- prototypes */

void antennas_initialize(void);
void antennas_initialize_for_new_map(void);
void antennas_dispose_from_old_map(void);
void antennas_dispose(void);
long antenna_new(long antenna_definition_index, long object_index);
void antenna_delete(long antenna_index);
void antenna_render(long object_index, long antenna_index);
void antennas_render_transparent(long object_index, long antenna_index);
void antennas_submit_transparent(short collection_type, long antenna_index);
void antennas_render_submit(short collection_type, long antenna_index);
void antennas_update(real dt);

/* ---------- globals */

extern s_data_array *antenna_data;

#endif // __ANTENNA_H__
