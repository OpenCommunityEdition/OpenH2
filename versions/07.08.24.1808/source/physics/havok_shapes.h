#ifndef __HAVOK_SHAPES_H__
#define __HAVOK_SHAPES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok_math.h"

#include <hkbase/hkBase.h>
#include <hkcollide2/shape/capsule/hkCapsuleShape.h>
#include <hkcollide2/shape/collection/hkShapeCollection.h>
#include <hkcollide2/shape/convex/hkConvexShape.h>
#include <hkcollide2/shape/mopp/hkMoppBvTreeShape.h>
#include <hkcollide2/shape/sphere/hkSphereShape.h>
/* The path with backslashes is in the assert of the allocator. */
#include <hkcollide2\shape\transform\hkTransformShape.h>

/* ---------- constants */

enum
{
	k_scenery_region_index_bits = 5,
	k_scenery_permuration_index_bits = 8
};

/* A shape key has the index in its low bits, then the sub index, then the identifier. */
enum
{
	k_shape_key_index_bits = 16,
	k_shape_key_sub_index_bits = 13,
	k_shape_key_identifier_bits = 3
};

/* The type of c_collision_surface_shape. */
#define HK_SHAPE_COLLISION_SURFACE HK_SHAPE_USER0

#define HAVOK_SHAPES_H "e:\\h2v\\main\\source\\physics\\havok_shapes.h"

/* ---------- forward declarations */

class hkMoppCode;
class hkShapeDisplayBuilder;
class hkDisplayGeometry;

/* ---------- classes */

/* One surface of a collision bsp. */
class c_collision_surface_shape :
	public hkConvexShape
{
public:
	c_collision_surface_shape(collision_bsp const *bsp, bool structure_bsp_surface, long model_definition_index, long surface_index, real_matrix4x3 const *transform, long user_data);

	virtual hkShapeType getType() const;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual hkSphere const *getCollisionSpheres(hkSphere *sphere_buffer) const;
	virtual void getCollisionSpheresInfo(hkCollisionSpheresInfo &info) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const;
	virtual void getFirstVertex(hkVector4 &vertex) const;
	virtual void getSupportingVertex(hkVector4 const &direction, hkCdVertex &supporting_vertex_out) const;
	virtual void convertVertexIdsToVertices(hkVertexId const *ids, int id_count, hkCdVertex *vertices_out) const;

	static void __cdecl build_shape_display(hkShape const *shape, hkTransform const &transform, hkArray<hkDisplayGeometry *> &display_geometries, hkShapeDisplayBuilder *builder);

	bool is_structure_bsp_surface() const;
	long get_surface_index() const;
	c_global_material_type get_global_material_type() const;
	byte get_collision_surface_flags() const;
	long get_vertex_count() const;
	hkVector4 const *get_vertex(long vertex_index) const;

private:
	long m_surface_index;
	long m_point_count;
	short m_material_index;
	byte m_collision_surface_flags;
	bool m_structure_bsp_surface;
	long m_model_definition_index;
	hkVector4 m_points[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
};

/* All surfaces of the collision bsp of an instanced geometry or a collision model. */
class c_collision_geometry_shape :
	public hkShapeCollection
{
public:
	c_collision_geometry_shape(collision_bsp const *bsp, long model_definition_index);
	c_collision_geometry_shape(bool finish_loaded_object, collision_bsp const *bsp);

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

	hkShape const *get_child_shape(hkShapeKey key, AllocBuffer &buffer, real_matrix4x3 const *transform, long user_data) const;

	collision_bsp const *m_bsp;
	hkVector4 m_center;
	hkVector4 m_half_extent;
	long m_model_definition_index;
};

/* The structure bsp, its instanced geometry and the scenery that never moves. */
class c_environment_surface_shape :
	public hkShapeCollection
{
public:
	enum e_identifier_key
	{
		_identified_key_first = 1,
		_identifier_key_surface = _identified_key_first,
		_identifier_key_poop,
		_identifier_key_physics_model,
		_identifier_key_collision_model,
		_identifier_key_virtual_poop_surface,
		_identified_key_last = _identifier_key_virtual_poop_surface
	};

	c_environment_surface_shape();
	virtual ~c_environment_surface_shape();

	static c_environment_surface_shape *get_environement_surface_shape_singleton();

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

	static long get_object_array_count();
	static long get_object_array_index(long array_index);
	static void set_object_array_index(long array_index, long object_index);
	bool is_key_alive(hkShapeKey key) const;
	static void notify_mopp_object_deleted(long object_index, long havok_mopp_index);
	static void notify_mopp_object_created(long object_index, long havok_mopp_index);
#ifdef TAG_BUILD
	void begin_building_mopp_code();
	void end_building_mopp_code();
	void verify_child_shapes();
#ifdef TAG_BUILD
	bool scenery_changed();
#endif
#endif

private:
	hkShape const *get_child_object_shape(hkShapeKey key, AllocBuffer &buffer) const;
	static long get_next_valid_scenery_sub_index(long object_index, long sub_index);
	static long get_next_valid_scenery_index(long index);
	static long get_shapes_in_mopp_count_for_scenery_index(long object_index);

	static c_environment_surface_shape *g_environment_surface_shape;

#ifdef TAG_BUILD
	long m_poop_shape_count;
	long m_scenery_shape_count;
	bool m_building_mopp_code;
#endif
	hkVector4 m_center;
	hkVector4 m_half_extent;
};

class c_environment_mopp_bv_tree_shape :
	public hkMoppBvTreeShape
{
public:
	c_environment_mopp_bv_tree_shape(c_environment_surface_shape const *environment_surface_shape, hkMoppCode const *code);
	virtual ~c_environment_mopp_bv_tree_shape();

	static c_environment_mopp_bv_tree_shape *get_environment_mopp_bv_tree_shape_singleton();

	virtual void querySphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits) const;
	virtual void queryObb(hkTransform const &bounding_volume_to_world, hkVector4 const &extent, hkReal tolerance, hkArray<hkShapeKey> &hits) const;
	virtual void queryAabb(hkAabb const &aabb, hkArray<hkShapeKey> &hits) const;

	void query_sphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits, bool stitch_virtual_poop_surfaces, bool filter) const;

