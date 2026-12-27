#ifndef __PHYSICS_MODEL_DEFINITIONS_H__
#define __PHYSICS_MODEL_DEFINITIONS_H__
#pragma once
#include "physics/havok_component.h"
struct s_physics_model_constraint_reference
{
    short constraint_type;
    short constraint_type_index;
};
struct s_physics_model_definition;
#include "game/materials.h"
void physics_model_fixup(long physics_model_definition_index, bool vtables_only);
string_id physics_model_compute_best_material_rigid_body(long physics_model_index, long rigid_body_index, c_global_material_type *global_material_type);

inline s_physics_model_constraint_reference c_havok_component::get_physics_model_constraint_reference(long constraint_index)
{
	s_physics_model_constraint_reference reference;
	s_constraint &constraint = m_constraints[constraint_index];
	reference.constraint_type = constraint.constraint_type;
	reference.constraint_type_index = constraint.constraint_type_index;
	return reference;
}
#endif
