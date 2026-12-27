/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "physics/havok.h"
#include "physics/physics_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define SPHERE_MOMENT_SCALE 0.4

/* ---------- prototypes */

static bool physics_postprocess(long tag_index, bool for_editing);
static void physics_delete(tag_block *block, long element_index);

/* ---------- definitions */

TAG_BLOCK(inertial_matrix_block, MAXIMUM_PHYSICS_INERTIAL_MATRICES, sizeof(real_matrix3x3), NULL, NULL, NULL)
{
	{ _field_real_vector3d, "yy+zz    -xy     -zx" },
	{ _field_real_vector3d, " -xy    zz+xx    -yz" },
	{ _field_real_vector3d, " -zx     -yz    xx+yy" },
	FIELD_TERMINATOR
};

TAG_FLAGS(powered_mass_point_flags, NUMBER_OF_POWERED_MASS_POINT_DEFINITION_FLAGS)
{
	"ground friction",
	"water friction",
	"air friction",
	"water lift",
	"air lift",
	"thrust",
	"antigrav"
};

TAG_BLOCK(powered_mass_point_block, MAXIMUM_POWERED_MASS_POINTS_PER_PHYSICS, sizeof(powered_mass_point_definition), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &powered_mass_point_flags },
	{ _field_real, "antigrav strength" },
	{ _field_real, "antigrav offset" },
	{ _field_real, "antigrav height" },
	{ _field_real, "antigrav damp fraction" },
	{ _field_real, "antigrav normal k1" },
	{ _field_real, "antigrav normal k0" },
	FIELD_PAD(17 * sizeof(real)),
	FIELD_TERMINATOR
};

TAG_FLAGS(mass_point_flags, NUMBER_OF_MASS_POINT_DEFINITION_FLAGS)
{
	"metallic"
};

TAG_ENUM(mass_point_friction_type_enum, NUMBER_OF_FRICTION_TYPES)
{
	"point",
	"forward",
	"left",
	"up"
};

TAG_BLOCK(mass_point_block, MAXIMUM_MASS_POINTS_PER_PHYSICS, sizeof(mass_point_definition), NULL, NULL, NULL)
{
	{ _field_string, "name^*" },
	{ _field_short_block_index, "powered mass point", &powered_mass_point_block },
	{ _field_short_integer, "model node*" },
	{ _field_long_flags, "flags", &mass_point_flags },
	{ _field_real, "relative mass" },
	{ _field_real, "mass*" },
	{ _field_real, "relative density" },
	{ _field_real, "density*" },
	{ _field_real_point3d, "position" },
	{ _field_real_vector3d, "forward" },
	{ _field_real_vector3d, "up" },
	{ _field_enum, "friction type", &mass_point_friction_type_enum },
	FIELD_PAD(sizeof(short)),
	{ _field_real, "friction parallel scale" },
	{ _field_real, "friction perpendicular scale" },
	{ _field_real, "radius" },
	FIELD_PAD(5 * sizeof(real)),
	FIELD_TERMINATOR
};

