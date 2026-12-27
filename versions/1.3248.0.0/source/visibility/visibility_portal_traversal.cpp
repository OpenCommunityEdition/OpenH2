#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memcpy
#undef memset
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_bsp_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_portal_activation.h"
#include "visibility/visibility_portal_traversal.h"
#include "visibility/visibility_projections_and_volumes.h"

#ifndef TAG_BUILD
#include "math/geometry.h" /* Its declarations restore the register load order in the portal stack. */
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\visibility\\visibility_portal_traversal.cpp"

enum
{
	MAXIMUM_POINTS_PER_PORTAL_HULL = 64,
	MAXIMUM_WORKING_PORTALS = 1024,
	AVERAGE_POINTS_PER_PORTAL_HULL = 20,
	MAXIMUM_WORKING_PORTAL_STACK_POINTS = MAXIMUM_WORKING_PORTALS * AVERAGE_POINTS_PER_PORTAL_HULL
};

enum
{
	_portal_facing_none = 0,
	_portal_facing_below,
	_portal_facing_above,
	_portal_facing_degenerate,
	NUMBER_OF_PORTAL_FACINGS
};

static real const k_visibility_merge_fudge_factor = 1.5f;

/* ---------- types */

template<>
void c_static_flags<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE>::clear_range(long count)
{
	if (count > 0 && count <= MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE)
	{
		long total_flag_count = NUMBEROF(m_flags);
		long last_word = (count - 1) / LONG_BITS;
		long byte_count = last_word * sizeof(unsigned long);
		byte *address = (byte *)m_flags;

		match_assert(STATIC_ARRAYS_H, 2072, (address + byte_count) <= (byte*)&m_flags[total_flag_count]);
		memset(address, 0, byte_count);
		long bits_in_last_word = (count - 1) % LONG_BITS + 1;
		m_flags[last_word] &= ~(0xFFFFFFFFUL >> (LONG_BITS - bits_in_last_word));
	}
}

template<>
void c_static_flags<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE>::fill(long count, byte value)
{
	match_vassert(STATIC_ARRAYS_H, 1879, IN_RANGE_INCLUSIVE(count, 0, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE), "IN_RANGE_INCLUSIVE(count, 0, t_type_maximum_count)");
	memset(m_flags, value, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(unsigned long));
}

template void c_static_flags<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE>::fill(long, byte);

struct portal_hull_s
{
	real_rectangle2d bounds;
	short point_count;
	real_point2d *points;
};

struct transformed_portal_s
{
	unsigned long flags;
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
	c_static_flags<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> traversed_portal_flags;
};

struct working_portal_stack_s
{
	c_static_stack<working_portal_s, MAXIMUM_WORKING_PORTALS> portal_stack;
	c_static_stack_allocator<real_point2d, MAXIMUM_WORKING_PORTAL_STACK_POINTS> point_stack;
};

template<typename t_index, long k_count>
struct static_index_queue_s
{
	long read;
	long write;
	t_index indices[k_count];

	static_index_queue_s() :
		read(0),
		write(0)
	{
	}

	bool valid()
	{
		return read >= 0 && read < k_count && write >= 0 && write < k_count;
	}

	bool empty()
	{
		match_assert(THIS_FILE, 111, valid());

		return read == write;
	}

	bool full()
	{
		match_assert(THIS_FILE, 112, valid());

		return (write + 1) % k_count == read;
	}

	long increment(long &index)
	{
		long result = index;

		index = index + 1;
		if (index == k_count)
		{
			index = 0;
		}

		return result;
	}

	void enqueue(t_index index)
	{
		match_assert(THIS_FILE, 114, !full());

		indices[increment(write)] = index;
	}

	t_index dequeue()
	{
		match_assert(THIS_FILE, 115, !empty());

		return indices[increment(read)];
	}
};

struct transformed_portal_cache_s
{
	structure_bsp const *structure;
	struct collision_bsp const *collision_bsp;
	visibility_projection const *projection;
	real_plane3d clip_plane;
	c_static_flags<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> transformed_portal_flags;
	c_static_array<transformed_portal_s, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> transformed_portals;
	c_static_stack_allocator<real_point2d, MAXIMUM_WORKING_PORTAL_STACK_POINTS> point_stack;

