/* ---------- headers */

#include "cseries/cseries.h"
#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#endif
#include "math/real_math.h"
#include "physics/bsp3d.h"
#ifdef TAG_BUILD
#include "physics/collision_instanced_geometry.h"
#endif
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#ifdef TAG_BUILD
#include "physics/havok.h"
#include "physics/havok_memory.h"
#endif
#include "physics/havok_utilities.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#ifdef TAG_BUILD
#include "tag_files/tag_group_tags.h"
#endif
#include "tag_files/tag_groups.h"

#include <hkbase/hkBase.h>
#include <hkmath2/basetypes/hkMotionState.h>
#include <hkcollide2/hkCollide2.h>
#include <hkcollide2/agent/hkCdBody.h>
#include <hkcollide2/agent/hkCollidable.h>
#include <hkcollide2/algorithms/mopp/code/hkMoppCode.h>
#include <hkcollide2/shape/hkRayHitCollector.h>
#include <hkcollide2/shape/hkShapeRayCastInput.h>
#include <hkcollide2/shape/hkShapeRayCastOutput.h>
#include <hkcollide2/shape/collection/hkShapeCollection.h>
#include <hkcollide2/shape/mopp/hkMoppBvTreeShape.h>
#ifdef TAG_BUILD
#include <hkcollide2/shape/mopp/hkMoppFitToleranceRequirements.h>
#include <hkcollide2/shape/mopp/hkMoppUtility.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\physics\\collision_instanced_geometry.cpp"

/* ---------- types */

class c_cluster_instanced_geometry_shape :
	public hkShapeCollection
{
public:
	c_cluster_instanced_geometry_shape(structure_bsp const *structure_bsp, structure_cluster const *cluster);

	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

protected:
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const { match_unreachable(THIS_FILE, 73); return false; }
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const { match_unreachable(THIS_FILE, 74); }
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const { match_unreachable(THIS_FILE, 75); }
	virtual hkReal getMaximumProjection(hkVector4 const &direction) const { match_unreachable(THIS_FILE, 76); return -k_real_max; }

	structure_bsp const *m_structure_bsp;
	structure_cluster const *m_cluster;
};

class c_instanced_geometry_shape :
	public hkShape
{
public:
	c_instanced_geometry_shape(structure_bsp const *structure_bsp, long instance_index);

	virtual hkReal getMaximumProjection(hkVector4 const &direction) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const;

protected:
	virtual hkShapeType getType() const { match_unreachable(THIS_FILE, 93); return HK_SHAPE_ALL; }
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const { match_unreachable(THIS_FILE, 94); }
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const { match_unreachable(THIS_FILE, 95); return false; }

	structure_bsp const *m_structure_bsp;
	long m_instance_index;
};

class c_instanced_geometry_ray_hit_collector :
	public hkRayHitCollector
{
public:
	c_instanced_geometry_ray_hit_collector(unsigned long flags, unsigned long bsp_flags, real_point3d const *point, real_vector3d const *vector, collision_result *collision);

	unsigned long m_flags;
	unsigned long m_bsp_flags;
	real_point3d const *m_point;
	real_vector3d const *m_vector;
	bool m_hit;
	collision_result *m_collision;

protected:
	virtual void addRayHit(hkCdBody const &body, hkShapeRayCastOutput const &output);
};

/* ---------- prototypes */

hkMoppCode const *mopp_code_data_get_mopp_code(tag_data const *data, long offset);
long instance_index_from_key(hkShapeKey key);
#ifdef TAG_BUILD
bool instanced_geometry_instance_is_collidable(structure_bsp const *structure_bsp, long instance_index);
hkShapeKey key_from_instance_index(long instance_index);
#endif

/* ---------- public code */

bool collision_instanced_geometry_cluster_test_vector(long cluster_index, unsigned long flags, unsigned long bsp_flags, real_point3d const *point, real_vector3d const *vector, collision_result *collision)
{
	bool hit = false;
	structure_bsp const *structure = global_structure_bsp_get();
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 274, structure)->clusters, cluster_index, structure_cluster);
	match_assert(THIS_FILE, 275, cluster);

	if (cluster->collision_mopp_code.size > 0)
	{
		c_cluster_instanced_geometry_shape collection_shape(structure, cluster);
		hkMoppCode const *mopp_code = mopp_code_data_get_mopp_code(&cluster->collision_mopp_code, 0);
		hkMoppBvTreeShape mopp_shape(&collection_shape, mopp_code);
		hkShapeRayCastInput input;
		hkMotionState motion_state;
		hkCollidable body(&mopp_shape, &motion_state);
		c_instanced_geometry_ray_hit_collector collector(flags, bsp_flags, point, vector, collision);

		/* the shapes live on the stack */
		collection_shape.m_memSizeAndCallbackFlag = 0;
		mopp_shape.m_memSizeAndCallbackFlag = 0;

		real_point3d end_point;
		add_vectors3d((real_vector3d const *)point, vector, (real_vector3d *)&end_point);
		hkVector4_from_real_point3d(&input.m_from, point);
		hkVector4_from_real_point3d(&input.m_to, &end_point);
		motion_state.getTransform().setIdentity();

		mopp_shape.castRayWithCollector(input, body, collector);
		if (collector.m_hit)
		{
			hit = true;
		}
	}

	return hit;
}

