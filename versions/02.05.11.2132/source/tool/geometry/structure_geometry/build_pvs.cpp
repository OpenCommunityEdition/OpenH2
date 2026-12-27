/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/progress.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/structure_geometry/build_pvs.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE "geometry\\structure_geometry\\build_pvs.cpp"

enum
{
	MAXIMUM_VERTICES_PER_PORTAL_SECTION = 256,
	MAXIMUM_CLUSTERS_PER_PVS = 65536
};

#define PORTAL_CLIP_EPSILON 0.001f
#define PORTAL_CLIP_PLANE_SLOP 0.01f
#define PORTAL_CLIP_VERTEX_EPSILON (1.0f / 4096.0f)

/* ---------- types */

/* The part of a cluster portal that can be seen. */
struct portal_section
{
	long plane_index;
	short cluster_indices[2];
	short direction;                              /* 1: we look along the normal of the plane, -1: against it */
	short vertex_count;
	real_point3d vertices[MAXIMUM_VERTICES_PER_PORTAL_SECTION];
};

/* ---------- prototypes */

static void portal_section_from_portal(cluster_portal const *portal, portal_section *section, short direction);
static void build_pvs_row(structure_bsp *structure, short cluster_index, real maximum_distance);
static void build_pvs_traverse(structure_bsp *structure, unsigned long *visited_clusters, unsigned long *pvs, long cluster_index, portal_section const *source_section, portal_section const *last_section, real maximum_distance);
static bool clip_portal_to_portals(structure_bsp const *structure, portal_section const *portal0, portal_section const *portal1, portal_section const *section, portal_section *result);
static bool clip_portal_to_portal_edge_and_vertex(portal_section const *edge_portal, short edge_index, portal_section const *vertex_portal, short vertex_index, portal_section *section);
static bool clip_portal_by_plane(portal_section const *section, real_plane3d const *plane, portal_section *result);
static real portals_inside_distance(portal_section const *portal0, portal_section const *portal1, real distance);
static void commute_pvs(structure_bsp *structure);

/* ---------- code */

bool build_pvs(structure_bsp *structure)
{
	profile_function_enter(build_pvs);
	short cluster_index;

	tool_tag_data_resize(THIS_FILE, 124, &structure->cluster_data, structure->clusters.count*BIT_VECTOR_SIZE_IN_BYTES(structure->clusters.count));
	progress_new("building pvs");

	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

		progress_update(cluster_index, structure->clusters.count);
		build_pvs_row(structure, cluster_index, REAL_MAX);
	}

	progress_done();
	commute_pvs(structure);
	profile_function_exit(build_pvs);

	return true;
}

bool build_sky_visibility(structure_bsp *structure)
{
	long cluster_index;
	long visible_cluster_index;

	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		unsigned long *pvs = structure_bsp_get_cluster_pvs(structure, (short)cluster_index);

		cluster->visible_sky_index = cluster->sky_index;

		for (visible_cluster_index = 0; visible_cluster_index < structure->clusters.count; visible_cluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(pvs, visible_cluster_index))
			{
				structure_cluster *visible_cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, visible_cluster_index, structure_cluster);

				if (visible_cluster->sky_index != NONE)
				{
					if (cluster->visible_sky_index != NONE && cluster->visible_sky_index != visible_cluster->sky_index)
					{
						error(_error_silent, "### WARNING: cluster %d can see more than one sky (#%d and #%d)", cluster->visible_sky_index, visible_cluster->sky_index);
					}
					else
					{
						cluster->visible_sky_index = visible_cluster->sky_index;
					}
				}
			}
		}
	}

	return true;
}

static void portal_section_from_portal(cluster_portal const *portal, portal_section *section, short direction)
{
	match_assert(THIS_FILE, 166, portal->vertices.count<MAXIMUM_VERTICES_PER_PORTAL_SECTION);

	section->plane_index = portal->plane_index;
	section->cluster_indices[0] = portal->cluster_indices[0];
	section->cluster_indices[1] = portal->cluster_indices[1];
	section->vertex_count = (short)portal->vertices.count;
	section->direction = direction;
	csmemcpy(section->vertices, portal->vertices.address, section->vertex_count * sizeof(real_point3d));
}

