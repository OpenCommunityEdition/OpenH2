#ifndef __VISIBILITY_COLLECTION_H__
#define __VISIBILITY_COLLECTION_H__
#pragma once

/* ---------- headers */

#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection_collection.h"

/* ---------- constants */

#define VISIBILITY_COLLECTION_H "..\\..\\source\\visibility\\visibility_collection.h"

enum e_collection_type
{
	_visibility_collection_type_camera = 0,
	_visibility_collection_type_light,
	_visibility_collection_type_lightmap_shadow,
	_visibility_collection_type_cinematic_shadow,
	k_number_collection_types
};

enum e_collection_shape
{
	_visibility_collection_shape_projections = 0,
	_visibility_collection_shape_sphere,
	_visibility_collection_shape_pvs,
	k_number_collection_shape_types
};

/* the flags of a c_visibility_collection */
enum
{
	_visibility_collection_using_region_intersection_bit = 0,
	_visibility_collection_render_debug_bit,
	_visibility_collection_ignore_portal_volumes_bit,
	_visibility_collection_ignore_lights_bit = 4,
	_visibility_collection_ignore_structure_bit,
	_visibility_collection_ignore_objects_bit,
	_visibility_collection_use_pvs_visibility_bit,
	_visibility_collection_force_frustum_visibility_bit,
	_visibility_collection_depth_of_field_bit,
	_visibility_collection_only_parent_bipeds_bit,
	k_number_of_visibility_collection_flags
};

enum
{
	k_subpart_bitvector_size_in_bits = 16384,
	k_maximum_region_memory_items = 512
};

/* ---------- types */

struct s_object_section_creation_data;

struct collection_maximums
{
	short k_collection_number_of_projections;
	short k_collection_maximum_clusters;
	short k_collection_maximum_lights;
	short k_collection_maximum_objects;
	short k_collection_maximum_geometry_instances;
	short k_collection_maximum_region_volume_intersections;
};

struct s_visibility_projections_region_volume_intersections
{
	long m_intersection_count;
	c_static_array<long, MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION> m_intersection_counts;
	c_static_array<long, MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION> m_first_intersection_indices;
	visibility_volume_intersection *m_traversal_intersection_storage;
};

struct s_visible_items
{
	unsigned long visible_subpart_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_subpart_bitvector_size_in_bits)];
	unsigned short visible_subpart_bitvector_count;
	unsigned short visiblity_region_cluster_memory_count;
	unsigned long visiblity_region_cluster_memory[k_maximum_region_memory_items][BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION)];
};

class c_visibility_collection
{
public:
	c_visibility_collection()
	{
	}

	~c_visibility_collection()
	{
	}

	static c_visibility_collection *compute(e_collection_type collection_type, long flags, visibility_projection const *projections, long projection_count, real_point3d const *sphere_center, real sphere_radius, c_visibility_collection *intersection_collection, bool depth_of_field, real focus_distance, long initial_cluster_reference);
	void create_render_visible_sections_from_items(bool render_attached_objects);
	bool get_cluster_visible(long index);
	short get_region_cluster_index_from_cluster_index(short cluster_index);
	unsigned long *get_subpart_bitvector_space(long subpart_count);
	bool create_render_visible_sections_from_object(long index, bool first_person_shadow, long *next_model_group_index, long model_group_index, bool render_attached_objects);
	unsigned long *render_visible_geometry_region_cluster_bitvector_get(short array_index);
	void allocate_collection(collection_maximums *maximums, s_visibility_region *region);
	void deallocate_collection();
	void postprocess_filter_isolate_shadowing_object(long object_index, bool self_shadows, long shadow_receiving_object_types);
	void postprocess_filter_overwrite_index_lists(long *cluster_indices, long cluster_count, long *light_indices, long light_count, long *object_indices, long object_count, long *instance_indices, long instance_count, bool append);
	bool postprocess_filter_force_lit_and_shadow_casting(bool lit, bool shadow_casting, bool objects, bool clusters, bool instances, long item);

	s_visibility_region *get_region()
	{
		return m_region;
	}

	location const *get_location()
	{
		return &m_location;
	}

	c_index_collection *get_clusters()
	{
		return m_clusters;
	}

	c_index_collection *get_lights()
	{
		return m_lights;
	}

	c_index_collection *get_objects()
	{
		return m_objects;
	}

	c_index_collection *get_instanced_geometries()
	{
		return m_instanced_geometries;
	}

	e_collection_type get_collection_type()
	{
		match_assert(VISIBILITY_COLLECTION_H, 144, m_collection_type>=0 && m_collection_type<k_number_collection_types);

		return m_collection_type;
	}

	e_collection_shape get_collection_shape()
	{
		match_assert(VISIBILITY_COLLECTION_H, 145, m_collection_shape>=0 && m_collection_shape<k_number_collection_shape_types);

		return m_collection_shape;
	}