inline hkMoppCode const *mopp_code_data_get_mopp_code(tag_data const *data, long offset)
{
	return mopp_code_data_get_mopp_code((tag_data *)data, offset);
}

inline c_cluster_instanced_geometry_shape::c_cluster_instanced_geometry_shape(structure_bsp const *structure_bsp, structure_cluster const *cluster)
{
	m_structure_bsp = structure_bsp;
	m_cluster = cluster;
}

inline c_instanced_geometry_ray_hit_collector::c_instanced_geometry_ray_hit_collector(unsigned long flags, unsigned long bsp_flags, real_point3d const *point, real_vector3d const *vector, collision_result *collision)
{
	m_flags = flags;
	m_bsp_flags = bsp_flags;
	m_point = point;
	m_vector = vector;
	m_hit = false;
	m_collision = collision;
	m_earlyOutHitFraction = collision->t;
}

#ifdef TAG_BUILD

/* An instance is collidable when the last surface of its definition is valid. */
bool instanced_geometry_instance_is_collidable(structure_bsp const *structure_bsp, long instance_index)
{
	structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);
	structure_instanced_geometry_definition const *definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

	match_assert(THIS_FILE, 142, definition->bsp.surfaces.count>0==definition->bsp.vertices.count>0);

	return definition->bsp.surfaces.count > 0 && !TEST_FLAG(TAG_BLOCK_GET_ELEMENT(&definition->bsp.surfaces, definition->bsp.surfaces.count - 1, collision_surface)->flags, _collision_surface_invalid_bit);
}

inline hkShapeKey key_from_instance_index(long instance_index)
{
	return instance_index;
}

/* The mopp codes of the instances in each cluster. */
void collision_instanced_geometry_build_mopp_codes(long structure_bsp_index)
{
	structure_bsp const *structure = (structure_bsp const *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	match_assert(THIS_FILE, 167, structure);

	havok_prepare_fpu_for_update();

	bool allocator_was_initialized = havok_memory_allocator_is_initialized();
	bool update_memory_was_initialized = is_havok_update_memory_initialized();
	e_memory_allocator_type active_allocator = allocator_was_initialized ? havok_get_active_memory_allocator() : _memory_allocator_type_none;

	if (update_memory_was_initialized)
	{
		havok_memory_update_dispose();
	}
	allocator_was_initialized ? havok_set_active_memory_allocator(_memory_allocator_type_system) : havok_memory_temporary_initialize_system_allocator();

	for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 174, structure)->clusters, cluster_index, structure_cluster);
		c_cluster_instanced_geometry_shape collection_shape(structure, cluster);

		tag_data_resize(&cluster->collision_mopp_code, 0);

		if (collection_shape.getNumChildShapes() > 0)
		{
			hkMoppFitToleranceRequirements requirements;
			hkMoppCode *mopp_code = hkMoppUtility::buildCode(&collection_shape, requirements);

			if (mopp_code != NULL)
			{
				long mopp_code_offset = mopp_code_data_add_mopp_code(&cluster->collision_mopp_code, mopp_code);

				if (mopp_code_offset != NONE)
				{
					match_assert(THIS_FILE, 191, mopp_code_offset==0);
				}
				else
				{
					error(_error_silent, "### WARNING couldn't add mopp code to cluster #%d, cluster instances won't be collidable", cluster_index);
				}

				match_assert(THIS_FILE, 198, mopp_code->getReferenceCount()==1);
				mopp_code->removeReference();
				mopp_code = NULL;
			}
			else
			{
				error(_error_silent, "### WARNING couldn't build mopp code for cluster #%d, cluster instances won't be collidable", cluster_index);
			}
		}
	}

	allocator_was_initialized ? havok_set_active_memory_allocator(active_allocator) : havok_memory_temporary_dispose_system_allocator();
	if (update_memory_was_initialized)
	{
		havok_memory_update_initialize();
	}
	havok_restore_fpu_from_update();
}

#endif

