#ifndef __BIPED_LIMP_NOODLE_H__
#define __BIPED_LIMP_NOODLE_H__
#pragma once

/* ---------- forward declarations */

union real_vector3d;

/* ---------- prototypes/BIPED_LIMP_NOODLE.CPP */

bool biped_limp_noodle_relax_nodes_onto_environment(long biped_index);
int biped_limp_noodle_get_max_relaxation_iterations(long biped_index);
void validate_real_vector3d_axes3(real_vector3d *forward, real_vector3d *left, real_vector3d *up);

#endif // __BIPED_LIMP_NOODLE_H__
