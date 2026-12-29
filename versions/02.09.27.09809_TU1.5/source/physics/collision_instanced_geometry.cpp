/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_utilities.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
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

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\collision_instanced_geometry.cpp"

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

/* ---------- public code */

bool collision_instanced_geometry_cluster_test_vector(long cluster_index, unsigned long flags, unsigned long bsp_flags, real_point3d const *point, real_vector3d const *vector, collision_result *collision)
{
	bool hit = false;
	structure_bsp *structure_bsp = global_structure_bsp_get();
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, structure_cluster);

	if (cluster->collision_mopp_code.size > 0)
	{
		c_cluster_instanced_geometry_shape collection_shape(structure_bsp, cluster);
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

int c_cluster_instanced_geometry_shape::getNumChildShapes() const
{
	int child_shape_count = 0;

	match_unreachable(THIS_FILE, 384);

	return child_shape_count;
}

hkShapeKey c_cluster_instanced_geometry_shape::getFirstKey() const
{
	hkShapeKey key = HK_INVALID_SHAPE_KEY;

	match_unreachable(THIS_FILE, 406);

	return key;
}

hkShapeKey c_cluster_instanced_geometry_shape::getNextKey(hkShapeKey old_key) const
{
	hkShapeKey key = HK_INVALID_SHAPE_KEY;

	match_unreachable(THIS_FILE, 439);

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

	match_unreachable(THIS_FILE, 481);

	return projection;
}

void c_instanced_geometry_shape::castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const
{
	hkShapeRayCastOutput output;

	match_assert(THIS_FILE, 494, instance_index_from_key(body.getShapeKey())==m_instance_index);

	collector.addRayHit(body, output);
}

inline long instance_index_from_key(hkShapeKey key)
{
	return key;
}

void c_instanced_geometry_ray_hit_collector::addRayHit(hkCdBody const &body, hkShapeRayCastOutput const &output)
{
	long instance_index = instance_index_from_key(body.getShapeKey());

#ifdef OPENH2_NATIVE
	/* port: check the shape key before narrowing it to the marker index. */
	if (!VALID_INDEX(instance_index, k_maximum_instance_geometry_instances_per_structure_bsp))
		return;
#endif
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
