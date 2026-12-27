/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/progress.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "physics/collision_bsp_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/structure_geometry/build_pvs.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\build_pvs.cpp"

enum
{
	MAXIMUM_VERTICES_PER_PORTAL_SECTION = 256,
	MAXIMUM_CLUSTERS_PER_PVS = 512,
	MAXIMUM_CLUSTERS_PER_ROW = 65536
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
static bool portal_can_be_seen_through(structure_bsp *structure, long portal_index, long cluster_index, bool closed_doors, bool *affected_by_one_way_portal, bool *affected_by_door_portal);
static void build_pvs_row(structure_bsp *structure, short start_cluster_index, real maximum_distance, unsigned long *pvs_row, bool closed_doors, bool *affected_by_one_way_portal, bool *affected_by_door_portal, long k_cluster_count);
static void build_pvs_traverse(structure_bsp *structure, unsigned long *visited_clusters, unsigned long *pvs, long cluster_index, portal_section const *source_section, portal_section const *last_section, real maximum_distance, bool closed_doors, bool *affected_by_one_way_portal, bool *affected_by_door_portal, long k_cluster_count);
static bool clip_portal_to_portals(structure_bsp const *structure, portal_section const *portal0, portal_section const *portal1, portal_section const *section, portal_section *result);
static bool clip_portal_to_portal_edge_and_vertex(portal_section const *edge_portal, short edge_index, portal_section const *vertex_portal, short vertex_index, portal_section *section);
static bool clip_portal_by_plane(portal_section const *section, real_plane3d const *plane, portal_section *result);
static real portals_inside_distance(portal_section const *portal0, portal_section const *portal1, real distance);
static void commute_pvs(structure_bsp *structure, c_static_flags<MAXIMUM_CLUSTERS_PER_PVS> const *one_way_flags, c_static_flags<MAXIMUM_CLUSTERS_PER_PVS> const *door_flags);
static void add_sky_owner_clusters_to_pvs(structure_bsp *structure);

/* ---------- globals */

static profile_section build_pvs_section = { "build_pvs", NONE, true };

/* ---------- code */

bool build_pvs(structure_bsp *structure)
{
	bool success = true;

	profile_enter(build_pvs_section);

	{
		c_static_flags<MAXIMUM_CLUSTERS_PER_PVS> cluster_pvs_affected_by_one_way_portal;
		c_static_flags<MAXIMUM_CLUSTERS_PER_PVS> cluster_pvs_affected_by_door_portal;

		cluster_pvs_affected_by_one_way_portal.fill(structure->clusters.count, 0);
		cluster_pvs_affected_by_door_portal.fill(structure->clusters.count, 0);

		/* the visible clusters with open doors, and after them those with closed ones */
		long const k_bytes_per_long = 4;
		long pvs_total_bitvector_size_in_longs = 2 * structure->clusters.count * BIT_VECTOR_SIZE_IN_LONGS(structure->clusters.count);

		tool_tag_data_resize(THIS_FILE, 144, &structure->cluster_pvs_data, pvs_total_bitvector_size_in_longs*k_bytes_per_long);

		long end_address = (long)tag_data_get_address(&structure->cluster_pvs_data) + pvs_total_bitvector_size_in_longs * sizeof(unsigned long);
		long cluster_index;

		progress_new(c_string_resource(0x134f).c_str());

		for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			real maximum_distance = REAL_MAX;
			unsigned long *pvs;
			bool affected_by_one_way_portal;
			bool affected_by_door_portal;

			progress_update(cluster_index, structure->clusters.count);

			pvs = structure_bsp_get_cluster_pvs(structure, (short)cluster_index);
			match_assert(THIS_FILE, 159, end_address-(long)pvs>=BIT_VECTOR_SIZE_IN_BYTES(structure->clusters.count));
			build_pvs_row(structure, (short)cluster_index, maximum_distance, pvs, false, &affected_by_one_way_portal, &affected_by_door_portal, structure->clusters.count);
			cluster_pvs_affected_by_one_way_portal.set(cluster_index, affected_by_one_way_portal);

			pvs = structure_bsp_get_cluster_closed_door_pvs(structure, (short)cluster_index);
			match_assert(THIS_FILE, 164, end_address-(long)pvs>=BIT_VECTOR_SIZE_IN_BYTES(structure->clusters.count));
			build_pvs_row(structure, (short)cluster_index, maximum_distance, pvs, true, &affected_by_one_way_portal, &affected_by_door_portal, structure->clusters.count);
			cluster_pvs_affected_by_door_portal.set(cluster_index, affected_by_door_portal);
		}

		progress_done();
		commute_pvs(structure, &cluster_pvs_affected_by_one_way_portal, &cluster_pvs_affected_by_door_portal);
	}

