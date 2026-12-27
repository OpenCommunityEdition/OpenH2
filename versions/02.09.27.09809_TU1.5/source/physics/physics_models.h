#ifndef __PHYSICS_MODELS_H__
#define __PHYSICS_MODELS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

struct s_model_definition;
struct s_physics_model_definition;
union real_argb_color;
class hkShape;
struct real_matrix4x3;

/* ---------- types */

struct s_physics_model_constraint_reference
{
	short constraint_type;
	short constraint_type_index;
};

struct s_physics_model_instance
{
	char get_region_permutation_index(long region_index) const;
	real_matrix4x3 const *get_node_matrix(long node_index) const;

	long object_index;
	long havok_component_index;
	real_matrix4x3 object_matrix;
	long model_definition_index;
	long physics_model_definition_index;
	s_model_definition *model;
	s_physics_model_definition *physics_model;
	char const *region_permutation_indices;
	real_matrix4x3 const *matrices;
};

/* ---------- prototypes */

void physics_model_fixup(long physics_model_definition_index, bool vtables_only);
bool physics_model_instance_new(s_physics_model_instance *instance, long object_index);
void render_debug_physics_model(s_physics_model_instance const *instance, real_argb_color const *color);
void render_debug_physics_shape(hkShape const *shape, real_matrix4x3 const *matrix, real_argb_color const *color);

#endif // __PHYSICS_MODELS_H__