TAG_GROUP_FULL(physics, PHYSICS_DEFINITION_TAG, 4, sizeof(physics_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, physics_postprocess, NULL, NULL, physics_delete, NULL)
{
	{ _field_real, "radius#positive uses old inferior physics, negative uses new improved physics" },
	{ _field_real_fraction, "moment scale" },
	{ _field_real, "mass" },
	{ _field_real_point3d, "center of mass*" },
	{ _field_real, "density" },
	{ _field_real, "gravity scale" },
	{ _field_real, "ground friction" },
	{ _field_real, "ground depth" },
	{ _field_real_fraction, "ground damp fraction" },
	{ _field_real, "ground normal k1" },
	{ _field_real, "ground normal k0" },
	FIELD_PAD(sizeof(real)),
	{ _field_real, "water friction" },
	{ _field_real, "water depth" },
	{ _field_real, "water density" },
	FIELD_PAD(sizeof(real)),
	{ _field_real_fraction, "air friction" },
	FIELD_PAD(sizeof(real)),
	{ _field_real, "xx moment" },
	{ _field_real, "yy moment" },
	{ _field_real, "zz moment" },
	{ _field_block, "inertial matrix and inverse*", &inertial_matrix_block },
	{ _field_block, "powered mass points", &powered_mass_point_block },
	{ _field_block, "mass points", &mass_point_block },
	FIELD_TERMINATOR
};

/* ---------- code */

static bool physics_postprocess(long tag_index, bool for_editing)
{
	physics_definition *physics = physics_definition_get(tag_index);

	physics->center_of_mass.x = 0.0f;
	physics->center_of_mass.y = 0.0f;
	physics->center_of_mass.z = 0.0f;
	physics->xx_moment = 0.0f;
	physics->yy_moment = 0.0f;
	physics->zz_moment = 0.0f;

	if (!tag_block_resize(&physics->inertial_matrix, MAXIMUM_PHYSICS_INERTIAL_MATRICES))
	{
		error(_error_silent, "### ERROR couldn't add inertial matrix and inverse to physics");
	}
	else
	{
		csmemset(physics->inertial_matrix.address, 0, MAXIMUM_PHYSICS_INERTIAL_MATRICES * sizeof(real_matrix3x3));
	}

	if (physics->mass_points.count > 0)
	{
		double total_relative_mass = 0.0;
		double total_relative_volume = 0.0;
		double x_sum = 0.0;
		double y_sum = 0.0;
		double z_sum = 0.0;
		short mass_point_index;

		for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
		{
			mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, mass_point_definition);

			mass_point->mass = 0.0f;
			mass_point->density = 0.0f;
			total_relative_mass += mass_point->relative_mass;
			if (mass_point->relative_density != 0.0f)
			{
				total_relative_volume += mass_point->relative_mass / mass_point->relative_density;
			}
		}

		for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
		{
			mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, mass_point_definition);

			if (total_relative_mass != 0.0)
			{
				double one_over_total_relative_mass = 1.0 / total_relative_mass;

				mass_point->mass = mass_point->relative_mass * physics->mass * one_over_total_relative_mass;
				mass_point->density = mass_point->relative_density * physics->density * one_over_total_relative_mass * total_relative_volume;
			}

			x_sum += mass_point->position.x * mass_point->mass;
			y_sum += mass_point->position.y * mass_point->mass;
			z_sum += mass_point->position.z * mass_point->mass;
		}

		if (physics->mass != 0.0f)
		{
			double one_over_mass = 1.0 / physics->mass;

			physics->center_of_mass.x = x_sum * one_over_mass;
			physics->center_of_mass.y = y_sum * one_over_mass;
			physics->center_of_mass.z = z_sum * one_over_mass;
		}

		for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
		{
			mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, mass_point_definition);
			double mass = mass_point->mass * physics->moment;
			double x = mass_point->position.x - physics->center_of_mass.x;
			double y = mass_point->position.y - physics->center_of_mass.y;
			double z = mass_point->position.z - physics->center_of_mass.z;
			double xx = x * x;
			double yy = y * y;
			double zz = z * z;

			physics->xx_moment += (yy + zz) * mass;
			physics->yy_moment += (zz + xx) * mass;
			physics->zz_moment += (xx + yy) * mass;

			if (!(physics->radius > 0.0f))
			{
				double sphere_moment = mass_point->radius * mass_point->radius * mass * SPHERE_MOMENT_SCALE;

				physics->xx_moment += sphere_moment;
				physics->yy_moment += sphere_moment;
				physics->zz_moment += sphere_moment;
			}
		}

		if (physics->inertial_matrix.count == MAXIMUM_PHYSICS_INERTIAL_MATRICES)
		{
			real_matrix3x3 *matrix = TAG_BLOCK_GET_ELEMENT(&physics->inertial_matrix, _physics_inertial_matrix, real_matrix3x3);
			real_matrix3x3 *inverse = TAG_BLOCK_GET_ELEMENT(&physics->inertial_matrix, _physics_inertial_matrix_inverse, real_matrix3x3);

			for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
			{
				mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, mass_point_definition);
				double mass = mass_point->mass * physics->moment;
				double sphere_moment = mass_point->radius * mass_point->radius * mass * SPHERE_MOMENT_SCALE;
				double x = mass_point->position.x - physics->center_of_mass.x;
				double y = mass_point->position.y - physics->center_of_mass.y;
				double z = mass_point->position.z - physics->center_of_mass.z;
				double xy = -x * y * mass;
				double yz = -y * z * mass;
				double zx = -z * x * mass;

				matrix->n[0][0] += ((y * y + z * z) * mass + sphere_moment);
				matrix->n[0][1] += xy;
				matrix->n[0][2] += zx;
				matrix->n[1][0] += xy;
				matrix->n[1][1] += ((z * z + x * x) * mass + sphere_moment);
				matrix->n[1][2] += yz;
				matrix->n[2][0] += zx;
				matrix->n[2][1] += yz;
				matrix->n[2][2] += ((x * x + y * y) * mass + sphere_moment);
			}

			matrix3x3_inverse(matrix, matrix3x3_determinant(matrix), inverse);
		}
	}

	if (!for_editing)
	{
		havok_physics_definition_new(physics);
	}

	return true;
}

static void physics_delete(tag_block *block, long element_index)
{
	havok_physics_definition_delete(TAG_BLOCK_GET_ELEMENT(block, element_index, physics_definition));
}