	profile_exit(build_pvs_section);

	return success;
}

static void build_pvs_row(structure_bsp *structure, short start_cluster_index, real maximum_distance, unsigned long *pvs_row, bool closed_doors, bool *affected_by_one_way_portal, bool *affected_by_door_portal, long k_cluster_count)
{
	unsigned long *visited_clusters = new unsigned long[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_ROW)];
	structure_cluster *start_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 268, structure)->clusters, start_cluster_index, structure_cluster);
	short source_portal_index;

	match_assert(THIS_FILE, 271, pvs_row && affected_by_one_way_portal && affected_by_door_portal);
	csmemset(pvs_row, 0, BIT_VECTOR_SIZE_IN_BYTES(structure->clusters.count));
	match_assert(THIS_FILE, 274, start_cluster_index>=0 && start_cluster_index<k_cluster_count);
	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 275, pvs_row), start_cluster_index, true);
	csmemset(visited_clusters, 0, BIT_VECTOR_SIZE_IN_BYTES(structure->clusters.count));
	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 277, visited_clusters), start_cluster_index, true);
	*affected_by_one_way_portal = false;
	*affected_by_door_portal = false;

	for (source_portal_index = 0; source_portal_index < start_cluster->portal_indices.count; source_portal_index++)
	{
		short source_cluster_portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 285, start_cluster)->portal_indices, source_portal_index, short);
		cluster_portal *source_portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 286, structure)->cluster_portals, source_cluster_portal_index, cluster_portal);

		if (portal_can_be_seen_through(structure, source_cluster_portal_index, start_cluster_index, closed_doors, affected_by_one_way_portal, affected_by_door_portal))
		{
			real_plane3d start_plane = *TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 290, structure)->collision_bsp, 0, collision_bsp)->bsp3d.planes, source_portal->plane_index, real_plane3d);
			portal_section start_portal_section;
			long next_cluster_index = source_portal->cluster_indices[0] == start_cluster_index ? source_portal->cluster_indices[1] : source_portal->cluster_indices[0];
			structure_cluster *next_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 294, structure)->clusters, next_cluster_index, structure_cluster);
			short portal_index;

			portal_section_from_portal(source_portal, &start_portal_section, source_portal->cluster_indices[0] == start_cluster_index ? 1 : -1);

			if (start_portal_section.direction == -1)
			{
				plane3d_negate(&start_plane, &start_plane);
			}

			match_assert(THIS_FILE, 301, next_cluster_index>=0 && next_cluster_index<k_cluster_count);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 302, pvs_row), next_cluster_index, true);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 303, visited_clusters), next_cluster_index, true);

			for (portal_index = 0; portal_index < next_cluster->portal_indices.count; portal_index++)
			{
				short cluster_portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 308, next_cluster)->portal_indices, portal_index, short);
				cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 309, structure)->cluster_portals, cluster_portal_index, cluster_portal);
				real_plane3d next_plane = *TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 310, structure)->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d);
				long far_cluster_index = portal->cluster_indices[0] == next_cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

				if (portal->plane_index != source_portal->plane_index &&
					far_cluster_index != start_cluster_index &&
					portal_can_be_seen_through(structure, cluster_portal_index, next_cluster_index, closed_doors, affected_by_one_way_portal, affected_by_door_portal))
				{
					portal_section next_portal_section;
					portal_section clipped_start_portal;

					portal_section_from_portal(portal, &next_portal_section, portal->cluster_indices[0] == next_cluster_index ? 1 : -1);

					if (next_portal_section.direction == 1)
					{
						plane3d_negate(&next_plane, &next_plane);
					}

					if (clip_portal_by_plane(&next_portal_section, &start_plane, &next_portal_section) && clip_portal_by_plane(&start_portal_section, &next_plane, &clipped_start_portal))
					{
						build_pvs_traverse(structure, visited_clusters, pvs_row, far_cluster_index, &clipped_start_portal, &next_portal_section, maximum_distance, closed_doors, affected_by_one_way_portal, affected_by_door_portal, k_cluster_count);
					}
				}
			}

			match_assert(THIS_FILE, 335, next_cluster_index>=0 && next_cluster_index<k_cluster_count);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 336, visited_clusters), next_cluster_index, false);
		}
	}

	delete [] visited_clusters;
}