	transformed_portal_cache_s(structure_bsp const *s, visibility_projection const *projection);
	transformed_portal_s *transform_portal(long portal_index);
	long compute_portal_facing(cluster_portal const *portal, long clipped_point_count, bool *projection_origin_in_portal_flag);
	bool projection_origin_in_portal(cluster_portal const *portal);
};

struct cluster_working_portals_s
{
	c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> first_working_portal_indices_flags;
	c_static_array<short, MAXIMUM_CLUSTERS_PER_STRUCTURE> first_working_portal_indices;
	c_static_array<short, MAXIMUM_WORKING_PORTALS> next_working_portal_indices;

	cluster_working_portals_s(structure_bsp const *structure);
	void insert(short cluster_index, short working_portal_index);
	short get_first(short cluster_index);
	short get_next(short cluster_index, short working_portal_index);
};

/* ---------- prototypes */

static bool build_working_portal_stack_traverse_portals(long projection_index, long initial_cluster_index, working_portal_stack_s *working_portal_stack, cluster_working_portals_s *cluster_working_portals, static_index_queue_s<short, MAXIMUM_WORKING_PORTALS> *working_portal_index_queue, transformed_portal_cache_s *transformed_portal_cache, visibility_projection const *projections);
static short build_working_portal_stack_setup_seed_working_portal(working_portal_stack_s *working_portal_stack, long initial_cluster_index, visibility_projection const *projection, long projection_index);
void build_working_portal_stack_merge_working_portals(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack);
void build_working_portal_stack_build_region(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, s_visibility_region *region);
bool build_working_portal_stack_add_working_portal_to_region(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, s_visibility_region *region, long working_portal_index, long cluster_index);
static short search_working_portal_parents(working_portal_stack_s *working_portal_stack, short working_portal_index, short portal_index);
static bool portal_hulls_intersect(portal_hull_s const *hull0, portal_hull_s const *hull1, portal_hull_s *result);
void render_debug_working_portal_stack(visibility_projection const *projection, working_portal_stack_s const *working_portal_stack);
static void render_debug_working_portal(working_portal_s const *working_portal, visibility_projection const *projection, real_argb_color const *color);
void render_debug_visibility_region(s_visibility_region const *region);
bool compare_region_cluster_indices(long cluster_a_index, long cluster_b_index, s_visibility_region const *region);

/* ---------- globals */

long visibility_debug_portals_cluster_index = NONE;
bool visibility_perform_final_checks = true;
bool visibility_merge_working_portals = true;

long visibility_debug_light_cluster_intersections_mode;
bool visibility_debug_light_cluster_intersections;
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

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

/* ---------- code */

void visibility_build_region_from_projections(long projection_count, visibility_projection const *projections, long initial_cluster_index, bool ignore_portal_volumes, bool region_is_rendered_camera, s_visibility_region *region)
{
	match_assert(THIS_FILE, 685, projection_count>0);
	match_assert(THIS_FILE, 686, projections);
	match_assert(THIS_FILE, 687, region);
	match_assert(THIS_FILE, 688, region->clusters);
	match_assert(THIS_FILE, 689, region->volumes);

	profile_enter(L"visibility_build_region_from_projections");

	region->projection_count = (short)projection_count;
	if (projections != region->projections)
	{
		memcpy(region->projections, projections, projection_count * sizeof(visibility_projection));
	}
	region->cluster_count = 0;
	region->volume_count = 0;

	if (initial_cluster_index != NONE)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		long clusters_to_region_clusters[MAXIMUM_CLUSTERS_PER_STRUCTURE];
		long projection_index;

		memset(clusters_to_region_clusters, NONE, sizeof(clusters_to_region_clusters));

		for (projection_index = 0; projection_index < projection_count; projection_index++)
		{
			visibility_projection const *projection = &projections[projection_index];
			working_portal_stack_s working_portal_stack;
			transformed_portal_cache_s transformed_portal_cache(structure, projection);
			cluster_working_portals_s cluster_working_portals(structure);

			profile_enter(L"visibility_build_portals_traverse");
			{
				static_index_queue_s<short, MAXIMUM_WORKING_PORTALS> working_portal_index_queue;
				short initial_working_portal_index = build_working_portal_stack_setup_seed_working_portal(&working_portal_stack, initial_cluster_index, projection, projection_index);

				cluster_working_portals.insert((short)initial_cluster_index, initial_working_portal_index);
				working_portal_index_queue.enqueue(initial_working_portal_index);

				build_working_portal_stack_traverse_portals(projection_index, initial_cluster_index, &working_portal_stack, &cluster_working_portals, &working_portal_index_queue, &transformed_portal_cache, projections);
			}
			profile_exit();

			if (visibility_debug_portals && region_is_rendered_camera)
			{
				render_debug_working_portal_stack(projection, &working_portal_stack);
			}

			profile_enter(L"visibility_build_portals_merge");
			build_working_portal_stack_merge_working_portals(&cluster_working_portals, &working_portal_stack);
			profile_exit();

			profile_enter(L"visibility_build_portals_build_region");
			build_working_portal_stack_build_region(&cluster_working_portals, &working_portal_stack, clusters_to_region_clusters, projections, projection_index, region);
			profile_exit();
		}
	}

	qsort_4byte(region->cluster_remap_table, region->cluster_count, (sort_4byte_compare_function)compare_region_cluster_indices, region);
	render_debug_visibility_region(region);

	profile_exit();
}

