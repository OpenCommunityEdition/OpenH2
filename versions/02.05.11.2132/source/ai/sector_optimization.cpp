/* ---------- headers */

#include <stdio.h>

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/sector.h"
#include "ai/sector_optimization.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "memory/array.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\sector_optimization.cpp"

/* ---------- prototypes */

static bool collapse_links(bool verbose);
static bool collapse_and_fuse_links(bool verbose);
static bool remove_redundant_edges(bool verbose);
static bool remove_degenerate_sectors(bool verbose);
static bool surfaces_compatible(sector_constructor *s0, sector_constructor *s1);
static bool remove_edge(long link_index, long link1, long link2, long link3, long link4);
static bool fuse_edges(long first_link_index, long last_link_index, long sector_index);
static real dot_between(real_point3d *p0, real_point3d *p1, real_point3d *p2);
static bool links_redundant(link_constructor *l1, link_constructor *l2);
static bool remove_degenerate_sector(long sector_index);

/* ---------- code */

bool sectors_optimize(bool verbose)
{
	short pass = 1;
	bool changed;

	progress_new("Optimizing sectors");

	do
	{
		if (verbose)
		{
			printf("Pass %i\n", pass);
		}

		changed = collapse_links(verbose);
		progress_update(0, 1);
		changed |= collapse_and_fuse_links(verbose);
		progress_update(0, 1);
		changed |= remove_redundant_edges(verbose);
		progress_update(0, 1);
		changed |= remove_degenerate_sectors(verbose);
		progress_update(1, 1);
		pass++;
	}
	while (changed);

	progress_done();

	return true;
}