static void portal_section_from_portal(cluster_portal const *portal, portal_section *section, short direction)
{
	match_assert(THIS_FILE, 186, portal->vertices.count<MAXIMUM_VERTICES_PER_PORTAL_SECTION);

	section->plane_index = portal->plane_index;
	section->cluster_indices[0] = portal->cluster_indices[0];
	section->cluster_indices[1] = portal->cluster_indices[1];
	section->vertex_count = (short)portal->vertices.count;
	section->direction = direction;
	csmemcpy(section->vertices, tag_block_get_address(&portal->vertices), section->vertex_count * sizeof(real_point3d));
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

static bool portal_can_be_seen_through(structure_bsp *structure, long portal_index, long cluster_index, bool closed_doors, bool *affected_by_one_way_portal, bool *affected_by_door_portal)
{
	cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 235, structure)->cluster_portals, portal_index, cluster_portal);
	bool blocked_by_door = TEST_FLAG(portal->flags, _cluster_portal_door_bit) && closed_doors;
	bool blocked_by_one_way;

	*affected_by_door_portal |= TEST_FLAG(portal->flags, _cluster_portal_door_bit);
	blocked_by_one_way =
		TEST_FLAG(portal->flags, _cluster_portal_one_way_bit) && portal->cluster_indices[0] == cluster_index ||
		TEST_FLAG(portal->flags, _cluster_portal_one_way_reversed_bit) && portal->cluster_indices[1] == cluster_index;
	*affected_by_one_way_portal |= blocked_by_one_way;

	bool no_way = TEST_BIT(portal->flags, _cluster_portal_no_way_bit);

	return !blocked_by_door && !blocked_by_one_way && !no_way;
}

static void build_pvs_traverse(structure_bsp *structure, unsigned long *visited_clusters, unsigned long *pvs, long cluster_index, portal_section const *source_section, portal_section const *last_section, real maximum_distance, bool closed_doors, bool *affected_by_one_way_portal, bool *affected_by_door_portal, long k_cluster_count)
{
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 359, structure)->clusters, cluster_index, structure_cluster);
	short portal_index;

	match_assert(THIS_FILE, 363, cluster_index>=0 && cluster_index<k_cluster_count);
	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 364, visited_clusters), cluster_index, true);
	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 365, pvs), cluster_index, true);

	for (portal_index = 0; portal_index < cluster->portal_indices.count; portal_index++)
	{
		short cluster_portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 370, cluster)->portal_indices, portal_index, short);
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 371, structure)->cluster_portals, cluster_portal_index, cluster_portal);
		long next_cluster_index = portal->cluster_indices[0] == cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

		match_assert(THIS_FILE, 374, next_cluster_index>=0 && next_cluster_index<k_cluster_count);

		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 375, visited_clusters), next_cluster_index) &&
			portal_can_be_seen_through(structure, cluster_portal_index, cluster_index, closed_doors, affected_by_one_way_portal, affected_by_door_portal) &&
			portal->plane_index != last_section->plane_index &&
			!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 381, visited_clusters), next_cluster_index))
		{
			portal_section clipped_exit_portal;
			portal_section clipped_start_portal;

			portal_section_from_portal(portal, &clipped_exit_portal, portal->cluster_indices[0] == cluster_index ? 1 : -1);

			if (clip_portal_to_portals(structure, source_section, last_section, &clipped_exit_portal, &clipped_exit_portal))
			{
				bool visible;

				/* look back from the new portal to the source */
				clipped_exit_portal.direction = clipped_exit_portal.direction * -1;
				((portal_section *)last_section)->direction = last_section->direction * -1;
				visible = clip_portal_to_portals(structure, &clipped_exit_portal, last_section, source_section, &clipped_start_portal);
				((portal_section *)last_section)->direction = last_section->direction * -1;

				if (visible)
				{
					clipped_exit_portal.direction = clipped_exit_portal.direction * -1;

					if (portals_inside_distance(&clipped_exit_portal, &clipped_start_portal, maximum_distance))
					{
						build_pvs_traverse(structure, visited_clusters, pvs, next_cluster_index, &clipped_start_portal, &clipped_exit_portal, maximum_distance, closed_doors, affected_by_one_way_portal, affected_by_door_portal, k_cluster_count);
					}
				}
			}
		}
	}

	match_assert(THIS_FILE, 416, cluster_index>=0 && cluster_index<k_cluster_count);
	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 417, visited_clusters), cluster_index, false);
}

