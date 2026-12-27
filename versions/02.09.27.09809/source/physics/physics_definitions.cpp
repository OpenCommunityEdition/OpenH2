/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/physics_definitions.h"
#include "tag_files/tag_groups.h"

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
	"antigrav",
	"gets damage from region"
};

TAG_BLOCK(powered_mass_point_block, MAXIMUM_POWERED_MASS_POINTS_PER_PHYSICS, sizeof(struct powered_mass_point_definition), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &powered_mass_point_flags },
	{ _field_real, "antigrav strength" },
	{ _field_real, "antigrav offset" },
	{ _field_real, "antigrav height" },
	{ _field_real, "antigrav damp fraction" },
	{ _field_real, "antigrav normal k1" },
	{ _field_real, "antigrav normal k0" },
	{ _field_string_id, "damage source region name" },
	FIELD_PAD(16 * sizeof(real)),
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

TAG_BLOCK(mass_point_block, MAXIMUM_MASS_POINTS_PER_PHYSICS, sizeof(struct mass_point_definition), NULL, NULL, NULL)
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

TAG_GROUP(physics, PHYSICS_DEFINITION_TAG, 4, sizeof(struct physics_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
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