static bool collapse_links(bool verbose)
{
	long collapsed_link_count = 0;
	long removed_sector_count = 0;
	long link_index;

	for (link_index = 0; link_index < global_num_links; link_index++)
	{
		link_constructor *link = link_constructor_get(link_index);

		if (link->index != NONE && !TEST_FLAG(link->flags, _sector_link_intersection_edge))
		{
			long degenerate_sector_count = 0;

			if (collapse_link(link_index, &degenerate_sector_count, false))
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

		if (link->index != NONE && !TEST_FLAG(link->flags, _sector_link_intersection_edge))
		{
			long degenerate_sector_count = 0;

			if (collapse_link(link_index, &degenerate_sector_count, true))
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
bool collapse_link(long link_index, long *degenerate_sector_count, bool fuse)
{
	bool success = false;
	link_constructor *link = link_constructor_get(link_index);

	match_assert(THIS_FILE, 154, link->sectors[0] != link->sectors[1]);
	match_assert(THIS_FILE, 155, link->links[0] != link_index);
	match_assert(THIS_FILE, 156, link->links[1] != link_index);

	long sector0 = link->sectors[0];
	long sector1 = link->sectors[1];
	sector_constructor *s0 = sector_constructor_get(sector0);
	sector_constructor *s1 = sector_constructor_get(sector1);

	if (surfaces_compatible(s0, s1))
	{
		sector_link_iterator iterator;
		real_vector3d normal;

		get_sector_normal(s0, &normal);

		short projection = projection_from_vector3d(&normal);
		bool projection_sign = projection_sign_from_vector3d(&normal, projection);
		long from_index = link->index;
		long to_index = link->index2;
		real_point3d *to = &vertex_constructor_get(to_index)->point;
		real_point3d *from = &vertex_constructor_get(from_index)->point;

		sector_link_iterator_new(&iterator, sector0, link_index);
		sector_link_iterator_next(&iterator);
		match_assert(THIS_FILE, 200, iterator.vertex_index == to_index);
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
		match_assert(THIS_FILE, 219, iterator.vertex_index == from_index);
		sector_link_iterator_next(&iterator);

		real_point3d *p2 = &vertex_constructor_get(iterator.vertex_index)->point;
		long link2 = iterator.link_index;
		link_constructor *l2 = link_constructor_get(link2);

		success = test_curvature_3_points(p1, from, p2, to, projection, projection_sign);

		bool fuse_from = false;
		bool fuse_to = false;

		if (!success && fuse)
		{
			long other_sector = opposite_surface(l1, s0);

			if (other_sector == opposite_surface(l2, s1) && surfaces_compatible(s0, sector_constructor_get(other_sector)))
			{
				long t1 = cw_link(link1, sector0);

				match_assert(THIS_FILE, 248, get_ccw_vertex(t1, s0) == get_cw_vertex(link1, s0));

				real_point3d *t1_point = &vertex_constructor_get(get_cw_vertex(t1, s0))->point;
				success = test_curvature_3_points(t1_point, p1, p2, from, projection, projection_sign);
				if (success)
				{
					long t2 = get_ccw_link(link2, sector1);

					match_assert(THIS_FILE, 256, get_cw_vertex(t2, s1) == get_ccw_vertex(link2, s1));

					real_point3d *t2_point = &vertex_constructor_get(get_ccw_vertex(t2, s1))->point;
					success = test_curvature_3_points(p1, p2, t2_point, from, projection, projection_sign);
					if (success)
					{
						fuse_from = true;
					}
				}
			}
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

			success = test_curvature_3_points(p3, to, p4, from, projection, projection_sign);

			if (!success && fuse)
			{
				long other_sector = opposite_surface(l3, s1);

				if (other_sector == opposite_surface(l4, s0) && surfaces_compatible(s0, sector_constructor_get(other_sector)))
				{
					long t3 = cw_link(link3, sector1);

					match_assert(THIS_FILE, 292, get_ccw_vertex(t3, s1) == get_cw_vertex(link3, s1));

					real_point3d *t3_point = &vertex_constructor_get(get_cw_vertex(t3, s1))->point;
					success = test_curvature_3_points(t3_point, p3, p4, to, projection, projection_sign);
					if (success)
					{
						long t4 = get_ccw_link(link4, sector0);

						match_assert(THIS_FILE, 300, get_cw_vertex(t4, s0) == get_ccw_vertex(link4, s0));

						real_point3d *t4_point = &vertex_constructor_get(get_ccw_vertex(t4, s0))->point;
						success = test_curvature_3_points(p3, p4, t4_point, to, projection, projection_sign);
						if (success)
						{
							fuse_to = true;
						}
					}
				}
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

static bool surfaces_compatible(sector_constructor *s0, sector_constructor *s1)
{
	if (s0 && s1 &&
		TEST_FLAG(s0->flags, _sector_walkable) == TEST_FLAG(s1->flags, _sector_walkable) &&
		TEST_FLAG(s0->flags, _sector_source_environment) &&
		TEST_FLAG(s1->flags, _sector_source_environment))
	{
		return !TEST_FLAG_RANGE(s0->flags, _sector_floor, _sector_wall_west) ||
			!TEST_FLAG_RANGE(s1->flags, _sector_floor, _sector_wall_west) ||
			(s0->flags & FLAG_RANGE(_sector_floor, _sector_wall_east)) == (s1->flags & FLAG_RANGE(_sector_floor, _sector_wall_east));
	}

	return false;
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
		if (normalize2d(&v2) != 0.0)
		{
			vector_from_points2d(&projected1, &projected3, &v3);
			if (!(normalize2d(&v3) < 0.0001))
			{
				if (dot_product2d(&v2, &v3) >= -dot_product2d(&v0, &v3))
				{
					real_vector2d perpendicular;

					perpendicular.i = -v3.j;
					perpendicular.j = v3.i;

					if (dot_product2d(&v0, &perpendicular) >= 0.0f && dot_product2d(&v2, &perpendicular) <= 0.0f)
					{
						return true;
					}
				}
			}
		}
	}

	return false;
}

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
			match_assert(THIS_FILE, 403, FALSE);
		}

		if (temp != link)
		{
			match_assert(THIS_FILE, 409, temp->sectors[0] != temp->sectors[1]);
			match_assert(THIS_FILE, 410, temp->links[0] != iterator.link_index);
			match_assert(THIS_FILE, 411, temp->links[1] != iterator.link_index);
		}
	}

	link_constructor *l3 = link_constructor_get(link3);
	bool reversed = s0 == sector_constructor_get(l3->sectors[1]);
	l3->links[reversed] = link4;
	match_assert(THIS_FILE, 422, l3->links[0] != link3);
	match_assert(THIS_FILE, 423, l3->links[1] != link3);
	match_assert(THIS_FILE, 424, l3->index != NONE);

	link_constructor *l1 = link_constructor_get(link1);
	reversed = s0 == sector_constructor_get(l1->sectors[1]);
	l1->links[reversed] = link2;
	match_assert(THIS_FILE, 430, l1->links[0] != link1);
	match_assert(THIS_FILE, 431, l1->links[1] != link1);
	match_assert(THIS_FILE, 432, l1->index != NONE);

	if (s0->first_link_index == link_index)
	{
		s0->first_link_index = link1;
	}

	s1->index = NONE;
	link->index = NONE;

	if (!TEST_FLAG_RANGE(s0->flags, _sector_floor, _sector_wall_west) || TEST_FLAG_RANGE(s1->flags, _sector_floor, _sector_wall_west))
	{
		SET_FLAG(s0->flags, _sector_floor, TEST_FLAG(s1->flags, _sector_floor));
		SET_FLAG(s0->flags, _sector_ceiling, TEST_FLAG(s1->flags, _sector_ceiling));
		SET_FLAG(s0->flags, _sector_wall_north, TEST_FLAG(s1->flags, _sector_wall_north));
		SET_FLAG(s0->flags, _sector_wall_south, TEST_FLAG(s1->flags, _sector_wall_south));
		SET_FLAG(s0->flags, _sector_wall_east, TEST_FLAG(s1->flags, _sector_wall_east));
		SET_FLAG(s0->flags, _sector_wall_west, TEST_FLAG(s1->flags, _sector_wall_west));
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
	match_assert(THIS_FILE, 477, get_ccw_link(prev_link_index, sector_index) == first_link_index);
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

static bool links_redundant(link_constructor *l1, link_constructor *l2)
{
	if (l1 && l2 &&
		!TEST_FLAG(l1->flags, _sector_link_intersection_edge) &&
		!TEST_FLAG(l2->flags, _sector_link_intersection_edge) &&
		((l1->sectors[0] == l2->sectors[0] && l1->sectors[1] == l2->sectors[1]) ||
		(l1->sectors[0] == l2->sectors[1] && l1->sectors[1] == l2->sectors[0])))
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
			}
			else
			{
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
						match_assert(THIS_FILE, 551, l2->index2 == l1->index);
						p2 = &vertex_constructor_get(l2->index)->point;
					}
				}
				else
				{
					match_assert(THIS_FILE, 557, (l1->index2 == l2->index) || (l1->index2 == l2->index2));

					p0 = &vertex_constructor_get(l1->index)->point;
					p1 = &vertex_constructor_get(l1->index2)->point;

					if (l2->index == l1->index2)
					{
						p2 = &vertex_constructor_get(l2->index2)->point;
					}
					else
					{
						match_assert(THIS_FILE, 568, l2->index2 == l1->index2);
						p2 = &vertex_constructor_get(l2->index)->point;
					}
				}

				return dot_between(p0, p1, p2) > 0.8;
			}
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

		if (sector->index != NONE)
		{
			sector_link_iterator iterator;
			link_constructor *link;
			link_constructor *previous_link;
			long redundant_link_count;
			long first_link_index;
			long last_link_index;

			sector_link_iterator_new(&iterator, sector_index, NONE);
			previous_link = NULL;
			redundant_link_count = 0;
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

		if (sector->index != NONE && remove_degenerate_sector(sector_index))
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
static bool remove_degenerate_sector(long sector_index)
{
	bool success = false;
	sector_constructor *sect = sector_constructor_get(sector_index);

	match_assert(THIS_FILE, 678, sect->index != NONE);

	long link1 = sect->first_link_index;
	long link2 = get_ccw_link(link1, sector_index);

	if (get_ccw_link(link2, sector_index) == link1)
	{
		match_assert(THIS_FILE, 690, link1 != link2);

		link_constructor *l1 = link_constructor_get(link1);
		link_constructor *l2 = link_constructor_get(link2);

		if (TEST_FLAG(l2->flags, _sector_link_intersection_edge))
		{
			long temp = link1;

			link1 = link2;
			link2 = temp;
			l1 = link_constructor_get(link1);
			l2 = link_constructor_get(link2);
			sect->first_link_index = link1;
		}

		long other_sect_index = opposite_surface(l2, sect);
		sector_constructor *other_sect = sector_constructor_get(other_sect_index);
		long l2ccw_index = get_ccw_link(link2, other_sect_index);
		long l2cw_index = cw_link(link2, other_sect_index);

		match_assert(THIS_FILE, 719, get_ccw_link(l2cw_index, other_sect_index) == link2);

		set_ccw_link(l2cw_index, other_sect, link1);
		replace_sector_ref(l1, sect, other_sect_index);
		set_ccw_link(link1, other_sect, l2ccw_index);
		other_sect->first_link_index = link1;
		sect->index = NONE;
		l2->index = NONE;

		verify_sector(other_sect_index);
		verify_sector(opposite_surface(l1, other_sect));
		success = true;
	}

	return success;
}
