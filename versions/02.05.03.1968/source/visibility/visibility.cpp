/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "render/old_render_debug.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_test.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\visibility\\visibility.cpp"

/* A point has to be at least this far in front of the origin to be projected. */
#define MINIMUM_PROJECTION_DISTANCE 0.0000152588f

enum
{
	MAXIMUM_POINTS_PER_PORTAL_HULL = 64,
	MAXIMUM_WORKING_PORTALS = 128
};

enum
{
	_portal_facing_none = 0,
	_portal_facing_below,
	_portal_facing_above,
	_portal_facing_degenerate,
	NUMBER_OF_PORTAL_FACINGS
};

enum
{
	k_vertices_per_cube_count = 8,
	k_edges_per_cube_count = 12,
	k_vertices_per_quadrilateral_count = 4
};

/* ---------- macros */

#define SQUARE(x) ((x) * (x))

#define vertex_on_plane(plane, vertex) \
	_realcmp(plane3d_distance_to_point(plane, vertex), 0.0f, 0.01f)

/* ---------- types */

template<long MAXIMUM_COUNT>
struct static_flags_s
{
	unsigned long flags[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_COUNT)];

	static_flags_s(long count, byte value) { fill(count, value); }

	void fill(long count, byte value) { match_assert(THIS_FILE, 101, count>=0 && count<=MAXIMUM_COUNT); csmemset(flags, value, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(unsigned long)); }
	void set(long index, bool value) { match_assert(THIS_FILE, 102, index>=0 && index<MAXIMUM_COUNT); BIT_VECTOR_SET_FLAG(flags, index, value); }
	bool test(long index) { match_assert(THIS_FILE, 103, index>=0 && index<MAXIMUM_COUNT); return BIT_VECTOR_TEST_FLAG(flags, index); }
};

template<typename t_type, long MAXIMUM_COUNT>
struct static_array_s
{
	t_type elements[MAXIMUM_COUNT];

	static_array_s() {}

	bool valid(long index) { return index >= 0 && index < MAXIMUM_COUNT; }
	t_type &operator[](long index) { match_assert(THIS_FILE, 114, valid(index)); return elements[index]; }
};

template<typename t_type, long MAXIMUM_COUNT>
struct static_stack_s
{
	long count;
	t_type elements[MAXIMUM_COUNT];

	static_stack_s() : count(0) {}

	bool valid() { return count >= 0 && count <= MAXIMUM_COUNT; }
	bool empty() { match_assert(THIS_FILE, 126, valid()); return count == 0; }
	bool full() { match_assert(THIS_FILE, 127, valid()); return count == MAXIMUM_COUNT; }
	long push() { match_assert(THIS_FILE, 128, !full()); return count++; }
	void pop() { match_assert(THIS_FILE, 129, !empty()); count--; }
	t_type const *get(long index) const { match_assert(THIS_FILE, 131, index>=0 && index<count && count<=MAXIMUM_COUNT); return &elements[index]; }
	t_type *get(long index) { match_assert(THIS_FILE, 132, index>=0 && index<count && count<=MAXIMUM_COUNT); return &elements[index]; }
};

template<typename t_index, long MAXIMUM_COUNT>
struct static_index_queue_s
{
	long read;
	long write;
	t_index indices[MAXIMUM_COUNT];

	static_index_queue_s() : read(0), write(0) {}

	bool valid() { return read >= 0 && read < MAXIMUM_COUNT && write >= 0 && write < MAXIMUM_COUNT; }
	bool empty() { match_assert(THIS_FILE, 146, valid()); return read == write; }
	bool full() { match_assert(THIS_FILE, 147, valid()); return (write + 1) % MAXIMUM_COUNT == read; }

	void enqueue(t_index index) { match_assert(THIS_FILE, 149, !full()); indices[increment(write)] = index; }
	t_index dequeue() { match_assert(THIS_FILE, 150, !empty()); return indices[increment(read)]; }

	long increment(long &index)
	{
		long result = index;

		index = index + 1;
		if (index == MAXIMUM_COUNT)
		{
			index = 0;
		}

		return result;
	}
};

struct portal_hull_s
{
	real_rectangle2d bounds;
	short point_count;
	real_point2d points[MAXIMUM_POINTS_PER_PORTAL_HULL];
};

struct transformed_portal_s
{
	byte facing;
	short cluster_indices[2];
	real nearest_z;
	portal_hull_s hull;
};

struct working_portal_s
{
	long projection_index;
	short parent_working_portal_index;
	short portal_index;
	short cluster_index;
	short created_volume_index;
	portal_hull_s hull;
	real nearest_z;
	long killed_by_index;
	unsigned long traversed_portal_flags[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE)];
};

struct transformed_portal_cache_s
{
	structure_bsp const *structure;
	struct collision_bsp const *collision_bsp;
	visibility_projection const *projection;
	real_plane3d clip_plane;
	static_flags_s<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> transformed_portal_flags;
	static_array_s<transformed_portal_s, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> transformed_portals;

	transformed_portal_cache_s(structure_bsp const *s, visibility_projection const *projection);
	transformed_portal_s *transform_portal(long portal_index);
	long compute_portal_facing(cluster_portal const *portal, long clipped_point_count, bool *projection_origin_in_portal_flag);
	bool projection_origin_in_portal(cluster_portal const *portal);
};

struct cluster_working_portals_s
{
	static_flags_s<MAXIMUM_CLUSTERS_PER_STRUCTURE> first_working_portal_indices_flags;
	static_array_s<short, MAXIMUM_CLUSTERS_PER_STRUCTURE> first_working_portal_indices;
	static_array_s<short, MAXIMUM_WORKING_PORTALS> next_working_portal_indices;

	cluster_working_portals_s(structure_bsp const *structure);
	void insert(short cluster_index, short working_portal_index);
	short get_first(short cluster_index);
	short get_next(short cluster_index, short working_portal_index);
};

/* ---------- prototypes */

bool build_working_portal_stack_traverse_portals(long projection_index, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, cluster_working_portals_s *cluster_working_portals, static_index_queue_s<short, MAXIMUM_WORKING_PORTALS> *working_portal_index_queue, transformed_portal_cache_s *transformed_portal_cache, visibility_projection const *projections);
short build_working_portal_stack_setup_seed_working_portal(static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, long initial_cluster_index, visibility_projection const *projection, long projection_index);
void build_working_portal_stack_merge_working_portals(cluster_working_portals_s *cluster_working_portals, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack);
void build_working_portal_stack_build_region(cluster_working_portals_s *cluster_working_portals, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, visibility_region *region);
void build_working_portal_stack_build_geneology(cluster_working_portals_s *cluster_working_portals, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, long *const clusters_to_region_clusters, visibility_region *region);

static bool build_working_portal_stack_add_working_portal_to_region(cluster_working_portals_s *cluster_working_portals, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, visibility_region *region, long working_portal_index, long cluster_index);
static short search_working_portal_parents(static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, short working_portal_index, short portal_index);
static bool portal_hulls_intersect(portal_hull_s const *hull0, portal_hull_s const *hull1, portal_hull_s *result);
static void render_debug_working_portal_stack(visibility_projection const *projection, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> const *working_portal_stack);
static void render_debug_working_portal(working_portal_s const *working_portal, visibility_projection const *projection, real_argb_color const *color);
static void render_debug_visibility_region(visibility_region const *region);
static bool compare_region_cluster_indices(long cluster_a_index, long cluster_b_index, visibility_region const *region);

/* ---------- globals */

bool visibility_perform_final_checks = true;
bool visibility_merge_working_portals = true;
real visibility_merge_fudge_factor = 1.5f;

bool visibility_debug_region_projections;
bool visibility_debug_working_portals;
bool visibility_debug_region_volumes;
bool visibility_debug_volume_intersections;
bool visibility_debug_region_volumes_by_cluster_index;
long visibility_debug_region_volumes_cluster_index;
bool visibility_debug_portals;
bool visibility_debug_subcluster_lighting;
bool visibility_debug_subcluster_cycle;
bool visibility_debug_subcluster_lighting_text_list;
bool visibility_dont_use_precomputed_lights;
bool visibility_disable_traversal_order_sorting;

/* ---------- public code */

