#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "tag_files/tag_groups.h"
#include "havok_shape_layout.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_vehicle_physics_definitions.cpp"

enum
{
	_vehicle_phantom_shape_has_aabb_phantom_bit = 0,
	_vehicle_phantom_shape_has_suspension_bit,
	k_vehicle_phantom_shape_flag_count
};

struct s_vehicle_phantom_shape_definition
{
	byte list_shape[0x68];
	long multisphere_count;
	unsigned long flags;
	long pad[2];
	real_rectangle3d aabb_phantom_rectange;
	byte multisphere_shapes[0x310 - 0x90];
};
static_assert(sizeof(s_vehicle_phantom_shape_definition) == 0x310);

bool havok_vehicle_physics_get_phantom_aabb(s_havok_vehicle_physics_definition const *physics, real_rectangle3d *aabb)
{
	bool result = false;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		if (TEST_BIT(phantom_shape_definition->flags, _vehicle_phantom_shape_has_aabb_phantom_bit))
		{
			*aabb = phantom_shape_definition->aabb_phantom_rectange;
			result = true;
		}
	}

	return result;
}

bool havok_vehicle_physics_has_suspension(s_havok_vehicle_physics_definition const *physics)
{
	bool has_suspension = false;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		has_suspension = TEST_BIT(phantom_shape_definition->flags, _vehicle_phantom_shape_has_suspension_bit);
	}

	return has_suspension;
}

hkShape const *havok_vehicle_physics_get_phantom_shape(s_havok_vehicle_physics_definition const *physics)
{
	hkShape const *shape = NULL;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		if (phantom_shape_definition->multisphere_count > 0)
		{
			hkShapeCollection const *list_shape = reinterpret_cast<hkShapeCollection const *>(phantom_shape_definition->list_shape);
			if (list_shape->getNumChildShapes() > 1)
			{
				shape = list_shape;
			}
			else
			{
				match_vassert(THIS_FILE, 781, list_shape->getNumChildShapes() == 1, "phantom_shape_definition->list_shape.getNumChildShapes()==1");
				shape = reinterpret_cast<hkShape const *>(phantom_shape_definition->multisphere_shapes);
			}
			match_assert(THIS_FILE, 786, shape!=NULL);
		}
	}

	return shape;
}
