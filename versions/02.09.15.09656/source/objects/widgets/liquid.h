#ifndef __LIQUID_H__
#define __LIQUID_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/widgets/liquid_definitions.h"

/* ---------- forward declarations */

struct s_data_array;

/* ---------- types */

/* What rasterizer_liquid.cpp animates of an arc. */
struct s_liquid_state
{
	unsigned long octave_seeds[k_maximum_octaves_per_liquid_arc];
	real octave_phases[k_maximum_octaves_per_liquid_arc];
	real instance_rotation;
	real time;
};

/* ---------- prototypes */

void liquid_initialize(void);
void liquid_initialize_for_new_map(void);
void liquid_dispose_from_old_map(void);
void liquid_dispose(void);
long liquid_new(long liquid_definition_index, long object_index);
void liquid_delete(long liquid_index);
void liquid_render(long object_index, long liquid_index);
void liquid_render_submit(short collection_type, long liquid_index);
void liquid_render_submit_all(void);
void liquid_update(real dt);
void liquid_update_scale_for_effect(long liquid_definition_index, long object_index, real scale);
s_liquid_state const *liquid_get_arc_state_const(long liquid_index, long arc_index);
long liquid_get_object_index(long liquid_index);

/* ---------- globals */

extern s_data_array *g_liquid_data;

#endif // __LIQUID_H__