bool build_working_portal_stack_traverse_portals(long projection_index, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, cluster_working_portals_s *cluster_working_portals, static_index_queue_s<short, MAXIMUM_WORKING_PORTALS> *working_portal_index_queue, transformed_portal_cache_s *transformed_portal_cache, visibility_projection const *projections)
{
	bool success = true;
	bool working_portal_stack_overflowed_flag = false;
	bool working_portal_index_queue_overflowed_flag = false;

	match_assert(THIS_FILE, 254, cluster_working_portals);
	match_assert(THIS_FILE, 255, working_portal_stack);
	match_assert(THIS_FILE, 256, working_portal_index_queue);
	match_assert(THIS_FILE, 257, transformed_portal_cache);
	match_assert(THIS_FILE, 258, projections);

	while (!working_portal_index_queue->empty())
	{
		short working_portal_index = working_portal_index_queue->dequeue();
		working_portal_s const *working_portal = working_portal_stack->get(working_portal_index);
		short cluster_index = working_portal->cluster_index;
		structure_bsp const *structure = global_structure_bsp_get();
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		long portal_index_index;

		for (portal_index_index = 0; portal_index_index < cluster->portal_indices.count; portal_index_index++)
		{
			long portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, portal_index_index, short);
			transformed_portal_s const *transformed_portal = transformed_portal_cache->transform_portal(portal_index);

			if (!BIT_VECTOR_TEST_FLAG(working_portal->traversed_portal_flags, portal_index) &&
				((transformed_portal->facing == _portal_facing_below && transformed_portal->cluster_indices[0] == cluster_index) ||
					(transformed_portal->facing == _portal_facing_above && transformed_portal->cluster_indices[1] == cluster_index) ||
					(transformed_portal->facing == _portal_facing_degenerate && search_working_portal_parents(working_portal_stack, working_portal_index, (short)portal_index) == NONE)) &&
				rectangle_intersects_rectangle2d(&working_portal->hull.bounds, &transformed_portal->hull.bounds))
			{
				if (!working_portal_stack->full())
				{
					short new_working_portal_index = (short)working_portal_stack->push();
					working_portal_s *new_working_portal = working_portal_stack->get(new_working_portal_index);

					if (portal_hulls_intersect(&working_portal->hull, &transformed_portal->hull, &new_working_portal->hull))
					{
						long new_cluster_index = transformed_portal->cluster_indices[0] == cluster_index ? transformed_portal->cluster_indices[1] : transformed_portal->cluster_indices[0];

						new_working_portal->projection_index = projection_index;
						new_working_portal->parent_working_portal_index = working_portal_index;
						new_working_portal->portal_index = (short)portal_index;
						new_working_portal->cluster_index = (short)new_cluster_index;
						new_working_portal->killed_by_index = NONE;
						new_working_portal->created_volume_index = NONE;
						new_working_portal->hull.bounds = *global_null_rectangle2d;
						new_working_portal->nearest_z = transformed_portal->nearest_z;
						csmemcpy(new_working_portal->traversed_portal_flags, working_portal->traversed_portal_flags, sizeof(new_working_portal->traversed_portal_flags));
						BIT_VECTOR_SET_FLAG(new_working_portal->traversed_portal_flags, portal_index, true);

						real_rectangle2d_enclose_points(&new_working_portal->hull.bounds, new_working_portal->hull.point_count, new_working_portal->hull.points);

						if (visibility_debug_working_portals)
						{
							visibility_projection const *projection = &projections[projection_index];
							real_argb_color color;

							render_debug_unique_color(portal_index_index, &color);
							render_debug_working_portal(new_working_portal, projection, &color);
						}

						cluster_working_portals->insert((short)new_cluster_index, new_working_portal_index);

						if (!working_portal_index_queue->full())
						{
							working_portal_index_queue->enqueue(new_working_portal_index);
						}
						else
						{
							working_portal_index_queue_overflowed_flag = true;
						}
					}
					else
					{
						working_portal_stack->pop();
					}
				}
				else
				{
					working_portal_stack_overflowed_flag = true;
				}
			}
		}
	}

	if (working_portal_stack_overflowed_flag)
	{
		success = false;
	}

	if (working_portal_index_queue_overflowed_flag)
	{
		success = false;
	}

	return success;
}

short build_working_portal_stack_setup_seed_working_portal(static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, long initial_cluster_index, visibility_projection const *projection, long projection_index)
{
	short initial_working_portal_index;
	working_portal_s *working_portal;

	match_assert(THIS_FILE, 384, working_portal_stack);
	match_assert(THIS_FILE, 385, projection);

	initial_working_portal_index = (short)working_portal_stack->push();
	working_portal = working_portal_stack->get(initial_working_portal_index);

	working_portal->projection_index = projection_index;
	working_portal->parent_working_portal_index = NONE;
	working_portal->portal_index = NONE;
	working_portal->created_volume_index = NONE;
	working_portal->killed_by_index = NONE;
	working_portal->cluster_index = (short)initial_cluster_index;
	working_portal->hull.bounds = projection->volume.frustum_bounds;

	csmemcpy(working_portal->hull.points, projection->convex_hull_points, projection->convex_hull_point_count * sizeof(real_point2d));
	working_portal->hull.point_count = (short)projection->convex_hull_point_count;
	working_portal->nearest_z = 0.0f;
	csmemset(working_portal->traversed_portal_flags, 0, sizeof(working_portal->traversed_portal_flags));

	return initial_working_portal_index;
}

void build_working_portal_stack_merge_working_portals(cluster_working_portals_s *cluster_working_portals, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack)
{
	long merged_count = 0;
	structure_bsp const *structure = global_structure_bsp_get();
	long cluster_index;

	match_assert(THIS_FILE, 415, cluster_working_portals);
	match_assert(THIS_FILE, 416, working_portal_stack);

	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		long working_portal_index = cluster_working_portals->get_first((short)cluster_index);

		while (working_portal_index != NONE)
		{
			working_portal_s *working_portal = working_portal_stack->get(working_portal_index);
			long other_working_portal_index = cluster_working_portals->get_next((short)cluster_index, (short)working_portal_index);

			while (other_working_portal_index != NONE)
			{
				working_portal_s *other_working_portal = working_portal_stack->get(other_working_portal_index);
				real_rectangle2d merged_bounds = other_working_portal->hull.bounds;
				real merged_area;
				real summed_area;

				real_rectangle2d_enclose_rectangle(&merged_bounds, &working_portal->hull.bounds);
				merged_area = real_rectangle2d_area(&merged_bounds);
				summed_area = real_rectangle2d_area(&working_portal->hull.bounds) + real_rectangle2d_area(&other_working_portal->hull.bounds);

				if (merged_area < summed_area * visibility_merge_fudge_factor)
				{
					working_portal->killed_by_index = other_working_portal_index;
					other_working_portal->nearest_z = MIN(working_portal->nearest_z, other_working_portal->nearest_z);
					other_working_portal->hull.bounds = merged_bounds;
					merged_count++;
					break;
				}

				other_working_portal_index = cluster_working_portals->get_next((short)cluster_index, (short)other_working_portal_index);
			}

			working_portal_index = cluster_working_portals->get_next((short)cluster_index, (short)working_portal_index);
		}
	}
}

void build_working_portal_stack_build_region(cluster_working_portals_s *cluster_working_portals, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, visibility_region *region)
{
	match_assert(THIS_FILE, 572, cluster_working_portals);
	match_assert(THIS_FILE, 573, working_portal_stack);
	match_assert(THIS_FILE, 574, projections);
	match_assert(THIS_FILE, 575, region);

	if (visibility_disable_traversal_order_sorting)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		long cluster_index;

		for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			long working_portal_index = cluster_working_portals->get_first((short)cluster_index);

			if (working_portal_index != NONE)
			{
				if (!build_working_portal_stack_add_working_portal_to_region(cluster_working_portals, working_portal_stack, clusters_to_region_clusters, projections, projection_index, region, working_portal_index, cluster_index))
				{
					break;
				}
			}
		}
	}
	else
	{
		long working_portal_index;

		for (working_portal_index = 0; working_portal_index < working_portal_stack->count; working_portal_index++)
		{
			long cluster_index = working_portal_stack->get(working_portal_index)->cluster_index;
			long first_working_portal_index = cluster_working_portals->get_first((short)cluster_index);

			if (working_portal_index == first_working_portal_index)
			{
				if (!build_working_portal_stack_add_working_portal_to_region(cluster_working_portals, working_portal_stack, clusters_to_region_clusters, projections, projection_index, region, working_portal_index, cluster_index))
				{
					break;
				}
			}
			else if (projection_index == 0)
			{
				match_assert(THIS_FILE, 644, clusters_to_region_clusters[cluster_index]==NONE);
			}
		}
	}
}

