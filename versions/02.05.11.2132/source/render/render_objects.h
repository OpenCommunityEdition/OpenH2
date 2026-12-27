#ifndef __RENDER_OBJECTS_H__
#define __RENDER_OBJECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/data.h"

/* ---------- forward declarations */

struct light_definition;
struct render_lighting;
struct s_render_submission_parameters;
struct s_rendered_model_storage;

/* ---------- prototypes */

void render_objects_initialize(void);
void render_objects_initialize_for_new_map(void);
void render_objects_dispose_from_old_map(void);
void render_objects_dispose(void);
void render_objects_prepare_for_window(void);
void render_objects_rendered_model_storage_reset(void);
void render_build_submission_parameters_for_object(long object_index, unsigned long flags, s_render_submission_parameters *parameters);
void render_build_submission_parameters_for_first_person_model(long first_person_model_index, unsigned long flags, s_render_submission_parameters *parameters);
s_rendered_model_storage *render_get_rendered_model_storage_from_object(long object_index);
s_rendered_model_storage *render_get_rendered_model_storage_from_first_person_model(long first_person_model_index);
bool render_object_should_be_visible(long object_index, bool *is_first_person_object);
bool render_object_should_be_lit(long object_index, light_definition const *light_definition, long parent_object_index, long ultimate_parent_object_index, bool *is_first_person_object);
bool render_object_should_cast_shadow(long object_index, light_definition const *light_definition, long parent_object_index, long ultimate_parent_object_index);
void render_objects_submit_visible_objects(long depth_range);
void render_objects_submit_lit_objects(light_definition const *light_definition, long parent_object_index, long ultimate_parent_object_index);
void render_debug_objects(void);
render_lighting *object_get_cached_render_lighting(long object_index, real level_of_detail_pixels);

/* ---------- globals */

extern bool debug_objects;
extern bool debug_inactive_objects;
extern s_data_array *cached_object_render_states;

#endif // __RENDER_OBJECTS_H__
