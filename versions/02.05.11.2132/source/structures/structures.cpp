/* ---------- headers */

#include "cseries/cseries.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_debug.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "cache/cache_files.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "scenario/sky_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_detail_objects.h"
#include "structures/structure_runtime_decals.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\structures\\structures.cpp"

enum
{
	NUMBER_OF_VERTICES_PER_TRIANGLE = 3
};

#define STRUCTURE_TEST_VECTOR_STEP (1.0f / 4096.0f)

/* ---------- prototypes */

static short structure_clusters_in_sphere_recursive(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices);

/* ---------- globals */

bool debug_fog_planes;
bool debug_structure_sampling;

static struct
{
	bool initialized;
	bool cluster_marker_initialized;
	long cluster_marker;
	long cluster_magic_numbers[MAXIMUM_CLUSTERS_PER_STRUCTURE];
} structure_globals;

/* ---------- code */

void structures_initialize(void)
{
	structure_detail_objects_initialize();
	structure_decals_initialize();
}

void structures_initialize_for_new_map(void)
{
	structure_detail_objects_initialize_for_new_map();
	structure_decals_initialize_for_new_map();
}

void structures_dispose_from_old_map(void)
{
	structure_decals_dispose_from_old_map();
	structure_detail_objects_dispose_from_old_map();
}

void structures_dispose(void)
{
	structure_decals_dispose();
	structure_detail_objects_dispose();
}

bool sphere_intersects_cluster_portal(structure_bsp *structure, short portal_index, real_point3d const *point, real radius)
{
	cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
	real planar_distance = plane3d_distance_to_point(
		TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d),
		point);

	if (fabs(planar_distance) < radius)
	{
		if (distance_squared3d(point, &portal->centroid) < (radius + portal->bounding_radius) * (radius + portal->bounding_radius))
		{
			real_point2d projected_points[MAXIMUM_VERTICES_PER_CLUSTER_PORTAL];
			real_point3d projected_centroid3d;
			real_point2d projected_centroid2d;
			short vertex_index;
			real projected_radius;
			real_plane3d *cluster_portal_plane = TAG_BLOCK_GET_ELEMENT(&global_bsp3d_get()->planes, portal->plane_index, real_plane3d);
			short projection = projection_from_vector3d(&cluster_portal_plane->n);
			bool sign = projection_sign_from_vector3d(&cluster_portal_plane->n, projection);

			point_from_line3d(point, &cluster_portal_plane->n, (-planar_distance), &projected_centroid3d);
			project_point3d(&projected_centroid3d, projection, sign, &projected_centroid2d);

			for (vertex_index = 0; vertex_index < portal->vertices.count; vertex_index++)
			{
				project_point3d(
					TAG_BLOCK_GET_ELEMENT(&portal->vertices, vertex_index, real_point3d),
					projection,
					sign,
					&projected_points[vertex_index]);
			}

			projected_radius = square_root(radius * radius - planar_distance * planar_distance);

			if (convex_hull2d_test_circle((short)portal->vertices.count, projected_points, &projected_centroid2d, projected_radius))
			{
				return true;
			}
		}
	}

	return false;
}

short structure_clusters_in_sphere(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices)
{
	short intersected_count = 0;

	match_assert(THIS_FILE, 137, position);
	match_assert(THIS_FILE, 138, radius>=0.f);
	match_assert(THIS_FILE, 139, maximum_count>0);
	match_assert(THIS_FILE, 140, intersected_indices);

	if (cluster_index != NONE)
	{
		if (radius > 0.0f)
		{
			structure_cluster_marker_begin();
			intersected_count = structure_clusters_in_sphere_recursive(
				cluster_index,
				position,
				radius,
				maximum_count,
				intersected_indices);
			structure_cluster_marker_end();
		}
		else if (maximum_count > 0)
		{
			intersected_count = 1;
			*intersected_indices = cluster_index;
		}
	}

	return intersected_count;
}

static short structure_clusters_in_sphere_recursive(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices)
{
	short portal_index_index;
	short result_count = 0;
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

	if (maximum_count-- > 0)
	{
		*intersected_indices++ = cluster_index;
	}

	structure_cluster_mark(cluster_index);
	result_count++;

	for (portal_index_index = 0; portal_index_index < cluster->portal_indices.count; portal_index_index++)
	{
		short portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, portal_index_index, short);
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
		short next_cluster_index = portal->cluster_indices[0] == cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

		if (structure_cluster_unmarked(next_cluster_index) &&
			sphere_intersects_cluster_portal(structure, portal_index, position, radius))
		{
			short count = structure_clusters_in_sphere_recursive(
				next_cluster_index,
				position,
				radius,
				maximum_count,
				intersected_indices);

			result_count += count;
			maximum_count -= count;
			intersected_indices += count;
		}
	}

	return result_count;
}

