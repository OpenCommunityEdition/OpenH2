#ifndef __PHYSICS_MODELS_H__
#define __PHYSICS_MODELS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

class hkShape;
struct s_model_definition;
struct s_physics_model_definition;

/* ---------- types */

struct s_physics_model_instance
{
	char get_region_permutation_index(long region_index) const;
	real_matrix4x3 const *get_node_matrix(long node_index) const;

	long object_index;
	real_matrix4x3 object_matrix;
	s_model_definition *model;
	s_physics_model_definition *physics_model;
	char const *region_permutation_indices;
	real_matrix4x3 const *matrices;
};

/* ---------- prototypes */

bool physics_model_instance_new(s_physics_model_instance *instance, long object_index);
void render_debug_physics_model(s_physics_model_instance const *instance);
void render_debug_physics_shape(hkShape const *shape, real_matrix4x3 const *matrix);

#endif // __PHYSICS_MODELS_H__