static void build_pvs_row(structure_bsp *structure, short cluster_index, real maximum_distance)
{
	unsigned long visited_clusters[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_PVS)];
	unsigned long *pvs = structure_bsp_get_cluster_pvs(structure, cluster_index);
	structure_cluster *start_cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
	short source_portal_index;

	csmemset(pvs, 0, BIT_VECTOR_SIZE_IN_BYTES(structure->clusters.count));
	BIT_VECTOR_SET_FLAG(pvs, cluster_index, true);
	csmemset(visited_clusters, 0, BIT_VECTOR_SIZE_IN_BYTES(structure->clusters.count));
	BIT_VECTOR_SET_FLAG(visited_clusters, cluster_index, true);

	for (source_portal_index = 0; source_portal_index < start_cluster->portal_indices.count; source_portal_index++)
	{
		short source_cluster_portal_index = *TAG_BLOCK_GET_ELEMENT(&start_cluster->portal_indices, source_portal_index, short);
		cluster_portal *source_portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, source_cluster_portal_index, cluster_portal);
		real_plane3d start_plane = *TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, source_portal->plane_index, real_plane3d);
		long adjacent_cluster_index = source_portal->cluster_indices[0] == cluster_index ? source_portal->cluster_indices[1] : source_portal->cluster_indices[0];
		structure_cluster *adjacent_cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, adjacent_cluster_index, structure_cluster);
		portal_section start_portal_section;
		short portal_index;

		portal_section_from_portal(source_portal, &start_portal_section, source_portal->cluster_indices[0] == cluster_index ? 1 : -1);

		if (start_portal_section.direction == -1)
		{
			plane3d_negate(&start_plane, &start_plane);
		}

		BIT_VECTOR_SET_FLAG(pvs, adjacent_cluster_index, true);
		BIT_VECTOR_SET_FLAG(visited_clusters, adjacent_cluster_index, true);

		for (portal_index = 0; portal_index < adjacent_cluster->portal_indices.count; portal_index++)
		{
			short cluster_portal_index = *TAG_BLOCK_GET_ELEMENT(&adjacent_cluster->portal_indices, portal_index, short);
			cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, cluster_portal_index, cluster_portal);
			real_plane3d next_plane = *TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d);
			long next_cluster_index = portal->cluster_indices[0] == adjacent_cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

			if (portal->plane_index != source_portal->plane_index && next_cluster_index != cluster_index)
			{
				portal_section next_portal_section;
				portal_section clipped_start_portal;

				portal_section_from_portal(portal, &next_portal_section, portal->cluster_indices[0] == adjacent_cluster_index ? 1 : -1);

				if (next_portal_section.direction == 1)
				{
					plane3d_negate(&next_plane, &next_plane);
				}

				if (clip_portal_by_plane(&next_portal_section, &start_plane, &next_portal_section) && clip_portal_by_plane(&start_portal_section, &next_plane, &clipped_start_portal))
				{
					build_pvs_traverse(structure, visited_clusters, pvs, next_cluster_index, &clipped_start_portal, &next_portal_section, maximum_distance);
				}
			}
		}

		BIT_VECTOR_SET_FLAG(visited_clusters, adjacent_cluster_index, false);
	}
}

static void build_pvs_traverse(structure_bsp *structure, unsigned long *visited_clusters, unsigned long *pvs, long cluster_index, portal_section const *source_section, portal_section const *last_section, real maximum_distance)
{
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
	short portal_index;

	BIT_VECTOR_SET_FLAG(visited_clusters, cluster_index, true);
	BIT_VECTOR_SET_FLAG(pvs, cluster_index, true);

	for (portal_index = 0; portal_index < cluster->portal_indices.count; portal_index++)
	{
		short cluster_portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, portal_index, short);
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, cluster_portal_index, cluster_portal);
		long next_cluster_index = portal->cluster_indices[0] == cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

		if (portal->plane_index != last_section->plane_index && !BIT_VECTOR_TEST_FLAG(visited_clusters, next_cluster_index))
		{
			portal_section clipped_exit_portal;
			portal_section clipped_start_portal;

			portal_section_from_portal(portal, &clipped_exit_portal, portal->cluster_indices[0] == cluster_index ? 1 : -1);

			if (clip_portal_to_portals(structure, source_section, last_section, &clipped_exit_portal, &clipped_exit_portal))
			{
				bool visible;

				/* look back from the new portal to the source */
				clipped_exit_portal.direction = -clipped_exit_portal.direction;
				((portal_section *)last_section)->direction = -last_section->direction;
				visible = clip_portal_to_portals(structure, &clipped_exit_portal, last_section, source_section, &clipped_start_portal);
				((portal_section *)last_section)->direction = -last_section->direction;

				if (visible)
				{
					clipped_exit_portal.direction = -clipped_exit_portal.direction;

					if (portals_inside_distance(&clipped_start_portal, &clipped_exit_portal, maximum_distance))
					{
						build_pvs_traverse(structure, visited_clusters, pvs, next_cluster_index, &clipped_start_portal, &clipped_exit_portal, maximum_distance);
					}
				}
			}
		}
	}

	BIT_VECTOR_SET_FLAG(visited_clusters, cluster_index, false);
}

static bool clip_portal_to_portals(structure_bsp const *structure, portal_section const *portal0, portal_section const *portal1, portal_section const *section, portal_section *result)
{
	real_plane3d start_plane = *TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal0->plane_index, real_plane3d);
	real_plane3d pass_plane = *TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal1->plane_index, real_plane3d);
	short vertex_index0;
	short vertex_index1;

	if (portal0->direction == -1)
	{
		plane3d_negate(&start_plane, &start_plane);
	}

	if (portal1->direction == -1)
	{
		plane3d_negate(&pass_plane, &pass_plane);
	}

	match_vassert(THIS_FILE, 360, section->vertex_count+1<MAXIMUM_VERTICES_PER_PORTAL_SECTION, "matt needs to raise MAXIMUM_VERTICES_PER_PORTAL_SECTION.");

	if (!clip_portal_by_plane(section, &start_plane, result) || !clip_portal_by_plane(result, &pass_plane, result))
	{
		return false;
	}

	for (vertex_index0 = 0; vertex_index0 < portal0->vertex_count; vertex_index0++)
	{
		for (vertex_index1 = 0; vertex_index1 < portal1->vertex_count; vertex_index1++)
		{
			if (!clip_portal_to_portal_edge_and_vertex(portal0, vertex_index0, portal1, vertex_index1, result) ||
				!clip_portal_to_portal_edge_and_vertex(portal1, vertex_index1, portal0, vertex_index0, result))
			{
				return false;
			}
		}
	}

	return true;
}

