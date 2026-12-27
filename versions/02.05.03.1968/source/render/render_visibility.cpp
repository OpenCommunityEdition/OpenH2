/* ---------- headers */

#include <stdio.h>
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "objects/objects.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_objects.h"
#include "render/render_visibility.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_test.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_visibility.cpp"

static long const k_edges_per_cube_count = 12;

enum
{
	k_faces_per_tetrahedron_count = 4
};

#define k_carmack_reverse_near_plane_distance 0.06f

/* ---------- types */

typedef long (*cluster_get_first_proc)(long *reference_index, long cluster_reference);
typedef long (*cluster_get_next_proc)(long *reference_index);
typedef void (*get_bounding_sphere_proc)(long index, real_point3d *center, real *radius);
typedef bool (*marker_proc)(long index);

/* ---------- prototypes */

static void render_visibility_generate_camera_bounds(void);
static void render_visibility_build_projection(render_camera const *camera, render_projection const *projection, long camera_cluster_reference, visibility_projection *visibility_projection);
static long render_visibility_find_objects(long *object_indices, long maximum_object_count);
static long render_visibility_find_lights(long *light_indices, long maximum_light_count);
static long render_visibility_find_clusters(long *visible_cluster_indices, long *visible_cluster_first_subcluster_bitvector_indices, long maximum_visible_cluster_count, unsigned long *cluster_visible_bitvector, long maximum_cluster_count, long *subcluster_visible_count, unsigned long *subcluster_visible_bitvector, long maximum_subcluster_visible_bitvector_count);
static void render_visibility_find_lit_objects_in_region_cluster(long projection_index, long region_cluster_index, bool visit_subclusters, bool visit_objects, bool casts_shadows);
static void render_visibility_find_shadow_casting_objects_in_region_cluster(long projection_index, long region_cluster_index, bool visit_subclusters, bool visit_objects);

/* ---------- globals */

bool render_use_full_pvs;
long debug_spherical_projection_index;
bool debug_spherical_projection_select;
bool debug_portals;
render_visible_light_globals render_visible_light;
render_visibility_globals render_visibility;

/* ---------- public code */

void debug_pvs(bool on)
{
	debug_portals = on;
	render_use_full_pvs = on;
}

long render_visible_clusters_iterate(void (*render_cluster_iterator)(long cluster_index))
{
	match_assert(THIS_FILE, 86, render_cluster_iterator);

	for (long index = 0; index < render_visibility.cluster_count; index++)
	{
		render_cluster_iterator(render_visibility.cluster_indices[index]);
	}

	return render_visibility.cluster_count;
}

long render_visible_objects_iterate(void (*render_object_iterator)(long object_index))
{
	match_assert(THIS_FILE, 101, render_object_iterator);

	for (long index = 0; index < render_visibility.object_count; index++)
	{
		render_object_iterator(render_visibility.object_indices[index]);
	}

	return render_visibility.object_count;
}

long render_visible_lights_iterate(void (*render_light_iterator)(long light_index))
{
	match_assert(THIS_FILE, 116, render_light_iterator);

	for (long index = 0; index < render_visibility.visible_light_count; index++)
	{
		render_light_iterator(render_visibility.visible_light_indices[index]);
	}

	return render_visibility.visible_light_count;
}

long render_lit_objects_iterate(void (*render_object_iterator)(long object_index, bool lit, bool shadow_casting, bool carmack_reverse))
{
	match_assert(THIS_FILE, 131, render_object_iterator);

	for (long index = 0; index < render_visible_light.object_count; index++)
	{
		render_object_iterator(
			render_visible_light.object_indices[index],
			BIT_VECTOR_TEST_FLAG(render_visible_light.object_lit_bitvector, index),
			BIT_VECTOR_TEST_FLAG(render_visible_light.object_shadow_casting_bitvector, index),
			BIT_VECTOR_TEST_FLAG(render_visible_light.object_carmack_reverse_bitvector, index));
	}

	return render_visible_light.object_count;
}

long render_visibility_get_visible_light_count(void)
{
	return render_visibility.visible_light_count;
}

long render_visibility_get_visible_light(long visible_light_index)
{
	match_assert(THIS_FILE, 152, (visible_light_index >= 0) && (visible_light_index < render_visibility.visible_light_count));

	return render_visibility.visible_light_indices[visible_light_index];
}

bool render_triangle_visible(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2)
{
	return visibility_volume_test_triangle(&render_visibility.projection.volume, p0, p1, p2) != 0;
}

long render_cube_visible(real_rectangle3d const *bounds, bool test_frustum_against_cube)
{
	return visibility_volume_test_box(&render_visibility.projection.volume, bounds, test_frustum_against_cube);
}

long render_sphere_visible(real_point3d const *center, real radius)
{
	return visibility_volume_test_sphere(&render_visibility.projection.volume, center, radius);
}

bool render_location_visible(location *location)
{
	structure_bsp *structure = global_structure_bsp_get();

	match_assert(THIS_FILE, 184, (location->cluster_index >= 0) && (location->cluster_index < structure->clusters.count));

	return BIT_VECTOR_TEST_FLAG(render_visibility.cluster_bitvector, location->cluster_index);
}

void render_visibility_get_frustum_world_planes(long world_plane_count, real_plane3d *world_planes)
{
	match_assert(THIS_FILE, 195, world_plane_count == k_planes_per_frustum_count);
	match_assert(THIS_FILE, 196, world_planes);

	csmemcpy(world_planes, render_visibility.projection.volume.world_planes, world_plane_count * sizeof(real_plane3d));
}

void render_visibility_light_begin(long cluster_reference, light_state const *state, light_geometry const *geometry)
{
	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_visibility);

	match_assert(THIS_FILE, 211, !render_visible_light.valid);

	render_visible_light.cluster_reference = cluster_reference;
	light_build_visibility_projections(state, geometry, render_visible_light.projections, &render_visible_light.projection_count);
	render_visible_light.valid = true;

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_visibility);
}

void render_visibility_light_end(void)
{
	match_assert(THIS_FILE, 228, render_visible_light.valid);

	render_visible_light.valid = false;
}

bool render_visibility_light_is_valid(void)
{
	return render_visible_light.valid;
}

void render_visibility_compute(render_camera const *camera, long camera_cluster_reference, render_projection const *projection)
{
	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_visibility);

	render_visibility_build_projection(camera, projection, camera_cluster_reference, &render_visibility.projection);

	render_visibility.region.clusters = render_visibility.region_clusters;
	render_visibility.region.volumes = render_visibility.region_volumes;
	render_visibility.region.intersections = NULL;
	render_visibility.region.cluster_remap_table = render_visibility.region_cluster_remap_table;

	if (render_use_full_pvs)
	{
		visibility_build_region_from_pvs(&render_visibility.projection, camera_cluster_reference, &render_visibility.region);
	}
	else
	{
		static profile_section profile_section_visibility_camera_region_computation = { "visibility_camera_region_computation", NONE, true };

		profile_enter(profile_section_visibility_camera_region_computation);
		visibility_build_region_from_projection(&render_visibility.projection, camera_cluster_reference, false, true, &render_visibility.region);
		profile_exit(profile_section_visibility_camera_region_computation);
	}

	render_visibility.cluster_count = render_visibility_find_clusters(
		render_visibility.cluster_indices,
		render_visibility.cluster_first_subcluster_indices,
		MAXIMUM_RENDERED_CLUSTERS,
		render_visibility.cluster_bitvector,
		k_render_visibility_cluster_bit_count,
		&render_visibility.subcluster_count,
		render_visibility.subcluster_bitvector,
		MAXIMUM_RENDERED_SUBCLUSTERS);
	render_visibility.object_count = render_visibility_find_objects(render_visibility.object_indices, MAXIMUM_RENDERED_OBJECTS);
	render_visibility.visible_light_count = render_visibility_find_lights(render_visibility.visible_light_indices, MAXIMUM_RENDERED_LIGHTS);

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_visibility);
}