static bool build_working_portal_stack_add_working_portal_to_region(cluster_working_portals_s *cluster_working_portals, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, visibility_region *region, long working_portal_index, long cluster_index)
{
	structure_bsp const *structure = global_structure_bsp_get();
	long region_cluster_index;
	visibility_cluster *region_cluster = NULL;
	bool success = true;

	match_assert(THIS_FILE, 476, cluster_index>=0 && cluster_index<structure->clusters.count);

	region_cluster_index = clusters_to_region_clusters[cluster_index];

	if (region_cluster_index != NONE)
	{
		match_assert(THIS_FILE, 481, (region_cluster_index >= 0) && (region_cluster_index < region->cluster_count));

		region_cluster = &region->clusters[region_cluster_index];
	}
	else if (region->cluster_count < MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION)
	{
		region_cluster_index = region->cluster_count++;
		region->cluster_remap_table[region_cluster_index] = region_cluster_index;
		clusters_to_region_clusters[cluster_index] = region_cluster_index;

		region_cluster = &region->clusters[region_cluster_index];
		region_cluster->cluster_index = (short)cluster_index;
		csmemset(region_cluster->volume_counts, 0, sizeof(region_cluster->volume_counts));
		csmemset(region_cluster->first_volume_indices, NONE, sizeof(region_cluster->first_volume_indices));
		csmemset(region_cluster->intersection_counts, 0, sizeof(region_cluster->intersection_counts));
		csmemset(region_cluster->first_intersection_indices, NONE, sizeof(region_cluster->first_intersection_indices));
	}
	else
	{
		match_vwarn(THIS_FILE, 501, false, "overflowed region clusters during region building");
		success = false;
	}

	if (success)
	{
		match_assert(THIS_FILE, 508, region_cluster);

		do
		{
			if (region->volume_count < MAXIMUM_VOLUMES_PER_VISIBILITY_REGION)
			{
				working_portal_s *working_portal = working_portal_stack->get(working_portal_index);

				if (working_portal->killed_by_index == NONE)
				{
					short volume_index = region->volume_count++;
					visibility_volume *volume = &region->volumes[volume_index];
					visibility_projection const *projection = &projections[working_portal->projection_index];

					if (visibility_volume_build(projection, working_portal->projection_index, &working_portal->hull.bounds, volume))
					{
						volume->region_cluster_index = region_cluster_index;
						volume->portal_nearest_z = working_portal->nearest_z;
						working_portal->created_volume_index = volume_index;

						if (working_portal->portal_index != NONE)
						{
							cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, working_portal->portal_index, cluster_portal);

							volume->plane_index = portal->plane_index;
						}
						else
						{
							volume->plane_index = NONE;
						}

						if (region_cluster->first_volume_indices[projection_index] == NONE)
						{
							region_cluster->first_volume_indices[projection_index] = volume_index;
						}
						region_cluster->volume_counts[projection_index]++;
					}
				}
			}
			else
			{
				match_vwarn(THIS_FILE, 550, false, "overflowed region volumes during region building");
				success = false;
				break;
			}

			working_portal_index = cluster_working_portals->get_next((short)cluster_index, (short)working_portal_index);
		}
		while (working_portal_index != NONE);
	}

	return success;
}

void build_working_portal_stack_build_geneology(cluster_working_portals_s *cluster_working_portals, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, long *const clusters_to_region_clusters, visibility_region *region)
{
	structure_bsp const *structure = global_structure_bsp_get();
	long cluster_index;

	match_assert(THIS_FILE, 662, cluster_working_portals);
	match_assert(THIS_FILE, 663, working_portal_stack);
	match_assert(THIS_FILE, 664, region);

	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		long working_portal_index = cluster_working_portals->get_first((short)cluster_index);

		if (working_portal_index != NONE)
		{
			visibility_cluster *region_cluster = NULL;
			long region_cluster_index = clusters_to_region_clusters[cluster_index];

			match_assert(THIS_FILE, 675, (region_cluster_index >= 0) && (region_cluster_index < region->cluster_count));
			region_cluster = &region->clusters[region_cluster_index];

			do
			{
				working_portal_s const *working_portal = working_portal_stack->get(working_portal_index);
				visibility_volume *volume;

				match_assert(THIS_FILE, 684, (working_portal->created_volume_index >= 0) && (working_portal->created_volume_index < region->volume_count));
				volume = &region->volumes[working_portal->created_volume_index];

				if (working_portal->parent_working_portal_index != NONE)
				{
					working_portal_s const *parent_working_portal = working_portal_stack->get(working_portal->parent_working_portal_index);

					match_assert(THIS_FILE, 692, (parent_working_portal->created_volume_index >= 0) && (parent_working_portal->created_volume_index < region->volume_count));
					volume->parent_volume_index = parent_working_portal->created_volume_index;
				}
				else
				{
					volume->parent_volume_index = NONE;
				}

				working_portal_index = cluster_working_portals->get_next((short)cluster_index, (short)working_portal_index);
			}
			while (working_portal_index != NONE);
		}
	}
}

void visibility_build_region_from_projections(long projection_count, visibility_projection const *projections, long initial_cluster_index, bool ignore_portal_volumes, bool region_is_rendered_camera, visibility_region *region)
{
	static profile_section profile_section_visibility_build_portals_build_geneology = { "visibility_build_portals_build_geneology", NONE, true };
	static profile_section profile_section_visibility_build_portals_build_region = { "visibility_build_portals_build_region", NONE, true };
	static profile_section profile_section_visibility_build_portals_merge = { "visibility_build_portals_merge", NONE, true };
	static profile_section profile_section_visibility_build_portals_traverse = { "visibility_build_portals_traverse", NONE, true };
	static profile_section profile_section_visibility_build_region_from_projections = { "visibility_build_region_from_projections", NONE, true };

	match_assert(THIS_FILE, 715, projection_count>0);
	match_assert(THIS_FILE, 716, projections);
	match_assert(THIS_FILE, 717, region);
	match_assert(THIS_FILE, 718, region->clusters);
	match_assert(THIS_FILE, 719, region->volumes);

	profile_enter(profile_section_visibility_build_region_from_projections);

	region->projection_count = (short)projection_count;
	for (long projection_index = 0; projection_index < projection_count; projection_index++)
	{
		region->projections[projection_index] = &projections[projection_index];
	}
	region->cluster_count = 0;
	region->volume_count = 0;

	if (initial_cluster_index != NONE)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		long clusters_to_region_clusters[MAXIMUM_CLUSTERS_PER_STRUCTURE];
		long projection_index;

		csmemset(clusters_to_region_clusters, NONE, sizeof(clusters_to_region_clusters));

		for (projection_index = 0; projection_index < projection_count; projection_index++)
		{
			visibility_projection const *projection = &projections[projection_index];
			static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> working_portal_stack;
			cluster_working_portals_s cluster_working_portals(structure);
			bool build_geneology_flag = true;

			profile_enter(profile_section_visibility_build_portals_traverse);
			{
				static_index_queue_s<short, MAXIMUM_WORKING_PORTALS> working_portal_index_queue;
				transformed_portal_cache_s transformed_portal_cache(structure, projection);
				short initial_working_portal_index = build_working_portal_stack_setup_seed_working_portal(&working_portal_stack, initial_cluster_index, projection, projection_index);

				cluster_working_portals.insert((short)initial_cluster_index, initial_working_portal_index);
				working_portal_index_queue.enqueue(initial_working_portal_index);

				build_working_portal_stack_traverse_portals(projection_index, &working_portal_stack, &cluster_working_portals, &working_portal_index_queue, &transformed_portal_cache, projections);
			}
			profile_exit(profile_section_visibility_build_portals_traverse);

			if (visibility_debug_portals && region_is_rendered_camera)
			{
				render_debug_working_portal_stack(projection, &working_portal_stack);
			}

			if (visibility_merge_working_portals)
			{
				build_geneology_flag = false;

				profile_enter(profile_section_visibility_build_portals_merge);
				build_working_portal_stack_merge_working_portals(&cluster_working_portals, &working_portal_stack);
				profile_exit(profile_section_visibility_build_portals_merge);
			}

			profile_enter(profile_section_visibility_build_portals_build_region);
			build_working_portal_stack_build_region(&cluster_working_portals, &working_portal_stack, clusters_to_region_clusters, projections, projection_index, region);
			profile_exit(profile_section_visibility_build_portals_build_region);

			if (build_geneology_flag)
			{
				profile_enter(profile_section_visibility_build_portals_build_geneology);
				build_working_portal_stack_build_geneology(&cluster_working_portals, &working_portal_stack, clusters_to_region_clusters, region);
				profile_exit(profile_section_visibility_build_portals_build_geneology);
			}
		}
	}

	qsort_4byte(region->cluster_remap_table, region->cluster_count, (sort_4byte_compare_function)compare_region_cluster_indices, region);
	render_debug_visibility_region(region);

	profile_exit(profile_section_visibility_build_region_from_projections);
}