short structure_clusters_in_cone(short position_cluster_index, real_point3d const *position, real_vector3d const *direction, real distance, real sine, real cosine, short maximum_cluster_count, short *cluster_indices)
{
	short cluster_count = 0;

	structure_cluster_marker_begin();

	{
		structure_bsp *structure = global_structure_bsp_get();
		short cluster_stack[MAXIMUM_CLUSTERS_PER_STRUCTURE];
		short stack_depth = 0;

		structure_cluster_mark(position_cluster_index);
		match_assert(THIS_FILE, 226, stack_depth<MAXIMUM_CLUSTERS_PER_STRUCTURE);
		cluster_stack[stack_depth++] = position_cluster_index;

		while (stack_depth > 0 && cluster_count < maximum_cluster_count)
		{
			short portal_index_index;
			short cluster_index = cluster_stack[--stack_depth];
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

			cluster_indices[cluster_count++] = cluster_index;

			for (portal_index_index = 0; portal_index_index < cluster->portal_indices.count; portal_index_index++)
			{
				short portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, portal_index_index, short);
				cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
				short next_cluster_index = portal->cluster_indices[0] == cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

				if (structure_cluster_unmarked(next_cluster_index) &&
					sphere_intersects_cone3d(&portal->centroid, portal->bounding_radius, position, direction, distance, sine, cosine))
				{
					structure_cluster_mark(next_cluster_index);
					match_assert(THIS_FILE, 248, stack_depth<MAXIMUM_CLUSTERS_PER_STRUCTURE);
					cluster_stack[stack_depth++] = next_cluster_index;
				}
			}
		}
	}

	structure_cluster_marker_end();

	return cluster_count;
}

void structure_cluster_marker_begin(void)
{
	match_assert(THIS_FILE, 262, !structure_globals.cluster_marker_initialized);
	structure_globals.cluster_marker++;
	structure_globals.cluster_marker_initialized = true;
}

bool structure_cluster_unmarked(short cluster_index)
{
	match_assert(THIS_FILE, 273, structure_globals.cluster_marker_initialized);
	match_assert(THIS_FILE, 274, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (structure_globals.cluster_magic_numbers[cluster_index] != structure_globals.cluster_marker)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool structure_cluster_mark(short cluster_index)
{
	match_assert(THIS_FILE, 289, structure_globals.cluster_marker_initialized);
	match_assert(THIS_FILE, 290, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (structure_globals.cluster_magic_numbers[cluster_index] != structure_globals.cluster_marker)
	{
		structure_globals.cluster_magic_numbers[cluster_index] = structure_globals.cluster_marker;
		return true;
	}
	else
	{
		return false;
	}
}

void structure_cluster_marker_end(void)
{
	match_assert(THIS_FILE, 307, structure_globals.cluster_marker_initialized);
	structure_globals.cluster_marker_initialized = false;
}

bool structure_render_surface_from_point_and_leaf(real_point3d const *point, long leaf_index, long plane_index, long *out_lightmap_index, long *out_cluster_index, long *out_part_index, long *out_part_strip_index, long *out_lightmap_triangle_index, real *s, real *t)
{
	long surface_reference_index;
	bool success = false;
	structure_bsp *structure = global_structure_bsp_get();
	structure_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index, structure_leaf);

	*out_lightmap_index = 0;
	*out_cluster_index = leaf->cluster_index;

	if (debug_structure_sampling)
	{
		OLD_render_debug_point(false, point, 0.1f, global_real_argb_cyan);
	}

	for (surface_reference_index = leaf->first_surface_reference_index;
		surface_reference_index < leaf->surface_reference_count + leaf->first_surface_reference_index;
		surface_reference_index++)
	{
		structure_surface_reference *reference = TAG_BLOCK_GET_ELEMENT(&structure->surface_references, surface_reference_index, structure_surface_reference);

		if (reference->bsp3d_node_index != NONE)
		{
			small_bsp3d_node *node = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.nodes, reference->bsp3d_node_index, small_bsp3d_node);

			if (node->plane_index == plane_index || debug_structure_sampling)
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, leaf->cluster_index, structure_cluster);

				if (structure_bsp_cluster_data_available(cluster))
				{
					structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
					byte winding;
					long vertex_order[NUMBER_OF_VERTICES_PER_TRIANGLE];
					long lightmap_index;
					long local_part_index;
					long vertex_index;
					real_point3d points[NUMBER_OF_VERTICES_PER_TRIANGLE];
					long strip_triangle_index;
					word *triangle_strip_indices = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.strip_indices, reference->strip_index, word);
					bool triangle_is_valid = false;

					structure_bsp_find_material_for_strip_index(structure, leaf->cluster_index, reference->strip_index, &lightmap_index, &local_part_index, &strip_triangle_index);

					winding = (byte)(strip_triangle_index & 1);
					vertex_order[0] = winding != 0;
					vertex_order[1] = winding == 0;
					vertex_order[2] = 2;

					if (cluster_data->geometry.raw_vertices.count > 0)
					{
						for (vertex_index = 0; vertex_index < NUMBER_OF_VERTICES_PER_TRIANGLE; vertex_index++)
						{
							points[vertex_index] = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.raw_vertices, triangle_strip_indices[vertex_order[vertex_index]], geometry_vertex)->position;
						}

						triangle_is_valid = true;
					}
					else
					{
						triangle_is_valid = true;

						for (vertex_index = 0; vertex_index < NUMBER_OF_VERTICES_PER_TRIANGLE; vertex_index++)
						{
							triangle_is_valid = triangle_is_valid && rasterizer_debug_get_cluster_vertex_position(cluster, cluster_data, triangle_strip_indices[vertex_order[vertex_index]], &points[vertex_index]);
						}
					}

					if (triangle_is_valid)
					{
						if (!success && point_in_triangle3d(point, &points[0], &points[1], &points[2], s, t))
						{
							*out_part_strip_index = strip_triangle_index;
							*out_lightmap_triangle_index = reference->lightmap_triangle_index;
							*out_lightmap_index = lightmap_index;
							*out_part_index = local_part_index;
							success = true;

							if (debug_structure_sampling)
							{
								OLD_render_debug_triangle(true, &points[0], &points[1], &points[2], global_real_argb_blue);
							}
							else
							{
								break;
							}
						}
						else if (debug_structure_sampling)
						{
							OLD_render_debug_triangle(true, &points[0], &points[1], &points[2], node->plane_index == plane_index ? global_real_argb_green : global_real_argb_red);
						}
					}
				}
			}
		}
	}

	return success;
}

