#ifndef __COLLISION_MODELS_H__
#define __COLLISION_MODELS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "models/render_model_definitions.h"
#include "physics/collision_bsp.h"

/* ---------- forward declarations */

struct collision_feature_list;
struct collision_model_definition;
struct s_model_definition;

/* ---------- types */

struct collision_model_instance
{
	long object_index;
	s_model_definition const *model;
	collision_model_definition const *collision_model;
	char const *region_permutation_indices;
	real_matrix4x3 const *matrices;
};

struct collision_model_bsp_iterator
{
	collision_model_definition const *collision_model;
	char collision_region_permutation_indices[MAXIMUM_REGIONS_PER_MODEL];
	unsigned long bsp_reference;
	collision_bsp const *bsp;
};

struct collision_model_test_vector_result
{
	unsigned long bsp_reference;
	short node_index;
	short region_index;
	collision_bsp_test_vector_result bsp_result;
};

struct collision_model_test_pill_result
{
	unsigned long bsp_reference;
	short node_index;
	short region_index;
	collision_bsp_test_pill_result bsp_result;
};

/* ---------- prototypes */

bool collision_model_instance_new(collision_model_instance *instance, long object_index);
collision_bsp const *collision_model_get_bsp(collision_model_instance const *instance, unsigned long bsp_reference);
long collision_model_get_bsp_node_index(collision_model_instance const *instance, unsigned long bsp_reference);
void collision_model_bsp_iterator_new(collision_model_bsp_iterator *iterator, s_model_definition const *model, collision_model_definition const *collision_model, char const *region_permutation_indices);
bool collision_model_bsp_iterator_next(collision_model_bsp_iterator *iterator);
void collision_model_plane_from_designator(collision_model_instance const *instance, unsigned long bsp_reference, long plane_designator, real_plane3d *plane);
bool collision_model_test_point(collision_model_instance const *instance, real_point3d const *point);
bool collision_model_test_sphere(collision_model_instance const *instance, real_point3d const *center, real radius);
bool collision_model_test_vector(collision_model_instance const *instance, unsigned long flags, real_point3d const *point, real_vector3d const *vector, collision_model_test_vector_result *result);
bool collision_model_test_pill(collision_model_instance const *instance, real_point3d const *point, real_vector3d const *vector, real radius, collision_model_test_pill_result *result);
bool collision_model_get_features_in_sphere(collision_model_instance const *instance, real_point3d const *center, real radius, real height, real width, collision_feature_list *features);
void render_debug_collision_model(collision_model_instance const *instance);

#endif // __COLLISION_MODELS_H__