void visibility_build_region_from_projection(visibility_projection const *projection, long initial_cluster_index, bool ignore_portal_volumes, bool region_is_rendered_camera, visibility_region *region)
{
	visibility_build_region_from_projections(1, projection, initial_cluster_index, ignore_portal_volumes, region_is_rendered_camera, region);
}

static short search_working_portal_parents(static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> *working_portal_stack, short working_portal_index, short portal_index)
{
	while (working_portal_index != NONE)
	{
		working_portal_s const *working_portal = working_portal_stack->get(working_portal_index);

		if (working_portal->portal_index == portal_index)
		{
			break;
		}

		working_portal_index = working_portal->parent_working_portal_index;
	}

	return working_portal_index;
}

static bool portal_hulls_intersect(portal_hull_s const *hull0, portal_hull_s const *hull1, portal_hull_s *result)
{
	result->point_count = convex_hull2d_intersect(hull0->point_count, hull0->points, hull1->point_count, hull1->points, MAXIMUM_POINTS_PER_PORTAL_HULL, result->points, _real_epsilon);

	if (result->point_count == NONE)
	{
		result->point_count = hull0->point_count;
		csmemcpy(result->points, hull0->points, hull0->point_count * sizeof(real_point2d));
	}

	return result->point_count >= 3;
}

static void render_debug_working_portal_stack(visibility_projection const *projection, static_stack_s<working_portal_s, MAXIMUM_WORKING_PORTALS> const *working_portal_stack)
{
	real scale = 2.0f * projection->near_distance;
	long working_portal_index;

	for (working_portal_index = 0; working_portal_index < working_portal_stack->count; working_portal_index++)
	{
		working_portal_s const *working_portal = working_portal_stack->get(working_portal_index);
		real_point3d points[MAXIMUM_POINTS_PER_PORTAL_HULL];
		long point_index;

		for (point_index = 0; point_index < working_portal->hull.point_count; point_index++)
		{
			real_point2d const *p = &working_portal->hull.points[point_index];
			real_point3d *q = &points[point_index];

			set_real_point3d(q, scale * p->x, scale * p->y, -scale);
			matrix4x3_transform_point(&projection->basis_to_world, q, q);
		}

		OLD_render_debug_polygon_edges(points, working_portal->hull.point_count, global_real_argb_white);
	}
}

static void render_debug_working_portal(working_portal_s const *working_portal, visibility_projection const *projection, real_argb_color const *color)
{
	if (working_portal->portal_index != NONE)
	{
		real scale = 2.0f * projection->near_distance;
		real_point3d points[MAXIMUM_POINTS_PER_PORTAL_HULL];
		long point_index;

		for (point_index = 0; point_index < working_portal->hull.point_count; point_index++)
		{
			real_point2d const *p = &working_portal->hull.points[point_index];
			real_point3d *q = &points[point_index];

			set_real_point3d(q, scale * p->x, scale * p->y, -2.0f * scale);
			matrix4x3_transform_point(&projection->basis_to_world, q, q);
		}

		OLD_render_debug_polygon_edges(points, working_portal->hull.point_count, global_real_argb_white);
	}
}

static void render_debug_visibility_region(visibility_region const *region)
{
	if (visibility_debug_region_projections)
	{
		for (long projection_index = 0; projection_index < region->projection_count; projection_index++)
		{
			visibility_projection const *projection = region->projections[projection_index];
			long const slice_count = 15;
			long slice_index;

			for (slice_index = 0; slice_index < slice_count; slice_index++)
			{
				real t = (real)slice_index / (real)(slice_count - 1);
				long point_index;
				real_point3d slice_points[NUMBEROF(projection->convex_hull_points)];
				real z_distance = ((projection->far_distance - projection->near_distance) * t) + projection->near_distance;

				for (point_index = 0; point_index < projection->convex_hull_point_count; point_index++)
				{
					real_point3d basis_space_point;

					basis_space_point.x = projection->convex_hull_points[point_index].x * z_distance;
					basis_space_point.y = projection->convex_hull_points[point_index].y * z_distance;
					basis_space_point.z = -z_distance;

					matrix4x3_transform_point(&projection->basis_to_world, &basis_space_point, &slice_points[point_index]);
				}

				OLD_render_debug_polygon_edges(slice_points, (short)projection->convex_hull_point_count, global_real_argb_cyan);
			}
		}
	}

	if (visibility_debug_region_volumes)
	{
		for (long volume_index = 0; volume_index < region->volume_count; volume_index++)
		{
			visibility_volume const *volume = &region->volumes[volume_index];
			bool draw = true;

			if (volume_index != 43)
			{
				draw = false;
			}

			if (draw)
			{
				OLD_render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_bottom_left], global_real_argb_lightblue);
				OLD_render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_bottom_right], global_real_argb_lightblue);
				OLD_render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_top_right], global_real_argb_lightblue);
				OLD_render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_top_left], global_real_argb_lightblue);
				OLD_render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
				OLD_render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
				OLD_render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
				OLD_render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
			}
		}
	}
}

static bool compare_region_cluster_indices(long cluster_a_index, long cluster_b_index, visibility_region const *region)
{
	visibility_cluster const *cluster_a = visibility_region_get_cluster(region, cluster_a_index);
	visibility_cluster const *cluster_b = visibility_region_get_cluster(region, cluster_b_index);

	return cluster_a->cluster_index > cluster_b->cluster_index;
}