private:
	void filter_hits(hkArray<hkShapeKey> &hits) const;

	static c_environment_mopp_bv_tree_shape *g_environment_mopp_bv_tree_shape;

	c_environment_surface_shape const *m_environment_surface_shape;
};

/* ---------- prototypes */

bool object_is_in_mopp_objects_list(long object_index);

inline unsigned int shape_key_from_values(long index_value, long sub_index_value, long identifier_value);
void havok_shapes_initialize();
void havok_shapes_dispose();
void havok_shapes_initialize_for_new_map();
void havok_shapes_dispose_from_old_map();
void havok_shapes_initialize_mopp_object_index_array();
void havok_shapes_dispose_mopp_object_index_array();
#ifdef DEBUG
void verify_mopp_objects_list();
#else
#define verify_mopp_objects_list() ((void)0)
#endif
long havok_environment_shape_object_index_from_shape_key(hkShapeKey environment_shape_key);

/* ---------- inline code */

inline void values_from_shape_key(long *index_value, long *sub_index_value, long *identifier_value, unsigned int key)
{
	match_assert(HAVOK_SHAPES_H, 248, (index_value!=NULL) && (identifier_value!=NULL));

	*index_value = key & ((1 << k_shape_key_index_bits) - 1);
	*sub_index_value = (key >> k_shape_key_index_bits) & ((1 << k_shape_key_sub_index_bits) - 1);
	*identifier_value = (key >> (k_shape_key_index_bits + k_shape_key_sub_index_bits)) & ((1 << k_shape_key_identifier_bits) - 1);

#ifdef DEBUG
	{
		static bool recursion_lock = false;
		if (!recursion_lock)
		{
			recursion_lock = true;
			match_assert(HAVOK_SHAPES_H, 261, shape_key_from_values(*index_value, *sub_index_value, *identifier_value)==key);
			recursion_lock = false;
		}
	}
#endif
}

inline unsigned int shape_key_from_values(long index_value, long sub_index_value, long identifier_value)
{
	match_assert(HAVOK_SHAPES_H, 218, IN_RANGE(identifier_value, c_environment_surface_shape::_identified_key_first, c_environment_surface_shape::_identified_key_last));
	match_assert(HAVOK_SHAPES_H, 220, index_value>=0);
	match_assert(HAVOK_SHAPES_H, 221, sub_index_value>=0);
	match_assert(HAVOK_SHAPES_H, 222, identifier_value>=0);

	unsigned int shape_key = index_value | (sub_index_value << k_shape_key_index_bits) | (identifier_value << (k_shape_key_index_bits + k_shape_key_sub_index_bits));

	{
		long index_value_test;
		long sub_index_value_test;
		long identifier_value_test;

		values_from_shape_key(&index_value_test, &sub_index_value_test, &identifier_value_test, shape_key);
		match_assert(HAVOK_SHAPES_H, 233, index_value_test==index_value);
		match_assert(HAVOK_SHAPES_H, 234, sub_index_value_test==sub_index_value);
		match_assert(HAVOK_SHAPES_H, 235, identifier_value_test==identifier_value);
	}

	return shape_key;
}

inline long encode_scenery_shape_sub_index(long region_index, long permutation_index)
{
	match_assert(HAVOK_SHAPES_H, 274, (((1<<k_scenery_region_index_bits)-1)&region_index)==region_index);
	match_assert(HAVOK_SHAPES_H, 275, (((1<<k_scenery_permuration_index_bits)-1)&permutation_index)==permutation_index);

	return region_index | (permutation_index << k_scenery_region_index_bits);
}

inline void decode_scenery_shape_sub_index(long sub_index, long *region_index, long *permutation_index)
{
	match_assert(HAVOK_SHAPES_H, 285, region_index!=NULL);
	match_assert(HAVOK_SHAPES_H, 286, permutation_index!=NULL);

	*region_index = sub_index & ((1 << k_scenery_region_index_bits) - 1);
	*permutation_index = (sub_index >> k_scenery_region_index_bits) & ((1 << k_scenery_permuration_index_bits) - 1);
	match_assert(HAVOK_SHAPES_H, 291, encode_scenery_shape_sub_index(*region_index, *permutation_index)==sub_index);
}

#endif // __HAVOK_SHAPES_H__
