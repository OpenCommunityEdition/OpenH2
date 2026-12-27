#ifndef __PARTICLE_EVENT_DEFINITIONS_H__
#define __PARTICLE_EVENT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/real_math.h"

/* ---------- classes */

class c_particle_collision_event
{
public:
	void initialize(real_point3d const *position, real_vector3d const *direction, real_vector3d const *normal, c_global_material_type material_type);

	real_point3d const *get_collision_point(void) const
	{
		return &m_collision_point;
	}

	real_vector3d const *get_collision_forward(void) const
	{
		return &m_collision_forward;
	}

	real_vector3d const *get_collision_normal(void) const
	{
		return &m_collision_normal;
	}

	c_global_material_type get_material_type(void) const
	{
		return m_material_type;
	}

private:
	real_point3d m_collision_point;
	real_vector3d m_collision_forward;
	real_vector3d m_collision_normal;
	c_global_material_type m_material_type;
};

#endif // __PARTICLE_EVENT_DEFINITIONS_H__