bool visibility_volume_build(visibility_projection const *projection, long projection_index, real_rectangle2d const *frustum_bounds, visibility_volume *volume)
{
	bool success = false;

	match_assert(THIS_FILE, 1051, projection);
	match_assert(THIS_FILE, 1052, frustum_bounds);
	match_assert(THIS_FILE, 1053, volume);

	if (frustum_bounds->x0 < frustum_bounds->x1 && frustum_bounds->y0 < frustum_bounds->y1)
	{
		static bool warn = true;
		char const *error_reason;
		real_rectangle2d far_bounds;

		volume->frustum_bounds = *frustum_bounds;
		volume->projection_index = projection_index;

		match_assert(THIS_FILE, 1059, volume->frustum_bounds.x0<volume->frustum_bounds.x1);
		match_assert(THIS_FILE, 1060, volume->frustum_bounds.y0<volume->frustum_bounds.y1);

		match_assert(THIS_FILE, 1062, projection->far_bounded_flag);
		match_assert_valid_real_vector3d_right_handed_axes3(THIS_FILE, 1065, &projection->basis_to_world.basis[_x], &projection->basis_to_world.basis[_y], &projection->basis_to_world.basis[_z]);
		match_assert_valid_real_point3d(THIS_FILE, 1066, &projection->basis_to_world.position);
		match_assert(THIS_FILE, 1067, projection->basis_to_world.scale == 1.0f);

		real_rectangle2d_scale_about_origin(&volume->frustum_bounds, projection->far_distance, &far_bounds);
		set_real_point3d(&volume->world_vertices[_pyramid_bottom_left], far_bounds.x0, far_bounds.y0, -projection->far_distance);
		set_real_point3d(&volume->world_vertices[_pyramid_bottom_right], far_bounds.x1, far_bounds.y0, -projection->far_distance);
		set_real_point3d(&volume->world_vertices[_pyramid_top_left], far_bounds.x0, far_bounds.y1, -projection->far_distance);
		set_real_point3d(&volume->world_vertices[_pyramid_top_right], far_bounds.x1, far_bounds.y1, -projection->far_distance);

		matrix4x3_transform_points(&projection->basis_to_world, k_vertices_per_quadrilateral_count, volume->world_vertices, volume->world_vertices);
		volume->world_vertices[_pyramid_tip] = projection->basis_to_world.position;

		volume->world_bounds = *global_null_rectangle3d;
		real_rectangle3d_enclose_points(&volume->world_bounds, NUMBEROF(volume->world_vertices), volume->world_vertices);

		set_real_vector3d(&volume->world_planes[_frustum_plane_left].n, -1.0f, 0.0f, -volume->frustum_bounds.x0);
		normalize3d(&volume->world_planes[_frustum_plane_left].n);
		volume->world_planes[_frustum_plane_left].d = 0.0f;
		matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_left], &volume->world_planes[_frustum_plane_left]);

		set_real_vector3d(&volume->world_planes[_frustum_plane_right].n, 1.0f, 0.0f, volume->frustum_bounds.x1);
		normalize3d(&volume->world_planes[_frustum_plane_right].n);
		volume->world_planes[_frustum_plane_right].d = 0.0f;
		matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_right], &volume->world_planes[_frustum_plane_right]);

		set_real_vector3d(&volume->world_planes[_frustum_plane_top].n, 0.0f, -1.0f, -volume->frustum_bounds.y0);
		normalize3d(&volume->world_planes[_frustum_plane_top].n);
		volume->world_planes[_frustum_plane_top].d = 0.0f;
		matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_top], &volume->world_planes[_frustum_plane_top]);

		set_real_vector3d(&volume->world_planes[_frustum_plane_bottom].n, 0.0f, 1.0f, volume->frustum_bounds.y1);
		normalize3d(&volume->world_planes[_frustum_plane_bottom].n);
		volume->world_planes[_frustum_plane_bottom].d = 0.0f;
		matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_bottom], &volume->world_planes[_frustum_plane_bottom]);

		if (projection->near_bounded_flag)
		{
			plane3d_negate(&projection->near_plane, &volume->world_planes[_frustum_plane_near]);
		}
		else
		{
			set_real_vector3d(&volume->world_planes[_frustum_plane_near].n, 0.0f, 0.0f, 1.0f);
			volume->world_planes[_frustum_plane_near].d = 0.0f;
			matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_near], &volume->world_planes[_frustum_plane_near]);
		}

		set_real_vector3d(&volume->world_planes[_frustum_plane_far].n, 0.0f, 0.0f, -1.0f);
		volume->world_planes[_frustum_plane_far].d = projection->far_distance;
		matrix4x3_transform_plane(&projection->basis_to_world, &volume->world_planes[_frustum_plane_far], &volume->world_planes[_frustum_plane_far]);

		vector_from_points3d(&volume->world_vertices[_pyramid_tip], &volume->world_vertices[_pyramid_top_left], &volume->world_edge_vectors[_pyramid_top_left]);
		vector_from_points3d(&volume->world_vertices[_pyramid_tip], &volume->world_vertices[_pyramid_bottom_left], &volume->world_edge_vectors[_pyramid_bottom_left]);
		vector_from_points3d(&volume->world_vertices[_pyramid_tip], &volume->world_vertices[_pyramid_top_right], &volume->world_edge_vectors[_pyramid_top_right]);
		vector_from_points3d(&volume->world_vertices[_pyramid_tip], &volume->world_vertices[_pyramid_bottom_right], &volume->world_edge_vectors[_pyramid_bottom_right]);

		error_reason = NULL;
		if (!vertex_on_plane(&volume->world_planes[_frustum_plane_left], &volume->world_vertices[_pyramid_bottom_left])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_top], &volume->world_vertices[_pyramid_bottom_left])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_far], &volume->world_vertices[_pyramid_bottom_left]))
		{
			error_reason = "_pyramid_bottom_left world-vertex off planes";
		}
		if (!vertex_on_plane(&volume->world_planes[_frustum_plane_right], &volume->world_vertices[_pyramid_bottom_right])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_top], &volume->world_vertices[_pyramid_bottom_right])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_far], &volume->world_vertices[_pyramid_bottom_right]))
		{
			error_reason = "_pyramid_bottom_right world-vertex off planes";
		}
		if (!vertex_on_plane(&volume->world_planes[_frustum_plane_left], &volume->world_vertices[_pyramid_top_left])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_bottom], &volume->world_vertices[_pyramid_top_left])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_far], &volume->world_vertices[_pyramid_top_left]))
		{
			error_reason = "_pyramid_top_left world-vertex off planes";
		}
		if (!vertex_on_plane(&volume->world_planes[_frustum_plane_right], &volume->world_vertices[_pyramid_top_right])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_bottom], &volume->world_vertices[_pyramid_top_right])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_far], &volume->world_vertices[_pyramid_top_right]))
		{
			error_reason = "_pyramid_top_right world-vertex off planes";
		}
		if (!vertex_on_plane(&volume->world_planes[_frustum_plane_left], &volume->world_vertices[_pyramid_tip])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_right], &volume->world_vertices[_pyramid_tip])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_top], &volume->world_vertices[_pyramid_tip])
			|| !vertex_on_plane(&volume->world_planes[_frustum_plane_bottom], &volume->world_vertices[_pyramid_tip]))
		{
			error_reason = "_pyramid_tip world-vertex off planes";
		}

		if (warn && error_reason)
		{
			match_vwarn(THIS_FILE, 1196, false, csprintf(temporary, "visibility_volume_build: geometry error (%s)", error_reason));
			warn = false;
		}

		success = true;
	}

	return success;
}

bool visibility_volumes_intersect(visibility_projection const *light_projection, visibility_volume const *light_volume, visibility_projection const *camera_projection, visibility_volume const *camera_volume, visibility_volume_intersection *output_intersection, bool create_convex_hull)
{
	bool volumes_intersect = false;
	real_point3d points[k_vertices_per_cube_count];
	long point_count;
	long edge_count;
	long const k_pyramid_edge_table[8][2] =
	{
		{ _pyramid_top_left, _pyramid_bottom_left }, { _pyramid_bottom_left, _pyramid_bottom_right },
		{ _pyramid_bottom_right, _pyramid_top_right }, { _pyramid_top_right, _pyramid_top_left },
		{ _pyramid_tip, _pyramid_top_left }, { _pyramid_tip, _pyramid_bottom_left },
		{ _pyramid_tip, _pyramid_top_right }, { _pyramid_tip, _pyramid_bottom_right }
	};
	long const k_frustum_edge_table[k_edges_per_cube_count][2] =
	{
		{ 0, 1 }, { 1, 3 }, { 3, 2 }, { 2, 0 },
		{ 4, 5 }, { 5, 7 }, { 7, 6 }, { 6, 4 },
		{ 4, 0 }, { 5, 1 }, { 6, 2 }, { 7, 3 }
	};
	long const (*edge_table)[2];

	if (camera_volume->plane_index != NONE)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, camera_volume->plane_index, real_plane3d);
		long point_index;

		for (point_index = 0; point_index < k_vertices_per_quadrilateral_count; point_index++)
		{
			real intersection_distance = vector_intersect_plane3d(&camera_volume->world_vertices[_pyramid_tip], &camera_volume->world_edge_vectors[point_index], plane);

			points[point_index] = camera_volume->world_vertices[point_index];
			point_from_line3d(&camera_volume->world_vertices[_pyramid_tip], &camera_volume->world_edge_vectors[point_index], intersection_distance, &points[point_index + k_vertices_per_quadrilateral_count]);
		}

		point_count = NUMBEROF(points);
		edge_count = NUMBEROF(k_frustum_edge_table);
		edge_table = k_frustum_edge_table;
	}
	else
	{
		csmemcpy(points, camera_volume->world_vertices, sizeof(camera_volume->world_vertices));
		point_count = NUMBEROF(camera_volume->world_vertices);
		edge_count = NUMBEROF(k_pyramid_edge_table);
		edge_table = k_pyramid_edge_table;
	}

	{
		long const MAXIMUM_CLIPPED_POINTS = 24;
		long input_edge_points_count = 0;
		long edge_index;
		real_point3d input_edge_points[MAXIMUM_CLIPPED_POINTS];
		real_point3d output_projected_clipped_points[MAXIMUM_CLIPPED_POINTS];
		short output_projected_clipped_point_count;
		real_rectangle3d projected_volume_bounds;
		real near_plane_offset = MAX(MINIMUM_PROJECTION_DISTANCE, light_volume->portal_nearest_z);

		projected_volume_bounds = *global_null_rectangle3d;

		match_assert(THIS_FILE, 1281, edge_count <= k_edges_per_cube_count);
		for (edge_index = 0; edge_index < edge_count; edge_index++)
		{
			long const *edge = edge_table[edge_index];

			match_assert(THIS_FILE, 1287, input_edge_points_count <= MAXIMUM_CLIPPED_POINTS-2);
			input_edge_points[input_edge_points_count] = points[edge[0]];
			input_edge_points_count++;
			input_edge_points[input_edge_points_count] = points[edge[1]];
			input_edge_points_count++;
		}

		visibility_project_connected_points_clipped(
			light_projection,
			near_plane_offset,
			input_edge_points,
			input_edge_points_count,
			output_projected_clipped_points,
			&output_projected_clipped_point_count,
			MAXIMUM_CLIPPED_POINTS,
			&projected_volume_bounds,
			true,
			true,
			false);

		output_intersection->intersection_bounds = *global_null_rectangle3d;
		output_intersection->lit_bounds = *global_null_rectangle3d;
		output_intersection->projected_points_convex_hull_count = 0;

		if (output_projected_clipped_point_count >= 4
			&& real_rectangle2d_compute_intersection((real_rectangle2d const *)&projected_volume_bounds, &light_volume->frustum_bounds, (real_rectangle2d *)&output_intersection->intersection_bounds))
		{
			volumes_intersect = true;

			match_assert(THIS_FILE, 1306, projected_volume_bounds.z0 <= projected_volume_bounds.z1);
			if (create_convex_hull)
			{
				output_intersection->projected_points_convex_hull_count = convex_hull2d_create_from_points3d(
					output_projected_clipped_point_count,
					output_projected_clipped_points,
					output_intersection->project_points_convex_hull);
			}

			output_intersection->intersection_bounds.z0 = projected_volume_bounds.z0;
			output_intersection->intersection_bounds.z1 = projected_volume_bounds.z1;
			output_intersection->lit_bounds = output_intersection->intersection_bounds;
		}
	}

	return volumes_intersect;
}

