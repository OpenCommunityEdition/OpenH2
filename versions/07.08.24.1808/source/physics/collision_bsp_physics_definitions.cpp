/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_bsp_physics_definitions.h"
#include "physics/havok.h"
#include "physics/havok_math.h"
#include "physics/havok_memory.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/tag_groups.h"

#include <hkbase/hkBase.h>
#include <hkcollide2/hkCollide2.h>
#include <hkcollide2/algorithms/mopp/code/hkMoppCode.h>
#include <hkcollide2/shape/collection/hkShapeCollection.h>
#include <hkcollide2/shape/convexwelder/hkConvexWelderShape.h>
#include <hkcollide2/shape/mopp/hkMoppBvTreeShape.h>
#ifdef TAG_BUILD
#include <hkcollide2/shape/mopp/hkMoppFitToleranceRequirements.h>
#include <hkcollide2/shape/mopp/hkMoppUtility.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\physics\\collision_bsp_physics_definitions.cpp"

enum
{
	k_mopp_code_post_shape_construction_additional_references = 1
};

#ifdef TAG_BUILD

/* ---------- definitions */

static TAG_DATA_DEFINITION(mopp_codes_data, 0, 4, k_maximum_mopp_codes_size, mopp_code_data_byte_swap, NULL);

GLOBAL_TAG_BLOCK_ALIGNED(collision_bsp_physics_block, (1024), sizeof(s_collision_bsp_physics_definition), 4, NULL, NULL, NULL)
{
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_PAD(4),
	FIELD_SKIP(32),
	FIELD_PAD(16),
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_PAD(4),
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_PAD(8),
	{ _field_data, "mopp code data*", &mopp_codes_data },
	{ _field_pad, NULL, (void *)8, 'algn' },
	FIELD_TERMINATOR
};

#endif

/* ---------- public code */

#ifdef TAG_BUILD

inline c_mopp_bv_tree_shape::c_mopp_bv_tree_shape(hkShapeCollection const *shape_collection, hkMoppCode const *mopp_code) :
	hkMoppBvTreeShape(shape_collection, mopp_code)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

void collision_bsp_physics_build(s_collision_bsp_physics_definition *definition, collision_bsp const *bsp, long model_definition_index)
{
	if (bsp->surfaces.count > 0)
	{
		hkMoppFitToleranceRequirements requirements;
		requirements.setAbsoluteFitToleranceOfTriangles(0.0625f);

		new(&definition->collision_geometry_shape) c_collision_geometry_shape(bsp, model_definition_index);

		long mopp_code_offset;

		{
			havok_prepare_fpu_for_update();

			bool allocator_was_initialized = havok_memory_allocator_is_initialized();
			bool update_memory_was_initialized = is_havok_update_memory_initialized();
			e_memory_allocator_type active_allocator = allocator_was_initialized ? havok_get_active_memory_allocator() : _memory_allocator_type_none;

			if (update_memory_was_initialized)
			{
				havok_memory_update_dispose();
			}
			allocator_was_initialized ? havok_set_active_memory_allocator(_memory_allocator_type_system) : havok_memory_temporary_initialize_system_allocator();

			hkMoppCode *mopp_code = hkMoppUtility::buildCode(&definition->collision_geometry_shape, requirements);
			tag_data_resize(&definition->mopp_code_data, 0);
			mopp_code_offset = mopp_code_data_add_mopp_code(&definition->mopp_code_data, mopp_code);

			match_vassert(THIS_FILE, 117, mopp_code_offset!=NONE, "looks like we ran out of memory adding a mopp code for a collision model");
			match_assert(THIS_FILE, 120, mopp_code->getReferenceCount()==1);
			mopp_code->removeReference();
			mopp_code = NULL;

			allocator_was_initialized ? havok_set_active_memory_allocator(active_allocator) : havok_memory_temporary_dispose_system_allocator();
			if (update_memory_was_initialized)
			{
				havok_memory_update_initialize();
			}
			havok_restore_fpu_from_update();
		}

		hkMoppCode *mopp_code = mopp_code_data_get_mopp_code(&definition->mopp_code_data, mopp_code_offset);
		match_assert(THIS_FILE, 131, mopp_code->getReferenceCount()==1);

		new(&definition->mopp_bv_tree_shape) c_mopp_bv_tree_shape(&definition->collision_geometry_shape, mopp_code);
		new(&definition->convex_welder_shape) c_convex_welder_shape(true, &definition->mopp_bv_tree_shape);

		match_assert(THIS_FILE, 136, mopp_code->getReferenceCount()==1+k_mopp_code_post_shape_construction_additional_references);
	}
}

#endif

void collision_bsp_physics_fixup(s_collision_bsp_physics_definition *collision_bsp_physics_definition, collision_bsp const *bsp)
{
	if (bsp->surfaces.count > 0)
	{
		match_assert(THIS_FILE, 150, collision_bsp_physics_definition);
		hkMoppCode *mopp_code = mopp_code_data_get_mopp_code(&collision_bsp_physics_definition->mopp_code_data, 0);
		new(&collision_bsp_physics_definition->collision_geometry_shape) c_collision_geometry_shape(true, bsp);
		new(&collision_bsp_physics_definition->mopp_bv_tree_shape) c_mopp_bv_tree_shape(true, NULL, &collision_bsp_physics_definition->collision_geometry_shape, mopp_code);
		new(&collision_bsp_physics_definition->convex_welder_shape) c_convex_welder_shape(true, &collision_bsp_physics_definition->mopp_bv_tree_shape);

		match_assert(THIS_FILE, 158, mopp_code->getReferenceCount()==1+k_mopp_code_post_shape_construction_additional_references);
	}
}

inline c_convex_welder_shape::c_convex_welder_shape(bool finish, hkBvTreeShape const *bv_tree_shape) :
	hkConvexWelderShape(bv_tree_shape)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}
