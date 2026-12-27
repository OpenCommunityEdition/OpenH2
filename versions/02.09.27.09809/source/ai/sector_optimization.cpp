/* ---------- headers */

#include <stdio.h>

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_optimization.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "memory/array.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\ai\\sector_optimization.cpp"

/* ---------- macros */

/* the new index of something that may be NONE */
#define REMAP_INDEX(type, index, table) \
	if ((index) != UNSIGNED_SHORT_MAX) \
	{ \
		(index) = (type)(table)[index]; \
	} \
	else \
	{ \
		(index) = UNSIGNED_SHORT_MAX; \
	}

/* ---------- prototypes */

static bool remove_edge(long link_index, long link1, long link2, long link3, long link4);
static bool fuse_edges(long first_link_index, long last_link_index, long sector_index);
bool remove_degenerate_sector(long sector_index);
static inline bool needs_curvature_test(bool ignore_interior, sector_constructor *s0, sector_constructor *s1);
static bool surfaces_compatible(long sector_index0, long sector_index1, link_constructor *link);
static bool sector_removable(pathfinding_data *pf_data, long sector_index);
static real dot_between(real_point3d *p0, real_point3d *p1, real_point3d *p2);
static bool links_redundant(link_constructor *l1, link_constructor *l2);
static bool remove_redundant_edges(bool verbose);
static bool remove_degenerate_sectors(bool verbose);
static bool links_collinear(long link_index0, long link_index1);
static bool collapse_t_junction(long link_index, long vertex_index);
static bool collapse_t_junctions(void);
static bool surfaces_fusible(long sector_index0, long sector_index1, long other_sector_index, link_constructor *l1, link_constructor *l2);
static bool collapse_links(bool verbose, bool ignore_interior);
static bool collapse_and_fuse_links(bool verbose);

/* ---------- globals */

/* the original's names of these switches are not known */
bool g_optimize_t_junctions = true;
bool g_optimize_collapse_t_junctions = true;
bool g_optimize_remove_degenerate_sectors = true;
bool g_optimize_remove_redundant_edges = true;
bool g_optimize_collapse_and_fuse_links = true;
bool g_optimize_collapse_links = true;
short g_maximum_optimization_passes = 50;

static unsigned long *g_processed_vertices;

/* ---------- code */

bool sectors_optimize(bool verbose)
{
	short pass = 1;
	bool changed;

	progress_new("PATHFINDING: Optimizing sectors");

	do
	{
		if (pass >= g_maximum_optimization_passes)
		{
			break;
		}

		changed = false;

		if (verbose)
		{
			printf("Pass %i\n", pass);
		}

		if (g_optimize_collapse_links)
		{
			changed = collapse_links(verbose, false);
		}
		progress_update(0, 1);

		if (g_optimize_collapse_and_fuse_links)
		{
			changed |= collapse_and_fuse_links(verbose);
		}
		progress_update(0, 1);

		if (g_optimize_remove_redundant_edges)
		{
			changed |= remove_redundant_edges(verbose);
		}
		progress_update(0, 1);

		if (g_optimize_remove_degenerate_sectors)
		{
			changed |= remove_degenerate_sectors(verbose);
		}
		progress_update(0, 1);

		if (g_optimize_collapse_t_junctions)
		{
			changed |= collapse_t_junctions();
		}
		progress_update(0, 1);

		if (g_optimize_remove_degenerate_sectors)
		{
			changed |= remove_degenerate_sectors(verbose);
		}
		progress_update(1, 1);
		pass++;
	}
	while (changed);

	progress_done();

	return true;
}

static bool collapse_links(bool verbose, bool ignore_interior)
{
	long collapsed_link_count = 0;
	long removed_sector_count = 0;
	long link_index;

	for (link_index = 0; link_index < global_num_links; link_index++)
	{
		link_constructor *link = link_constructor_get(link_index);

		if (link->index != NONE && !link->deleted && link->hint_index == NONE)
		{
			long degenerate_sector_count = 0;

			if (collapse_link(link_index, &degenerate_sector_count, false, ignore_interior))
			{
				collapsed_link_count++;
				removed_sector_count += degenerate_sector_count;
			}
		}
	}

	if (verbose)
	{
		printf("Collapsed %i links\n", collapsed_link_count);
		printf("Removed %i degenerate sectors\n", removed_sector_count);
	}

	return collapsed_link_count > 0;
}

static bool collapse_and_fuse_links(bool verbose)
{
	long collapsed_link_count = 0;
	long removed_sector_count = 0;
	long link_index;

	for (link_index = 0; link_index < global_num_links; link_index++)
	{
		link_constructor *link = link_constructor_get(link_index);

		if (link->index != NONE && !link->deleted && link->hint_index == NONE)
		{
			long degenerate_sector_count = 0;

			if (collapse_link(link_index, &degenerate_sector_count, true, false))
			{
				collapsed_link_count++;
				removed_sector_count += degenerate_sector_count;
			}
		}
	}

	if (verbose)
	{
		printf("Collapsed %i links\n", collapsed_link_count);
		printf("Removed %i degenerate sectors\n", removed_sector_count);
	}

	return collapsed_link_count > 0;
}

/* Removes the link between two sectors when the sector that results is still convex.
   link1 and link2 meet at the first vertex of the link, link3 and link4 at the second. */
