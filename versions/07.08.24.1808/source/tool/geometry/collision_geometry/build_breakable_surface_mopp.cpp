/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_memory_interface.h" /* before any header of the SDK */
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "physics/breakable_surface_keys.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok.h"
#include "physics/havok_math.h"
#include "physics/havok_memory.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/collision_geometry/build_breakable_surface_mopp.h"

#include <hkbase/hkBase.h>
#include <hkmath2/hkMath.h>
#include <hkmath2/basetypes/hkAabb.h>
#include <hkcollide2/algorithms/mopp/code/hkMoppCode.h>
#include <hkcollide2/algorithms/util/hkAabbUtil.h>
#include <hkcollide2/shape/mopp/hkMoppFitToleranceRequirements.h>
#include <hkcollide2/shape/mopp/hkMoppUtility.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\collision_geometry\\build_breakable_surface_mopp.cpp"

/* ---------- classes */

/* The collision surfaces of one breakable surface. */
class c_breakable_surface_shape :
	public hkShapeCollection
{
public:
	c_breakable_surface_shape(long structure_bsp_index, long key_index) :
		hkShapeCollection(),
		m_structure_bsp_index(structure_bsp_index),
		m_key_index(key_index)
	{
	}

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

	long get_key_index() const
	{
		return m_key_index;
	}

	void build_collision_surface_shapes();

	hkArray<c_collision_surface_shape> m_collision_surface_shapes;
	hkArray<long> m_surface_indexes;
	long m_structure_bsp_index;
	long m_key_index;                             /* structure_physics.breakable_surface_key_table */
	hkVector4 m_center;
	hkVector4 m_half_extent;
};

/* All breakable surfaces of a structure bsp. */
class c_structure_breakable_surfaces_shape :
	public hkShapeCollection
{
public:
	c_structure_breakable_surfaces_shape() :
		hkShapeCollection()
	{
	}

	virtual ~c_structure_breakable_surfaces_shape();

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

	void compute_bounds();

	hkVector4 m_center;
	hkVector4 m_half_extent;
	hkArray<c_breakable_surface_shape> m_breakable_surface_shapes;
};

/* ---------- code */

void c_structure_breakable_surfaces_shape::compute_bounds()
{
	real_rectangle3d b = *global_null_rectangle3d;

	for (long shape_index = 0; shape_index < m_breakable_surface_shapes.getSize(); shape_index++)
	{
		c_breakable_surface_shape &breakable_surface_shape = m_breakable_surface_shapes[shape_index];

		for (long surface_index = 0; surface_index < breakable_surface_shape.m_collision_surface_shapes.getSize(); surface_index++)
		{
			for (long vertex_index = 0; vertex_index < breakable_surface_shape.m_collision_surface_shapes[surface_index].get_vertex_count(); vertex_index++)
			{
				real_point3d point;

				real_point3d_from_hkVector4(&point, breakable_surface_shape.m_collision_surface_shapes[surface_index].get_vertex(vertex_index));
				real_rectangle3d_enclose_point(&b, &point);
			}
		}
	}

	m_center.set((b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f, (b.z0 + b.z1) * 0.5f, 0.0f);
	m_half_extent.set((b.x1 - b.x0) * 0.5f, (b.y1 - b.y0) * 0.5f, (b.z1 - b.z0) * 0.5f, 0.0f);
}

hkShapeKey c_breakable_surface_shape::getFirstKey() const
{
	match_assert(THIS_FILE, 53, getNumChildShapes()>0);

	return 0;
}

int c_breakable_surface_shape::getNumChildShapes() const
{
	match_assert(THIS_FILE, 45, m_collision_surface_shapes.getSize()==m_surface_indexes.getSize());

	return m_collision_surface_shapes.getSize();
}

hkShapeKey c_breakable_surface_shape::getNextKey(hkShapeKey old_key) const
{
	return old_key + 1 < (hkShapeKey)m_collision_surface_shapes.getSize() ? old_key + 1 : HK_INVALID_SHAPE_KEY;
}

hkShape const *c_breakable_surface_shape::getChildShape(hkShapeKey key, AllocBuffer &buffer) const
{
	return &m_collision_surface_shapes[key];
}

void c_breakable_surface_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkAabbUtil::calcAabb(local_to_world, m_half_extent, m_center, tolerance, out);
}