int c_cluster_instanced_geometry_shape::getNumChildShapes() const
{
	int child_shape_count = 0;

#ifdef TAG_BUILD
	for (long index = 0; index < m_cluster->instanced_geometry_indices.count; index++)
	{
		long instance_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 378, m_cluster)->instanced_geometry_indices, index, short);

		if (instanced_geometry_instance_is_collidable(m_structure_bsp, instance_index))
		{
			child_shape_count++;
		}
	}
#else
	match_unreachable(THIS_FILE, 386);
#endif

	return child_shape_count;
}

hkShapeKey c_cluster_instanced_geometry_shape::getFirstKey() const
{
	hkShapeKey key = HK_INVALID_SHAPE_KEY;

#ifdef TAG_BUILD
	for (long index = 0; index < m_cluster->instanced_geometry_indices.count; index++)
	{
		long instance_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 399, m_cluster)->instanced_geometry_indices, index, short);

		if (instanced_geometry_instance_is_collidable(m_structure_bsp, instance_index))
		{
			key = key_from_instance_index(instance_index);
			break;
		}
	}
#else
	match_unreachable(THIS_FILE, 408);
#endif

	return key;
}

hkShapeKey c_cluster_instanced_geometry_shape::getNextKey(hkShapeKey old_key) const
{
	hkShapeKey key = HK_INVALID_SHAPE_KEY;

#ifdef TAG_BUILD
	for (long index = 0; index < m_cluster->instanced_geometry_indices.count; index++)
	{
		long instance_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 422, m_cluster)->instanced_geometry_indices, index, short);

		if (instance_index == instance_index_from_key(old_key))
		{
			for (long next_index = index + 1; next_index < m_cluster->instanced_geometry_indices.count; next_index++)
			{
				long next_instance_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 428, m_cluster)->instanced_geometry_indices, next_index, short);

				if (instanced_geometry_instance_is_collidable(m_structure_bsp, next_instance_index))
				{
					key = key_from_instance_index(next_instance_index);
					break;
				}
			}
			break;
		}
	}
#else
	match_unreachable(THIS_FILE, 441);
#endif

	return key;
}

hkShape const *c_cluster_instanced_geometry_shape::getChildShape(hkShapeKey key, AllocBuffer &buffer) const
{
	return new(buffer) c_instanced_geometry_shape(m_structure_bsp, key);
}

inline c_instanced_geometry_shape::c_instanced_geometry_shape(structure_bsp const *structure_bsp, long instance_index)
{
	m_structure_bsp = structure_bsp;
	m_instance_index = instance_index;
}

hkReal c_instanced_geometry_shape::getMaximumProjection(hkVector4 const &direction) const
{
	real projection = -k_real_max;

#ifdef TAG_BUILD
	structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&m_structure_bsp->instanced_geometry_instances, m_instance_index, structure_instanced_geometry_instance);
	structure_instanced_geometry_definition const *definition = TAG_BLOCK_GET_ELEMENT(&m_structure_bsp->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

	for (long vertex_index = 0; vertex_index < definition->bsp.vertices.count; vertex_index++)
	{
		collision_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&definition->bsp.vertices, vertex_index, collision_vertex);
		real_point3d transformed_point;

		matrix4x3_transform_point(&instance->world_transform, &vertex->point, &transformed_point);

		real vertex_projection = dot_product3d((real_vector3d const *)&transformed_point, real_vector3d_from_hkVector4_in_place(&direction));

		if (projection < vertex_projection)
		{
			projection = vertex_projection;
		}
	}

	match_assert(THIS_FILE, 481, projection!=-REAL_MAX);
#else
	match_unreachable(THIS_FILE, 483);
#endif

	return projection;
}

void c_instanced_geometry_shape::castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const
{
	hkShapeRayCastOutput output;

	match_assert(THIS_FILE, 496, instance_index_from_key(body.getShapeKey())==m_instance_index);

	collector.addRayHit(body, output);
}

inline long instance_index_from_key(hkShapeKey key)
{
	return key;
}

void c_instanced_geometry_ray_hit_collector::addRayHit(hkCdBody const &body, hkShapeRayCastOutput const &output)
{
	long instance_index = instance_index_from_key(body.getShapeKey());

	if (structure_instanced_geometry_mark(instance_index))
	{
		collision_log_begin_function(_collision_function_vector_bounds_instance);

		if (instanced_geometry_test_vector_internal(instance_index, m_flags, m_bsp_flags, m_point, m_vector, m_collision))
		{
			if (TEST_BIT(m_flags, _collision_test_allow_early_out_bit))
			{
				m_earlyOutHitFraction = 0.0f;
			}
			else
			{
				m_earlyOutHitFraction = MIN(m_earlyOutHitFraction, m_collision->t);
			}
			m_hit = true;
		}

		collision_log_end_function(_collision_function_vector_bounds_instance);
	}
}
