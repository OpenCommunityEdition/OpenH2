#ifndef __RENDER_VISIBILITY_H__
#define __RENDER_VISIBILITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "visibility/visibility.h"

/* ---------- constants */

enum
{
	MAXIMUM_LIT_CLUSTERS = 64,
	MAXIMUM_LIT_SUBCLUSTERS = 2048,
	MAXIMUM_LIT_OBJECTS = 512,
	MAXIMUM_RENDERED_CLUSTERS = 128,
	MAXIMUM_RENDERED_SUBCLUSTERS = 4096,
	MAXIMUM_RENDERED_OBJECTS = 512,
	MAXIMUM_RENDERED_LIGHTS = 128,
	k_render_visibility_cluster_bit_count = 512
};

/* ---------- forward declarations */

struct light_definition;
struct light_geometry;
struct light_state;
struct location;
struct render_camera;
struct render_projection;
struct scenario_cutscene_camera_point;

/* ---------- types */

/* What the light that is being rendered lights, and what casts a shadow in it. */
struct render_visible_light_globals
{
	bool valid;
	long cluster_reference;
	long projection_count;
	visibility_projection projections[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
	visibility_region region;
	visibility_cluster region_clusters[MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION];
	visibility_volume region_volumes[MAXIMUM_VOLUMES_PER_VISIBILITY_REGION];
	visibility_volume_intersection region_intersections[MAXIMUM_INTERSECTIONS_PER_VISIBILITY_REGION];
	long region_cluster_remap_table[MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION];
	long projection_first_intersection_indices[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
	long projection_intersection_counts[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];

	/* the near sphere of the camera as each projection sees it */
	bool camera_is_projected[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
	real_rectangle3d projected_camera_bounds[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];

	long cluster_count;
	long cluster_indices[MAXIMUM_LIT_CLUSTERS];
	long region_cluster_to_lit_cluster_table[MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION];
	long cluster_first_subcluster_indices[MAXIMUM_LIT_CLUSTERS];
	unsigned long cluster_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_render_visibility_cluster_bit_count)];
	long subcluster_count;
	unsigned long subcluster_lit_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIT_SUBCLUSTERS)];
	unsigned long subcluster_shadow_casting_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIT_SUBCLUSTERS)];
	unsigned long subcluster_carmack_reverse_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIT_SUBCLUSTERS)];
	long object_count;
	long object_indices[MAXIMUM_LIT_OBJECTS];
	unsigned long object_lit_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIT_OBJECTS)];
	unsigned long object_shadow_casting_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIT_OBJECTS)];
	unsigned long object_carmack_reverse_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIT_OBJECTS)];
};

/* What the camera sees. */
struct render_visibility_globals
{
	visibility_projection projection;
	visibility_region region;
	visibility_cluster region_clusters[MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION];
	visibility_volume region_volumes[MAXIMUM_VOLUMES_PER_VISIBILITY_REGION];
	long region_cluster_remap_table[MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION];

	long cluster_count;
	long cluster_indices[MAXIMUM_RENDERED_CLUSTERS];
	long cluster_first_subcluster_indices[MAXIMUM_RENDERED_CLUSTERS];
	unsigned long cluster_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_render_visibility_cluster_bit_count)];
	long subcluster_count;
	unsigned long subcluster_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_RENDERED_SUBCLUSTERS)];

	/* the clusters that any of the views of this frame saw */
	unsigned long frame_cluster_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_render_visibility_cluster_bit_count)];

	long object_count;
	long object_indices[MAXIMUM_RENDERED_OBJECTS];
	long visible_light_count;
	long visible_light_indices[MAXIMUM_RENDERED_LIGHTS];
};

/* ---------- prototypes */

void debug_pvs(bool on);
void render_visibility_predict_resources_for_pvs(long cluster_index);
void render_visibility_predict_resources_for_cluster(long cluster_index);
void render_visibility_predict_resources_for_camera_point(scenario_cutscene_camera_point const *camera_point);
long render_visible_clusters_iterate(void (*render_cluster_iterator)(long cluster_index));
long render_visible_objects_iterate(void (*render_object_iterator)(long object_index));
long render_visible_lights_iterate(void (*render_light_iterator)(long light_index));
long render_lit_objects_iterate(void (*render_object_iterator)(long object_index, bool lit, bool shadow_casting, bool carmack_reverse));
long render_visibility_get_visible_light_count(void);
long render_visibility_get_visible_light(long visible_light_index);
bool render_triangle_visible(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2);
long render_cube_visible(real_rectangle3d const *bounds, bool test_frustum_against_cube);
long render_sphere_visible(real_point3d const *center, real radius);
bool render_location_visible(location *location);
void render_visibility_get_frustum_world_planes(long world_plane_count, real_plane3d *world_planes);
void render_visibility_light_begin(long cluster_reference, light_state const *state, light_geometry const *geometry);
void render_visibility_light_end(void);
bool render_visibility_light_is_valid(void);
void render_visibility_compute(render_camera const *camera, long camera_cluster_reference, render_projection const *projection);
void render_visibility_light_entire_visible_world(light_definition const *light, long light_index, long light_object_index);
void render_visibility_compute_lit_and_shadow_casting_objects_simple(light_definition const *definition, long light_index);
void visibility_copy_region_from_structure_bsp(long precomputed_lighting_index, long *projection_count, visibility_projection *projections, visibility_region *region);
void render_visibility_light_compute_lit_region(long precomputed_lighting_index);
bool render_visibility_find_visible_lit_region(bool create_convex_hull);
void render_visibility_find_lit_objects(light_definition const *light, long light_index, long light_object_index);
void render_visibility_find_shadow_casting_objects(light_definition const *light, long light_index, long light_object_index);
void visibility_profile_display(char *buffer);
bool render_visibility_box_should_be_carmack_reverse(real_point3d const *point, real_rectangle3d const *bounds);
void render_visibility_reset_visible_clusters_for_frame(void);
void render_visibility_add_current_visible_clusters_to_frame_visible_clusters(void);
bool render_visibility_location_visible_in_frame(location const *location);

/* ---------- globals */

extern bool render_use_full_pvs;
extern long debug_spherical_projection_index;
extern bool debug_spherical_projection_select;
extern bool debug_portals;
extern render_visible_light_globals render_visible_light;
extern render_visibility_globals render_visibility;

#endif // __RENDER_VISIBILITY_H__