void visibility_build_region_from_pvs(visibility_projection const *projection, long initial_cluster_reference, visibility_region *region)
{
	match_assert(THIS_FILE, 1333, projection);

	region->projections[0] = projection;
	region->projection_count = 1;
	region->cluster_count = 0;
	region->volume_count = 0;

	if (initial_cluster_reference != NONE)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		unsigned long const *pvs = structure_bsp_get_cluster_pvs(structure, (short)initial_cluster_reference);

		{
			bool region_clusters_overflowed_flag = false;
			bool region_volumes_overflowed_flag = false;
			long cluster_index;

			for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
			{
				if (BIT_VECTOR_TEST_FLAG(pvs, cluster_index))
				{
					if (region->cluster_count < MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION)
					{
						visibility_cluster *cluster = &region->clusters[region->cluster_count];

						region->cluster_count++;
						cluster->cluster_index = (short)cluster_index;
						cluster->volume_counts[0] = 0;
						cluster->first_volume_indices[0] = NONE;

						if (region->volume_count < MAXIMUM_VOLUMES_PER_VISIBILITY_REGION)
						{
							short volume_index = region->volume_count++;
							visibility_volume *volume = &region->volumes[volume_index];
							bool visibility_volume_build_success = visibility_volume_build(projection, 0, &projection->volume.frustum_bounds, volume);

							match_assert(THIS_FILE, 1374, visibility_volume_build_success);

							cluster->volume_counts[0] += 1;
							if (cluster->first_volume_indices[0] == NONE)
							{
								cluster->first_volume_indices[0] = volume_index;
							}
						}
						else
						{
							region_volumes_overflowed_flag = true;
						}
					}
					else
					{
						region_clusters_overflowed_flag = true;
					}
				}
			}

			if (region_clusters_overflowed_flag)
			{
				match_vwarn(THIS_FILE, 1397, false, "overflowed region clusters during visiblity from pvs");
			}

			if (region_volumes_overflowed_flag)
			{
				match_vwarn(THIS_FILE, 1402, false, "overflowed region volumes during visibility from pvs");
			}
		}
	}
}

bool visibility_region_test_sphere(visibility_region const *region, long region_cluster_index, real_point3d const *bounding_center, real bounding_radius)
{
	visibility_cluster const *cluster = visibility_region_get_cluster(region, region_cluster_index);
	bool intersection = false;
	long projection_index;
	long cluster_volume_index;

	for (projection_index = 0; projection_index < region->projection_count; projection_index++)
	{
		for (cluster_volume_index = 0; cluster_volume_index < cluster->volume_counts[projection_index]; cluster_volume_index++)
		{
			visibility_volume const *volume = visibility_region_get_cluster_volume(region, cluster, projection_index, cluster_volume_index);

			if (visibility_volume_test_sphere(volume, bounding_center, bounding_radius) != _visibility_none)
			{
				intersection = true;
				break;
			}
		}
	}

	return intersection;
}

bool visibility_region_test_box(visibility_region const *region, long region_cluster_index, real_rectangle3d const *bounding_box, bool test_frustum_against_cube)
{
	visibility_cluster const *cluster = visibility_region_get_cluster(region, region_cluster_index);
	bool intersection = false;
	long cluster_volume_index;
	long projection_index;

	for (projection_index = 0; projection_index < region->projection_count; projection_index++)
	{
		for (cluster_volume_index = 0; cluster_volume_index < cluster->volume_counts[projection_index]; cluster_volume_index++)
		{
			visibility_volume const *volume = visibility_region_get_cluster_volume(region, cluster, projection_index, cluster_volume_index);

			if (visibility_volume_test_box(volume, bounding_box, test_frustum_against_cube) != _visibility_none)
			{
				intersection = true;
				break;
			}
		}
	}

	return intersection;
}

bool visibility_project_sphere(visibility_projection const *projection, real_point3d const *center, real radius, real_rectangle3d *projected_bounds)
{
	bool projection_valid = true;
	real_point3d basis_space_center;

	match_assert(THIS_FILE, 1479, projection);
	match_assert(THIS_FILE, 1480, center);
	match_assert(THIS_FILE, 1481, projected_bounds);

	matrix4x3_transform_point(&projection->world_to_basis, center, &basis_space_center);

	if (basis_space_center.z > radius)
	{
		projection_valid = false;
	}
	else
	{
		real_rectangle3d sphere_bound;
		long dimension_index;

		for (dimension_index = 0; dimension_index < 2; dimension_index++)
		{
			real dist_2d = sqrt(SQUARE(basis_space_center.n[dimension_index]) + SQUARE(basis_space_center.z));

			if (dist_2d <= radius)
			{
				sphere_bound.m[dimension_index][0] = -FLT_MAX;
				sphere_bound.m[dimension_index][1] = FLT_MAX;
			}
			else
			{
				real alpha = asin(radius / dist_2d);
				real theta = atan2(basis_space_center.n[dimension_index], -basis_space_center.z);

				if (theta - alpha < -_pi / 2.0f)
				{
					sphere_bound.m[dimension_index][0] = -FLT_MAX;
				}
				else
				{
					sphere_bound.m[dimension_index][0] = tan(theta - alpha);
				}

				if (theta + alpha > _pi / 2.0f)
				{
					sphere_bound.m[dimension_index][1] = FLT_MAX;
				}
				else
				{
					sphere_bound.m[dimension_index][1] = tan(theta + alpha);
				}
			}
		}

		sphere_bound.z0 = MIN(basis_space_center.z - radius, -MINIMUM_PROJECTION_DISTANCE);
		sphere_bound.z1 = MIN(basis_space_center.z + radius, -MINIMUM_PROJECTION_DISTANCE);

		*projected_bounds = sphere_bound;
	}

	return projection_valid;
}

bool visibility_project_box(visibility_projection const *projection, real_rectangle3d const *bound, real_rectangle3d *projected_bounds)
{
	bool all_behind = true;
	real_point3d worldspace_points[k_vertices_per_cube_count];
	long corner_index;

	match_assert(THIS_FILE, 1553, projection);
	match_assert(THIS_FILE, 1554, bound);
	match_assert(THIS_FILE, 1555, projected_bounds);

	*projected_bounds = *global_null_rectangle3d;
	rectangle3d_build_vertices(bound, k_vertices_per_cube_count, worldspace_points);

	for (corner_index = 0; corner_index < k_vertices_per_cube_count; corner_index++)
	{
		real_point3d transformed_point;
		real_point3d projected_point;
		real safe_z;

		matrix4x3_transform_point(&projection->world_to_basis, &worldspace_points[corner_index], &transformed_point);

		if (transformed_point.z < -MINIMUM_PROJECTION_DISTANCE)
		{
			all_behind = false;
		}

		safe_z = MIN(-MINIMUM_PROJECTION_DISTANCE, transformed_point.z);
		projected_point.x = -transformed_point.x / safe_z;
		projected_point.y = -transformed_point.y / safe_z;
		projected_point.z = transformed_point.z;

		real_rectangle3d_enclose_point(projected_bounds, &projected_point);
	}

	return !all_behind;
}