bool collapse_link(long link_index, long *degenerate_sector_count, bool fuse, bool ignore_interior)
{
	bool success = false;
	link_constructor *link = link_constructor_get(link_index);

	match_assert(THIS_FILE, 181, link->sectors[0] != link->sectors[1]);
	match_assert(THIS_FILE, 182, link->links[0] != link_index);
	match_assert(THIS_FILE, 183, link->links[1] != link_index);

	long sector0 = link->sectors[0];
	long sector1 = link->sectors[1];
	sector_constructor *s0 = sector_constructor_get(sector0);
	sector_constructor *s1 = sector_constructor_get(sector1);

	if (surfaces_compatible(sector0, sector1, link))
	{
		sector_link_iterator iterator;
		real_vector3d normal;

		long from_index = link->index;
		long to_index = link->index2;
		bool fuse_from = false;
		bool fuse_to = false;

		get_sector_normal(s0, &normal);

		short projection = projection_from_vector3d(&normal);
		bool projection_sign = projection_sign_from_vector3d(&normal, projection);
		real_point3d *to = &vertex_constructor_get(to_index)->point;
		real_point3d *from = &vertex_constructor_get(from_index)->point;

		sector_link_iterator_new(&iterator, sector0, link_index);
		sector_link_iterator_next(&iterator);
		match_assert(THIS_FILE, 222, iterator.vertex_index == to_index);
		sector_link_iterator_next(&iterator);

		long link4 = iterator.link_index;
		link_constructor *l4 = link_constructor_get(link4);
		real_point3d *p4 = &vertex_constructor_get(iterator.vertex_index)->point;
		real_point3d *p1 = p4;

		while (sector_link_iterator_next(&iterator) && iterator.vertex_index != from_index)
		{
			p1 = &vertex_constructor_get(iterator.vertex_index)->point;
		}

		long link1 = iterator.link_index;
		link_constructor *l1 = link_constructor_get(link1);

		sector_link_iterator_new(&iterator, sector1, link_index);
		sector_link_iterator_next(&iterator);
		match_assert(THIS_FILE, 241, iterator.vertex_index == from_index);
		sector_link_iterator_next(&iterator);

		real_point3d *p2 = &vertex_constructor_get(iterator.vertex_index)->point;
		long link2 = iterator.link_index;
		link_constructor *l2 = link_constructor_get(link2);

		if (needs_curvature_test(ignore_interior, s0, s1))
		{
			success = test_curvature_3_points(p1, from, p2, to, projection, projection_sign);
			if (!success && fuse)
			{
				long other_sector = opposite_surface(l1, s0);
				long opposite_sector = opposite_surface(l2, s1);

				if (other_sector == opposite_sector && surfaces_fusible(sector0, sector1, other_sector, l1, l2))
				{
					/* inferred: always true, so its text is not in the program; only the registers show it */
					match_assert(THIS_FILE, 270, other_sector == opposite_sector);

					long t1 = cw_link(link1, sector0);

					match_assert(THIS_FILE, 275, get_ccw_vertex(t1, s0) == get_cw_vertex(link1, s0));

					real_point3d *t1_point = &vertex_constructor_get(get_cw_vertex(t1, s0))->point;
					success = test_curvature_3_points(t1_point, p1, p2, from, projection, projection_sign);
					if (success)
					{
						long t2 = get_ccw_link(link2, sector1);

						match_assert(THIS_FILE, 282, get_cw_vertex(t2, s1) == get_ccw_vertex(link2, s1));

						real_point3d *t2_point = &vertex_constructor_get(get_ccw_vertex(t2, s1))->point;
						success = test_curvature_3_points(p1, p2, t2_point, from, projection, projection_sign);
						if (success)
						{
							fuse_from = true;
						}
					}
				}
			}
		}
		else
		{
			success = true;
		}

		if (success)
		{
			real_point3d *p3 = p2;

			while (sector_link_iterator_next(&iterator) && iterator.vertex_index != to_index)
			{
				p3 = &vertex_constructor_get(iterator.vertex_index)->point;
			}

			long link3 = iterator.link_index;
			link_constructor *l3 = link_constructor_get(link3);

			if (needs_curvature_test(ignore_interior, s0, s1))
			{
				success = test_curvature_3_points(p3, to, p4, from, projection, projection_sign);
				if (!success && fuse)
				{
					long other_sector = opposite_surface(l3, s1);

					if (other_sector == opposite_surface(l4, s0) && surfaces_fusible(sector0, sector1, other_sector, l3, l4))
					{
						long t3 = cw_link(link3, sector1);

						match_assert(THIS_FILE, 326, get_ccw_vertex(t3, s1) == get_cw_vertex(link3, s1));

						real_point3d *t3_point = &vertex_constructor_get(get_cw_vertex(t3, s1))->point;
						success = test_curvature_3_points(t3_point, p3, p4, to, projection, projection_sign);
						if (success)
						{
							long t4 = get_ccw_link(link4, sector0);

							match_assert(THIS_FILE, 333, get_cw_vertex(t4, s0) == get_ccw_vertex(link4, s0));

							real_point3d *t4_point = &vertex_constructor_get(get_ccw_vertex(t4, s0))->point;
							success = test_curvature_3_points(p3, p4, t4_point, to, projection, projection_sign);
							if (success)
							{
								fuse_to = true;
							}
						}
					}
				}
			}
			else
			{
				success = true;
			}

			if (success)
			{
				if (link1 != link2 && link3 != link4 && link1 != link_index && link3 != link_index)
				{
					success = remove_edge(link_index, link1, link2, link3, link4);
					verify_sector(sector0);

					if (fuse_from)
					{
						fuse_edges(link1, link2, sector0);
						if (remove_degenerate_sector(opposite_surface(link_constructor_get(link2), s0)))
						{
							(*degenerate_sector_count)++;
						}
					}

					if (fuse_to)
					{
						fuse_edges(link3, link4, sector0);
						if (remove_degenerate_sector(opposite_surface(link_constructor_get(link4), s0)))
						{
							(*degenerate_sector_count)++;
						}
					}
				}
				else
				{
					success = false;
				}
			}
		}
	}

	return success;
}

/* The flags of a link that must be the same before two links become one. */
#define LINK_FLAGS_COMPATIBLE(l0, l1) \
	(TEST_FLAG((l0)->flags, _sector_link_intersection_edge) == TEST_FLAG((l1)->flags, _sector_link_intersection_edge) && \
	TEST_FLAG((l0)->flags, _sector_link_leanable_wall) == TEST_FLAG((l1)->flags, _sector_link_leanable_wall) && \
	TEST_FLAG((l0)->flags, _sector_link_wall_base) == TEST_FLAG((l1)->flags, _sector_link_wall_base))

