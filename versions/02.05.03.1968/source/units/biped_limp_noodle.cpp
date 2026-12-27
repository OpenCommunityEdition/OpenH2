/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "units/biped_limp_noodle.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\units\\biped_limp_noodle.cpp"

enum
{
	MAXIMUM_LIMP_NOODLE_RELAXATION_ITERATIONS = 20
};

/* ---------- code */

bool biped_limp_noodle_relax_nodes_onto_environment(long biped_index)
{
	bool done_relaxing = true;

	return done_relaxing;
}

int biped_limp_noodle_get_max_relaxation_iterations(long biped_index)
{
	return MAXIMUM_LIMP_NOODLE_RELAXATION_ITERATIONS;
}

void validate_real_vector3d_axes3(real_vector3d *forward, real_vector3d *left, real_vector3d *up)
{
	match_assert(THIS_FILE, 554, forward); match_assert(THIS_FILE, 554, left); match_assert(THIS_FILE, 554, up);

	if (normalize3d(forward) == 0.f)
	{
		*forward = *global_forward3d;
	}

	if (normalize3d(up) == 0.f)
	{
		*up = *global_up3d;
	}

	cross_product3d(up, forward, left);
	if (normalize3d(left) == 0.f)
	{
		*left = *global_left3d;
	}

	cross_product3d(forward, left, up);
	if (normalize3d(up) == 0.f)
	{
		*up = *global_up3d;
	}

	cross_product3d(up, forward, left);
	if (normalize3d(left) == 0.f)
	{
		*left = *global_left3d;
	}
}