static inline bool render_visibility_object_shadow_intersects_camera(long object_index)
{
	bool found = false;
	real_point3d object_center;
	real radius;
	long projection_index;

	object_get_bounding_sphere(object_index, &object_center, &radius);

	for (projection_index = 0; projection_index < render_visible_light.projection_count; projection_index++)
	{
		real_rectangle3d bounds;

		if (visibility_project_sphere(&render_visible_light.projections[projection_index], &object_center, radius, &bounds))
		{
			bounds.z0 = REAL_MIN;
			if (rectangle_intersects_rectangle3d(&bounds, &render_visible_light.projected_camera_bounds[projection_index]))
			{
				found = true;
				break;
			}
		}
	}

	return found;
}

static inline bool render_visibility_subcluster_shadow_intersects_camera(structure_subcluster const *subcluster)
{
	bool result = false;

	for (long projection_index = 0; projection_index < render_visible_light.projection_count; projection_index++)
	{
		real_rectangle3d bounds;

		if (visibility_project_box(&render_visible_light.projections[projection_index], &subcluster->bounds, &bounds))
		{
			bounds.z0 = REAL_MIN;
			if (rectangle_intersects_rectangle3d(&bounds, &render_visible_light.projected_camera_bounds[projection_index]))
			{
				result = true;
				break;
			}
		}
	}

	return result;
}

void render_visibility_light_entire_visible_world(light_definition const *light, long light_index, long light_object_index)
{
	long bit_index;
	structure_bsp *structure = global_structure_bsp_get();
	bool cast_shadow = !TEST_FLAG(light->flags, _light_no_shadow_bit);

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_visibility);

	match_assert(THIS_FILE, 364, render_visible_light.valid);

	render_visible_light.cluster_count = MIN(render_visibility.cluster_count, MAXIMUM_LIT_CLUSTERS);
	csmemcpy(render_visible_light.cluster_indices, render_visibility.cluster_indices, render_visible_light.cluster_count * sizeof(long));
	csmemcpy(render_visible_light.cluster_first_subcluster_indices, render_visibility.cluster_first_subcluster_indices, render_visible_light.cluster_count * sizeof(long));
	csmemset(render_visible_light.subcluster_lit_bitvector, 0, sizeof(render_visible_light.subcluster_lit_bitvector));
	csmemset(render_visible_light.subcluster_shadow_casting_bitvector, 0, sizeof(render_visible_light.subcluster_shadow_casting_bitvector));
	csmemset(render_visible_light.subcluster_carmack_reverse_bitvector, 0, sizeof(render_visible_light.subcluster_carmack_reverse_bitvector));

	if (cast_shadow)
	{
		render_visibility_generate_camera_bounds();
	}

	bit_index = 0;
	for (long lit_cluster_index = 0; lit_cluster_index < render_visible_light.cluster_count; lit_cluster_index++)
	{
		long cluster_index = render_visible_light.cluster_indices[lit_cluster_index];
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		long subcluster_index;

		for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(render_visibility.subcluster_bitvector, bit_index))
			{
				BIT_VECTOR_SET_FLAG(render_visible_light.subcluster_lit_bitvector, bit_index, true);

				if (cast_shadow)
				{
					structure_subcluster *subcluster = TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, structure_subcluster);
					bool carmack_reverse = render_visibility_subcluster_shadow_intersects_camera(subcluster);

					BIT_VECTOR_SET_FLAG(render_visible_light.subcluster_shadow_casting_bitvector, bit_index, true);
					BIT_VECTOR_SET_FLAG(render_visible_light.subcluster_carmack_reverse_bitvector, bit_index, carmack_reverse);
				}
			}
			bit_index++;
		}
	}
	render_visible_light.subcluster_count = bit_index;

	render_visible_light.object_count = 0;
	for (long visible_object_index = 0; visible_object_index < render_visibility.object_count; visible_object_index++)
	{
		if (render_visible_light.object_count < MAXIMUM_LIT_OBJECTS)
		{
			long object_index = render_visibility.object_indices[visible_object_index];
			bool lit = render_object_should_be_lit(object_index, light, light_index, light_object_index, NULL);
			bool should_cast_shadow = cast_shadow && render_object_should_cast_shadow(object_index, light, light_index, light_object_index);
			bool carmack_reverse = should_cast_shadow && render_visibility_object_shadow_intersects_camera(object_index);

			if (lit || should_cast_shadow)
			{
				long lit_object_index = render_visible_light.object_count++;

				match_assert(THIS_FILE, 436, (lit_object_index >= 0) && (lit_object_index < MAXIMUM_LIT_OBJECTS));

				render_visible_light.object_indices[lit_object_index] = object_index;
				BIT_VECTOR_SET_FLAG(render_visible_light.object_lit_bitvector, lit_object_index, lit);
				BIT_VECTOR_SET_FLAG(render_visible_light.object_shadow_casting_bitvector, lit_object_index, should_cast_shadow);
				BIT_VECTOR_SET_FLAG(render_visible_light.object_carmack_reverse_bitvector, lit_object_index, carmack_reverse);
			}
		}
		else
		{
			break;
		}
	}

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_visibility);
}

static inline void render_visibility_test_lit_and_shadow_casting_object_simple(point_light const *light, bool casts_shadows, long object_index)
{
	if (render_visible_light.object_count < MAXIMUM_LIT_OBJECTS)
	{
		real_point3d center;
		real radius;

		object_get_bounding_sphere(object_index, &center, &radius);

		if (object_unmarked_function(object_index) && point_in_sphere(&light->bounding_center, &center, (light->bounding_radius) + radius))
		{
			long lit_object_index = render_visible_light.object_count++;

			object_mark_function(object_index);

			match_assert(THIS_FILE, 475, (lit_object_index >= 0) && (lit_object_index < MAXIMUM_LIT_OBJECTS));

			render_visible_light.object_indices[lit_object_index] = object_index;
			BIT_VECTOR_SET_FLAG(render_visible_light.object_lit_bitvector, lit_object_index, true);
			BIT_VECTOR_SET_FLAG(render_visible_light.object_shadow_casting_bitvector, lit_object_index, casts_shadows);
			BIT_VECTOR_SET_FLAG(render_visible_light.object_carmack_reverse_bitvector, lit_object_index, casts_shadows);
		}
	}
}