/* Removes a link: its second sector becomes a part of the first. */
static bool remove_edge(long link_index, long link1, long link2, long link3, long link4)
{
	link_constructor *link = link_constructor_get(link_index);
	long sector0 = link->sectors[0];
	long sector1 = link->sectors[1];
	sector_constructor *s0 = sector_constructor_get(sector0);
	sector_constructor *s1 = sector_constructor_get(sector1);
	long old_sector_index = link->sectors[1];
	sector_link_iterator iterator;
	link_constructor *temp;

	sector_link_iterator_new(&iterator, sector1, link_index);
	while ((temp = sector_link_iterator_next(&iterator)) != NULL)
	{
		if (temp->sectors[0] == old_sector_index)
		{
			temp->sectors[0] = link->sectors[0];
		}
		else if (temp->sectors[1] == old_sector_index)
		{
			temp->sectors[1] = link->sectors[0];
		}
		else
		{
			match_assert(THIS_FILE, 427, false);
		}

		if (temp != link)
		{
			match_assert(THIS_FILE, 433, temp->sectors[0] != temp->sectors[1]);
			match_assert(THIS_FILE, 434, temp->links[0] != iterator.link_index);
			match_assert(THIS_FILE, 435, temp->links[1] != iterator.link_index);
		}
	}

	link_constructor *l3 = link_constructor_get(link3);
	bool reversed = s0 == sector_constructor_get(l3->sectors[1]);
	l3->links[reversed] = link4;
	match_assert(THIS_FILE, 446, l3->links[0] != link3);
	match_assert(THIS_FILE, 447, l3->links[1] != link3);
	match_assert(THIS_FILE, 448, l3->index != NONE);

	link_constructor *l1 = link_constructor_get(link1);
	reversed = s0 == sector_constructor_get(l1->sectors[1]);
	l1->links[reversed] = link2;
	match_assert(THIS_FILE, 454, l1->links[0] != link1);
	match_assert(THIS_FILE, 455, l1->links[1] != link1);
	match_assert(THIS_FILE, 456, l1->index != NONE);

	if (s0->first_link_index == link_index)
	{
		s0->first_link_index = link1;
	}

	s1->surface_index = NONE;
	link->index = NONE;

	if (!((s0->flags & FLAG_RANGE(_sector_floor, _sector_wall_west)) != 0) || ((s1->flags & FLAG_RANGE(_sector_floor, _sector_wall_west)) != 0))
	{
		SET_FLAG(s0->flags, _sector_floor, TEST_FLAG(s1->flags, _sector_floor));
		SET_FLAG(s0->flags, _sector_ceiling, TEST_FLAG(s1->flags, _sector_ceiling));
		SET_FLAG(s0->flags, _sector_wall_north, TEST_FLAG(s1->flags, _sector_wall_north));
		SET_FLAG(s0->flags, _sector_wall_south, TEST_FLAG(s1->flags, _sector_wall_south));
		SET_FLAG(s0->flags, _sector_wall_east, TEST_FLAG(s1->flags, _sector_wall_east));
		SET_FLAG(s0->flags, _sector_wall_west, TEST_FLAG(s1->flags, _sector_wall_west));
	}

	if (!TEST_FLAG(s0->flags, _sector_walkable) || !TEST_FLAG(s1->flags, _sector_walkable))
	{
		SET_FLAG(s0->flags, _sector_walkable, false);
	}

	if (TEST_FLAG(s0->flags, _sector_interior) || TEST_FLAG(s1->flags, _sector_interior))
	{
		SET_FLAG(s0->flags, _sector_interior, true);
	}

	return true;
}

/* Makes one link of all links from the first to the last. */
static bool fuse_edges(long first_link_index, long last_link_index, long sector_index)
{
	sector_constructor *sector = sector_constructor_get(sector_index);
	link_constructor *first_link = link_constructor_get(first_link_index);
	link_constructor *last_link = link_constructor_get(last_link_index);
	long other_sector_index = opposite_surface(last_link, sector);
	sector_constructor *other_sector = sector_constructor_get(other_sector_index);
	long prev_link_index;
	sector_link_iterator iterator;
	link_constructor *link;

	if (other_sector)
	{
		set_ccw_link(last_link_index, other_sector, get_ccw_link(first_link_index, other_sector_index));
	}

	prev_link_index = cw_link(first_link_index, sector_index);
	match_assert(THIS_FILE, 511, get_ccw_link(prev_link_index, sector_index) == first_link_index);
	set_ccw_link(prev_link_index, sector, last_link_index);
	set_cw_vertex(last_link_index, sector, get_cw_vertex(first_link_index, sector));

	sector_link_iterator_new(&iterator, sector_index, first_link_index);
	while ((link = sector_link_iterator_next(&iterator)) != NULL && link != last_link)
	{
		link->index = NONE;
	}

	sector->first_link_index = last_link_index;
	if (other_sector)
	{
		other_sector->first_link_index = last_link_index;
	}

	verify_sector(sector_index);
	verify_sector(other_sector_index);

	return true;
}

static bool links_redundant(link_constructor *l1, link_constructor *l2)
{
	if (!l1 || !l2 || l1->hint_index != NONE || l2->hint_index != NONE || !LINK_FLAGS_COMPATIBLE(l1, l2))
	{
		return false;
	}

	if ((l1->sectors[0] == l2->sectors[0] && l1->sectors[1] == l2->sectors[1]) ||
			(l1->sectors[0] == l2->sectors[1] && l1->sectors[1] == l2->sectors[0]))
	{
		if (!((link_constructor_get(l1->links[0]) == l2 || link_constructor_get(l1->links[1]) == l2) &&
					(link_constructor_get(l2->links[0]) == l1 || link_constructor_get(l2->links[1]) == l1)))
		{
			SET_FLAG(l1->flags, _sector_link_chain_error, true);
			SET_FLAG(l2->flags, _sector_link_chain_error, true);
			if (ai_debug.pathfinding_generation_verbose)
			{
				error(_error_silent, "### WARNING: Chained edges reference same surfaces but not each other");
			}
		}
		else
		{
			long next1 = link_constructor_get(l1->links[0]) == l2 ? l1->links[1] : l1->links[0];
			long next2 = link_constructor_get(l2->links[0]) == l1 ? l2->links[1] : l2->links[0];

			if (next1 == next2)
			{
				SET_FLAG(l1->flags, _sector_link_topology_error, true);
				SET_FLAG(l2->flags, _sector_link_topology_error, true);
				if (ai_debug.pathfinding_generation_verbose)
				{
					error(_error_silent, "### WARNING: Redundant links form loop with 3rd edge");
				}
				return false;
			}

			real_point3d *p0;
			real_point3d *p1;
			real_point3d *p2;

			if (l1->index == l2->index || l1->index == l2->index2)
			{
				p0 = &vertex_constructor_get(l1->index2)->point;
				p1 = &vertex_constructor_get(l1->index)->point;

				if (l2->index == l1->index)
				{
					p2 = &vertex_constructor_get(l2->index2)->point;
				}
				else
				{
					match_assert(THIS_FILE, 591, l2->index2 == l1->index);
					p2 = &vertex_constructor_get(l2->index)->point;
				}
			}
			else
			{
				match_assert(THIS_FILE, 597, (l1->index2 == l2->index) || (l1->index2 == l2->index2));

				p0 = &vertex_constructor_get(l1->index)->point;
				p1 = &vertex_constructor_get(l1->index2)->point;

				if (l2->index == l1->index2)
				{
					p2 = &vertex_constructor_get(l2->index2)->point;
				}
				else
				{
					match_assert(THIS_FILE, 608, l2->index2 == l1->index2);
					p2 = &vertex_constructor_get(l2->index)->point;
				}
			}

			return dot_between(p0, p1, p2) > 0.8;
		}
	}

	return false;
}