static bool build_working_portal_stack_traverse_portals(long projection_index, long initial_cluster_index, working_portal_stack_s *working_portal_stack, cluster_working_portals_s *cluster_working_portals, static_index_queue_s<short, MAXIMUM_WORKING_PORTALS> *working_portal_index_queue, transformed_portal_cache_s *transformed_portal_cache, visibility_projection const *projections)
{
	bool success = true;
	bool working_portal_stack_overflowed_flag = false;
	bool working_portal_index_queue_overflowed_flag = false;
	bool transform_portal_point_stack_overflowed_flag = false;

	match_assert(THIS_FILE, 208, cluster_working_portals);
	match_assert(THIS_FILE, 209, working_portal_stack);
	match_assert(THIS_FILE, 210, working_portal_index_queue);
	match_assert(THIS_FILE, 211, transformed_portal_cache);
	match_assert(THIS_FILE, 212, projections);

	while (!working_portal_index_queue->empty())
	{
		short working_portal_index = working_portal_index_queue->dequeue();
		working_portal_s const *working_portal = working_portal_stack->portal_stack.get(working_portal_index);
		short cluster_index = working_portal->cluster_index;
		structure_bsp const *structure = global_structure_bsp_get();
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 221, structure)->clusters, cluster_index, structure_cluster);
		match_assert(THIS_FILE, 225, cluster);
		long portal_index_index;

		for (portal_index_index = 0; portal_index_index < cluster->portal_indices.count; portal_index_index++)
		{
			long portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 230, cluster)->portal_indices, portal_index_index, short);
			transformed_portal_s const *transformed_portal = transformed_portal_cache->transform_portal(portal_index);

			if (transformed_portal)
			{
				if (!working_portal->traversed_portal_flags.test(portal_index) &&
					portal_activation_portal_is_active(portal_index) &&
					!(transformed_portal->facing == _portal_facing_below && TEST_FLAG(transformed_portal->flags, _cluster_portal_one_way_bit)) &&
					!(transformed_portal->facing == _portal_facing_above && TEST_FLAG(transformed_portal->flags, _cluster_portal_one_way_reversed_bit)) &&
					((transformed_portal->facing == _portal_facing_below && transformed_portal->cluster_indices[0] == cluster_index) ||
						(transformed_portal->facing == _portal_facing_above && transformed_portal->cluster_indices[1] == cluster_index) ||
						(transformed_portal->facing == _portal_facing_degenerate && search_working_portal_parents(working_portal_stack, working_portal_index, (short)portal_index) == NONE)) &&
					rectangle_intersects_rectangle2d(&working_portal->hull.bounds, &transformed_portal->hull.bounds))
				{
					if (!working_portal_stack->portal_stack.full() && working_portal_stack->point_stack.remaining() >= MAXIMUM_POINTS_PER_PORTAL_HULL)
					{
						short new_working_portal_index = (short)working_portal_stack->portal_stack.push();
						working_portal_s *new_working_portal = working_portal_stack->portal_stack.get(new_working_portal_index);

						new_working_portal->hull.points = working_portal_stack->point_stack.allocate(MAXIMUM_POINTS_PER_PORTAL_HULL);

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
							new_working_portal->traversed_portal_flags = working_portal->traversed_portal_flags;
							new_working_portal->traversed_portal_flags.set(portal_index, true);

							working_portal_stack->point_stack.reallocate(new_working_portal->hull.points, new_working_portal->hull.point_count);
							real_rectangle2d_enclose_points(&new_working_portal->hull.bounds, new_working_portal->hull.point_count, new_working_portal->hull.points);

							if (visibility_debug_working_portals)
							{
								real_argb_color color;
								visibility_projection const *projection = &projections[projection_index];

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
							working_portal_stack->point_stack.deallocate(new_working_portal->hull.points);
							working_portal_stack->portal_stack.pop();
						}
					}
					else
					{
						working_portal_stack_overflowed_flag = true;
					}
				}
			}
			else
			{
				transform_portal_point_stack_overflowed_flag = true;
			}
		}
	}

	if (working_portal_stack_overflowed_flag)
	{
		error(_error_silent, "overflowed working portal stack during visibility traversal");
		success = false;
	}

	if (transform_portal_point_stack_overflowed_flag)
	{
		error(_error_silent, "overflowed transform portal poitn stack during visibility traversal");
		success = false;
	}

	if (working_portal_index_queue_overflowed_flag)
	{
		error(_error_silent, "overflowed working portal index queue during visibility traversal");
		success = false;
	}

	return success;
}