static bool clip_portal_to_portal_edge_and_vertex(portal_section const *edge_portal, short edge_index, portal_section const *vertex_portal, short vertex_index, portal_section *section)
{
	real_plane3d plane;
	long next_edge_index;

	if (edge_portal->direction == 1)
	{
		next_edge_index = edge_index + 1 == edge_portal->vertex_count ? 0 : edge_index + 1;
	}
	else
	{
		next_edge_index = edge_index == 0 ? edge_portal->vertex_count - 1 : edge_index - 1;
	}

	if (plane3d_from_points(&plane, &edge_portal->vertices[edge_index], &edge_portal->vertices[next_edge_index], &vertex_portal->vertices[vertex_index]))
	{
		bool in_front;
		bool behind;
		short index;

		/* the first portal has to be behind the plane */
		behind = false;

		for (index = 0; index < edge_portal->vertex_count; index++)
		{
			real distance = plane3d_distance_to_point(&plane, &edge_portal->vertices[index]);

			if (distance > PORTAL_CLIP_EPSILON)
			{
				return true;
			}

			if (distance < -PORTAL_CLIP_EPSILON)
			{
				behind = true;
			}
		}

		if (!behind)
		{
			return true;
		}

		/* and the second one in front of it */
		in_front = false;

		for (index = 0; index < vertex_portal->vertex_count; index++)
		{
			real distance = plane3d_distance_to_point(&plane, &vertex_portal->vertices[index]);

			if (distance < -PORTAL_CLIP_EPSILON)
			{
				return true;
			}

			if (distance > PORTAL_CLIP_EPSILON)
			{
				in_front = true;
			}
		}

		if (!in_front)
		{
			return true;
		}

		match_vassert(THIS_FILE, 427, section->vertex_count<MAXIMUM_VERTICES_PER_PORTAL_SECTION, "matt needs to raise MAXIMUM_VERTICES_PER_PORTAL_SECTION.");

		return clip_portal_by_plane(section, &plane, section);
	}

	return true;
}

static bool clip_portal_by_plane(portal_section const *section, real_plane3d const *plane, portal_section *result)
{
	short vertex_count = section->vertex_count;
	real_plane3d offset_plane;

	offset_plane.n = plane->n;
	offset_plane.d = plane->d + PORTAL_CLIP_PLANE_SLOP;
	result->vertex_count = convex_polygon3d_clip_to_plane(vertex_count, section->vertices, &offset_plane, MAXIMUM_VERTICES_PER_PORTAL_SECTION, result->vertices, NULL, PORTAL_CLIP_VERTEX_EPSILON, false);

	if (result->vertex_count == NONE)
	{
		result->vertex_count = vertex_count;
	}

	if (result->vertex_count && section != result)
	{
		result->plane_index = section->plane_index;
		result->cluster_indices[0] = section->cluster_indices[0];
		result->cluster_indices[1] = section->cluster_indices[1];
		result->direction = section->direction;
	}

	return result->vertex_count > 0;
}

static real portals_inside_distance(portal_section const *portal0, portal_section const *portal1, real distance)
{
	short vertex_index0;
	short vertex_index1;

	for (vertex_index1 = 0; vertex_index1 < portal1->vertex_count; vertex_index1++)
	{
		for (vertex_index0 = 0; vertex_index0 < portal0->vertex_count; vertex_index0++)
		{
			if (distance3d(&portal1->vertices[vertex_index1], &portal0->vertices[vertex_index0]) < distance)
			{
				return true;
			}
		}
	}

	return false;
}

static void commute_pvs(structure_bsp *structure)
{
	short cluster_index0;
	short cluster_index1;

	for (cluster_index0 = 0; cluster_index0 < structure->clusters.count; cluster_index0++)
	{
		unsigned long *from_pvs = structure_bsp_get_cluster_pvs(structure, cluster_index0);

		for (cluster_index1 = 0; cluster_index1 < structure->clusters.count; cluster_index1++)
		{
			unsigned long *to_pvs = structure_bsp_get_cluster_pvs(structure, cluster_index1);

			if (BIT_VECTOR_TEST_FLAG(from_pvs, cluster_index1) && !BIT_VECTOR_TEST_FLAG(to_pvs, cluster_index0))
			{
				BIT_VECTOR_SET_FLAG(from_pvs, cluster_index1, false);
			}
		}
	}
}