static bool remove_redundant_edges(bool verbose)
{
	long removed_edge_count = 0;
	long sector_index;

	for (sector_index = 0; sector_index < global_num_sectors; sector_index++)
	{
		sector_constructor *sector = sector_constructor_get(sector_index);

		if (sector->surface_index != NONE && !sector->deleted)
		{
			sector_link_iterator iterator;
			link_constructor *link;
			link_constructor *previous_link;
			long redundant_link_count;
			long first_link_index;
			long last_link_index;

			previous_link = NULL;
			redundant_link_count = 0;
			sector_link_iterator_new(&iterator, sector_index, NONE);
			while ((link = sector_link_iterator_next(&iterator)) != NULL)
			{
				if (!links_redundant(link, previous_link))
				{
					if (redundant_link_count > 0 && fuse_edges(first_link_index, last_link_index, sector_index))
					{
						removed_edge_count++;
						sector_link_iterator_new(&iterator, sector_index, iterator.link_index);
						sector_link_iterator_next(&iterator);
					}

					redundant_link_count = 0;
					first_link_index = iterator.link_index;
				}
				else
				{
					redundant_link_count++;
				}

				previous_link = link;
				last_link_index = iterator.link_index;
			}
		}
	}

	if (verbose)
	{
		printf("Removed %i redundant edges\n", removed_edge_count);
	}

	return removed_edge_count > 0;
}

static bool remove_degenerate_sectors(bool verbose)
{
	long removed_sector_count = 0;
	long sector_index;

	for (sector_index = 0; sector_index < global_num_sectors; sector_index++)
	{
		sector_constructor *sector = sector_constructor_get(sector_index);

		if (sector->surface_index != NONE && !sector->deleted && TEST_FLAG(sector->flags, _sector_source_environment) && remove_degenerate_sector(sector_index))
		{
			removed_sector_count++;
		}
	}

	if (verbose)
	{
		printf("Removed %i degenerate sectors\n", removed_sector_count);
	}

	return removed_sector_count > 0;
}

/* Removes a sector that has only two links. */
bool remove_degenerate_sector(long sector_index)
{
	bool success = false;
	sector_constructor *sect = sector_constructor_get(sector_index);

	match_assert(THIS_FILE, 713, sect->surface_index != NONE);

	long link1 = sect->first_link_index;
	long link2 = get_ccw_link(link1, sector_index);

	if (get_ccw_link(link2, sector_index) == link1)
	{
		link_constructor *l1 = link_constructor_get(link1);
		link_constructor *l2 = link_constructor_get(link2);

		match_assert(THIS_FILE, 724, link1 != link2);

		if (TEST_FLAG(l2->flags, _sector_link_intersection_edge))
		{
			long temp = link1;

			link1 = link2;
			link2 = temp;
			l1 = link_constructor_get(link1);
			l2 = link_constructor_get(link2);
			sect->first_link_index = link1;
		}

		long other_sect_index1 = opposite_surface(l1, sect);
		long other_sect_index = opposite_surface(l2, sect);

		if (other_sect_index != other_sect_index1)
		{
			long l2ccw_index = get_ccw_link(link2, other_sect_index);

			if (get_ccw_link(link1, other_sect_index1) != l2ccw_index)
			{
				sector_constructor *other_sect = sector_constructor_get(other_sect_index);
				long l2cw_index = cw_link(link2, other_sect_index);

				match_assert(THIS_FILE, 756, get_ccw_link(l2cw_index, other_sect_index) == link2);

				set_ccw_link(l2cw_index, other_sect, link1);
				replace_sector_ref(l1, sect, other_sect_index);
				set_ccw_link(link1, other_sect, l2ccw_index);
				other_sect->first_link_index = link1;
				sect->surface_index = NONE;
				l2->index = NONE;

				verify_sector(other_sect_index);
				verify_sector(opposite_surface(l1, other_sect));

				success = true;
			}
		}
	}

	return success;
}

static bool links_collinear(long link_index0, long link_index1)
{
	link_constructor *l0 = link_constructor_get(link_index0);
	link_constructor *l1 = link_constructor_get(link_index1);
	bool collinear = false;

	if (l0->hint_index == NONE && l1->hint_index == NONE && LINK_FLAGS_COMPATIBLE(l0, l1))
	{
		real_vector3d v0;
		real_vector3d v1;

		vector_from_points3d(&vertex_constructor_get(l0->index)->point, &vertex_constructor_get(l0->index2)->point, &v0);
		v0.k = 0.0f;
		vector_from_points3d(&vertex_constructor_get(l1->index)->point, &vertex_constructor_get(l1->index2)->point, &v1);
		v1.k = 0.0f;

		if (normalize3d(&v0) > 0.0f && normalize3d(&v1) > 0.0f && fabs(dot_product3d(&v0, &v1)) > 0.98f)
		{
			collinear = true;
		}
	}
	else
	{
		collinear = false;
	}

	return collinear;
}

/* Where three floor sectors meet at a vertex and two of the links make a straight line,
   the third link is moved to one end of that line and the line becomes one link. */
