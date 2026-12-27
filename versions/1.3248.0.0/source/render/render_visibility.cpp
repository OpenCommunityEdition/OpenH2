#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "render/render_cameras.h"
#include "render/render_submit.h"
#include "render/render_visibility.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_projections_and_volumes.h"
#include "visibility/visibility_test.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_visibility.cpp"

/* ---------- globals */

bool debug_pvs_activation = false;
bool debug_pvs_render_all = false;
bool debug_pvs = false;
bool debug_portals = false;

/* ---------- public code */

long render_visible_clusters_iterate(void (*function)(long cluster_index, short flags), long user_index)
{
	match_assert(THIS_FILE, 28, function);

	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
	c_index_collection *clusters = collection->get_clusters();
	unsigned short all_flags = 0xffff;

	clusters->function_iterator(function, user_index, all_flags);

	return clusters->get_count();
}

long render_visible_objects_iterate(void (*function)(long object_index, short flags), long user_index)
{
	match_assert(THIS_FILE, 44, function);

	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
	c_index_collection *objects = collection->get_objects();
	unsigned short all_flags = 0xffff;

	objects->function_iterator(function, user_index, all_flags);

	return objects->get_count();
}

long render_visible_lights_iterate(void (*function)(long light_index, short flags), long user_index)
{
	match_assert(THIS_FILE, 60, function);

	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
	c_index_collection *lights = collection->get_lights();
	unsigned short all_flags = 0xffff;

	lights->function_iterator(function, user_index, all_flags);

	return lights->get_count();
}

long render_lit_objects_iterate(void (*function)(long object_index, short flags), long user_index)
{
	match_assert(THIS_FILE, 76, function);

	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
	c_index_collection *objects = collection->get_objects();
	unsigned short lit_flags = FLAG(_visible_item_lit_bit);

	objects->function_iterator(function, user_index, lit_flags);

	return objects->get_count();
}

long render_visibility_get_visible_light_count(void)
{
	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();

	return collection->get_lights()->get_count();
}

long render_visibility_get_visible_light(long light_index)
{
	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();

	return collection->get_lights()->get_item((short)light_index);
}

long render_sphere_visible(real_point3d const *center, real radius)
{
	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
	s_visibility_region *region = collection->get_region();

	return visibility_volume_test_sphere(&region->projections[0].volume, center, radius);
}

void render_visibility_build_projection(render_camera const *camera, render_projection const *projection, long camera_cluster_reference, visibility_projection *visibility_projection)
{
	bool success;

	match_assert(THIS_FILE, 124, camera);
	match_assert(THIS_FILE, 125, projection);

	memset(visibility_projection, 0, sizeof(*visibility_projection));

	visibility_projection->parallel_projection_flag = false;

	match_vassert(THIS_FILE, 131, !camera->mirrored, "mirrored cameras do not work");

	visibility_projection->basis_to_world.basis[_y] = camera->up;
	normalize3d(&visibility_projection->basis_to_world.basis[_y]);

	negate_vector3d(&camera->forward, &visibility_projection->basis_to_world.basis[_z]);
	normalize3d(&visibility_projection->basis_to_world.basis[_z]);

	cross_product3d(&visibility_projection->basis_to_world.basis[_y], &visibility_projection->basis_to_world.basis[_z], &visibility_projection->basis_to_world.basis[_x]);
	normalize3d(&visibility_projection->basis_to_world.basis[_x]);

	match_assert_valid_real_vector3d_right_handed_axes3(THIS_FILE, 161, &visibility_projection->basis_to_world.basis[_x], &visibility_projection->basis_to_world.basis[_y], &visibility_projection->basis_to_world.basis[_z]);

	visibility_projection->basis_to_world.origin = camera->position;
	visibility_projection->basis_to_world.scale = 1.0f;

	matrix4x3_inverse(&visibility_projection->basis_to_world, &visibility_projection->world_to_basis);

	visibility_projection->near_bounded_flag = true;
	visibility_projection->near_distance = camera->z_near;
	visibility_projection->near_plane.n = camera->forward;
	visibility_projection->near_plane.d = dot_product3d((real_vector3d const *)&camera->position, &camera->forward) + camera->z_near;

	visibility_projection->far_bounded_flag = true;
	visibility_projection->far_distance = camera->z_far;

	visibility_projection->convex_hull_point_count = polygon2d_from_bounds(&projection->projection_bounds, NUMBEROF(visibility_projection->convex_hull_points), visibility_projection->convex_hull_points);

	visibility_projection->volume_bounded_flag = true;

	success = visibility_volume_build(visibility_projection, 0, &projection->projection_bounds, &visibility_projection->volume);
	match_assert(THIS_FILE, 188, success);
}

void visibility_profile_display(char *buffer, long buffer_size)
{
	c_visibility_collection *camera_collection = visibility_collection_get_global_camera_collection();
	c_visibility_collection *light_collection = visibility_collection_get_global_light_collection();
	long cluster_vertex_count = 0;
	long instanced_geometry_vertex_count = 0;
	long object_vertex_count = 0;

	for (long type = 0; type < k_renders_submit_profile_type_count; type++)
	{
		cluster_vertex_count += render_submit_profile_get((short)type, _render_submit_geometry_type_environment, _render_submit_attribute_indices);
		instanced_geometry_vertex_count += render_submit_profile_get((short)type, _render_submit_geometry_type_instances, _render_submit_attribute_indices);
		object_vertex_count += render_submit_profile_get((short)type, _render_submit_geometry_type_models, _render_submit_attribute_indices);
	}

	csnzappendf(buffer, buffer_size, "|nobjects: %d verts: %d|n", camera_collection->get_objects()->get_count(), object_vertex_count);
	csnzappendf(buffer, buffer_size, "clusters: %d verts: %d|n", camera_collection->get_clusters()->get_count(), cluster_vertex_count);
	csnzappendf(buffer, buffer_size, "instances: %d verts: %d|n", camera_collection->get_instanced_geometries()->get_count(), instanced_geometry_vertex_count);
	csnzappendf(buffer, buffer_size, "vis c_vol %d l_vol %d|n", camera_collection->get_region()->volume_count, light_collection->get_region()->volume_count);
}