void render_visibility_compute_lit_and_shadow_casting_objects_simple(light_definition const *definition, long light_index)
{
	point_light *light = light_get(light_index);
	structure_bsp *structure = global_structure_bsp_get();
	bool cast_shadow = !TEST_FLAG(definition->flags, _light_no_shadow_bit);
	long subcluster_base_index = 0;
	light_cluster_iterator iterator;
	short cluster_index;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_visibility);

	match_assert(THIS_FILE, 498, render_visible_light.valid);

	render_visible_light.cluster_count = 0;
	render_visible_light.subcluster_count = 0;
	render_visible_light.object_count = 0;

	for (cluster_index = light_get_first_cluster(&iterator, light_index); cluster_index != NONE; cluster_index = light_get_next_cluster(&iterator, light_index))
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		long lit_cluster_index = render_visible_light.cluster_count;

		if (lit_cluster_index < MAXIMUM_LIT_CLUSTERS)
		{
			render_visible_light.cluster_indices[lit_cluster_index] = cluster_index;
			render_visible_light.cluster_first_subcluster_indices[lit_cluster_index] = subcluster_base_index;
			render_visible_light.cluster_count++;
			subcluster_base_index += cluster->subclusters.count;
		}
	}
	render_visible_light.subcluster_count = subcluster_base_index;

	csmemset(render_visible_light.subcluster_lit_bitvector, 0, sizeof(render_visible_light.subcluster_lit_bitvector));
	csmemset(render_visible_light.subcluster_shadow_casting_bitvector, 0, sizeof(render_visible_light.subcluster_shadow_casting_bitvector));
	csmemset(render_visible_light.subcluster_carmack_reverse_bitvector, 0, sizeof(render_visible_light.subcluster_carmack_reverse_bitvector));

	{
		long lit_subcluster_index = 0;

		object_marker_begin();
		for (long lit_cluster_index = 0; lit_cluster_index < render_visible_light.cluster_count; lit_cluster_index++)
		{
			long cluster_index = render_visible_light.cluster_indices[lit_cluster_index];
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
			long subcluster_index;
			long object_index;
			long state;

			render_visible_light.cluster_first_subcluster_indices[lit_cluster_index] = lit_subcluster_index;

			for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
			{
				structure_subcluster *subcluster = TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, structure_subcluster);

				if (sphere_intersects_rectangle3d(&light->bounding_center, light->bounding_radius, &subcluster->bounds))
				{
					BIT_VECTOR_SET_FLAG(render_visible_light.subcluster_lit_bitvector, lit_subcluster_index, true);

					if (cast_shadow)
					{
						bool carmack_reverse = true;

						BIT_VECTOR_SET_FLAG(render_visible_light.subcluster_shadow_casting_bitvector, lit_subcluster_index, true);
						BIT_VECTOR_SET_FLAG(render_visible_light.subcluster_carmack_reverse_bitvector, lit_subcluster_index, carmack_reverse);
					}
				}
				lit_subcluster_index++;
			}

			for (object_index = cluster_get_first_noncollideable_object(&state, cluster_index); object_index != NONE; object_index = cluster_get_next_noncollideable_object(&state))
			{
				render_visibility_test_lit_and_shadow_casting_object_simple(light, cast_shadow, object_index);
			}

			for (object_index = cluster_get_first_collideable_object(&state, cluster_index); object_index != NONE; object_index = cluster_get_next_collideable_object(&state))
			{
				render_visibility_test_lit_and_shadow_casting_object_simple(light, cast_shadow, object_index);
			}
		}
		object_marker_end();
	}

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_visibility);
}

void visibility_copy_region_from_structure_bsp(long precomputed_lighting_index, long *projection_count, visibility_projection *projections, visibility_region *region)
{
	structure_bsp *structure = global_structure_bsp_get();
	structure_precomputed_light *precomputed_light = TAG_BLOCK_GET_ELEMENT(&structure->precomputed_lighting, precomputed_lighting_index, structure_precomputed_light);

	match_assert(THIS_FILE, 598, region);
	match_assert(THIS_FILE, 599, region->clusters);
	match_assert(THIS_FILE, 600, region->cluster_remap_table);
	match_assert(THIS_FILE, 601, region->volumes);
	match_assert(THIS_FILE, 602, projection_count);
	match_assert(THIS_FILE, 603, projections);

	*projection_count = precomputed_light->visibility.projection_count;
	csmemcpy(projections, precomputed_light->visibility.projections.address, precomputed_light->visibility.projection_count * sizeof(visibility_projection));

	region->projection_count = (short)*projection_count;
	for (long projection_index = 0; projection_index < *projection_count; projection_index++)
	{
		region->projections[projection_index] = &projections[projection_index];
	}

	region->cluster_count = precomputed_light->visibility.cluster_count;
	csmemcpy(region->clusters, precomputed_light->visibility.clusters.address, precomputed_light->visibility.clusters.size);
	csmemcpy(region->cluster_remap_table, precomputed_light->visibility.cluster_remap_table.address, precomputed_light->visibility.cluster_remap_table.size);
	region->volume_count = precomputed_light->visibility.volume_count;
	csmemcpy(region->volumes, precomputed_light->visibility.volumes.address, precomputed_light->visibility.volumes.size);
}

void render_visibility_light_compute_lit_region(long precomputed_lighting_index)
{
	static profile_section profile_section_visibility_light_region_computation = { "visibility_light_region_computation", NONE, true };

	match_assert(THIS_FILE, 636, render_visible_light.valid);

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_visibility);
	profile_enter(profile_section_visibility_light_region_computation);

	render_visible_light.region.clusters = render_visible_light.region_clusters;
	render_visible_light.region.volumes = render_visible_light.region_volumes;
	render_visible_light.region.intersections = render_visible_light.region_intersections;
	render_visible_light.region.cluster_remap_table = render_visible_light.region_cluster_remap_table;
	csmemset(render_visible_light.projection_first_intersection_indices, NONE, sizeof(render_visible_light.projection_first_intersection_indices));
	csmemset(render_visible_light.projection_intersection_counts, 0, sizeof(render_visible_light.projection_intersection_counts));

	if (debug_spherical_projection_select && render_visible_light.projection_count == k_faces_per_tetrahedron_count)
	{
		match_assert(THIS_FILE, 653, debug_spherical_projection_index>=0 && debug_spherical_projection_index<k_faces_per_tetrahedron_count);

		visibility_build_region_from_projection(&render_visible_light.projections[debug_spherical_projection_index], render_visible_light.cluster_reference, false, false, &render_visible_light.region);
	}
	else
	{
		bool dont_use_precomputed_lights = false;

		dont_use_precomputed_lights = visibility_dont_use_precomputed_lights || game_mode_get() == _game_mode_editor;

		if (precomputed_lighting_index == NONE || dont_use_precomputed_lights)
		{
			visibility_build_region_from_projections(render_visible_light.projection_count, render_visible_light.projections, render_visible_light.cluster_reference, false, false, &render_visible_light.region);
		}
		else
		{
			visibility_copy_region_from_structure_bsp(precomputed_lighting_index, &render_visible_light.projection_count, render_visible_light.projections, &render_visible_light.region);
		}
	}

	profile_exit(profile_section_visibility_light_region_computation);
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_visibility);
}