static bool collapse_t_junction(long link_index, long vertex_index)
{
	short link_count = 0;
	bool success = false;
	bool all_floor = true;
	sector_vertex_link_iterator iterator;

	sector_vertex_link_iterator_new(&iterator, vertex_index, link_index);
	while (sector_vertex_link_iterator_next(&iterator))
	{
		if (!TEST_FLAG(sector_constructor_get(iterator.sector_index)->flags, _sector_floor))
		{
			all_floor = false;
			break;
		}

		link_count++;
		if (link_count > 3)
		{
			break;
		}
	}

	if (link_count <= 3 && all_floor)
	{
		if (link_count == 3)
		{
			long start_index = link_index;

			for (short i = 0; i < 3; i++)
			{
				sector_vertex_link_iterator_new(&iterator, vertex_index, start_index);
				sector_vertex_link_iterator_next(&iterator);
				match_assert(THIS_FILE, 873, iterator.link_index == start_index);

				long start_vertex_index = iterator.other_vertex_index;

				sector_vertex_link_iterator_next(&iterator);
				match_assert(THIS_FILE, 877, iterator.link_index != NONE);
				match_assert(THIS_FILE, 878, iterator.link_index != start_index);

				long end_index = iterator.link_index;
				long end_vertex_index = iterator.other_vertex_index;

				if (links_collinear(start_index, end_index))
				{
					long far_sector_index = iterator.other_sector_index;

					sector_vertex_link_iterator_next(&iterator);
					match_assert(THIS_FILE, 890, iterator.link_index != NONE);
					match_assert(THIS_FILE, 891, iterator.link_index != start_index);
					match_assert(THIS_FILE, 892, iterator.link_index != end_index);

					long mid_link_index = iterator.link_index;
					long mid_vertex_index = iterator.other_vertex_index;
					long sector_index0 = iterator.sector_index;
					long sector_index1 = iterator.other_sector_index;

					if (start_index != NONE && end_index != NONE && mid_link_index != NONE &&
						start_vertex_index != NONE && end_vertex_index != NONE &&
						sector_index0 != NONE && sector_index1 != NONE && far_sector_index != NONE)
					{
						link_constructor *mid_link = link_constructor_get(mid_link_index);

						if (surfaces_compatible(sector_index0, sector_index1, NULL) &&
							!TEST_FLAG(mid_link->flags, _sector_link_intersection_edge) &&
							mid_link->hint_index == NONE)
						{
							real start_weight = 0.0f;
							real end_weight = 0.0f;
							bool start_possible = false;
							bool end_possible = false;
							link_constructor *start_link = link_constructor_get(start_index);
							link_constructor *end_link = link_constructor_get(end_index);
							sector_constructor *sector0 = sector_constructor_get(sector_index0);
							sector_constructor *sector1 = sector_constructor_get(sector_index1);
							real_point3d *mid_point = &vertex_constructor_get(mid_vertex_index)->point;
							real_point3d *start_point = &vertex_constructor_get(start_vertex_index)->point;
							real_point3d *end_point = &vertex_constructor_get(end_vertex_index)->point;
							bool start_reversed = start_link->index2 == vertex_index;
							bool end_reversed = end_link->index2 == vertex_index;
							bool mid_reversed = mid_link->index2 == vertex_index;

							if (end_link->links[end_reversed] != start_index)
							{
								if (start_link->links[start_reversed] != mid_link_index)
								{
									long post_mid_link_index = get_ccw_link(mid_link_index, sector_index1);

									if (post_mid_link_index >= 0 && post_mid_link_index < global_num_links)
									{
										match_assert(THIS_FILE, 949, get_cw_vertex(post_mid_link_index, sector1) == mid_vertex_index);

										long next_vertex_index = get_ccw_vertex(post_mid_link_index, sector1);

										if (next_vertex_index >= 0 && next_vertex_index < global_num_vertices)
										{
											real_point3d *next_point = &vertex_constructor_get(next_vertex_index)->point;

											start_possible = test_curvature_3_points(start_point, mid_point, next_point, end_point, _z, true);
											if (start_possible)
											{
												start_weight = 1.0f / (distance_squared3d(start_point, mid_point) + 1.0f);
											}
										}
									}
								}

								if (cw_link(end_index, sector_index1) != mid_link_index)
								{
									long pre_mid_link_index = cw_link(mid_link_index, sector_index0);

									if (pre_mid_link_index >= 0 && pre_mid_link_index < global_num_links)
									{
										match_assert(THIS_FILE, 972, get_ccw_vertex(pre_mid_link_index, sector0) == mid_vertex_index);

										long previous_vertex_index = get_cw_vertex(pre_mid_link_index, sector0);

										if (previous_vertex_index >= 0 && previous_vertex_index < global_num_vertices)
										{
											real_point3d *previous_point = &vertex_constructor_get(previous_vertex_index)->point;

											end_possible = test_curvature_3_points(previous_point, mid_point, end_point, start_point, _z, true);
											if (end_possible)
											{
												end_weight = 1.0f / (distance_squared3d(end_point, mid_point) + 1.0f);
											}
										}
									}
								}

								if (start_possible && (!end_possible || start_weight > end_weight))
								{
									end_link->links[!end_reversed] = start_index;
									mid_link->links[!mid_reversed] = start_link->links[start_reversed];
									start_link->links[start_reversed] = mid_link_index;

									if (!mid_reversed)
									{
										mid_link->index = start_vertex_index;
									}
									else
									{
										mid_link->index2 = start_vertex_index;
									}

									start_link->sectors[start_reversed] = sector_index1;
									sector0->first_link_index = mid_link_index;
									success = true;
								}
								else if (end_possible)
								{
									long previous_link_index = cw_link(end_index, sector_index1);
									link_constructor *previous_link = link_constructor_get(previous_link_index);

									if (previous_link->sectors[0] == sector_index1)
									{
										previous_link->links[0] = mid_link_index;
									}
									else
									{
										previous_link->links[1] = mid_link_index;
									}

									end_link->links[!end_reversed] = start_index;
									mid_link->links[!mid_reversed] = end_index;

									if (!mid_reversed)
									{
										mid_link->index = end_vertex_index;
									}
									else
									{
										mid_link->index2 = end_vertex_index;
									}

									end_link->sectors[!end_reversed] = sector_index0;
									sector1->first_link_index = mid_link_index;
									success = true;
								}
							}

							verify_sector(sector_index0);
							verify_sector(sector_index1);
							verify_sector(far_sector_index);

							if (success)
							{
								success = fuse_edges(start_index, end_index, far_sector_index);
							}
						}
					}

					break;
				}

				start_index = end_index;
			}
		}
	}
	else
	{
		success = false;
	}

	return success;
}

static bool collapse_t_junctions(void)
{
	bool changed = false;

	g_processed_vertices = (unsigned long *)match_malloc(THIS_FILE, 1058, BIT_VECTOR_SIZE_IN_LONGS(global_num_vertices) * sizeof(long));
	csmemset(g_processed_vertices, 0, BIT_VECTOR_SIZE_IN_LONGS(global_num_vertices) * sizeof(long));

	if (g_optimize_t_junctions)
	{
		for (long link_index = 0; link_index < global_num_links; link_index++)
		{
			link_constructor *link = link_constructor_get(link_index);
			sector_constructor *s0 = sector_constructor_get(link->sectors[0]);
			sector_constructor *s1 = sector_constructor_get(link->sectors[1]);

			if (TEST_FLAG(s0->flags, _sector_floor) && TEST_FLAG(s1->flags, _sector_floor) &&
				TEST_FLAG(s0->flags, _sector_source_environment) && TEST_FLAG(s1->flags, _sector_source_environment) &&
				link->index != NONE && link->index2 != NONE && !link->deleted)
			{
				{
					long vertex_index = link->index;

					if (VALID_INDEX(vertex_index, global_num_vertices) && !BIT_VECTOR_TEST_FLAG(g_processed_vertices, vertex_index))
					{
						bool collapsed = collapse_t_junction(link_index, vertex_index);

						/* inferred: always true, so its text is not in the program; only the registers show it */
						match_assert(THIS_FILE, 1080, vertex_index >= 0);
						changed |= collapsed;
						BIT_VECTOR_SET_FLAG(g_processed_vertices, vertex_index, true);
					}
				}

				{
					long vertex_index = link->index2;

					if (VALID_INDEX(vertex_index, global_num_vertices) && !BIT_VECTOR_TEST_FLAG(g_processed_vertices, vertex_index))
					{
						bool collapsed = collapse_t_junction(link_index, vertex_index);

						/* inferred, as above */
						match_assert(THIS_FILE, 1090, vertex_index >= 0);
						changed |= collapsed;
						BIT_VECTOR_SET_FLAG(g_processed_vertices, vertex_index, true);
					}
				}
			}
		}
	}

	match_free(THIS_FILE, 1101, g_processed_vertices);

	return changed;
}