bool structure_test_vector(real_point3d const *p, real_vector3d const *v, real_point3d *collision_point, bool require_lightmap, long *lightmap_index, long *cluster_index, long *part_index, long *part_strip_index, long *lightmap_triangle_index, real *s, real *t)
{
	unsigned long structure_test_flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit);
	collision_result collision;
	bool done;
	bool found = false;

	match_assert(THIS_FILE, 481, p);
	match_assert(THIS_FILE, 482, v);
	match_assert(THIS_FILE, 483, cluster_index);
	match_assert(THIS_FILE, 484, part_index);
	match_assert(THIS_FILE, 485, part_strip_index);
	match_assert(THIS_FILE, 486, s);
	match_assert(THIS_FILE, 487, t);

	*collision_point = *p;

	do
	{
		done = true;

		collision_log_begin_user(THIS_FILE, 496, _collision_user_structure_lighting);

		if (collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit), collision_point, v, NONE, &collision))
		{
			*collision_point = collision.point;

			if (structure_render_surface_from_point_and_leaf(collision_point, collision.location.leaf_index, collision.plane_designator & SHORT_MAX, lightmap_index, cluster_index, part_index, part_strip_index, lightmap_triangle_index, s, t)
				&& (!require_lightmap || global_structure_lightmap_get()))
			{
				found = true;
			}

			if (!found && TEST_FLAG(collision.flags, _collision_surface_two_sided_bit))
			{
				point_from_line3d(collision_point, v, STRUCTURE_TEST_VECTOR_STEP, collision_point);
				done = false;
			}
		}

		collision_log_end_user(THIS_FILE, 517);
	}
	while (!done);

	return found;
}

long structure_get_planar_fog_definition_index(structure_bsp const *structure, short cluster_index, bool get_fog_from_sky)
{
	long definition_index = NONE;

	if (cluster_index != NONE)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

		if (get_fog_from_sky)
		{
			sky *sky_definition = scenario_get_sky(0);

			if (sky_definition)
			{
				definition_index = sky_definition->indoor_fog_plane.index;
			}
		}
		else if (cluster->fog_designator != NONE)
		{
			short region_index;

			if (cluster->fog_designator & FLAG(_cluster_fog_designator_plane_bit))
			{
				region_index = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit), structure_fog_plane)->region_index;
			}
			else
			{
				region_index = cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit);
			}

			if (region_index != NONE)
			{
				structure_fog_region *region = TAG_BLOCK_GET_ELEMENT(&structure->fog_regions, region_index, structure_fog_region);

				if (region->fog_palette_index != NONE)
				{
					structure_fog_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&structure->fog_palette, region->fog_palette_index, structure_fog_palette_entry);

					definition_index = palette_entry->fog.index;
				}
			}
		}
	}

	return definition_index;
}