static inline bool render_visibility_compute_volume_intersections(long camera_visibility_cluster_index, long light_visibility_cluster_index, long projection_index, bool create_convex_hull)
{
	bool success = false;
	visibility_cluster const *camera_visibility_cluster;
	visibility_cluster *light_visibility_cluster;
	long light_volume_index;

	match_assert(THIS_FILE, 693, camera_visibility_cluster_index>=0 && camera_visibility_cluster_index<render_visibility.region.cluster_count);
	match_assert(THIS_FILE, 694, light_visibility_cluster_index>=0 && light_visibility_cluster_index<render_visible_light.region.cluster_count);

	camera_visibility_cluster = visibility_region_get_cluster(&render_visibility.region, camera_visibility_cluster_index);
	light_visibility_cluster = &render_visible_light.region.clusters[light_visibility_cluster_index];

	for (light_volume_index = 0; light_volume_index < light_visibility_cluster->volume_counts[projection_index]; light_volume_index++)
	{
		visibility_volume const *light_volume = visibility_region_get_cluster_volume(&render_visible_light.region, light_visibility_cluster, projection_index, light_volume_index);
		long camera_volume_index;

		for (camera_volume_index = 0; camera_volume_index < camera_visibility_cluster->volume_counts[0]; camera_volume_index++)
		{
			visibility_volume const *camera_volume = visibility_region_get_cluster_volume(&render_visibility.region, camera_visibility_cluster, 0, camera_volume_index);

			if (render_visible_light.region.intersection_count < MAXIMUM_INTERSECTIONS_PER_VISIBILITY_REGION)
			{
				visibility_volume_intersection *intersection = &render_visible_light.region.intersections[render_visible_light.region.intersection_count];
				bool intersects;

				match_assert(THIS_FILE, 714, render_visibility.region.projection_count==1);

				intersects = visibility_volumes_intersect(render_visible_light.region.projections[light_volume->projection_index], light_volume, render_visibility.region.projections[0], camera_volume, intersection, true);
				if (intersects)
				{
					long intersection_index = render_visible_light.region.intersection_count++;

					intersection->light_volume_index = light_visibility_cluster->first_volume_indices[projection_index] + light_volume_index;
					intersection->light_projection_index = projection_index;

					if (light_visibility_cluster->first_intersection_indices[projection_index] == NONE)
					{
						light_visibility_cluster->first_intersection_indices[projection_index] = (short)intersection_index;
					}
					light_visibility_cluster->intersection_counts[projection_index]++;

					if (render_visible_light.projection_first_intersection_indices[projection_index] == NONE)
					{
						render_visible_light.projection_first_intersection_indices[projection_index] = intersection_index;
					}
					render_visible_light.projection_intersection_counts[projection_index]++;

					success = true;
				}
			}
			else
			{
				match_vwarn(THIS_FILE, 748, false, "exceeded MAXIMUM_INTERSECTIONS_PER_VISIBILITY_REGION");
				return false;
			}
		}
	}

	return success;
}

static inline long render_visibility_get_lit_cluster_num(long region_cluster_index)
{
	long lit_cluster_index = render_visible_light.region_cluster_to_lit_cluster_table[region_cluster_index];

	if (lit_cluster_index == NONE)
	{
		if (render_visible_light.cluster_count < MAXIMUM_LIT_CLUSTERS)
		{
			visibility_cluster const *region_cluster = visibility_region_get_cluster(&render_visible_light.region, region_cluster_index);
			structure_bsp *structure = global_structure_bsp_get();
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, region_cluster->cluster_index, structure_cluster);

			if (render_visible_light.subcluster_count + cluster->subclusters.count < MAXIMUM_LIT_SUBCLUSTERS)
			{
				lit_cluster_index = render_visible_light.cluster_count;
				render_visible_light.cluster_indices[lit_cluster_index] = region_cluster->cluster_index;
				render_visible_light.region_cluster_to_lit_cluster_table[region_cluster_index] = lit_cluster_index;
				render_visible_light.cluster_first_subcluster_indices[lit_cluster_index] = render_visible_light.subcluster_count;
				render_visible_light.subcluster_count += cluster->subclusters.count;
				BIT_VECTOR_SET_FLAG(render_visible_light.cluster_bitvector, region_cluster->cluster_index, true);
				render_visible_light.cluster_count++;
			}
			else
			{
				match_vwarn(THIS_FILE, 785, false, "exceeded MAXIMUM_LIT_SUBCLUSTERS");
			}
		}
		else
		{
			match_vwarn(THIS_FILE, 790, false, "exceeded MAXIMUM_LIT_CLUSTERS");
		}
	}

	return lit_cluster_index;
}

static void render_visibility_generate_camera_bounds(void)
{
	match_assert(THIS_FILE, 802, render_visible_light.valid);

	for (long projection_index = 0; projection_index < render_visible_light.projection_count; projection_index++)
	{
		real_point3d const *center = &render.camera.position;
		real radius = render.camera.z_near * 2.0f;
		bool success = visibility_project_sphere(&render_visible_light.projections[projection_index], center, radius, &render_visible_light.projected_camera_bounds[projection_index]);

		render_visible_light.camera_is_projected[projection_index] = success;

		if (false)
		{
			visibility_draw_projected_box(&render_visible_light.projections[projection_index], &render_visible_light.projected_camera_bounds[projection_index], global_real_argb_white);
		}
	}
}

bool render_visibility_find_visible_lit_region(bool create_convex_hull)
{
	static profile_section profile_section_visibility_compute_volume_intersections = { "visibility_compute_volume_intersections", NONE, true };
	bool result = false;
	long projection_index;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_visibility);

	match_assert(THIS_FILE, 835, render_visible_light.valid);

	csmemset(render_visible_light.region_cluster_to_lit_cluster_table, NONE, sizeof(render_visible_light.region_cluster_to_lit_cluster_table));
	csmemset(render_visible_light.cluster_bitvector, 0, sizeof(render_visible_light.cluster_bitvector));
	render_visible_light.cluster_count = 0;
	csmemset(render_visible_light.object_lit_bitvector, 0, sizeof(render_visible_light.object_lit_bitvector));
	csmemset(render_visible_light.object_shadow_casting_bitvector, 0, sizeof(render_visible_light.object_shadow_casting_bitvector));
	render_visible_light.object_count = 0;
	render_visible_light.subcluster_count = 0;
	csmemset(render_visible_light.subcluster_lit_bitvector, 0, sizeof(render_visible_light.subcluster_lit_bitvector));
	csmemset(render_visible_light.subcluster_shadow_casting_bitvector, 0, sizeof(render_visible_light.subcluster_shadow_casting_bitvector));
	render_visible_light.region.intersection_count = 0;

	object_marker_begin();
	profile_enter(profile_section_visibility_compute_volume_intersections);

	for (projection_index = 0; projection_index < render_visible_light.projection_count; projection_index++)
	{
		long camera_index = 0;
		long light_index = 0;

		while (camera_index < render_visibility.region.cluster_count && light_index < render_visible_light.region.cluster_count)
		{
			long camera_visibility_cluster_index = render_visibility.region.cluster_remap_table[camera_index];
			long light_visibility_cluster_index = render_visible_light.region.cluster_remap_table[light_index];
			visibility_cluster const *camera_visibility_cluster = visibility_region_get_cluster(&render_visibility.region, camera_visibility_cluster_index);
			visibility_cluster const *light_visibility_cluster = visibility_region_get_cluster(&render_visible_light.region, light_visibility_cluster_index);

			if (camera_visibility_cluster->cluster_index < light_visibility_cluster->cluster_index)
			{
				camera_index++;
			}
			else if (camera_visibility_cluster->cluster_index > light_visibility_cluster->cluster_index)
			{
				light_index++;
			}
			else
			{
				bool visible = false;

				if (camera_visibility_cluster->volume_counts[0] > 0 && light_visibility_cluster->volume_counts[projection_index] > 0)
				{
					visible = render_visibility_compute_volume_intersections(camera_visibility_cluster_index, light_visibility_cluster_index, projection_index, create_convex_hull);
				}
				if (visible)
				{
				}
				result = result || visible;
				camera_index++;
				light_index++;
			}
		}
	}

	profile_exit(profile_section_visibility_compute_volume_intersections);
	object_marker_end();
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_visibility);

	return result;
}