/* Whether the parts of a third sector's edge along two sectors can become one edge. */
static bool surfaces_fusible(long sector_index0, long sector_index1, long other_sector_index, link_constructor *l1, link_constructor *l2)
{
	bool fusible = false;
	sector_constructor *s0 = sector_constructor_get(sector_index0);
	sector_constructor *s1 = sector_constructor_get(sector_index1);
	sector_constructor *other_sector = sector_constructor_get(other_sector_index);

	if (TEST_FLAG(l1->flags, _sector_link_intersection_edge) != TEST_FLAG(l2->flags, _sector_link_intersection_edge) &&
		!(TEST_FLAG(s0->flags, _sector_interior) && TEST_FLAG(s1->flags, _sector_interior) && TEST_FLAG(other_sector->flags, _sector_interior)))
	{
		fusible = false;
	}
	else if (surfaces_compatible(sector_index0, other_sector_index, NULL))
	{
		fusible = true;
	}
	else if (other_sector &&
		TEST_FLAG(other_sector->flags, _sector_source_environment) &&
		TEST_FLAG(s0->flags, _sector_floor) &&
		TEST_FLAG(s1->flags, _sector_floor) &&
		TEST_FLAG(other_sector->flags, _sector_floor) &&
		!TEST_FLAG(other_sector->flags, _sector_breakable) &&
		s0->two_sided_ceiling == other_sector->two_sided_ceiling &&
		TEST_FLAG(s0->flags, _sector_interior) &&
		TEST_FLAG(s1->flags, _sector_interior) &&
		!TEST_FLAG(other_sector->flags, _sector_interior) &&
		TEST_FLAG(l1->flags, _sector_link_intersection_edge) &&
		TEST_FLAG(l2->flags, _sector_link_intersection_edge) &&
		TEST_FLAG(l1->flags, _sector_link_wall_base) == TEST_FLAG(l2->flags, _sector_link_wall_base) &&
		!TEST_FLAG(l1->flags, _sector_link_leanable_wall) &&
		!TEST_FLAG(l2->flags, _sector_link_leanable_wall) &&
		l1->hint_index == NONE &&
		l2->hint_index == NONE)
	{
		long common_vertex_index = NONE;

		if (l1->index == l2->index || l1->index == l2->index2)
		{
			common_vertex_index = l1->index;
		}
		else if (l1->index2 == l2->index || l1->index2 == l2->index2)
		{
			common_vertex_index = l1->index2;
		}

		if (common_vertex_index != NONE)
		{
			real_vector3d v0;
			real_vector3d v1;
			real_vector3d cross;

			if (l1->index == common_vertex_index)
			{
				vector_from_points3d(&vertex_constructor_get(l1->index)->point, &vertex_constructor_get(l1->index2)->point, &v0);
			}
			else
			{
				vector_from_points3d(&vertex_constructor_get(l1->index2)->point, &vertex_constructor_get(l1->index)->point, &v0);
			}
			if (l2->index == common_vertex_index)
			{
				vector_from_points3d(&vertex_constructor_get(l2->index)->point, &vertex_constructor_get(l2->index2)->point, &v1);
			}
			else
			{
				vector_from_points3d(&vertex_constructor_get(l2->index2)->point, &vertex_constructor_get(l2->index)->point, &v1);
			}
			cross_product3d(&v0, &v1, &cross);

			if (magnitude_squared3d(&cross) < 0.8f * 0.8f)
			{
				fusible = true;
			}
		}
	}

	return fusible;
}

static bool surfaces_compatible(long sector_index0, long sector_index1, link_constructor *link)
{
	bool compatible = false;
	sector_constructor *s0 = sector_constructor_get(sector_index0);
	sector_constructor *s1 = sector_constructor_get(sector_index1);

	if (s0 && s1 &&
		TEST_FLAG(s0->flags, _sector_source_environment) &&
		TEST_FLAG(s1->flags, _sector_source_environment) &&
		(s0->flags & FLAG_RANGE(_sector_floor, _sector_wall_east)) == (s1->flags & FLAG_RANGE(_sector_floor, _sector_wall_east)) &&
		!TEST_FLAG(s0->flags, _sector_breakable) &&
		!TEST_FLAG(s1->flags, _sector_breakable) &&
		TEST_FLAG(s0->flags, _sector_crouchable) == TEST_FLAG(s1->flags, _sector_crouchable) &&
		s0->two_sided_ceiling == s1->two_sided_ceiling &&
		TEST_FLAG(s0->flags, _sector_aligned) == TEST_FLAG(s1->flags, _sector_aligned))
	{
		if (TEST_FLAG(s0->flags, _sector_walkable) == TEST_FLAG(s1->flags, _sector_walkable) &&
			TEST_FLAG(s0->flags, _sector_interior) == TEST_FLAG(s1->flags, _sector_interior))
		{
			compatible = true;
		}
		else if (TEST_FLAG(s0->flags, _sector_interior) != TEST_FLAG(s1->flags, _sector_interior) &&
			link && !TEST_FLAG(link->flags, _sector_link_intersection_edge))
		{
			/* an interior sector may be joined with one that lies outside of the object */
			long object_index = TEST_FLAG(s0->flags, _sector_interior) ? s0->interior_object_index : s1->interior_object_index;
			long sector_index = TEST_FLAG(s0->flags, _sector_interior) ? sector_index1 : sector_index0;

			if (object_index != NONE && sector_inside_environment_object(object_index, sector_index))
			{
				compatible = true;
			}
		}
	}

	return compatible;
}