bool structure_get_sky(long cluster_index, long *visible_sky_index)
{
	scenario *scenario = global_scenario_get();
	structure_bsp *structure = global_structure_bsp_get();
	bool success = false;

	match_assert(THIS_FILE, 588, visible_sky_index);

	*visible_sky_index = NONE;

	if (cluster_index != NONE)
	{
		sky *sky_definition;

		*visible_sky_index = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster)->visible_sky_index;

		if (*visible_sky_index == NONE && TEST_FLAG(scenario->flags, _scenario_always_draw_sky_bit) && scenario->sky_references.count > 0)
		{
			*visible_sky_index = 0;
		}

		sky_definition = scenario_get_sky((short)*visible_sky_index);

		if (sky_definition && sky_definition->model.index != NONE)
		{
			success = true;
		}
	}

	return success;
}

void structure_get_planar_fog(short cluster_index, render_fog *fog)
{
	match_assert(THIS_FILE, 621, fog);

	fog->planar_mode = _render_fog_planar_mode_none;
	fog->fog_definition_flags = 0;
	fog->screen = NULL;

	if (render_fog_enabled)
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();
		long definition_index = structure_get_planar_fog_definition_index(structure_bsp, cluster_index, false);
		bool is_sky_fog = false;

		if (definition_index == NONE)
		{
			definition_index = structure_get_planar_fog_definition_index(structure_bsp, cluster_index, true);
			is_sky_fog = true;
		}

		if (definition_index != NONE)
		{
			struct structure_bsp *structure = global_structure_bsp_get();
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
			fog_definition *definition = fog_definition_get(definition_index);

			if (is_sky_fog)
			{
				fog->runtime_flags |= FLAG(_render_fog_runtime_screen_use_sky_interpolator_bit);
				fog->fog_definition_flags = (word)definition->flags;
				fog->screen = &definition->screen;
			}
			else
			{
				if (cluster->fog_designator & FLAG(_cluster_fog_designator_plane_bit))
				{
					real offset_scale = 0.0f;
					real offset;

					fog->planar_mode = _render_fog_planar_mode_surface;
					fog->plane = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit), structure_fog_plane)->plane;
					offset = offset_scale * definition->animation_distance;
					fog->plane.d += offset;
					scale_vector3d(&fog->plane.n, offset, &fog->planar_eye_offset);
				}
				else
				{
					fog->planar_mode = _render_fog_planar_mode_immersed;
				}

				fog->planar_color = definition->color;
				fog->planar_maximum_density = definition->maximum_density;
				fog->planar_maximum_depth = definition->maximum_depth;
				fog->planar_maximum_distance = definition->maximum_distance;
				fog->fog_definition_flags = (word)definition->flags;
				fog->screen = &definition->screen;
			}
		}
	}
}

void render_debug_fog_planes(void)
{
	if (debug_fog_planes)
	{
		if (render.fog.planar_mode == _render_fog_planar_mode_surface && render.camera_cluster_index != NONE)
		{
			structure_bsp *structure = global_structure_bsp_get();
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, render.camera_cluster_index, structure_cluster);
			structure_fog_plane *plane = TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, cluster->fog_designator & MASK(_cluster_fog_designator_plane_bit), structure_fog_plane);
			short vertex_index;

			for (vertex_index = 0; vertex_index < plane->vertices.count; vertex_index++)
			{
				real_point3d offset_vertex;
				real_point3d next_offset_vertex;
				short next_vertex_index = (vertex_index + 1) % plane->vertices.count;
				real_point3d *vertex = TAG_BLOCK_GET_ELEMENT(&plane->vertices, vertex_index, real_point3d);
				real_point3d *next_vertex = TAG_BLOCK_GET_ELEMENT(&plane->vertices, next_vertex_index, real_point3d);

				point_from_line3d(vertex, &plane->plane.n, -render.fog.planar_maximum_distance, &offset_vertex);
				point_from_line3d(next_vertex, &plane->plane.n, -render.fog.planar_maximum_distance, &next_offset_vertex);
				OLD_render_debug_line(true, vertex, next_vertex, global_real_argb_white);
				OLD_render_debug_line(true, &offset_vertex, &next_offset_vertex, global_real_argb_black);
				OLD_render_debug_line_shaded(true, vertex, &offset_vertex, global_real_argb_white, global_real_argb_black);
				OLD_render_debug_line_shaded(true, next_vertex, &next_offset_vertex, global_real_argb_white, global_real_argb_black);
			}
		}
	}
}