void render_visibility_find_lit_objects(light_definition const *light, long light_index, long light_object_index)
{
	static profile_section profile_section_visibility_find_lit_objects = { "visibility_find_lit_objects", NONE, true };
	long projection_index;
	bool cast_shadow = !TEST_FLAG(light->flags, _light_no_shadow_bit);

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_visibility);
	profile_enter(profile_section_visibility_find_lit_objects);

	for (projection_index = 0; projection_index < render_visible_light.region.projection_count; projection_index++)
	{
		for (long region_cluster_index = 0; region_cluster_index < render_visible_light.region.cluster_count; region_cluster_index++)
		{
			visibility_cluster const *cluster = visibility_region_get_cluster(&render_visible_light.region, region_cluster_index);

			if (cluster->intersection_counts[projection_index] > 0)
			{
				render_visibility_find_lit_objects_in_region_cluster(
					projection_index,
					region_cluster_index,
					!TEST_FLAG(light->flags, _light_environment_doesnt_cast_stencil_shadows_bit),
					!TEST_FLAG(light->flags, _light_objects_dont_cast_stencil_shadows_bit),
					cast_shadow);
			}
		}
	}

	profile_exit(profile_section_visibility_find_lit_objects);
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_visibility);
}

void render_visibility_find_shadow_casting_objects(light_definition const *light, long light_index, long light_object_index)
{
	static profile_section profile_section_visibility_find_shadow_casting_objects = { "visibility_find_shadow_casting_objects", NONE, true };

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_visibility);
	profile_enter(profile_section_visibility_find_shadow_casting_objects);

	render_visibility_generate_camera_bounds();

	for (long projection_index = 0; projection_index < render_visible_light.region.projection_count; projection_index++)
	{
		for (long region_cluster_index = 0; region_cluster_index < render_visible_light.region.cluster_count; region_cluster_index++)
		{
			render_visibility_find_shadow_casting_objects_in_region_cluster(
				projection_index,
				region_cluster_index,
				!TEST_FLAG(light->flags, _light_environment_doesnt_cast_stencil_shadows_bit),
				!TEST_FLAG(light->flags, _light_objects_dont_cast_stencil_shadows_bit));
		}
	}

	profile_exit(profile_section_visibility_find_shadow_casting_objects);
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_visibility);
}

/* ---------- private code */

static void render_visibility_build_projection(render_camera const *camera, render_projection const *projection, long camera_cluster_reference, visibility_projection *visibility_projection)
{
	bool success;

	match_assert(THIS_FILE, 988, camera);
	match_assert(THIS_FILE, 989, projection);

	csmemset(visibility_projection, 0, sizeof(*visibility_projection));

	visibility_projection->parallel_projection_flag = false;

	match_vassert(THIS_FILE, 995, !camera->mirrored, "mirrored cameras do not work");

	visibility_projection->basis_to_world.basis[_y] = camera->up;
	negate_vector3d(&camera->forward, &visibility_projection->basis_to_world.basis[_z]);
	cross_product3d(&visibility_projection->basis_to_world.basis[_y], &visibility_projection->basis_to_world.basis[_z], &visibility_projection->basis_to_world.basis[_x]);

	match_assert_valid_real_vector3d_right_handed_axes3(THIS_FILE, 1018, &visibility_projection->basis_to_world.basis[_x], &visibility_projection->basis_to_world.basis[_y], &visibility_projection->basis_to_world.basis[_z]);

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
	match_assert(THIS_FILE, 1041, success);
}

static inline long visibility_region_find_items_in_cluster_partition(visibility_region *region, long *indices, long maximum_count, cluster_get_first_proc get_first, cluster_get_next_proc get_next, get_bounding_sphere_proc get_bounding_sphere, marker_proc unmarked, marker_proc mark)
{
	long region_cluster_index;
	long result_count = 0;

	for (region_cluster_index = 0; region_cluster_index < region->cluster_count; region_cluster_index++)
	{
		visibility_cluster const *cluster = visibility_region_get_cluster(region, region_cluster_index);
		long state;
		long index;

		for (index = get_first(&state, cluster->cluster_index); index != NONE; index = get_next(&state))
		{
			if (unmarked(index))
			{
				real_point3d center;
				real radius;

				get_bounding_sphere(index, &center, &radius);

				if (result_count < maximum_count)
				{
					bool is_visible = false;

					if (render.camera_cluster_index == NONE)
					{
						is_visible = true;
					}
					else if (render_use_full_pvs)
					{
						is_visible = true;
					}
					else if (visibility_region_test_sphere(region, region_cluster_index, &center, radius))
					{
						is_visible = true;
					}

					if (is_visible)
					{
						indices[result_count] = index;
						result_count++;
						mark(index);
					}
				}
			}
		}
	}

	return result_count;
}

static long render_visibility_find_objects(long *object_indices, long maximum_object_count)
{
	long object_count = 0;

	object_marker_begin();
	object_count += visibility_region_find_items_in_cluster_partition(&render_visibility.region, object_indices, maximum_object_count, cluster_get_first_collideable_object, cluster_get_next_collideable_object, object_get_bounding_sphere, object_unmarked_function, object_mark_function);
	object_count += visibility_region_find_items_in_cluster_partition(&render_visibility.region, object_indices + object_count, maximum_object_count - object_count, cluster_get_first_noncollideable_object, cluster_get_next_noncollideable_object, object_get_bounding_sphere, object_unmarked_function, object_mark_function);
	object_marker_end();

	static bool warn = true;

	if (warn && object_count == maximum_object_count)
	{
		error(_error_silent, "### WARNING: exceeded MAXIMUM_RENDERED_OBJECTS (%d)", maximum_object_count);
		warn = false;
	}

	return object_count;
}

static long render_visibility_find_lights(long *light_indices, long maximum_light_count)
{
	long light_count;

	light_marker_begin();
	light_count = visibility_region_find_items_in_cluster_partition(&render_visibility.region, light_indices, maximum_light_count, cluster_get_first_light, cluster_get_next_light, light_get_bounding_sphere, light_unmarked, light_mark);
	light_marker_end();

	return light_count;
}