	long get_flags()
	{
		return m_flags;
	}

	real_point3d const *get_center()
	{
		match_assert(VISIBILITY_COLLECTION_H, 159, get_collection_shape()==_visibility_collection_shape_sphere);

		return &m_sphere_center;
	}

	real get_radius()
	{
		match_assert(VISIBILITY_COLLECTION_H, 160, get_collection_shape()==_visibility_collection_shape_sphere);

		return m_sphere_radius;
	}

protected:
	void collect_objects_and_lights_from_regions();
	void intersect_light_region_with_camera_region(s_visibility_region *light_region, s_visibility_region *camera_region, s_visibility_projections_region_volume_intersections *intersections);
	bool project_sphere_and_try_intersection(real_point3d *center, real radius, bool *lit, bool *shadow_casting, bool *fully_contained);
	void light_try_and_add_to_collection(long light_index, long region_cluster_index, bool force_visible);
	unsigned short get_collection_flags(bool lit, bool shadow_casting, bool in_planar_fog, bool sky, bool fully_contained, bool in_near, bool in_far);
	e_collection_shape prepare_collection_for_build(long flags, e_collection_type collection_type, visibility_projection const *projections, long projection_count, long initial_cluster_reference, c_visibility_collection *intersection_collection, real_point3d const *sphere_center, real sphere_radius, bool depth_of_field, real focus_distance);
	void setup_projections_region(visibility_projection const *projections, long projection_count);
	void setup_sphere_region();
	void setup_pvs_region(visibility_projection const *useless_projection, long initial_cluster_reference);
	bool sphere_is_visible(real_point3d *center, real radius, c_index_collection *intersection_items, long item_index, short region_cluster_index, bool force_visible, bool *fully_contained, bool *lit, bool *shadow_casting);
	void sphere_determine_depth_of_field_intersection(real_point3d *center, real radius, bool *in_near, bool *in_far);
	void object_try_and_add_to_collection(long object_index, long region_cluster_index, bool in_planar_fog, bool sky);
	void add_item_flag(c_index_collection *collection, long item, long flag);
	long item_flags_to_section_visibility_flags(unsigned short item_flags) const;
	void create_render_visible_sections_from_clusters();
	void create_render_visible_sections_from_instances();
	void create_render_visible_sections_from_objects(bool render_attached_objects);
	void create_render_visible_sections_for_attached_objects(s_object_section_creation_data *data, bool render_attached_objects, bool effect_pass, bool ignore_first_person);
	void add_object_geometry_sections_to_be_rendered(s_object_section_creation_data *data, bool only_this_object);
	void sort_prt_objects_to_front_of_the_list();
	void region_cluster_bitvector_add_index(short array_index, short region_cluster_index);
	long region_cluster_memory_new(short region_cluster_index);
	void collect_structure_elements_from_regions();
	void region_collection_begin();
	void region_collection_end();

public:
	bool m_reusable;
	bool m_valid;

private:
	s_visibility_region *m_region;
	location m_location;
	c_index_collection *m_clusters;
	c_index_collection *m_lights;
	c_index_collection *m_objects;
	c_index_collection *m_instanced_geometries;
	c_static_array<char, MAXIMUM_CLUSTERS_PER_STRUCTURE> m_cluster_to_region_cluster_table;
	unsigned long m_visible_cluster_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	s_visible_items m_items;
	long m_flags;
	short m_projection_count;
	real_point3d m_sphere_center;
	real m_sphere_radius;
	e_collection_type m_collection_type;
	e_collection_shape m_collection_shape;
	long m_unused;
	real m_focus_distance;
	real_plane3d m_focus_plane;
	s_visibility_projections_region_volume_intersections m_intersections;
	c_visibility_collection *m_intersection_collection;
	collection_maximums m_maximums;
};

/* ---------- prototypes */

c_visibility_collection *visibility_collection_get_global_camera_collection(void);
c_visibility_collection *visibility_collection_get_global_light_collection(void);
void visibility_collection_initialize(void);
void visibility_collection_dispose(void);
bool visibility_collection_is_available(void);
void *visibility_collection_borrow_region_memory(long *region_memory_size);
void visibility_collection_return_region_memory(void);
bool new_visibility_compute_volume_intersections(s_visibility_region *region_one, s_visibility_region *region_two, long region_one_visibility_cluster_index, long region_two_visibility_cluster_index, long region_one_projection_index, long region_two_projection_index, s_visibility_projections_region_volume_intersections *projections_intersection, long k_maximum_region_volume_intersections);
bool rectangle_encompasses_rectangle3d(real_rectangle3d *encompasser, real_rectangle3d *encompassee);

/* ---------- globals */

extern bool visibility_debug_dof;

#endif // __VISIBILITY_COLLECTION_H__