static short build_working_portal_stack_setup_seed_working_portal(working_portal_stack_s *working_portal_stack, long initial_cluster_index, visibility_projection const *projection, long projection_index)
{
	short initial_working_portal_index;
	working_portal_s *working_portal;

	match_assert(THIS_FILE, 389, working_portal_stack);
	match_assert(THIS_FILE, 390, projection);

	initial_working_portal_index = (short)working_portal_stack->portal_stack.push();
	working_portal = working_portal_stack->portal_stack.get(initial_working_portal_index);

	working_portal->projection_index = projection_index;
	working_portal->parent_working_portal_index = NONE;
	working_portal->portal_index = NONE;
	working_portal->created_volume_index = NONE;
	working_portal->killed_by_index = NONE;
	working_portal->cluster_index = (short)initial_cluster_index;
	working_portal->hull.bounds = projection->volume.frustum_bounds;

	match_assert(THIS_FILE, 403, working_portal_stack->point_stack.remaining()>=projection->convex_hull_point_count);

	working_portal->hull.points = working_portal_stack->point_stack.allocate(projection->convex_hull_point_count);
	match_vassert(THIS_FILE, 406, projection->convex_hull_point_count >= 0 && projection->convex_hull_point_count <= NUMBEROF(projection->convex_hull_points),
		"projection->convex_hull_point_count >= 0 && projection->convex_hull_point_count <= _countof(projection->convex_hull_points)");
	memcpy(working_portal->hull.points, projection->convex_hull_points, projection->convex_hull_point_count * sizeof(real_point2d));
	working_portal->hull.point_count = (short)projection->convex_hull_point_count;
	working_portal->nearest_z = 0.0f;
	working_portal->traversed_portal_flags.clear_range(MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE);

	return initial_working_portal_index;
}