static long render_visibility_find_clusters(long *visible_cluster_indices, long *visible_cluster_first_subcluster_bitvector_indices, long maximum_visible_cluster_count, unsigned long *cluster_visible_bitvector, long maximum_cluster_count, long *subcluster_visible_count, unsigned long *subcluster_visible_bitvector, long maximum_subcluster_visible_bitvector_count)
{
	structure_bsp *structure = global_structure_bsp_get();
	long subcluster_bitvector_count = 0;
	long visible_cluster_count = 0;
	long region_cluster_index;

	match_assert(THIS_FILE, 1200, visible_cluster_indices);
	match_assert(THIS_FILE, 1201, visible_cluster_first_subcluster_bitvector_indices);
	match_assert(THIS_FILE, 1202, cluster_visible_bitvector);
	match_assert(THIS_FILE, 1203, subcluster_visible_count);
	match_assert(THIS_FILE, 1204, subcluster_visible_bitvector);

	match_assert(THIS_FILE, 1206, structure->clusters.count <= maximum_cluster_count);

	csmemset(cluster_visible_bitvector, 0, BIT_VECTOR_SIZE_IN_LONGS(maximum_cluster_count) * sizeof(long));

	for (region_cluster_index = 0; region_cluster_index < render_visibility.region.cluster_count; region_cluster_index++)
	{
		visibility_cluster const *region_cluster = visibility_region_get_cluster(&render_visibility.region, region_cluster_index);
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, region_cluster->cluster_index, structure_cluster);
		bool any_subcluster_visible = false;

		if (subcluster_bitvector_count + cluster->subclusters.count < maximum_subcluster_visible_bitvector_count)
		{
			for (long subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
			{
				structure_subcluster *subcluster = TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, structure_subcluster);
				bool subcluster_visible;

				if (render_use_full_pvs)
				{
					subcluster_visible = true;
				}
				else
				{
					subcluster_visible = visibility_region_test_box(&render_visibility.region, region_cluster_index, &subcluster->bounds, false);
				}

				BIT_VECTOR_SET_FLAG(subcluster_visible_bitvector, subcluster_bitvector_count + subcluster_index, subcluster_visible);
				any_subcluster_visible |= subcluster_visible;
			}
		}
		else
		{
			match_vwarn(THIS_FILE, 1245, false, "render_visibility_find_clusters: overflowed maximum_subcluster_visible_bitvector_count");
		}

		visible_cluster_indices[visible_cluster_count] = region_cluster->cluster_index;
		BIT_VECTOR_SET_FLAG(cluster_visible_bitvector, region_cluster->cluster_index, true);

		if (any_subcluster_visible)
		{
			visible_cluster_first_subcluster_bitvector_indices[visible_cluster_count] = subcluster_bitvector_count;
			subcluster_bitvector_count += cluster->subclusters.count;
		}
		else
		{
			visible_cluster_first_subcluster_bitvector_indices[visible_cluster_count] = NONE;
		}
		visible_cluster_count++;

		if (visible_cluster_count >= maximum_visible_cluster_count)
		{
			match_vwarn(THIS_FILE, 1267, false, "render_visibility_find_clusters: overflowed maximum_visible_cluster_count");
			break;
		}
	}

	match_assert(THIS_FILE, 1272, subcluster_bitvector_count <= maximum_subcluster_visible_bitvector_count);
	match_assert(THIS_FILE, 1273, visible_cluster_count <= maximum_visible_cluster_count);

	*subcluster_visible_count = subcluster_bitvector_count;

	return visible_cluster_count;
}

inline real_rectangle3d *real_rectangle3d_expand(real_rectangle3d const *bounds, real expansion, real_rectangle3d *result)
{
	result->x0 = bounds->x0 - expansion;
	result->x1 = bounds->x1 + expansion;
	result->y0 = bounds->y0 - expansion;
	result->y1 = bounds->y1 + expansion;
	result->z0 = bounds->z0 - expansion;
	result->z1 = bounds->z1 + expansion;

	return result;
}

/* Whether the shadow volume of a box can contain a sphere around the camera. */
static inline bool render_visibility_classify_point_in_shadow_volume(real_point3d const *camera_position, real tolerance, real_point3d const *light_position, real_rectangle3d const *bounds)
{
	real px = camera_position->x - light_position->x;
	real py = camera_position->y - light_position->y;
	real pz = camera_position->z - light_position->z;
	real x0 = bounds->x0 - light_position->x;
	real y0 = bounds->y0 - light_position->y;
	real z0 = bounds->z0 - light_position->z;
	real x1 = bounds->x1 - light_position->x;
	real y1 = bounds->y1 - light_position->y;
	real z1 = bounds->z1 - light_position->z;

	if (x0 <= 0.0f && y0 <= 0.0f && z0 <= 0.0f && x1 >= 0.0f && y1 >= 0.0f && z1 >= 0.0f)
	{
		return true;
	}

	if (x0 >= 0.0f && px + tolerance <= x0) return false;
	if (y0 >= 0.0f && py + tolerance <= y0) return false;
	if (z0 >= 0.0f && pz + tolerance <= z0) return false;
	if (x1 <= 0.0f && px - tolerance >= x1) return false;
	if (y1 <= 0.0f && py - tolerance >= y1) return false;
	if (z1 <= 0.0f && pz - tolerance >= z1) return false;

	if (x0 * y0 <= 0.0f && ((px + tolerance) * y0 - (py + tolerance) * x0) * x0 >= 0.0f) return false;
	if (x0 * y1 >= 0.0f && ((px + tolerance) * y1 - (py - tolerance) * x0) * x0 <= 0.0f) return false;
	if (x0 * z0 <= 0.0f && ((px + tolerance) * z0 - (pz + tolerance) * x0) * x0 >= 0.0f) return false;
	if (x0 * z1 >= 0.0f && ((px + tolerance) * z1 - (pz - tolerance) * x0) * x0 <= 0.0f) return false;
	if (y0 * z0 <= 0.0f && ((py + tolerance) * z0 - (pz + tolerance) * y0) * y0 >= 0.0f) return false;
	if (y0 * z1 >= 0.0f && ((py + tolerance) * z1 - (pz - tolerance) * y0) * y0 <= 0.0f) return false;
	if (x1 * y0 >= 0.0f && ((px - tolerance) * y0 - (py + tolerance) * x1) * x1 >= 0.0f) return false;
	if (x1 * y1 <= 0.0f && ((px - tolerance) * y1 - (py - tolerance) * x1) * x1 <= 0.0f) return false;
	if (x1 * z0 >= 0.0f && ((px - tolerance) * z0 - (pz + tolerance) * x1) * x1 >= 0.0f) return false;
	if (x1 * z1 <= 0.0f && ((px - tolerance) * z1 - (pz - tolerance) * x1) * x1 <= 0.0f) return false;
	if (y1 * z0 >= 0.0f && ((py - tolerance) * z0 - (pz + tolerance) * y1) * y1 >= 0.0f) return false;
	if (y1 * z1 <= 0.0f && ((py - tolerance) * z1 - (pz - tolerance) * y1) * y1 <= 0.0f) return false;

	return true;
}