static bool clip_portal_to_portals(structure_bsp const *structure, portal_section const *portal0, portal_section const *portal1, portal_section const *section, portal_section *result)
{
	real_plane3d start_plane = *TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 434, structure)->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal0->plane_index, real_plane3d);
	real_plane3d pass_plane = *TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 435, structure)->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal1->plane_index, real_plane3d);

	if (portal0->direction == -1)
	{
		plane3d_negate(&start_plane, &start_plane);
	}

	if (portal1->direction == -1)
	{
		plane3d_negate(&pass_plane, &pass_plane);
	}

	match_vassert(THIS_FILE, 439, section->vertex_count+1<MAXIMUM_VERTICES_PER_PORTAL_SECTION, "matt needs to raise MAXIMUM_VERTICES_PER_PORTAL_SECTION.");

	if (!clip_portal_by_plane(section, &start_plane, result))
	{
		return false;
	}

	if (!clip_portal_by_plane(result, &pass_plane, result))
	{
		return false;
	}

	for (short vertex_index0 = 0; vertex_index0 < portal0->vertex_count; vertex_index0++)
	{
		for (short vertex_index1 = 0; vertex_index1 < portal1->vertex_count; vertex_index1++)
		{
			if (!clip_portal_to_portal_edge_and_vertex(portal0, vertex_index0, portal1, vertex_index1, result))
			{
				return false;
			}

			if (!clip_portal_to_portal_edge_and_vertex(portal1, vertex_index1, portal0, vertex_index0, result))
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

	if (plane3d_from_points(
		&plane,
		&edge_portal->vertices[edge_index],
		&edge_portal->vertices[edge_portal->direction == 1 ?
			(edge_index + 1 == edge_portal->vertex_count ? 0 : edge_index + 1) :
			(edge_index == 0 ? edge_portal->vertex_count - 1 : edge_index - 1)],
		&vertex_portal->vertices[vertex_index]))
	{
		short index;
		bool found = false;

		/* the first portal has to be behind the plane */

		for (index = 0; index < edge_portal->vertex_count; index++)
		{
			real distance = plane3d_distance_to_point(&plane, &edge_portal->vertices[index]);

			if (distance > PORTAL_CLIP_EPSILON)
			{
				return true;
			}
			else if (distance < -PORTAL_CLIP_EPSILON)
			{
				found = true;
			}
		}

		if (!found)
		{
			return true;
		}

		/* and the second one in front of it */
		found = false;

		for (index = 0; index < vertex_portal->vertex_count; index++)
		{
			real distance = plane3d_distance_to_point(&plane, &vertex_portal->vertices[index]);

			if (distance < -PORTAL_CLIP_EPSILON)
			{
				return true;
			}
			else if (distance > PORTAL_CLIP_EPSILON)
			{
				found = true;
			}
		}

		if (!found)
		{
			return true;
		}

		match_vassert(THIS_FILE, 506, section->vertex_count<MAXIMUM_VERTICES_PER_PORTAL_SECTION, "matt needs to raise MAXIMUM_VERTICES_PER_PORTAL_SECTION.");

		return clip_portal_by_plane(section, &plane, section);
	}

	return true;
}

static real portals_inside_distance(portal_section const *portal0, portal_section const *portal1, real distance)
{
	for (short vertex_index0 = 0; vertex_index0 < portal0->vertex_count; vertex_index0++)
	{
		for (short vertex_index1 = 0; vertex_index1 < portal1->vertex_count; vertex_index1++)
		{
			if (distance3d(&portal0->vertices[vertex_index0], &portal1->vertices[vertex_index1]) < distance)
			{
				return true;
			}
		}
	}

	return false;
}

/* a cluster sees another one only if that one sees it, too: except through a portal with one way */
static void commute_pvs(structure_bsp *structure, c_static_flags<MAXIMUM_CLUSTERS_PER_PVS> const *one_way_flags, c_static_flags<MAXIMUM_CLUSTERS_PER_PVS> const *door_flags)
{
	short cluster_index0;
	short cluster_index1;
	short commuted_count = 0;

	for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 577, structure)->clusters, cluster_index, structure_cluster);

		cluster->flags = 0;

		if (one_way_flags->test(cluster_index))
		{
			SET_FLAG(cluster->flags, _structure_cluster_pvs_affected_by_one_way_portal_bit, true);
		}

		if (door_flags->test(cluster_index))
		{
			SET_FLAG(cluster->flags, _structure_cluster_pvs_affected_by_door_portal_bit, true);
		}
	}

	for (cluster_index0 = 0; cluster_index0 < structure->clusters.count; cluster_index0++)
	{
		unsigned long *from_pvs = structure_bsp_get_cluster_pvs(structure, cluster_index0);
		structure_cluster *cluster0 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 595, structure)->clusters, cluster_index0, structure_cluster);

		if (!TEST_FLAG(cluster0->flags, _structure_cluster_pvs_affected_by_one_way_portal_bit))
		{
			for (cluster_index1 = 0; cluster_index1 < structure->clusters.count; cluster_index1++)
			{
				unsigned long *to_pvs = structure_bsp_get_cluster_pvs(structure, cluster_index1);
				structure_cluster *cluster1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 603, structure)->clusters, cluster_index1, structure_cluster);

				if (!TEST_FLAG(cluster1->flags, _structure_cluster_pvs_affected_by_one_way_portal_bit) &&
					BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 607, from_pvs), cluster_index1) &&
					!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 609, to_pvs), cluster_index0))
				{
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 611, from_pvs), cluster_index1, false);
					commuted_count++;
				}
			}
		}
	}

	/* without a door in sight both are the same */
	for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 623, structure)->clusters, cluster_index, structure_cluster);

		if (!door_flags->test(cluster_index))
		{
			unsigned long const *pvs = structure_bsp_get_cluster_pvs(structure, (short)cluster_index);
			unsigned long *closed_door_pvs = structure_bsp_get_cluster_closed_door_pvs(structure, (short)cluster_index);

			csmemcpy(closed_door_pvs, pvs, BIT_VECTOR_SIZE_IN_BYTES(structure->clusters.count));
		}
	}
}