void c_breakable_surface_shape::build_collision_surface_shapes()
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, m_structure_bsp_index);
	s_structure_physics *structure_physics = &structure->structure_physics;
	s_strucure_physics_breakable_surface_key_value *key = TAG_BLOCK_GET_ELEMENT(&structure_physics->breakable_surface_key_table, m_key_index, s_strucure_physics_breakable_surface_key_value);
	collision_bsp const *bsp;

	if (key->instanced_geometry_index != NONE)
	{
		structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, key->instanced_geometry_index, structure_instanced_geometry_instance);

		structure_instanced_geometry_definition const *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

		bsp = &definition->bsp;
	}
	else
	{
		bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 94, structure)->collision_bsp, 0, collision_bsp);
	}

	m_collision_surface_shapes.setSize(m_surface_indexes.getSize());
	for (long shape_index = 0; shape_index < m_surface_indexes.getSize(); shape_index++)
	{
		real_matrix4x3 const *transform = NULL;

		if (key->instanced_geometry_index != NONE)
		{
			structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, m_structure_bsp_index);
			structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, key->instanced_geometry_index, structure_instanced_geometry_instance);

			transform = &instance->world_transform;
		}

		new (&m_collision_surface_shapes[shape_index]) c_collision_surface_shape(bsp, key->instanced_geometry_index == NONE, NONE, m_surface_indexes[shape_index], transform, 0);
	}

	real_rectangle3d b = *global_null_rectangle3d;

	for (long shape_index = 0; shape_index < m_collision_surface_shapes.getSize(); shape_index++)
	{
		for (long vertex_index = 0; vertex_index < m_collision_surface_shapes[shape_index].get_vertex_count(); vertex_index++)
		{
			real_point3d point;

			real_point3d_from_hkVector4(&point, m_collision_surface_shapes[shape_index].get_vertex(vertex_index));
			real_rectangle3d_enclose_point(&b, &point);
		}
	}

	m_center.set((b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f, (b.z0 + b.z1) * 0.5f, 0.0f);
	m_half_extent.set((b.x1 - b.x0) * 0.5f, (b.y1 - b.y0) * 0.5f, (b.z1 - b.z0) * 0.5f, 0.0f);

	hkTransform local_to_world;
	hkAabb aabb;

	local_to_world.setIdentity();
	getAabb(local_to_world, 0.1f, aabb);
	real_rectangle3d_from_hkAabb(&key->bounding_rectangle, &aabb);
}

hkShapeKey c_structure_breakable_surfaces_shape::getNextKey(hkShapeKey old_key) const
{
	hkShapeKey next_key = old_key < (hkShapeKey)(getNumChildShapes() - 1) ? old_key + 1 : HK_INVALID_SHAPE_KEY;

	return next_key;
}

int c_structure_breakable_surfaces_shape::getNumChildShapes() const
{
	return m_breakable_surface_shapes.getSize();
}

hkShapeKey c_structure_breakable_surfaces_shape::getFirstKey() const
{
	return m_breakable_surface_shapes.getSize() > 0 ? m_breakable_surface_shapes[0].get_key_index() : HK_INVALID_SHAPE_KEY;
}

hkShape const *c_structure_breakable_surfaces_shape::getChildShape(hkShapeKey key, AllocBuffer &buffer) const
{
	hkShape const *shape = NULL; // unused in the original as well

	return &m_breakable_surface_shapes[key];
}

void c_structure_breakable_surfaces_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkAabbUtil::calcAabb(local_to_world, m_half_extent, m_center, tolerance, out);
}

c_structure_breakable_surfaces_shape::~c_structure_breakable_surfaces_shape()
{
	for (long shape_index = 0; shape_index < m_breakable_surface_shapes.getSize(); shape_index++)
	{
		m_breakable_surface_shapes[shape_index].~c_breakable_surface_shape();
	}
}

