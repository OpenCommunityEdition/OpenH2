#ifndef __RENDER_OBJECTS_H__
#define __RENDER_OBJECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/first_person_weapons.h"
#include "memory/data.h"
#include "models/render_model_definitions.h"
#include "render/render.h"
#include "render/shader_extern_info.h"

/* ---------- forward declarations */

struct real_matrix4x3;
struct shader_extern_info;
union real_point3d;
struct render_lighting;
struct light_definition;

/* ---------- constants */

enum
{
	k_maximum_cached_object_render_states = 256,
	k_number_of_player_windows = 4
};

/* ---------- types */

/* An element of cached_object_render_states. */
struct object_render_state
{
	short identifier;
	bool lighting_valid;                         /* the radiosity has been sampled */
	bool distant_lights_valid;                   /* render_info.lighting has been built from it */
	long object_index;
	long refresh_frame_index;
	long render_frame_index;
	real_point3d refresh_sample_position;
	render_radiosity radiosity;
	render_radiosity desired_radiosity;
	shader_extern_info render_info;
	char last_level_of_detail_rendered[k_number_of_player_windows];
	char last_rendered_permutation_indices[k_number_of_player_windows][MAXIMUM_REGIONS_PER_MODEL];
};

struct s_render_object_globals
{
	long first_person_camera_object_index;
	long first_person_model_count;
	render_first_person_model first_person_models[MAXIMUM_NUMBER_OF_FIRST_PERSON_MODELS];
	light_definition const *lightmap_shadow_light_definition; /* only ever written */
	byte unknown343C[0x8]; /* 0x343C */
};

/* ---------- prototypes */

void render_objects_initialize(void);
void render_objects_initialize_for_new_map(void);
void render_objects_dispose_from_old_map(void);
void render_objects_dispose(void);
void render_objects_prepare_for_window(void);
short render_object_get_render_model_count(long object_index, bool first_person);
bool render_object_first_person_globals_valid(void);
char *render_object_get_render_state_last_permutations(long object_index);
char *render_object_get_render_state_last_level_of_detail(long object_index);
bool render_object_get_render_state_last_sample_position(long object_index, real_point3d *position);
void render_object_adjust_skinning_for_sky(long object_index, long skinning_matrix_count, real_matrix4x3 const *object_skinning_matrices, real_matrix4x3 *out_object_skinning_matrices);
void render_object_get_render_model_from_index(long object_index, bool first_person, short render_model_index_index, long *flags, long *render_model_object_index, long *render_model_index, real_matrix4x3 const **object_node_matrices, long *object_node_matrix_count);
void render_objects_cache_first_person_models(void);
bool render_object_should_be_lit(long object_index, light_definition const *light, long light_index, long light_object_index, bool *is_first_person_object);
bool render_object_should_cast_shadow(long object_index, light_definition const *light, long light_index, long light_object_index);
bool render_object_should_cast_lightmap_shadows(long object_index, real *out_lightmap_shadow_alpha, bool *out_is_creature);
void render_debug_objects(void);
render_lighting *object_update_cached_render_lighting(long object_index, real level_of_detail_pixels);
render_lighting const *object_get_cached_render_lighting(long object_index);
void render_object_invalidate_render_state(long object_index);
void render_model_compute_region_section_indices(long object_index, long render_model_index, byte level_of_detail, byte *region_section_indices, unsigned long region_section_indices_count);
bool render_model_load(long render_model_index, byte *region_section_indices);
long render_model_allocate_and_fill_skinning_matrices(long render_model_index, byte *region_section_indices, byte level_of_detail, real_matrix4x3 const *node_matrices, long *skinning_matrix_count, long extra_memory_to_allocate_in_bytes);
void render_objects_reset_render_state(long game_state_proc_flags);
bool render_object_is_first_person(long object_index);
void render_object_update_change_colors(long object_index, bool force_update);
bool render_object_should_be_visible(long object_index, bool *is_first_person_object);
shader_extern_info *render_object_get_render_state_info(long object_index);
long object_get_cached_render_state(long object_index);

/* ---------- globals */

extern s_render_object_globals render_object_globals;
extern bool render_debug_fake_lightprobes;
extern bool render_debug_object_lighting;
extern bool render_debug_object_lighting_refresh;
extern bool debug_objects;
extern s_data_array *cached_object_render_states;
extern bool debug_inactive_objects;

#endif // __RENDER_OBJECTS_H__