/* Marks what the intersections of a light's region with the camera's region touch: once for what is lit and once for what casts shadows. */
class find_lit_or_shadow_casting_object_visitor
{
public:
	void initialize_debug_text()
	{
		m_debug_text[0] = 0;
	}

	void render_debug_text()
	{
		if (m_debug_text[0])
		{
			console_printf("%s", m_debug_text);
		}
	}

	void visit_object_index(long object_index, bool casts_shadows)
	{
		object_datum const *object = object_get(object_index);
		bool object_casts_shadow = !TEST_FLAG(object->object.flags, _object_shadowless_bit);
		bool should_test = m_find_lit ? object_unmarked_function(object_index) : (object_unmarked_function_secondary(object_index) && object_casts_shadow);

		{
			static profile_section profile_section_visibility_visit_object_index = { "visibility_visit_object_index", NONE, true };

			profile_enter(profile_section_visibility_visit_object_index);

			if (should_test)
			{
				real_point3d object_center;
				real radius;
				real_rectangle3d visible_bounds;

				object_get_bounding_sphere(object_index, &object_center, &radius);
				real_rectangle3d_expand(&render_visible_light.region.projections[m_projection_index]->volume.world_bounds, radius, &visible_bounds);

				if (point_in_rectangle3d(&object_center, &visible_bounds))
				{
					real_rectangle3d object_rectangle = *global_null_rectangle3d;
					bool visible = visibility_project_sphere(render_visible_light.region.projections[m_projection_index], &object_center, radius, &object_rectangle);
					long index;

					if (!m_find_lit)
					{
						object_rectangle.z0 = REAL_MIN;
					}

					if (visible)
					{
						for (index = 0; index < m_intersection_count; index++)
						{
							visibility_volume_intersection *intersection = &m_intersections[index];

							if (rectangle_intersects_rectangle3d(&object_rectangle, &intersection->intersection_bounds))
							{
								if (m_find_lit)
								{
									real_rectangle3d_enclose_rectangle(&intersection->lit_bounds, &object_rectangle);
									real_rectangle2d_clamp_bounds((real_rectangle2d *)&intersection->lit_bounds, &render_visible_light.region.projections[0]->volume.frustum_bounds);
								}

								if (object_unmarked_function_secondary(object_index))
								{
									if (m_find_lit)
									{
										object_mark_function(object_index);
										global_profile_objects_lit++;
									}
									object_mark_function_secondary(object_index);
									global_profile_objects_shadow_casting++;

									if (render_visible_light.object_count < MAXIMUM_LIT_OBJECTS)
									{
										long lit_object_index = render_visible_light.object_count++;

										render_visible_light.object_indices[lit_object_index] = object_index;
										if (m_find_lit)
										{
											BIT_VECTOR_SET_FLAG(render_visible_light.object_lit_bitvector, lit_object_index, true);
										}
										if (casts_shadows && m_casts_shadows)
										{
											BIT_VECTOR_SET_FLAG(render_visible_light.object_shadow_casting_bitvector, lit_object_index, true);
										}

										{
											real_rectangle3d object_bounds;
											bool carmack_reverse;

											set_real_rectangle3d(&object_bounds, object_center.x - radius, object_center.x + radius, object_center.y - radius, object_center.y + radius, object_center.z - radius, object_center.z + radius);
											carmack_reverse = render_visibility_classify_point_in_shadow_volume(&render_visibility.projection.basis_to_world.origin, k_carmack_reverse_near_plane_distance, &render_visible_light.projections[0].basis_to_world.origin, &object_bounds);
											BIT_VECTOR_SET_FLAG(render_visible_light.object_carmack_reverse_bitvector, lit_object_index, carmack_reverse);
										}
									}
									else
									{
										match_vwarn(THIS_FILE, 1477, false, "exceeded MAXIMUM_LIT_OBJECTS");
										return;
									}
								}
								else if (m_find_lit)
								{
									match_vwarn(THIS_FILE, 1485, false, "visit_object_index() is angry");
								}
								break;
							}
						}
					}
				}
			}

			profile_exit(profile_section_visibility_visit_object_index);
		}
	}

	void visit_subcluster(long cluster_index, long subcluster_index, long region_cluster_index, bool casts_shadows)
	{
		structure_bsp *structure = global_structure_bsp_get();
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		structure_subcluster *subcluster = TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, structure_subcluster);
		long lit_cluster_index = render_visibility_get_lit_cluster_num(region_cluster_index);
		bool already_marked = !m_find_lit && BIT_VECTOR_TEST_FLAG(render_visible_light.subcluster_shadow_casting_bitvector, render_visible_light.cluster_first_subcluster_indices[lit_cluster_index] + subcluster_index);
		real_rectangle3d projected_bounds;