void build_working_portal_stack_merge_working_portals(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack)
{
	long cluster_index;
	long merged_count = 0;
	structure_bsp const *structure = global_structure_bsp_get();

	match_assert(THIS_FILE, 423, cluster_working_portals);
	match_assert(THIS_FILE, 424, working_portal_stack);

	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		long working_portal_index = cluster_working_portals->get_first((short)cluster_index);

		while (working_portal_index != NONE)
		{
			working_portal_s *working_portal = working_portal_stack->portal_stack.get(working_portal_index);
			long other_working_portal_index = cluster_working_portals->get_next((short)cluster_index, (short)working_portal_index);

			while (other_working_portal_index != NONE)
			{
				working_portal_s *other_working_portal = working_portal_stack->portal_stack.get(other_working_portal_index);
				real summed_area;
				real merged_area;
				real_rectangle2d merged_bounds = other_working_portal->hull.bounds;

				real_rectangle2d_enclose_rectangle(&merged_bounds, &working_portal->hull.bounds);
				merged_area = real_rectangle2d_area(&merged_bounds);
				summed_area = real_rectangle2d_area(&working_portal->hull.bounds) + real_rectangle2d_area(&other_working_portal->hull.bounds);

				if (merged_area < summed_area * k_visibility_merge_fudge_factor)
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

void build_working_portal_stack_build_region(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, s_visibility_region *region)
{
	long working_portal_index;
	long working_portal_count;

	match_assert(THIS_FILE, 577, cluster_working_portals);
	match_assert(THIS_FILE, 578, working_portal_stack);
	match_assert(THIS_FILE, 579, projections);
	match_assert(THIS_FILE, 580, region);

	for (working_portal_index = 0, working_portal_count = working_portal_stack->portal_stack.count(); working_portal_index < working_portal_count; working_portal_index++)
	{
		long cluster_index = working_portal_stack->portal_stack.get(working_portal_index)->cluster_index;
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
			match_assert(THIS_FILE, 615, clusters_to_region_clusters[cluster_index]==NONE);
		}
	}
}

bool build_working_portal_stack_add_working_portal_to_region(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, s_visibility_region *region, long working_portal_index, long cluster_index)
{
	structure_bsp const *structure = global_structure_bsp_get();
	visibility_cluster *region_cluster = NULL;
	long region_cluster_index;
	bool success = true;

	match_assert(THIS_FILE, 483, cluster_index>=0 && cluster_index<structure->clusters.count);

	region_cluster_index = clusters_to_region_clusters[cluster_index];

	if (region_cluster_index != NONE)
	{
		match_assert(THIS_FILE, 488, (region_cluster_index >= 0) && (region_cluster_index < region->cluster_count));

		region_cluster = &region->clusters[region_cluster_index];
	}
	else if (region->cluster_count < MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION)
	{
		region_cluster_index = region->cluster_count++;
		region->cluster_remap_table[region_cluster_index] = region_cluster_index;
		clusters_to_region_clusters[cluster_index] = region_cluster_index;

		region_cluster = &region->clusters[region_cluster_index];
		region_cluster->cluster_index = (short)cluster_index;
		memset(region_cluster->volume_counts, 0, sizeof(region_cluster->volume_counts));
		memset(region_cluster->first_volume_indices, NONE, sizeof(region_cluster->first_volume_indices));
	}
	else
	{
		error(_error_silent, "overflowed region clusters during region building");
		success = false;
	}

	if (success)
	{
		match_assert(THIS_FILE, 513, region_cluster);

		do
		{
			if (region->volume_count < MAXIMUM_VOLUMES_PER_VISIBILITY_REGION)
			{
				working_portal_s *working_portal = working_portal_stack->portal_stack.get(working_portal_index);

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
							cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 536, structure)->cluster_portals, working_portal->portal_index, cluster_portal);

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
				error(_error_silent, "overflowed region volumes during region building");
				success = false;
				break;
			}

			working_portal_index = cluster_working_portals->get_next((short)cluster_index, (short)working_portal_index);
		}
		while (working_portal_index != NONE);
	}

	return success;
}