bool visibility_project_connected_points_clipped(visibility_projection const *projection, real k_near_plane_offset, real_point3d const *k_world_volume_points, long k_world_volume_points_count, real_point3d *clipped_projected_point_cloud_out, short *clipped_projected_point_cloud_out_count, long k_max_clipped_points_out, real_rectangle3d *projected_bounds, bool clip_near_plane, bool clip_far_plane, bool clip_output_points_to_projection)
{
	static profile_section profile_section_visibility_project_connected_points_clipped = { "visibility_project_connected_points_clipped", NONE, true };

	long const k_max_point_cloud_count = 32;
	long const k_max_edge_count = k_max_point_cloud_count / 2;
	real_point3d working_world_point_cloud[k_max_point_cloud_count];
	real_plane3d projection_near_plane;
	real_plane3d projection_far_plane;
	bool edge_fully_outside_volume[k_max_edge_count];
	bool all_behind = true;

	match_assert(THIS_FILE, 1606, projection);
	match_assert(THIS_FILE, 1607, projected_bounds);
	match_assert(THIS_FILE, 1608, k_world_volume_points);
	match_assert(THIS_FILE, 1609, k_world_volume_points_count<k_max_point_cloud_count);
	match_assert(THIS_FILE, 1610, k_max_clipped_points_out<=k_max_point_cloud_count);

	profile_enter(profile_section_visibility_project_connected_points_clipped);

	clip_far_plane &= projection->far_bounded_flag || projection->far_bounded_spherical_flag;

	*projected_bounds = *global_null_rectangle3d;
	csmemset(edge_fully_outside_volume, 0, sizeof(edge_fully_outside_volume));

	{
		real near_plane_offset = MAX(MINIMUM_PROJECTION_DISTANCE, projection->volume.portal_nearest_z + k_near_plane_offset);
		real_vector3d far_plane_normal;

		plane3d_from_point_and_normal(&projection_near_plane, &projection->volume.world_vertices[_pyramid_tip], &projection->basis_to_world.up);
		plane3d_negate(&projection_near_plane, &projection_near_plane);
		projection_near_plane.d += near_plane_offset;

		negate_vector3d(&projection->basis_to_world.up, &far_plane_normal);
		plane3d_from_point_and_normal(&projection_far_plane, &projection->volume.world_vertices[_pyramid_top_left], &far_plane_normal);
		plane3d_negate(&projection_far_plane, &projection_far_plane);
	}

	csmemcpy(working_world_point_cloud, k_world_volume_points, k_world_volume_points_count * sizeof(real_point3d));

	{
		long const k_number_of_volume_clip_planes = 2;
		long plane_index;

		for (plane_index = 0; plane_index < k_number_of_volume_clip_planes; plane_index++)
		{
			real_plane3d const *intersection_plane;
			bool point_facing[k_max_point_cloud_count];

			if (plane_index == 0 && !clip_near_plane)
			{
				continue;
			}
			if (plane_index == 1 && !clip_far_plane)
			{
				continue;
			}

			if (plane_index == 0)
			{
				intersection_plane = &projection_near_plane;
			}
			else
			{
				intersection_plane = &projection_far_plane;
			}

			for (long point_index = 0; point_index < k_world_volume_points_count; point_index++)
			{
				point_facing[point_index] = plane3d_distance_to_point(intersection_plane, &working_world_point_cloud[point_index]) > -_real_epsilon;
			}

			for (long edge_index = 0; edge_index < k_world_volume_points_count / 2; edge_index++)
			{
				long point_index = edge_index * 2;
				long index_zero = point_index;
				long index_one = point_index + 1;

				match_assert(THIS_FILE, 1693, index_one<k_world_volume_points_count);

				edge_fully_outside_volume[edge_index] |= !point_facing[index_zero] && !point_facing[index_one];
				if (!edge_fully_outside_volume[edge_index] && point_facing[index_zero] != point_facing[index_one])
				{
					real_vector3d edge_vector;
					real intersection_distance;
					real_point3d newly_clipped_point;

					vector_from_points3d(&working_world_point_cloud[index_zero], &working_world_point_cloud[index_one], &edge_vector);
					intersection_distance = vector_intersect_plane3d(&working_world_point_cloud[index_zero], &edge_vector, intersection_plane);
					point_from_line3d(&working_world_point_cloud[index_zero], &edge_vector, intersection_distance, &newly_clipped_point);

					if (!point_facing[index_zero])
					{
						working_world_point_cloud[index_zero] = newly_clipped_point;
					}
					else
					{
						working_world_point_cloud[index_one] = newly_clipped_point;
					}
				}
			}
		}
	}

	{
		long clipped_point_count = 0;
		long edge_index;

		for (edge_index = 0; edge_index < k_world_volume_points_count / 2; edge_index++)
		{
			if (!edge_fully_outside_volume[edge_index])
			{
				for (long point_index = 0; point_index < 2; point_index++)
				{
					long world_point_index = edge_index * 2 + point_index;
					real_point3d basis_space_clip_point;
					real_point3d projected_point;
					real oo_safe_z;

					match_assert(THIS_FILE, 1746, clipped_point_count<k_max_point_cloud_count);
					matrix4x3_transform_point(&projection->world_to_basis, &working_world_point_cloud[world_point_index], &basis_space_clip_point);

					oo_safe_z = -1.0f / MIN(basis_space_clip_point.z, -MINIMUM_PROJECTION_DISTANCE);
					projected_point.x = basis_space_clip_point.x * oo_safe_z;
					projected_point.y = basis_space_clip_point.y * oo_safe_z;
					projected_point.z = basis_space_clip_point.z;

					if (clipped_projected_point_cloud_out)
					{
						match_assert(THIS_FILE, 1758, clipped_point_count<k_max_clipped_points_out);
						clipped_projected_point_cloud_out[clipped_point_count] = projected_point;
					}

					all_behind = false;
					real_rectangle3d_enclose_point(projected_bounds, &projected_point);
					clipped_point_count++;
				}
			}
		}

		if (clipped_projected_point_cloud_out_count)
		{
			*clipped_projected_point_cloud_out_count = (short)clipped_point_count;
		}
	}

	profile_exit(profile_section_visibility_project_connected_points_clipped);

	return !all_behind;
}

bool visibility_draw_projected_box(visibility_projection const *projection, real_rectangle3d const *projected_bounds, real_argb_color const *color)
{
	real_point3d projected_points[k_vertices_per_cube_count];
	long const slice_count = 10;
	real_point3d worldspace_points[k_vertices_per_cube_count];
	long corner_index;
	long slice_index;

	rectangle3d_build_vertices(projected_bounds, k_vertices_per_cube_count, projected_points);

	for (corner_index = 0; corner_index < k_vertices_per_cube_count; corner_index++)
	{
		real_point3d unprojected_point;
		real safe_z = PIN(projected_points[corner_index].z, -65536.0f, 65536.0f);

		unprojected_point.x = -projected_points[corner_index].x * safe_z;
		unprojected_point.y = -projected_points[corner_index].y * safe_z;
		unprojected_point.z = safe_z;
		matrix4x3_inverse_transform_point(&projection->world_to_basis, &unprojected_point, &worldspace_points[corner_index]);
	}

	for (slice_index = 0; slice_index < slice_count; slice_index++)
	{
		real_point3d corners[k_vertices_per_quadrilateral_count];
		real t = (real)slice_index / (slice_count - 1);

		for (corner_index = 0; corner_index < k_vertices_per_quadrilateral_count; corner_index++)
		{
			real_vector3d vec;

			vector_from_points3d(&worldspace_points[corner_index], &worldspace_points[corner_index + k_vertices_per_quadrilateral_count], &vec);
			point_from_line3d(&worldspace_points[corner_index], &vec, t, &corners[corner_index]);
		}

		OLD_render_debug_line(true, &corners[0], &corners[1], color);
		OLD_render_debug_line(true, &corners[1], &corners[3], color);
		OLD_render_debug_line(true, &corners[3], &corners[2], color);
		OLD_render_debug_line(true, &corners[2], &corners[0], color);
	}

	return true;
}