		{
			static profile_section profile_section_visibility_visit_subcluster = { "visibility_visit_subcluster", NONE, true };

			profile_enter(profile_section_visibility_visit_subcluster);

			if (!already_marked)
			{
				bool visible = false;
				real_point3d edges[k_edges_per_cube_count][2];

				if (rectangle_intersects_rectangle3d(&subcluster->bounds, &render_visible_light.region.projections[m_projection_index]->volume.world_bounds))
				{
					rectangle3d_build_edges(&subcluster->bounds, k_edges_per_cube_count, edges);
					visible = visibility_project_connected_points_clipped(render_visible_light.region.projections[m_projection_index], 0.0f, edges[0], k_edges_per_cube_count * 2, NULL, NULL, 0, &projected_bounds, true, true, false);

					if (visible)
					{
						for (long index = 0; index < m_intersection_count; index++)
						{
							visibility_volume_intersection *intersection = &m_intersections[index];
							bool bounds_intersect;

							if (m_find_lit)
							{
								bounds_intersect = rectangle_intersects_rectangle3d(&projected_bounds, &intersection->intersection_bounds);
							}
							else
							{
								projected_bounds.z0 = REAL_MIN;
								bounds_intersect = rectangle_intersects_rectangle3d(&projected_bounds, &intersection->lit_bounds);
							}

							if (bounds_intersect)
							{
								bool intersects = true;

								if (visibility_perform_final_checks)
								{
									if (m_find_lit)
									{
										real_rectangle3d camera_bounds;

										visibility_project_box(&render_visibility.projection, &subcluster->bounds, &camera_bounds);
										intersects = rectangle_intersects_rectangle2d(&render_visibility.projection.volume.frustum_bounds, (real_rectangle2d *)&camera_bounds);
									}
									else if (intersection->projected_points_convex_hull_count >= 3)
									{
										intersects = convex_hull2d_intersects_box2d(intersection->projected_points_convex_hull_count, intersection->project_points_convex_hull, (real_rectangle2d *)&projected_bounds);
									}
								}

								if (intersects)
								{
									if (visibility_debug_subcluster_lighting_text_list)
									{
										bool listed = m_find_lit ?
											BIT_VECTOR_TEST_FLAG(render_visible_light.subcluster_lit_bitvector, render_visible_light.cluster_first_subcluster_indices[lit_cluster_index] + subcluster_index) :
											BIT_VECTOR_TEST_FLAG(render_visible_light.subcluster_shadow_casting_bitvector, render_visible_light.cluster_first_subcluster_indices[lit_cluster_index] + subcluster_index);

										listed = false;
										if (!listed && strlen(m_debug_text) < sizeof(m_debug_text) - 32)
										{
											csnzappendf(m_debug_text, sizeof(m_debug_text), "%c(%d %d %d %d),", m_find_lit ? 'l' : 's', cluster_index, subcluster_index, region_cluster_index, m_projection_index);
										}
									}

									if (m_find_lit)
									{
										real_rectangle3d_enclose_rectangle(&intersection->lit_bounds, &projected_bounds);
										real_rectangle2d_clamp_bounds((real_rectangle2d *)&intersection->lit_bounds, &render_visible_light.region.projections[0]->volume.frustum_bounds);
									}

									if (visibility_debug_subcluster_lighting)
									{
										long debug_subcluster_index = system_milliseconds() / 600 % 12;

										if (!visibility_debug_subcluster_cycle)
										{
											debug_subcluster_index = subcluster_index;
										}
										else
										{
											console_printf("%d", debug_subcluster_index);
										}

										if (subcluster_index == debug_subcluster_index)
										{
											if (m_find_lit)
											{
												OLD_render_debug_box_outline(false, &subcluster->bounds, &global_real_argb_color_table[subcluster_index % 13 + 3]);
											}
											else
											{
												OLD_render_debug_box_outline(false, &subcluster->bounds, &global_real_argb_color_table[2]);
											}
										}
									}

									if (m_find_lit)
									{
										BIT_VECTOR_SET_FLAG(render_visible_light.subcluster_lit_bitvector, render_visible_light.cluster_first_subcluster_indices[lit_cluster_index] + subcluster_index, true);
									}
									if (casts_shadows && m_casts_shadows)
									{
										BIT_VECTOR_SET_FLAG(render_visible_light.subcluster_shadow_casting_bitvector, render_visible_light.cluster_first_subcluster_indices[lit_cluster_index] + subcluster_index, true);
									}

									{
										bool carmack_reverse = render_visibility_classify_point_in_shadow_volume(&render_visibility.projection.basis_to_world.origin, k_carmack_reverse_near_plane_distance, &render_visible_light.projections[0].basis_to_world.origin, &subcluster->bounds);
										BIT_VECTOR_SET_FLAG(render_visible_light.subcluster_carmack_reverse_bitvector, render_visible_light.cluster_first_subcluster_indices[lit_cluster_index] + subcluster_index, carmack_reverse);
									}
									break;
								}
							}
						}
					}
				}
			}

			profile_exit(profile_section_visibility_visit_subcluster);
		}
	}

	visibility_volume_intersection *m_intersections;
	long m_intersection_count;
	long m_projection_index;
	bool m_casts_shadows;
	bool m_find_lit;
	char m_debug_text[256];
};

inline void visibility_cluster_visit_contents(long region_cluster_index, find_lit_or_shadow_casting_object_visitor &visitor, bool visit_subclusters, bool visit_objects)
{
	visibility_cluster const *region_cluster = visibility_region_get_cluster(&render_visible_light.region, region_cluster_index);
	long object_index;
	long state;

	if (visitor.m_find_lit || visit_objects)
	{
		for (object_index = cluster_get_first_noncollideable_object(&state, region_cluster->cluster_index); object_index != NONE; object_index = cluster_get_next_noncollideable_object(&state))
		{
			visitor.visit_object_index(object_index, visit_objects);
		}

		for (object_index = cluster_get_first_collideable_object(&state, region_cluster->cluster_index); object_index != NONE; object_index = cluster_get_next_collideable_object(&state))
		{
			visitor.visit_object_index(object_index, visit_objects);
		}
	}

	if (visitor.m_find_lit || visit_subclusters)
	{
		structure_bsp *structure = global_structure_bsp_get();
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, region_cluster->cluster_index, structure_cluster);
		long subcluster_index;

		if (visibility_debug_subcluster_lighting_text_list)
		{
			visitor.initialize_debug_text();
		}

		for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
		{
			visitor.visit_subcluster(region_cluster->cluster_index, subcluster_index, region_cluster_index, visit_subclusters);
		}

		if (visibility_debug_subcluster_lighting_text_list)
		{
			visitor.render_debug_text();
		}
	}
}

static void render_visibility_find_lit_objects_in_region_cluster(long projection_index, long region_cluster_index, bool visit_subclusters, bool visit_objects, bool casts_shadows)
{
	visibility_cluster const *cluster = &render_visible_light.region.clusters[region_cluster_index];
	find_lit_or_shadow_casting_object_visitor visitor;

	visitor.m_intersections = &render_visible_light.region.intersections[cluster->first_intersection_indices[projection_index]];
	visitor.m_intersection_count = cluster->intersection_counts[projection_index];
	visitor.m_casts_shadows = casts_shadows;
	visitor.m_projection_index = projection_index;
	visitor.m_find_lit = true;

	visibility_cluster_visit_contents(region_cluster_index, visitor, visit_subclusters, visit_objects);
}

static void render_visibility_find_shadow_casting_objects_in_region_cluster(long projection_index, long region_cluster_index, bool visit_subclusters, bool visit_objects)
{
	find_lit_or_shadow_casting_object_visitor visitor;

	visitor.m_intersections = &render_visible_light.region.intersections[render_visible_light.projection_first_intersection_indices[projection_index]];
	visitor.m_intersection_count = render_visible_light.projection_intersection_counts[projection_index];
	visitor.m_casts_shadows = true;
	visitor.m_projection_index = projection_index;
	visitor.m_find_lit = false;

	if (render_visible_light.projection_intersection_counts[projection_index] > 0)
	{
		visibility_cluster_visit_contents(region_cluster_index, visitor, visit_subclusters, visit_objects);
	}
}

void visibility_profile_display(char *buffer)
{
	long intersection_count = 0;

	for (long projection_index = 0; projection_index < render_visible_light.region.projection_count; projection_index++)
	{
		intersection_count += render_visible_light.projection_intersection_counts[projection_index];
	}

	sprintf(buffer + strlen(buffer), "vis c_vol %d l_vol %d int_cnt %d|n", render_visibility.region.volume_count, render_visible_light.region.volume_count, intersection_count);
}

bool render_visibility_box_should_be_carmack_reverse(real_point3d const *point, real_rectangle3d const *bounds)
{
	return render_visibility_classify_point_in_shadow_volume(&render_visibility.projection.basis_to_world.origin, k_carmack_reverse_near_plane_distance, point, bounds);
}

void render_visibility_reset_visible_clusters_for_frame(void)
{
	csmemset(render_visibility.frame_cluster_bitvector, 0, sizeof(render_visibility.frame_cluster_bitvector));
}

void render_visibility_add_current_visible_clusters_to_frame_visible_clusters(void)
{
	for (long index = 0; index < NUMBEROF(render_visibility.frame_cluster_bitvector); index++)
	{
		render_visibility.frame_cluster_bitvector[index] |= render_visibility.cluster_bitvector[index];
	}
}

bool render_visibility_location_visible_in_frame(location const *location)
{
	match_assert(THIS_FILE, 1844, location!=NULL);

	return BIT_VECTOR_TEST_FLAG(render_visibility.frame_cluster_bitvector, location->cluster_index);
}