static short search_working_portal_parents(working_portal_stack_s *working_portal_stack, short working_portal_index, short portal_index)
{
	while (working_portal_index != NONE)
	{
		working_portal_s const *working_portal = working_portal_stack->portal_stack.get(working_portal_index);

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
	result->point_count = convex_hull2d_intersect_new(hull0->point_count, hull0->points, hull1->point_count, hull1->points, MAXIMUM_POINTS_PER_PORTAL_HULL, result->points, k_real_epsilon);

	if (result->point_count == NONE)
	{
		result->point_count = hull0->point_count;
		memcpy(result->points, hull0->points, hull0->point_count * sizeof(real_point2d));
	}

	return result->point_count >= 3;
}

void render_debug_working_portal_stack(visibility_projection const *projection, working_portal_stack_s const *working_portal_stack)
{
	real scale = 2.0f * projection->near_distance;
	structure_bsp const *structure = global_structure_bsp_get();

	for (long working_portal_index = 0, working_portal_count = working_portal_stack->portal_stack.count(); working_portal_index < working_portal_count; working_portal_index++)
	{
		working_portal_s const *working_portal = working_portal_stack->portal_stack.get(working_portal_index);
		bool render_this_portal = true;

		if (visibility_debug_portals_cluster_index != NONE)
		{
			if (working_portal->portal_index != NONE)
			{
				cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 856, structure)->cluster_portals, working_portal->portal_index, cluster_portal const);

				if (portal->cluster_indices[0] != visibility_debug_portals_cluster_index && portal->cluster_indices[1] != visibility_debug_portals_cluster_index)
				{
					render_this_portal = false;
				}
			}
			else if (working_portal->cluster_index != visibility_debug_portals_cluster_index)
			{
				render_this_portal = false;
			}
		}

		if (render_this_portal)
		{
			long point_index;
			real_point3d points[MAXIMUM_POINTS_PER_PORTAL_HULL];
			real_argb_color const *col = global_real_argb_white;

			if (working_portal->portal_index != NONE)
			{
				cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 881, structure)->cluster_portals, working_portal->portal_index, cluster_portal const);
				match_assert(THIS_FILE, 883, portal);

				if (TEST_FLAG(portal->flags, _cluster_portal_one_way_bit) || TEST_FLAG(portal->flags, _cluster_portal_one_way_reversed_bit))
				{
					col = global_real_argb_yellow;
				}

				if (TEST_FLAG(portal->flags, _cluster_portal_door_bit))
				{
					col = portal_activation_portal_is_active(working_portal->portal_index) ? global_real_argb_green : global_real_argb_red;
				}

				if (TEST_FLAG(portal->flags, _cluster_portal_ai_deafening_bit))
				{
					col = global_real_argb_blue;
				}

				{
					real_point3d *ppoints = (real_point3d *)tag_block_get_address(&portal->vertices);
					real_vector3d dir;
					real_vector3d c_b;
					real_vector3d a_b;
					real_point3d point;

					vector_from_points3d(&ppoints[1], &ppoints[2], &c_b);
					vector_from_points3d(&ppoints[1], ppoints, &a_b);
					normalize3d(&c_b);
					normalize3d(&a_b);
					cross_product3d(&c_b, &a_b, &dir);
					normalize3d(&dir);
					point_from_line3d(ppoints, &dir, 1.0f, &point);

					render_debug_line(true, ppoints, &point, global_real_argb_magenta);
				}
			}

			for (point_index = 0; point_index < working_portal->hull.point_count; point_index++)
			{
				real_point2d const *p = &working_portal->hull.points[point_index];
				real_point3d *q = &points[point_index];

				set_real_point3d(q, scale * p->x, scale * p->y, -scale);
				matrix4x3_transform_point(&projection->basis_to_world, q, q);
			}

			render_debug_polygon_edges(points, working_portal->hull.point_count, col);
		}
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

		render_debug_polygon_edges(points, working_portal->hull.point_count, global_real_argb_white);
	}
}

void render_debug_visibility_region(s_visibility_region const *region)
{
	if (visibility_debug_region_projections)
	{
		for (long projection_index = 0; projection_index < region->projection_count; projection_index++)
		{
			visibility_projection const *projection = &region->projections[projection_index];
			long const slice_count = 15;
			long slice_index;

			for (slice_index = 0; slice_index < slice_count; slice_index++)
			{
				real t = (real)slice_index / (real)(slice_count - 1);
				real z_distance = ((projection->far_distance - projection->near_distance) * t) + projection->near_distance;
				real_point3d slice_points[NUMBEROF(projection->convex_hull_points)];
				long point_index;

				for (point_index = 0; point_index < projection->convex_hull_point_count; point_index++)
				{
					real_point3d basis_space_point;

					basis_space_point.x = projection->convex_hull_points[point_index].x * z_distance;
					basis_space_point.y = projection->convex_hull_points[point_index].y * z_distance;
					basis_space_point.z = -z_distance;

					matrix4x3_transform_point(&projection->basis_to_world, &basis_space_point, &slice_points[point_index]);
				}

				render_debug_polygon_edges(slice_points, (short)projection->convex_hull_point_count, global_real_argb_cyan);
			}
		}
	}

	if (visibility_debug_region_volumes)
	{
		for (long volume_index = 0; volume_index < region->volume_count; volume_index++)
		{
			visibility_volume const *volume = &region->volumes[volume_index];
			bool draw = true;

			if (draw)
			{
				render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_bottom_left], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_bottom_right], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_top_right], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_top_left], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
			}
		}
	}
}