bool test_curvature_3_points(real_point3d *p0, real_point3d *p1, real_point3d *p2, real_point3d *p3, short projection, bool projection_sign)
{
	real_point2d projected0;
	real_point2d projected1;
	real_point2d projected2;
	real_point2d projected3;
	real_vector2d v0;
	real_vector2d v2;
	real_vector2d v3;

	project_point3d(p0, projection, projection_sign, &projected0);
	project_point3d(p1, projection, projection_sign, &projected1);
	project_point3d(p2, projection, projection_sign, &projected2);
	project_point3d(p3, projection, projection_sign, &projected3);

	vector_from_points2d(&projected1, &projected0, &v0);
	if (normalize2d(&v0) != 0.0)
	{
		vector_from_points2d(&projected1, &projected2, &v2);
		real length = normalize2d(&v2);

		if (length != 0.0)
		{
			vector_from_points2d(&projected1, &projected3, &v3);
			if (!(normalize2d(&v3) < 0.001))
			{
				if (dot_product2d(&v2, &v3) + 0.001 >= -dot_product2d(&v0, &v3))
				{
					real_vector2d perpendicular;

					perpendicular.i = -v3.j;
					perpendicular.j = v3.i;

					if (dot_product2d(&v0, &perpendicular) >= -0.001 && dot_product2d(&v2, &perpendicular) <= 0.001)
					{
						return true;
					}
				}
			}
		}
	}

	return false;
}

static real dot_between(real_point3d *p0, real_point3d *p1, real_point3d *p2)
{
	real_vector3d v0;
	real_vector3d v1;

	vector_from_points3d(p0, p1, &v0);
	normalize3d(&v0);
	vector_from_points3d(p1, p2, &v1);
	normalize3d(&v1);

	return dot_product3d(&v0, &v1);
}

/* Two interior sectors may be joined to a shape that is not convex. */
static inline bool needs_curvature_test(bool ignore_interior, sector_constructor *s0, sector_constructor *s1)
{
	bool needed = true;

	if (ignore_interior && TEST_FLAG(s0->flags, _sector_interior) && TEST_FLAG(s1->flags, _sector_interior))
	{
		needed = false;
	}

	return needed;
}

/* A sector that nothing needs when the game runs. */
static bool sector_removable(pathfinding_data *pf_data, long sector_index)
{
	sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	bool removable = false;

	if (TEST_FLAG(sect->flags, _sector_source_environment))
	{
		if (!TEST_FLAG(sect->flags, _sector_floor) && sect->hint_index == NONE && !TEST_FLAG(sect->flags, _sector_step))
		{
			removable = true;
		}
		else if (!TEST_FLAG(sect->flags, _sector_walkable) && !TEST_FLAG(sect->flags, _sector_interior))
		{
			removable = true;
		}

		if (removable && sector_constructor_get(sector_index)->perch)
		{
			removable = false;
		}
	}

	return removable;
}