bool build_breakable_surface_mopps(long structure_bsp_index)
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

	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	s_structure_physics *structure_physics = &structure->structure_physics;
	collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 255, structure)->collision_bsp, 0, collision_bsp);
	c_structure_breakable_surfaces_shape *structure_breakable_surfaces_shape = new c_structure_breakable_surfaces_shape();
	hkArray<c_breakable_surface_shape> &breakable_surface_shapes = structure_breakable_surfaces_shape->m_breakable_surface_shapes;
	bool success = true; // unused in the original as well

	match_assert(THIS_FILE, 260, &breakable_surface_shapes==&structure_breakable_surfaces_shape->m_breakable_surface_shapes);
	tag_block_resize(&structure_physics->breakable_surface_key_table, 0);

	for (long surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
	{
		collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);

		if (TEST_BIT(surface->flags, _collision_surface_breakable_bit))
		{
			bool found = false;

			for (long key_index = 0; key_index < structure_physics->breakable_surface_key_table.count; key_index++)
			{
				s_strucure_physics_breakable_surface_key_value *key = TAG_BLOCK_GET_ELEMENT(&structure_physics->breakable_surface_key_table, key_index, s_strucure_physics_breakable_surface_key_value);

				if (key->instanced_geometry_index == NONE && key->breakable_surface_index == surface->breakable_surface_index)
				{
					breakable_surface_shapes[key_index].m_surface_indexes.expandOne() = surface_index;
					found = true;
					break;
				}
			}

			if (!found)
			{
				c_breakable_surface_shape *breakable_surface_shape = &breakable_surface_shapes.expandOne();

				long new_key_index = tag_block_add_element(&structure_physics->breakable_surface_key_table);
				s_strucure_physics_breakable_surface_key_value *key = TAG_BLOCK_GET_ELEMENT(&structure_physics->breakable_surface_key_table, new_key_index, s_strucure_physics_breakable_surface_key_value);

				key->breakable_surface_index = surface->breakable_surface_index;
				key->instanced_geometry_index = NONE;
				key->seed_surface_index = surface_index;
				new (breakable_surface_shape) c_breakable_surface_shape(structure_bsp_index, new_key_index);
				match_assert(THIS_FILE, 297, breakable_surface_shape->m_surface_indexes.getSize()==0);
				breakable_surface_shape->m_surface_indexes.expandOne() = surface_index;
			}
		}
	}

	for (long instance_index = 0; instance_index < structure->instanced_geometry_instances.count; instance_index++)
	{
		structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);
		structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);
		collision_bsp *definition_bsp = &definition->bsp;

		for (long surface_index = 0; surface_index < definition_bsp->surfaces.count; surface_index++)
		{
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&definition_bsp->surfaces, surface_index, collision_surface);

			if (TEST_BIT(surface->flags, _collision_surface_breakable_bit))
			{
				bool found = false;

				for (long key_index = 0; key_index < structure_physics->breakable_surface_key_table.count; key_index++)
				{
					s_strucure_physics_breakable_surface_key_value *key = TAG_BLOCK_GET_ELEMENT(&structure_physics->breakable_surface_key_table, key_index, s_strucure_physics_breakable_surface_key_value);

					if (key->instanced_geometry_index == instance_index && key->breakable_surface_index == surface->breakable_surface_index)
					{
						breakable_surface_shapes[key_index].m_surface_indexes.expandOne() = surface_index;
						found = true;
						break;
					}
				}

				if (!found)
				{
					c_breakable_surface_shape *breakable_surface_shape = &breakable_surface_shapes.expandOne();

					long new_key_index = tag_block_add_element(&structure_physics->breakable_surface_key_table);
					s_strucure_physics_breakable_surface_key_value *key = TAG_BLOCK_GET_ELEMENT(&structure_physics->breakable_surface_key_table, new_key_index, s_strucure_physics_breakable_surface_key_value);

					key->breakable_surface_index = surface->breakable_surface_index;
					key->instanced_geometry_index = (short)instance_index;
					key->seed_surface_index = surface_index;
					new (breakable_surface_shape) c_breakable_surface_shape(structure_bsp_index, new_key_index);
					match_assert(THIS_FILE, 343, breakable_surface_shape->m_surface_indexes.getSize()==0);
					breakable_surface_shape->m_surface_indexes.expandOne() = surface_index;
				}
			}
		}
	}

	for (long shape_index = 0; shape_index < breakable_surface_shapes.getSize(); shape_index++)
	{
		breakable_surface_shapes[shape_index].build_collision_surface_shapes();
	}
	structure_breakable_surfaces_shape->compute_bounds();

	if (breakable_surface_shapes.getSize() > 0)
	{
		hkMoppFitToleranceRequirements requirements;
		requirements.setAbsoluteFitToleranceOfTriangles(0.0625f);

		hkMoppCode *mopp_code = hkMoppUtility::buildCode(structure_breakable_surfaces_shape, requirements);

		if (!tag_data_resize(&structure_physics->breakable_surface_mopp_code, 0) || mopp_code_data_add_mopp_code(&structure_physics->breakable_surface_mopp_code, mopp_code) == NONE)
		{
			match_vassert(THIS_FILE, 368, false, "couldn't write the breakable surfaces mopp code data to the structure physics");
		}
		match_assert(THIS_FILE, 371, structure_physics->breakable_surface_mopp_code.size>0);
		match_assert(THIS_FILE, 372, mopp_code->getReferenceCount()==1);
		mopp_code->removeReference();
	}
	else
	{
		tag_data_resize(&structure_physics->breakable_surface_mopp_code, 0);
		match_assert(THIS_FILE, 379, structure_physics->breakable_surface_key_table.count==0);
	}

	match_assert(THIS_FILE, 382, structure_breakable_surfaces_shape->getReferenceCount()==1);
	structure_breakable_surfaces_shape->removeReference();

	allocator_was_initialized ? havok_set_active_memory_allocator(active_allocator) : havok_memory_temporary_dispose_system_allocator();
	if (update_memory_was_initialized)
	{
		havok_memory_update_initialize();
	}
	havok_restore_fpu_from_update();

	return true;
}