bool compare_region_cluster_indices(long cluster_a_index, long cluster_b_index, s_visibility_region const *region)
{
	visibility_cluster const *cluster_a = visibility_region_get_cluster(region, cluster_a_index);
	visibility_cluster const *cluster_b = visibility_region_get_cluster(region, cluster_b_index);

	return cluster_a->cluster_index > cluster_b->cluster_index;
}

void visibility_build_region_from_pvs(visibility_projection const *projection, long initial_cluster_reference, s_visibility_region *region)
{
	match_assert(THIS_FILE, 1064, projection);

	region->projections[0] = *projection;
	region->projection_count = 1;
	region->cluster_count = 0;
	region->volume_count = 0;

	if (initial_cluster_reference != NONE)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		unsigned long pvs_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
		long pvs_size_bytes = BIT_VECTOR_SIZE_IN_LONGS(structure->clusters.count) * sizeof(unsigned long);

		match_assert(THIS_FILE, 1078, pvs_size_bytes<=sizeof(pvs_bitvector));
		structure_bsp_compute_cluster_active_pvs(structure, (short)initial_cluster_reference, pvs_bitvector, (short)pvs_size_bytes);

		{
			bool region_clusters_overflowed_flag = false;
			bool region_volumes_overflowed_flag = false;
			long cluster_index;

			for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
			{
				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1090, pvs_bitvector), cluster_index))
				{
					if (region->cluster_count < MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION)
					{
						visibility_cluster *cluster = &region->clusters[region->cluster_count];

						region->cluster_remap_table[region->cluster_count] = region->cluster_count;
						cluster->cluster_index = (short)cluster_index;
						cluster->volume_counts[0] = 0;
						cluster->first_volume_indices[0] = NONE;
						region->cluster_count++;

						if (region->volume_count < MAXIMUM_VOLUMES_PER_VISIBILITY_REGION)
						{
							short volume_index = region->volume_count++;
							visibility_volume *volume = &region->volumes[volume_index];
							bool visibility_volume_build_success = visibility_volume_build(projection, 0, &projection->volume.frustum_bounds, volume);

							match_assert(THIS_FILE, 1113, visibility_volume_build_success);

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
				error(_error_silent, "overflowed region clusters during visibility from pvs");
			}

			if (region_volumes_overflowed_flag)
			{
				error(_error_silent, "overflowed region volumes during visibility from pvs");
			}
		}

		qsort_4byte(region->cluster_remap_table, region->cluster_count, (sort_4byte_compare_function)compare_region_cluster_indices, region);
	}
}

/* ---------- transformed_portal_cache_s */

transformed_portal_cache_s::transformed_portal_cache_s(structure_bsp const *s, visibility_projection const *projection) :
	structure(s),
	collision_bsp(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1158, s)->collision_bsp, 0, struct collision_bsp const)),
	projection(projection),
	transformed_portal_flags(s->cluster_portals.count, 0),
	transformed_portals{}
{
	set_real_vector3d(&clip_plane.n, 0.0f, 0.0f, -1.0f);
	clip_plane.d = 0.0f;
}

