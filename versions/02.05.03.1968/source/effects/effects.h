#ifndef __EFFECTS_H__
#define __EFFECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"

/* ---------- forward declarations */

enum string_id;
union real_point3d;
union real_rgb_color;
union real_vector3d;

/* ---------- types */

struct effects_information
{
	short effect_count;
	short location_count;
	short active_effect_count;
};

struct effect_vector_field
{
	void *identifier;
	void (*translational)(real_vector3d *, real_point3d const *, void *);
	void (*angular)(real_vector3d *, real_point3d const *, void *);
};

/* ---------- prototypes */

void effects_initialize(void);
void effects_dispose(void);
void effects_initialize_for_new_map(void);
void effects_dispose_from_old_map(void);
void effects_initialize_for_new_structure_bsp(void);
void effects_dispose_from_old_structure_bsp(void);
long effect_new_unattached_from_markers(long definition_index, long owner_object_index, real_vector3d const *translational_velocity, short marker_count, string_id const *marker_names, real_point3d const *marker_points, real_vector3d const *marker_forwards, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field, bool deterministic);
void effects_update(real dt);
void effects_notify_first_person(long user_index, long object_index, bool first_person);
bool dangerous_effects_near_player(void);
void effect_add_particle_system(long effect_index, long particle_system_index);
real effect_get_scale_a(long effect_index);
real effect_get_scale_b(long effect_index);
void effects_information_get(effects_information *information);
void effect_stop(long effect_index, bool and_delete);
long effect_new_from_object(long definition_index, long owner_object_index, long object_index, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field);
bool effect_delete(long effect_index);
long effect_new_looping(long definition_index, long object_index, short scale_a_function_index, short scale_b_function_index, short change_color_index);
long effect_new_attached_from_markers(long definition_index, long owner_object_index, long object_index, short node_index, short marker_count, string_id const *marker_names, real_point3d const *marker_points, real_vector3d const *marker_forwards, real scale_a, real scale_b, real_rgb_color const *color, effect_vector_field const *impulse_field);

/* ---------- globals */

extern s_data_array *effect_data;
extern s_data_array *effect_location_data;
extern bool effects_corpse_nonviolent;
extern bool debug_effects_nonviolent;

#endif // __EFFECTS_H__