/* Removes the sectors, links and vertices that nothing refers to, and corrects all indices. */
bool pathfinding_data_optimize(pathfinding_data *pf_data)
{
	long *sector_remap = (long *)match_malloc(THIS_FILE, 1369, global_num_sectors * sizeof(long));
	long *link_remap = (long *)match_malloc(THIS_FILE, 1370, global_num_links * sizeof(long));
	long *vertex_remap = (long *)match_malloc(THIS_FILE, 1371, global_num_vertices * sizeof(long));
	array_template<unsigned long> used_sectors;
	array_template<unsigned long> used_links;
	array_template<unsigned long> used_vertices;

	used_sectors.resize(BIT_VECTOR_SIZE_IN_LONGS(global_num_sectors));
	used_links.resize(BIT_VECTOR_SIZE_IN_LONGS(global_num_links));
	used_vertices.resize(BIT_VECTOR_SIZE_IN_LONGS(global_num_vertices));
	used_sectors.bit_vector_clear();
	used_links.bit_vector_clear();
	used_vertices.bit_vector_clear();

	for (long index = 0; index < pf_data->sectors.count; index++)
	{
		bool removable = sector_removable(pf_data, index);

		if (!removable)
		{
			used_sectors.bit_vector_set_flag(index, true);
		}
	}

	for (long index = 0; index < pf_data->hints.count; index++)
	{
		pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, index, pathfinding_hint_data);

		switch (hint->type)
		{
		case _hint_type_intersection:
			used_links.bit_vector_set_flag(hint->intersection.link_index, true);
			if (hint->intersection.environment_link_index != NONE)
			{
				used_links.bit_vector_set_flag(hint->intersection.environment_link_index, true);
			}
			if (hint->intersection.adjacent_object_links[0] != NONE)
			{
				used_links.bit_vector_set_flag(hint->intersection.adjacent_object_links[0], true);
			}
			if (hint->intersection.adjacent_object_links[1] != NONE)
			{
				used_links.bit_vector_set_flag(hint->intersection.adjacent_object_links[1], true);
			}
			break;
		case _hint_type_jump:
		case _hint_type_wall_jump:
			used_vertices.bit_vector_set_flag(hint->jump.point_index0, true);
			used_vertices.bit_vector_set_flag(hint->jump.point_index1, true);
			used_vertices.bit_vector_set_flag(hint->jump.point_index2, true);
			used_vertices.bit_vector_set_flag(hint->jump.point_index3, true);
			used_sectors.bit_vector_set_flag(hint->jump.destination_sector_index, true);
			break;
		case _hint_type_climb:
			used_vertices.bit_vector_set_flag(hint->climb.point_index, true);
			used_vertices.bit_vector_set_flag(hint->climb.normal_index, true);
			used_sectors.bit_vector_set_flag(hint->climb.sector_index, true);
			break;
		case _hint_type_hoist:
			used_vertices.bit_vector_set_flag(hint->hoist.point_index0, true);
			used_vertices.bit_vector_set_flag(hint->hoist.point_index1, true);
			used_vertices.bit_vector_set_flag(hint->hoist.normal_index, true);
			used_sectors.bit_vector_set_flag(hint->hoist.sector_index, true);
			break;
		}
	}

	for (long index = 0; index < pf_data->sectors.count; index++)
	{
		if (used_sectors.bit_vector_test_flag(index))
		{
			runtime_link_iterator iterator;

			runtime_link_iterator_new(&iterator, pf_data, index, false);
			sector_link *link;

			while ((link = runtime_link_iterator_next(&iterator)) != NULL)
			{
				used_links.bit_vector_set_flag(iterator.link_index, true);
				used_vertices.bit_vector_set_flag(iterator.vertex_index, true);
			}
		}
	}

	for (long index = 0; index < pf_data->sector_links.count; index++)
	{
		if (used_links.bit_vector_test_flag(index))
		{
			sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, index, sector_link);

			used_vertices.bit_vector_set_flag(link->index, true);
			used_vertices.bit_vector_set_flag(link->index2, true);
		}
	}

	/* where the sector on one side goes, its links are skipped */
	for (long index = 0; index < pf_data->sector_links.count; index++)
	{
		if (used_links.bit_vector_test_flag(index))
		{
			sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, index, sector_link);

			if (used_sectors.bit_vector_test_flag(link->sectors[0]) ^ used_sectors.bit_vector_test_flag(link->sectors[1]))
			{
				bool reversed = used_sectors.bit_vector_test_flag(link->sectors[1]);
				long vertex_index = reversed ? link->index2 : link->index;
				word next_link_index = runtime_cw_link(pf_data, index, link->sectors[reversed]);

				while (next_link_index != UNSIGNED_SHORT_MAX)
				{
					sector_link *next_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, next_link_index, sector_link);

					if (next_link != link)
					{
						if (used_sectors.bit_vector_test_flag(next_link->sectors[0]) ^ used_sectors.bit_vector_test_flag(next_link->sectors[1]))
						{
							link->links[!reversed] = next_link_index;
							break;
						}

						bool next_reversed = next_link->index2 == vertex_index;

						next_link_index = runtime_cw_link(pf_data, next_link_index, next_link->sectors[next_reversed]);
					}
				}
			}
		}
	}

	long sector_count = 0;
	for (long index = 0; index < pf_data->sectors.count; index++)
	{
		if (used_sectors.bit_vector_test_flag(index))
		{
			if (index != sector_count)
			{
				sector *source = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, index, sector);
				sector *destination = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_count, sector);

				*destination = *source;
			}
			sector_remap[index] = sector_count++;
		}
		else
		{
			sector_remap[index] = NONE;
		}
	}
	global_num_sectors = sector_count;

	long link_count = 0;
	for (long index = 0; index < pf_data->sector_links.count; index++)
	{
		if (used_links.bit_vector_test_flag(index))
		{
			if (link_count != index)
			{
				sector_link *source = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, index, sector_link);
				sector_link *destination = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_count, sector_link);

				*destination = *source;
			}
			link_remap[index] = link_count++;
		}
		else
		{
			link_remap[index] = NONE;
		}
	}
	global_num_links = link_count;

	long vertex_count = 0;
	for (long index = 0; index < pf_data->sector_vertices.count; index++)
	{
		if (used_vertices.bit_vector_test_flag(index))
		{
			if (vertex_count != index)
			{
				sector_vertex *source = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, index, sector_vertex);
				sector_vertex *destination = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, vertex_count, sector_vertex);

				*destination = *source;
			}
			vertex_remap[index] = vertex_count++;
		}
		else
		{
			vertex_remap[index] = NONE;
		}
	}
	global_num_vertices = vertex_count;

	tag_block_resize(&pf_data->sectors, global_num_sectors);
	tag_block_resize(&pf_data->sector_links, global_num_links);
	tag_block_resize(&pf_data->sector_vertices, global_num_vertices);

	for (long index = 0; index < pf_data->sectors.count; index++)
	{
		sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, index, sector);

		sect->first_link_index = link_remap[sect->first_link_index];
	}

	for (long index = 0; index < pf_data->sector_links.count; index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, index, sector_link);

		REMAP_INDEX(word, link->index, vertex_remap);
		REMAP_INDEX(word, link->index2, vertex_remap);
		REMAP_INDEX(word, link->links[0], link_remap);
		REMAP_INDEX(word, link->links[1], link_remap);
		REMAP_INDEX(word, link->sectors[0], sector_remap);
		REMAP_INDEX(word, link->sectors[1], sector_remap);
	}

	for (long index = 0; index < pf_data->hints.count; index++)
	{
		pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, index, pathfinding_hint_data);

		switch (hint->type)
		{
		case _hint_type_intersection:
			REMAP_INDEX(long, hint->intersection.link_index, link_remap);
			REMAP_INDEX(long, hint->intersection.environment_link_index, link_remap);
			REMAP_INDEX(long, hint->intersection.adjacent_object_links[0], link_remap);
			REMAP_INDEX(long, hint->intersection.adjacent_object_links[1], link_remap);
			break;
		case _hint_type_jump:
		case _hint_type_wall_jump:
			REMAP_INDEX(word, hint->jump.point_index0, vertex_remap);
			REMAP_INDEX(word, hint->jump.point_index1, vertex_remap);
			REMAP_INDEX(word, hint->jump.point_index2, vertex_remap);
			REMAP_INDEX(word, hint->jump.point_index3, vertex_remap);
			REMAP_INDEX(word, hint->jump.destination_sector_index, sector_remap);
			break;
		case _hint_type_climb:
			REMAP_INDEX(word, hint->climb.point_index, vertex_remap);
			REMAP_INDEX(word, hint->climb.normal_index, vertex_remap);
			REMAP_INDEX(word, hint->climb.sector_index, sector_remap);
			break;
		case _hint_type_hoist:
			REMAP_INDEX(word, hint->hoist.point_index0, vertex_remap);
			REMAP_INDEX(word, hint->hoist.point_index1, vertex_remap);
			REMAP_INDEX(word, hint->hoist.normal_index, vertex_remap);
			REMAP_INDEX(word, hint->hoist.sector_index, sector_remap);
			break;
		}
	}

	for (long index = 0; index < pf_data->bsp2d_refs.count; index++)
	{
		bsp2d_ref *ref = TAG_BLOCK_GET_ELEMENT(&pf_data->bsp2d_refs, index, bsp2d_ref);

		if (!(ref->bsp2d_node_index & FLAG(31)))
		{
			REMAP_INDEX(long, ref->bsp2d_node_index, sector_remap);
		}
	}

	for (long index = 0; index < pf_data->bsp2d_nodes.count; index++)
	{
		sector_bsp2d_node *node = TAG_BLOCK_GET_ELEMENT(&pf_data->bsp2d_nodes, index, sector_bsp2d_node);

		if (!(node->front_child & FLAG(31)))
		{
			REMAP_INDEX(long, node->front_child, sector_remap);
		}
		if (!(node->back_child & FLAG(31)))
		{
			REMAP_INDEX(long, node->back_child, sector_remap);
		}
	}

	environment_objects_fix_sector_indices(pf_data, sector_remap);

	match_free(THIS_FILE, 1703, sector_remap);
	match_free(THIS_FILE, 1704, link_remap);
	match_free(THIS_FILE, 1705, vertex_remap);

	return true;
}