transformed_portal_s *transformed_portal_cache_s::transform_portal(long portal_index)
{
	transformed_portal_s *transformed_portal = &transformed_portals[portal_index];

	if (!transformed_portal_flags.test(portal_index))
	{
		if (point_stack.remaining() >= MAXIMUM_POINTS_PER_PORTAL_HULL)
		{
			cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1180, structure)->cluster_portals, portal_index, cluster_portal const);
			match_assert(THIS_FILE, 1186, portal);
			real_point3d basis_points[MAXIMUM_POINTS_PER_PORTAL_HULL];
			real_point3d clipped_points[MAXIMUM_POINTS_PER_PORTAL_HULL];
			long clipped_point_count;
			bool projection_origin_in_portal_flag;

			matrix4x3_transform_points(&projection->world_to_basis, portal->vertices.count, (real_point3d const *)tag_block_get_address(&portal->vertices), basis_points);
			clipped_point_count = plane3d_clip_polygon(&clip_plane, true, 0.0078125f, portal->vertices.count, basis_points, MAXIMUM_POINTS_PER_PORTAL_HULL, clipped_points);

			transformed_portal->facing = (byte)compute_portal_facing(portal, clipped_point_count, &projection_origin_in_portal_flag);
			transformed_portal->cluster_indices[0] = portal->cluster_indices[0];
			transformed_portal->cluster_indices[1] = portal->cluster_indices[1];
			transformed_portal->nearest_z = k_real_max;
			transformed_portal->hull.bounds = *global_null_rectangle2d;
			transformed_portal->hull.points = point_stack.allocate(MAXIMUM_POINTS_PER_PORTAL_HULL);
			transformed_portal->hull.point_count = (short)clipped_point_count;
			transformed_portal->flags = portal->flags;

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

					match_assert(THIS_FILE, 1226, clipped_point->z<-_real_epsilon);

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
						memcpy(transformed_portal->hull.points, projection->convex_hull_points, projection->convex_hull_point_count * sizeof(real_point2d));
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

				point_stack.reallocate(transformed_portal->hull.points, transformed_portal->hull.point_count);
			}

			transformed_portal_flags.set(portal_index, true);
		}
		else
		{
			transformed_portal = NULL;
		}
	}

	return transformed_portal;
}

long transformed_portal_cache_s::compute_portal_facing(cluster_portal const *portal, long clipped_point_count, bool *projection_origin_in_portal_flag)
{
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&collision_bsp->bsp3d.planes, portal->plane_index, real_plane3d const);
	real distance = plane3d_distance_to_point(plane, &projection->basis_to_world.position);
	long portal_facing;

	if ((real)fabs(distance) > 0.015625f)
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

static inline short portal_projection_axis(real_vector3d const *n)
{
	match_assert(REAL_MATH_H, 1131, n);

	real i = (real)fabs(n->i);
	real j = (real)fabs(n->j);
	real k = (real)fabs(n->k);
	if (k >= j && k >= i)
	{
		return _z;
	}
	else if (j >= i)
	{
		return _y;
	}
	else
	{
		return _x;
	}
}

bool transformed_portal_cache_s::projection_origin_in_portal(cluster_portal const *portal)
{
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&collision_bsp->bsp3d.planes, portal->plane_index, real_plane3d const);
	short projection_axis;
	bool projection_sign;
	real_point3d origin_on_plane;
	real_point2d origin2d;
	real_point2d vertices2d[MAXIMUM_VERTICES_PER_CLUSTER_PORTAL];
	long vertex_index;

	projection_axis = portal_projection_axis(&plane->n);
	projection_sign = plane->n.n[projection_axis] > 0.0f;

	point_from_line3d(&projection->basis_to_world.position, &plane->n, -plane3d_distance_to_point(plane, &projection->basis_to_world.position), &origin_on_plane);
	project_point3d(&origin_on_plane, projection_axis, projection_sign, &origin2d);

	for (vertex_index = 0; vertex_index < portal->vertices.count; vertex_index++)
	{
		project_point3d(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1345, portal)->vertices, vertex_index, real_point3d const), projection_axis, projection_sign, &vertices2d[vertex_index]);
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

	match_assert(THIS_FILE, 1390, first_working_portal_indices_flags.test(cluster_index));

	for (found_working_portal_index = first_working_portal_indices[cluster_index]; found_working_portal_index != NONE; found_working_portal_index = next_working_portal_indices[found_working_portal_index])
	{
		if (found_working_portal_index == working_portal_index)
		{
			break;
		}
	}

	match_assert(THIS_FILE, 1404, found_working_portal_index!=NONE);

	return next_working_portal_indices[working_portal_index];
}