/* ---------- transformed_portal_cache_s */

transformed_portal_cache_s::transformed_portal_cache_s(structure_bsp const *s, visibility_projection const *projection) :
	structure(s),
	collision_bsp(TAG_BLOCK_GET_ELEMENT(&s->collision_bsp, 0, struct collision_bsp const)),
	projection(projection),
	transformed_portal_flags(s->cluster_portals.count, 0)
{
	set_real_vector3d(&clip_plane.n, 0.0f, 0.0f, -1.0f);
	clip_plane.d = 0.0f;
}

transformed_portal_s *transformed_portal_cache_s::transform_portal(long portal_index)
{
	transformed_portal_s *transformed_portal = &transformed_portals[portal_index];

	if (!transformed_portal_flags.test(portal_index))
	{
		cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal const);
		real_point3d basis_points[MAXIMUM_POINTS_PER_PORTAL_HULL];
		real_point3d clipped_points[MAXIMUM_POINTS_PER_PORTAL_HULL];
		long clipped_point_count;
		bool projection_origin_in_portal_flag;

		matrix4x3_transform_points(&projection->world_to_basis, portal->vertices.count, (real_point3d const *)portal->vertices.address, basis_points);
		clipped_point_count = plane3d_clip_polygon(&clip_plane, true, 0.0078125f, portal->vertices.count, basis_points, MAXIMUM_POINTS_PER_PORTAL_HULL, clipped_points);

		transformed_portal->facing = (byte)compute_portal_facing(portal, clipped_point_count, &projection_origin_in_portal_flag);
		transformed_portal->cluster_indices[0] = portal->cluster_indices[0];
		transformed_portal->cluster_indices[1] = portal->cluster_indices[1];
		transformed_portal->nearest_z = FLT_MAX;
		transformed_portal->hull.bounds = *global_null_rectangle2d;
		transformed_portal->hull.point_count = (short)clipped_point_count;

		if (transformed_portal->facing != _portal_facing_none)
		{
			long initial_transformed_point_index = transformed_portal->facing == _portal_facing_below ? clipped_point_count - 1 : 0;
			long transformed_point_delta = transformed_portal->facing == _portal_facing_below ? -1 : 1;
			long clipped_point_index;
			long transformed_point_index;

			for (clipped_point_index = 0, transformed_point_index = initial_transformed_point_index; clipped_point_index < clipped_point_count; clipped_point_index++, transformed_point_index += transformed_point_delta)
			{
				real_point3d const *clipped_point = &clipped_points[clipped_point_index];
				real_point2d *transformed_point = &transformed_portal->hull.points[transformed_point_index];
				real scale = -1.0f / clipped_point->z;

				match_assert(THIS_FILE, 1926, clipped_point->z<-_real_epsilon);

				transformed_point->x = clipped_point->x * scale;
				transformed_point->y = clipped_point->y * scale;
				real_rectangle2d_enclose_point(&transformed_portal->hull.bounds, transformed_point);
				transformed_portal->nearest_z = MIN(transformed_portal->nearest_z, -clipped_point->z);
			}

			if (transformed_portal->facing == _portal_facing_degenerate)
			{
				if (projection_origin_in_portal_flag)
				{
					transformed_portal->nearest_z = (real)MIN(transformed_portal->nearest_z, 0.015625);
					transformed_portal->hull.bounds = projection->volume.frustum_bounds;
					transformed_portal->hull.point_count = (short)projection->convex_hull_point_count;
					csmemcpy(transformed_portal->hull.points, projection->convex_hull_points, projection->convex_hull_point_count * sizeof(real_point2d));
				}
				else
				{
					real_rectangle2d_expand(&transformed_portal->hull.bounds, 0.00390625f, &transformed_portal->hull.bounds);
					transformed_portal->hull.point_count = (short)polygon2d_from_bounds(&transformed_portal->hull.bounds, MAXIMUM_POINTS_PER_PORTAL_HULL, transformed_portal->hull.points);
				}
			}

			if (projection->far_bounded_flag && transformed_portal->nearest_z > projection->far_distance)
			{
				transformed_portal->facing = _portal_facing_none;
			}
		}

		transformed_portal_flags.set(portal_index, true);
	}

	return transformed_portal;
}

long transformed_portal_cache_s::compute_portal_facing(cluster_portal const *portal, long clipped_point_count, bool *projection_origin_in_portal_flag)
{
	long portal_facing;
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&collision_bsp->bsp3d.planes, portal->plane_index, real_plane3d const);
	real distance = plane3d_distance_to_point(plane, &projection->basis_to_world.position);

	if (fabs(distance) > 0.015625)
	{
		*projection_origin_in_portal_flag = false;

		if (clipped_point_count <= 0)
		{
			portal_facing = _portal_facing_none;
		}
		else if (clipped_point_count < 3)
		{
			portal_facing = _portal_facing_degenerate;
		}
		else if (distance < 0.0f)
		{
			portal_facing = _portal_facing_below;
		}
		else
		{
			portal_facing = _portal_facing_above;
		}
	}
	else
	{
		*projection_origin_in_portal_flag = projection_origin_in_portal(portal);

		if (*projection_origin_in_portal_flag || clipped_point_count > 0)
		{
			portal_facing = _portal_facing_degenerate;
		}
		else
		{
			portal_facing = _portal_facing_none;
		}
	}

	return portal_facing;
}

bool transformed_portal_cache_s::projection_origin_in_portal(cluster_portal const *portal)
{
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&collision_bsp->bsp3d.planes, portal->plane_index, real_plane3d const);
	long vertex_index;
	real_point3d origin_on_plane;
	short projection_axis;
	real_point2d origin2d;
	bool projection_sign;
	real_point2d vertices2d[MAXIMUM_VERTICES_PER_CLUSTER_PORTAL];

	projection_axis = projection_from_vector3d(&plane->n);
	projection_sign = projection_sign_from_vector3d(&plane->n, projection_axis) != false;

	point_from_line3d(&projection->basis_to_world.position, &plane->n, -plane3d_distance_to_point(plane, &projection->basis_to_world.position), &origin_on_plane);
	project_point3d(&origin_on_plane, projection_axis, projection_sign, &origin2d);

	for (vertex_index = 0; vertex_index < portal->vertices.count; vertex_index++)
	{
		project_point3d(TAG_BLOCK_GET_ELEMENT(&portal->vertices, vertex_index, real_point3d const), projection_axis, projection_sign, &vertices2d[vertex_index]);
	}

	return convex_hull2d_test_point((short)portal->vertices.count, vertices2d, &origin2d, _real_epsilon) != false;
}

/* ---------- cluster_working_portals_s */

cluster_working_portals_s::cluster_working_portals_s(structure_bsp const *structure) :
	first_working_portal_indices_flags(structure->clusters.count, 0)
{
}

void cluster_working_portals_s::insert(short cluster_index, short working_portal_index)
{
	if (!first_working_portal_indices_flags.test(cluster_index))
	{
		next_working_portal_indices[working_portal_index] = NONE;
		first_working_portal_indices[cluster_index] = working_portal_index;
		first_working_portal_indices_flags.set(cluster_index, true);
	}
	else
	{
		next_working_portal_indices[working_portal_index] = first_working_portal_indices[cluster_index];
		first_working_portal_indices[cluster_index] = working_portal_index;
	}
}

short cluster_working_portals_s::get_first(short cluster_index)
{
	return first_working_portal_indices_flags.test(cluster_index) ? first_working_portal_indices[cluster_index] : NONE;
}

short cluster_working_portals_s::get_next(short cluster_index, short working_portal_index)
{
	short found_working_portal_index;

	match_assert(THIS_FILE, 2083, first_working_portal_indices_flags.test(cluster_index));

	for (found_working_portal_index = first_working_portal_indices[cluster_index]; found_working_portal_index != NONE; found_working_portal_index = next_working_portal_indices[found_working_portal_index])
	{
		if (found_working_portal_index == working_portal_index)
		{
			break;
		}
	}

	match_assert(THIS_FILE, 2097, found_working_portal_index!=NONE);

	return next_working_portal_indices[working_portal_index];
}
