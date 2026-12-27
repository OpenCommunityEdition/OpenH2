/* ---------- headers */

#include "physics/havok_tag_shapes.h"
#include "physics/physics_model_shapes.h"

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/havok_utilities.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\havok_vehicle_physics_definitions.cpp"

enum
{
	k_maximum_multisphere_shapes_per_phantom_shape = 4
};

enum
{
	_vehicle_phantom_shape_has_aabb_phantom_bit = 0,
	_vehicle_phantom_shape_has_suspension_bit,
	k_vehicle_phantom_shape_flag_count
};

/* ---------- types */

struct s_vehicle_phantom_shape_definition
{
	c_list_shape list_shape;
	long multisphere_count;
	unsigned long flags;
	long pad[2];
	real_rectangle3d aabb_phantom_rectange;
	c_multi_sphere_shape multisphere_shapes[k_maximum_multisphere_shapes_per_phantom_shape];
};

/* ---------- public code */

hkShape const *havok_vehicle_physics_get_phantom_shape(s_havok_vehicle_physics_definition const *physics)
{
	hkShape const *shape = NULL;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		if (phantom_shape_definition->multisphere_count > 0)
		{
			if (phantom_shape_definition->list_shape.getNumChildShapes() > 1)
			{
				shape = &phantom_shape_definition->list_shape;
			}
			else
			{
				match_assert(THIS_FILE, 790, phantom_shape_definition->list_shape.getNumChildShapes()==1);
				shape = &phantom_shape_definition->multisphere_shapes[0];
			}
			match_assert(THIS_FILE, 795, shape!=NULL);
		}
	}

	return shape;
}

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

void havok_vehicle_physics_definition_fixup(s_havok_vehicle_physics_definition *physics)
{
	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition);

		for (long multisphere_index = 0; multisphere_index < phantom_shape_definition->multisphere_count; multisphere_index++)
		{
			new (&phantom_shape_definition->multisphere_shapes[multisphere_index]) c_multi_sphere_shape(true);
		}

		if (phantom_shape_definition->multisphere_count > 0)
		{
			c_list_shape *list_shape = &phantom_shape_definition->list_shape;
			hkListShape::ChildInfo *shapes = list_shape->m_childInfo.getInternalStorage();

			match_assert(THIS_FILE, 855, list_shape->m_childInfo.usesInternalStorage());

			for (long shape_index = 0; shape_index < phantom_shape_definition->multisphere_count; shape_index++)
			{
				shapes[shape_index].m_shape = &phantom_shape_definition->multisphere_shapes[shape_index];
				shapes[shape_index].m_collisionFilterInfo = 0;
				shapes[shape_index].m_shape->setUserData(shape_index + 1);
				match_assert(THIS_FILE, 862, HAVOK_USER_DATA_IS_INDEX(shapes[shape_index].m_shape->getUserData()));
			}

			new (list_shape) c_list_shape(true, NULL, phantom_shape_definition->multisphere_count, shapes);
		}
	}
}

inline c_list_shape::c_list_shape(bool finish, void *user_data, long shape_count, ChildInfo *child_info) :
	hkListShape(finish, user_data, shape_count, child_info)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}
