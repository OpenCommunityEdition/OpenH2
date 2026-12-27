/* ---------- headers */

#include "physics/havok_tag_shapes.h"
#include "physics/physics_model_shapes.h"

#include "cseries/cseries.h"
#include "physics/character_physics_definitions.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\character_physics_definitions.cpp"

/* ---------- macros */

#define character_physics_definition_get_pill(character_physics_definition, pills_block_index) \
	TAG_BLOCK_GET_ELEMENT(&(character_physics_definition)->pills, pills_block_index, s_physics_model_pill)

/* ---------- public code */

void character_physics_definition_fixup(s_character_physics_definition *character_physics_definition)
{
	for (long dead_physics_index = 0; dead_physics_index < character_physics_definition->dead_spheres.count; dead_physics_index++)
	{
		s_physics_model_sphere *dead_sphere = TAG_BLOCK_GET_ELEMENT(&character_physics_definition->dead_spheres, dead_physics_index, s_physics_model_sphere);

		new (&dead_sphere->sphere_shape) c_sphere_shape(true);
		new (&dead_sphere->transform_shape) c_transform_shape(true, NULL, &dead_sphere->sphere_shape);

		match_assert(THIS_FILE, 373, dead_sphere->sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		match_assert(THIS_FILE, 374, dead_sphere->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
	}

	for (long pills_block_index = 0; pills_block_index < character_physics_definition->pills.count; pills_block_index++)
	{
		new (&character_physics_definition_get_pill(character_physics_definition, pills_block_index)->pill_shape) c_capsule_shape(true);

		match_assert(THIS_FILE, 382, character_physics_definition_get_pill(character_physics_definition, pills_block_index)->pill_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
	}

	for (long spheres_block_index = 0; spheres_block_index < character_physics_definition->spheres.count; spheres_block_index++)
	{
		s_physics_model_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&character_physics_definition->spheres, spheres_block_index, s_physics_model_sphere);

		new (&sphere->sphere_shape) c_sphere_shape(true);
		new (&sphere->transform_shape) c_transform_shape(true, NULL, &sphere->sphere_shape);

		match_assert(THIS_FILE, 393, sphere->sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
		match_assert(THIS_FILE, 394, sphere->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count);
	}
}

hkShape const *character_physics_definition_get_shape(s_character_physics_definition const *character_physics_definition, s_character_physics_definition::e_shape_type type)
{
	hkShape const *shape = NULL;

	if (character_physics_definition->pills.count != 0)
	{
		shape = &character_physics_definition_get_pill(character_physics_definition, type)->pill_shape;
	}
	else
	{
		shape = &TAG_BLOCK_GET_ELEMENT(&character_physics_definition->spheres, type, s_physics_model_sphere)->transform_shape;
	}

	return shape;
}