bool build_sky_visibility(structure_bsp *structure, long preferred_sky_index)
{
	match_assert(THIS_FILE, 654, structure);

	for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 659, structure)->clusters, cluster_index, structure_cluster);
		unsigned long const *pvs = structure_bsp_get_cluster_pvs(structure, cluster_index);

		cluster->scenario_visible_sky_index = cluster->scenario_sky_palette_index;

		for (long visible_cluster_index = 0; visible_cluster_index < structure->clusters.count; visible_cluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 668, pvs), visible_cluster_index))
			{
				structure_cluster *visible_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 670, structure)->clusters, visible_cluster_index, structure_cluster);

				if (visible_cluster->scenario_sky_palette_index != NONE)
				{
					if (cluster->scenario_visible_sky_index == NONE)
					{
						cluster->scenario_visible_sky_index = visible_cluster->scenario_sky_palette_index;
					}
					else if (cluster->scenario_visible_sky_index == visible_cluster->scenario_sky_palette_index)
					{
					}
					else if (visible_cluster->scenario_sky_palette_index == preferred_sky_index)
					{
						cluster->scenario_visible_sky_index = visible_cluster->scenario_sky_palette_index;
					}
					else
					{
						error(_error_silent, c_string_resource(3752).c_str(), cluster_index, cluster->scenario_visible_sky_index, visible_cluster->scenario_sky_palette_index);
					}
				}
			}
		}
	}

	add_sky_owner_clusters_to_pvs(structure);

	return true;
}

static void add_sky_owner_clusters_to_pvs(structure_bsp *structure)
{
	long cluster_index;

	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 539, structure)->clusters, cluster_index, structure_cluster);
		unsigned long *pvs = structure_bsp_get_cluster_pvs(structure, (short)cluster_index);
		unsigned long *closed_pvs = structure_bsp_get_cluster_closed_door_pvs(structure, (short)cluster_index);
		long sky_index = cluster->scenario_sky_palette_index;

		if (sky_index == NONE)
		{
			sky_index = cluster->scenario_visible_sky_index;
		}

		if (sky_index != NONE)
		{
			short const *sky_owner_cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 553, structure)->structure_sky_to_owner_cluster_lookup, sky_index, short);

			if (*sky_owner_cluster_index != NONE)
			{
				match_assert(THIS_FILE, 557, *sky_owner_cluster_index>=0 && *sky_owner_cluster_index<structure->clusters.count);
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 558, pvs), *sky_owner_cluster_index, true);
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 559, closed_pvs), *sky_owner_cluster_index, true);
			}
		}
	}
}
