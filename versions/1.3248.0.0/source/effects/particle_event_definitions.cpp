#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/particle_event_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle_event_definitions.cpp"

/* ---------- public code */

void c_particle_collision_event::initialize(real_point3d const *position, real_vector3d const *direction, real_vector3d const *normal, c_global_material_type material_type)
{
	match_assert(THIS_FILE, 210, position != NULL);
	match_assert(THIS_FILE, 211, direction != NULL);
	match_assert(THIS_FILE, 212, normal != NULL);

	real_vector3d forward = *direction;

	normalize3d_with_default(&forward, global_down3d);

	m_material_type = material_type;
	m_collision_point = *position;
	m_collision_forward = forward;
	m_collision_normal = *normal;
}
