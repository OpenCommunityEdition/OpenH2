/*
SECTOR_SURFACE_BSP.CPP

Builds a 2d bsp on every surface of the collision bsp, whose leaves are the sectors on the surface.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/sector.h"
#include "ai/sector_surface_bsp.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

#include <math.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\sector_surface_bsp.cpp"

#define BSP2D_NODE_FLAG 0x80000000

/* ---------- macros */

#define sector_vertex_get(pf_data, index) TAG_BLOCK_GET_ELEMENT(&(pf_data)->sector_vertices, index, sector_vertex)
#define collision_surface_get(bsp, index) TAG_BLOCK_GET_ELEMENT(&(bsp)->surfaces, index, small_collision_surface)
#define collision_edge_get(bsp, index) TAG_BLOCK_GET_ELEMENT(&(bsp)->edges, index, small_collision_edge)
#define collision_vertex_get(bsp, index) TAG_BLOCK_GET_ELEMENT(&(bsp)->vertices, index, small_collision_vertex)
#define bsp2d_node_constructor_get(index) ((bsp2d_node_constructor *)dynamic_array_get_element(&bsp2d_node_array, index, sizeof(bsp2d_node_constructor)))

/* ---------- types */

/* an edge that uses a vertex */
struct edge_vertex_ref
{
	long edge_index;
	edge_vertex_ref *next;
};

/* goes over the edges of a vertex */
struct ev_iterator
{
	long vertex_index;
	long other_vertex_index;
	long surface_index;
	long other_surface_index;
	edge_vertex_ref *next_ref;
};

/* ---------- prototypes */

void ev_iterator_new(ev_iterator *iterator, long vertex_index);
small_collision_edge *ev_iterator_next(ev_iterator *iterator);
static void create_edge_refs(pathfinding_data *pf_data, long *vertex_indices);
static void local_centroid(pathfinding_data *pf_data, long link_index, long sector_index, real_point3d *centroid);
static void find_edge_normal(pathfinding_data *pf_data, long link_index, real_vector3d *normal);
static void recursive_create_edge_refs(pathfinding_data *pf_data, sector_link *link, real_vector3d *plane_normal, real_point3d *plane_point, real_vector3d *edge_normal, real_vector3d *direction, long vertex_index, long surface_index, long edge_index, real_point3d point, int depth, long *vertex_indices, long *surface_indices, long *edge_indices, bool reversed);
static void create_surface_2dbsp(long surface_index);
static void create_2dbsps(bool verbose);
static short estimate_cost(bsp2d_node_constructor *node, long first_node_index);
static void flood_fill_untouched_surfaces(bool verbose, pathfinding_data *pf_data);
static long flood_fill_untouched_surface(pathfinding_data *pf_data, long surface_index, long object_index, unsigned long bsp_reference, collision_bsp const *bsp);

/* ---------- globals */

edge_vertex_ref **vertex_look_up_table;
edge_vertex_ref *ev_refs;
dynamic_array bsp2d_node_array;
long *sector_valid_flags;
long *building_sector_flags;
long number_of_flood_filled_surfaces;

/* ---------- code */

inline long collision_edge_get_next_edge_index(small_collision_edge const *edge, long surface_index)
{
	return edge->edge_indices[(bool)(edge->surface_indices[1] == surface_index)];
}

void ev_iterator_new(ev_iterator *iterator, long vertex_index)
{
	iterator->vertex_index = vertex_index;
	iterator->other_vertex_index = NONE;
	iterator->surface_index = NONE;
	iterator->other_surface_index = NONE;
	iterator->next_ref = vertex_look_up_table[vertex_index];
}

small_collision_edge *ev_iterator_next(ev_iterator *iterator)
{
	small_collision_edge *edge;
	bool reversed;

	if (iterator->next_ref == NULL)
	{
		return NULL;
	}

	long edge_index = iterator->next_ref->edge_index;

	edge = collision_edge_get(global_sector_bsp, edge_index);
	reversed = edge->vertex_indices[1] == iterator->vertex_index;
	iterator->other_surface_index = edge->surface_indices[reversed];
	iterator->surface_index = edge->surface_indices[!reversed];
	iterator->other_vertex_index = edge->vertex_indices[!reversed];
	iterator->next_ref = iterator->next_ref->next;

	return edge;
}

bool sector_generate_bsp2ds(pathfinding_data *pf_data, long *vertex_indices, bool verbose)
{
	long index;

	ev_refs = (edge_vertex_ref *)match_malloc(THIS_FILE, 96, 2 * global_sector_bsp->edges.count * sizeof(edge_vertex_ref));
	vertex_look_up_table = (edge_vertex_ref **)match_malloc(THIS_FILE, 97, global_sector_bsp->vertices.count * sizeof(edge_vertex_ref *));

	for (index = 0; index < global_sector_bsp->vertices.count; index++)
	{
		vertex_look_up_table[index] = NULL;
	}

	for (index = 0; index < global_sector_bsp->edges.count; index++)
	{
		small_collision_edge *edge = collision_edge_get(global_sector_bsp, index);

		for (short i = 0; i < 2; i++)
		{
			long vertex_index;

			ev_refs[2 * index + i].edge_index = index;
			ev_refs[2 * index + i].next = NULL;

			vertex_index = edge->vertex_indices[i];
			if (vertex_look_up_table[vertex_index] != NULL)
			{
				ev_refs[2 * index + i].next = vertex_look_up_table[vertex_index];
				vertex_look_up_table[vertex_index] = &ev_refs[2 * index + i];
			}
			else
			{
				vertex_look_up_table[vertex_index] = &ev_refs[2 * index + i];
			}
		}
	}

	if (verbose)
	{
		printf("Creating sector bsps on collision surfaces...\n");
	}

	sector_valid_flags = (long *)match_malloc(THIS_FILE, 145, BIT_VECTOR_SIZE_IN_LONGS(global_sector_bsp->surfaces.count) * sizeof(long));
	building_sector_flags = (long *)match_malloc(THIS_FILE, 146, BIT_VECTOR_SIZE_IN_LONGS(global_sector_bsp->surfaces.count) * sizeof(long));
	csmemset(sector_valid_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(global_sector_bsp->surfaces.count) * sizeof(long));
	csmemset(building_sector_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(global_sector_bsp->surfaces.count) * sizeof(long));

	for (index = 0; index < global_sector_bsp->surfaces.count; index++)
	{
		long ref_index = tag_block_add_element(&global_pathfinding_data->bsp2d_refs);
		bsp2d_ref *ref = TAG_BLOCK_GET_ELEMENT(&global_pathfinding_data->bsp2d_refs, ref_index, bsp2d_ref);

		ref->index = 0;
	}

	create_edge_refs(pf_data, vertex_indices);
	create_2dbsps(verbose);
	flood_fill_untouched_surfaces(verbose, global_pathfinding_data);
	progress_done();

	match_free(THIS_FILE, 173, sector_valid_flags);
	sector_valid_flags = NULL;
	match_free(THIS_FILE, 175, building_sector_flags);
	building_sector_flags = NULL;

	match_free(THIS_FILE, 178, vertex_look_up_table);
	match_free(THIS_FILE, 179, ev_refs);

	return true;
}

/* Follows every link over the surfaces it lies on, starting at an end whose place on the collision bsp is known. */
static void create_edge_refs(pathfinding_data *pf_data, long *vertex_indices)
{
	long link_count = global_pathfinding_data->sector_links.count;
	long links_left = link_count;
	long last_links_left = link_count + 1;
	long *link_flags;
	long *surface_indices;
	long *edge_indices;
	long index;

	link_flags = (long *)match_malloc(THIS_FILE, 196, BIT_VECTOR_SIZE_IN_LONGS(link_count) * sizeof(long));
	csmemset(link_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(global_pathfinding_data->sector_links.count) * sizeof(long));

	surface_indices = (long *)match_malloc(THIS_FILE, 200, global_pathfinding_data->sector_vertices.count * sizeof(long));
	for (index = 0; index < global_pathfinding_data->sector_vertices.count; index++)
	{
		surface_indices[index] = NONE;
	}

	edge_indices = (long *)match_malloc(THIS_FILE, 207, global_pathfinding_data->sector_vertices.count * sizeof(long));
	for (index = 0; index < global_pathfinding_data->sector_vertices.count; index++)
	{
		edge_indices[index] = NONE;
	}

	progress_new("Creating collision-surface -> sector mapping");

	while (links_left > 0 && links_left < last_links_left)
	{
		progress_update(global_pathfinding_data->sector_links.count - links_left, global_pathfinding_data->sector_links.count);
		last_links_left = links_left;

		for (index = 0; index < global_pathfinding_data->sector_links.count; index++)
		{
			sector_link *link = TAG_BLOCK_GET_ELEMENT(&global_pathfinding_data->sector_links, index, sector_link);

			if (!BIT_VECTOR_TEST_FLAG(link_flags, index))
			{
				if (!TEST_FLAG(link->flags, _sector_link_environment_edge))
				{
					BIT_VECTOR_SET_FLAG(link_flags, index, true);
					links_left--;
				}
				else
				{
					real_vector3d edge_normal;
					real_vector3d plane_normal;
					real_vector3d direction;

					find_edge_normal(pf_data, index, &edge_normal);

					if (vertex_indices[link->index] != NONE || surface_indices[link->index] != NONE || edge_indices[link->index] != NONE)
					{
						vector_from_points3d(&sector_vertex_get(global_pathfinding_data, link->index)->point, &sector_vertex_get(global_pathfinding_data, link->index2)->point, &direction);
						normalize3d(&direction);
						cross_product3d(&edge_normal, &direction, &plane_normal);
						normalize3d(&plane_normal);

						recursive_create_edge_refs(
							pf_data,
							link,
							&plane_normal,
							&sector_vertex_get(global_pathfinding_data, link->index)->point,
							&edge_normal,
							&direction,
							vertex_indices[link->index],
							surface_indices[link->index],
							edge_indices[link->index],
							sector_vertex_get(global_pathfinding_data, link->index)->point,
							0,
							vertex_indices,
							surface_indices,
							edge_indices,
							false);

						links_left--;
						BIT_VECTOR_SET_FLAG(link_flags, index, true);
					}
					else if (vertex_indices[link->index2] != NONE || surface_indices[link->index2] != NONE || edge_indices[link->index2] != NONE)
					{
						vector_from_points3d(&sector_vertex_get(global_pathfinding_data, link->index2)->point, &sector_vertex_get(global_pathfinding_data, link->index)->point, &direction);
						normalize3d(&direction);
						cross_product3d(&edge_normal, &direction, &plane_normal);
						normalize3d(&plane_normal);

						recursive_create_edge_refs(
							pf_data,
							link,
							&plane_normal,
							&sector_vertex_get(global_pathfinding_data, link->index2)->point,
							&edge_normal,
							&direction,
							vertex_indices[link->index2],
							surface_indices[link->index2],
							edge_indices[link->index2],
							sector_vertex_get(global_pathfinding_data, link->index2)->point,
							0,
							vertex_indices,
							surface_indices,
							edge_indices,
							true);

						links_left--;
						BIT_VECTOR_SET_FLAG(link_flags, index, true);
					}
				}
			}
		}
	}

	progress_done();

	if (links_left > 0 && ai_debug.pathfinding_generation_verbose)
	{
		error(_error_silent, "###warning: Not all edges could register themselves on a set of collision surfaces");
	}

	match_free(THIS_FILE, 320, surface_indices);
	match_free(THIS_FILE, 321, edge_indices);
	match_free(THIS_FILE, 322, link_flags);
}

/* The middle between the neighbors of a link in its sector. */
static void local_centroid(pathfinding_data *pf_data, long link_index, long sector_index, real_point3d *centroid)
{
	long ccw_link_index = runtime_ccw_link(pf_data, link_index, sector_index);
	sector_link *ccw_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, ccw_link_index, sector_link);
	long cw_link_index;
	sector_link *cw_link;
	long ccw_vertex_index;
	long cw_vertex_index;
	sector_vertex *ccw_vertex;
	sector_vertex *cw_vertex;

	if (ccw_link->sectors[0] == sector_index)
	{
		ccw_vertex_index = ccw_link->index2;
	}
	else
	{
		ccw_vertex_index = ccw_link->index;
	}

	cw_link_index = runtime_cw_link(pf_data, link_index, sector_index);
	cw_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, cw_link_index, sector_link);
	if (cw_link->sectors[0] == sector_index)
	{
		cw_vertex_index = cw_link->index;
	}
	else
	{
		cw_vertex_index = cw_link->index2;
	}

	ccw_vertex = sector_vertex_get(pf_data, ccw_vertex_index);
	cw_vertex = sector_vertex_get(pf_data, cw_vertex_index);
	add_vectors3d((real_vector3d *)&ccw_vertex->point, (real_vector3d *)&cw_vertex->point, (real_vector3d *)centroid);
	scale_vector3d((real_vector3d *)centroid, 0.5f, (real_vector3d *)centroid);
}

/* The mean of the normals of the sectors on both sides of a link. */
static void find_edge_normal(pathfinding_data *pf_data, long link_index, real_vector3d *normal)
{
	sector_link *link = TAG_BLOCK_GET_ELEMENT(&global_pathfinding_data->sector_links, link_index, sector_link);
	real_vector3d normal0;
	real_vector3d normal1;

	get_sector_normal(TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, link->sectors[0], sector), &normal0);
	get_sector_normal(TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, link->sectors[1], sector), &normal1);
	add_vectors3d(&normal0, &normal1, normal);
	scale_vector3d(normal, 0.5f, normal);

	if (magnitude3d(normal) < 0.00001)
	{
		real_vector3d edge_vector;
		real_point3d centroid0;
		real_point3d centroid1;
		real_vector3d vector0;
		real_vector3d vector1;

		/* the sectors lie on each other */
		vector_from_points3d(&sector_vertex_get(global_pathfinding_data, link->index)->point, &sector_vertex_get(global_pathfinding_data, link->index2)->point, &edge_vector);
		normalize3d(&edge_vector);
		cross_product3d(&edge_vector, &normal0, normal);

		local_centroid(pf_data, link_index, link->sectors[0], &centroid0);
		local_centroid(pf_data, link_index, link->sectors[1], &centroid1);
		vector_from_points3d(&sector_vertex_get(pf_data, link->index)->point, &centroid0, &vector0);
		normalize3d(&vector0);
		vector_from_points3d(&sector_vertex_get(pf_data, link->index)->point, &centroid1, &vector1);
		normalize3d(&vector1);

		if (!(triple_product3d(&vector0, &vector1, &edge_vector) < 0.0f))
		{
			scale_vector3d(normal, -1.0f, normal);
		}
	}

	normalize3d(normal);
	match_assert(THIS_FILE, 433, magnitude3d(normal) > 0.99);
}

/* Splits the surfaces under a link, from a point on one of them to the end of the link. */
static void recursive_create_edge_refs(pathfinding_data *pf_data, sector_link *link, real_vector3d *plane_normal, real_point3d *plane_point, real_vector3d *edge_normal, real_vector3d *direction, long vertex_index, long surface_index, long edge_index, real_point3d point, int depth, long *vertex_indices, long *surface_indices, long *edge_indices, bool reversed)
{
	long end_vertex_index = reversed ? vertex_indices[link->index] : vertex_indices[link->index2];
	real_plane3d plane;
	collision_surface_edge_iterator iterator;

	if (vertex_index != NONE)
	{
		real best_alignment;
		ev_iterator vertex_iterator;
		small_collision_edge *edge;

		/* the surface at the vertex that the link enters */
		ev_iterator_new(&vertex_iterator, vertex_index);
		best_alignment = -0.01f;
		while ((edge = ev_iterator_next(&vertex_iterator)) != NULL)
		{
			long other_edge_index;
			small_collision_edge *other_edge;
			real_vector3d vector0;
			real_vector3d vector1;

			if (vertex_iterator.other_vertex_index == end_vertex_index)
			{
				real_plane3d plane0;
				real_plane3d plane1;
				real_vector3d normal;
				bool facing;

				small_bsp3d_get_plane_from_designator(&global_sector_bsp->bsp3d, collision_surface_get(global_sector_bsp, edge->surface_indices[0])->plane_designator, &plane0);
				small_bsp3d_get_plane_from_designator(&global_sector_bsp->bsp3d, collision_surface_get(global_sector_bsp, edge->surface_indices[1])->plane_designator, &plane1);
				set_real_vector3d(&normal, plane0.n.i + plane1.n.i, plane0.n.j + plane1.n.j, plane0.n.k + plane1.n.k);
				normalize3d(&normal);

				facing = dot_product3d(&normal, edge_normal) > -0.2;
				if (facing)
				{
					bsp2d_node_split_edge(link, edge, edge->vertex_indices[1] == vertex_index);

					return;
				}
			}

			other_edge_index = collision_edge_get_next_edge_index(edge, vertex_iterator.surface_index);
			other_edge = collision_edge_get(global_sector_bsp, other_edge_index);
			match_assert(THIS_FILE, 543, other_edge_index != NONE);

			vector_from_points3d(&point, &collision_vertex_get(global_sector_bsp, vertex_iterator.other_vertex_index)->point, &vector0);
			if (other_edge->vertex_indices[0] == vertex_index)
			{
				small_collision_vertex *vertex = collision_vertex_get(global_sector_bsp, other_edge->vertex_indices[1]);

				vector_from_points3d(&point, &vertex->point, &vector1);
			}
			else if (other_edge->vertex_indices[1] == vertex_index)
			{
				small_collision_vertex *vertex = collision_vertex_get(global_sector_bsp, other_edge->vertex_indices[0]);

				vector_from_points3d(&point, &vertex->point, &vector1);
			}
			else
			{
				match_assert(THIS_FILE, 557, FALSE);
			}

			if (dot_product3d(&vector0, plane_normal) >= 0.0f && dot_product3d(&vector1, plane_normal) < 0.0f)
			{
				real_plane3d plane;

				small_bsp3d_get_plane_from_designator(&global_sector_bsp->bsp3d, collision_surface_get(global_sector_bsp, vertex_iterator.surface_index)->plane_designator, &plane);
				if (dot_product3d(&plane.n, edge_normal) > -0.2)
				{
					real_vector3d middle;
					real alignment0;
					real alignment1;
					real middle_alignment;
					real alignment;

					normalize3d(&vector0);
					normalize3d(&vector1);
					add_vectors3d(&vector0, &vector1, &middle);
					normalize3d(&middle);

					alignment0 = dot_product3d(&vector0, direction);
					alignment1 = dot_product3d(&vector1, direction);
					middle_alignment = dot_product3d(&middle, direction);
					alignment = MAX(alignment0, MAX(alignment1, middle_alignment));
					if (alignment > best_alignment)
					{
						best_alignment = alignment;
						surface_index = vertex_iterator.surface_index;
					}
				}
			}
		}
	}
	else if (edge_index != NONE)
	{
		small_collision_edge *edge = collision_edge_get(global_sector_bsp, edge_index);
		real_vector3d edge_vector;

		vector_from_points3d(&collision_vertex_get(global_sector_bsp, edge->vertex_indices[0])->point, &collision_vertex_get(global_sector_bsp, edge->vertex_indices[1])->point, &edge_vector);
		normalize3d(&edge_vector);
		if (triple_product3d(edge_normal, &edge_vector, direction) > 0.0f)
		{
			surface_index = edge->surface_indices[0];
		}
		else
		{
			surface_index = edge->surface_indices[1];
		}
	}

	if (surface_index == NONE)
	{
		SET_FLAG(link->flags, _sector_link_bsp2d_creation_error, true);
		if (ai_debug.pathfinding_generation_verbose)
		{
			error(_error_silent, "### WARNING: Found no viable surface from start of link %x\n", link);
		}
	}
	else
	{
		small_collision_surface *surface = collision_surface_get(global_sector_bsp, surface_index);
		long new_vertex_index = NONE;
		long new_surface_index = NONE;
		long new_edge_index = NONE;
		real best_distance = 0.0f;
		bool found = false;
		real_point3d new_point;
		small_collision_edge *edge;

		plane3d_from_point_and_normal(&plane, plane_point, plane_normal);

		/* does the link leave the surface through a vertex? */
		collision_surface_edge_iterator_new(&iterator, surface_index);
		while ((edge = collision_surface_edge_iterator_next(&iterator)) != NULL)
		{
			small_collision_vertex *vertex = collision_vertex_get(global_sector_bsp, iterator.vertex_index);

			if (iterator.vertex_index != vertex_index)
			{
				bool on_link = false;

				if (iterator.vertex_index == end_vertex_index)
				{
					on_link = true;
				}
				else
				{
					real_vector3d vector;

					vector_from_points3d(plane_point, &vertex->point, &vector);
					if (fabs(dot_product3d(&vector, plane_normal)) < 0.01)
					{
						real distance;

						vector_from_points3d(&point, &vertex->point, &vector);
						distance = dot_product3d(&vector, direction);
						if (distance > best_distance)
						{
							best_distance = distance;
							on_link = true;
						}
					}
				}

				if (on_link)
				{
					set_real_point3d(&new_point, vertex->point.x, vertex->point.y, vertex->point.z);
					found = true;
					new_vertex_index = iterator.vertex_index;
					new_surface_index = NONE;
					new_edge_index = NONE;

					if (vertex_index != NONE)
					{
						if (edge->vertex_indices[0] == vertex_index || edge->vertex_indices[1] == vertex_index)
						{
							new_edge_index = iterator.edge_index;
						}
						else
						{
							long next_edge_index = collision_edge_get_next_edge_index(edge, surface_index);
							small_collision_edge *next_edge = collision_edge_get(global_sector_bsp, next_edge_index);

							if (next_edge->vertex_indices[0] == vertex_index || next_edge->vertex_indices[1] == vertex_index)
							{
								new_edge_index = next_edge_index;
							}
						}
					}
					else if (edge_index != NONE)
					{
						if (iterator.edge_index == edge_index)
						{
							new_edge_index = edge_index;
						}
						else if (collision_edge_get_next_edge_index(edge, surface_index) == edge_index)
						{
							new_edge_index = edge_index;
						}
					}

					if (iterator.vertex_index == end_vertex_index)
					{
						break;
					}
				}
			}
		}

		if (!found)
		{
			/* or through an edge? */
			new_vertex_index = NONE;
			new_surface_index = NONE;
			new_edge_index = NONE;
			best_distance = 0.0f;

			collision_surface_edge_iterator_new(&iterator, surface_index);
			while ((edge = collision_surface_edge_iterator_next(&iterator)) != NULL)
			{
				if (edge->vertex_indices[0] != vertex_index && edge->vertex_indices[1] != vertex_index)
				{
					small_collision_vertex *vertex0 = collision_vertex_get(global_sector_bsp, edge->vertex_indices[0]);
					small_collision_vertex *vertex1 = collision_vertex_get(global_sector_bsp, edge->vertex_indices[1]);
					real_point3d intersection;

					if (plane_line_segment_intersection(&plane, &vertex0->point, &vertex1->point, &intersection))
					{
						real_vector3d vector;
						real distance;

						vector_from_points3d(&point, &intersection, &vector);
						distance = dot_product3d(&vector, direction);
						if (distance > best_distance)
						{
							best_distance = distance;
							set_real_point3d(&new_point, intersection.x, intersection.y, intersection.z);
							found = true;

							if (edge->surface_indices[0] == surface_index)
							{
								new_surface_index = edge->surface_indices[1];
							}
							else if (edge->surface_indices[1] == surface_index)
							{
								new_surface_index = edge->surface_indices[0];
							}

							new_edge_index = iterator.edge_index;
							new_vertex_index = NONE;
						}
					}
				}
			}
		}

		if (!found)
		{
			SET_FLAG(link->flags, _sector_link_bsp2d_creation_error, true);
			if (ai_debug.pathfinding_generation_verbose)
			{
				error(_error_silent, "### WARNING: Couldn't find intersecting edge in pathfinding bsp2d creation for link %x\n", link);
			}
		}
		else
		{
			long link_vertex_index = reversed ? link->index : link->index2;
			real_plane3d end_plane;
			real distance_to_end;
			bool reached_end;

			plane3d_from_point_and_normal(&end_plane, &sector_vertex_get(pf_data, link_vertex_index)->point, direction);
			distance_to_end = plane3d_distance_to_point(&end_plane, &new_point);
			reached_end = false;
			if (distance_to_end > -0.01)
			{
				reached_end = true;
			}

			if (new_vertex_index != NONE && new_edge_index != NONE)
			{
				small_collision_edge *new_edge = collision_edge_get(global_sector_bsp, new_edge_index);

				bsp2d_node_split_edge(link, new_edge, new_edge->vertex_indices[reversed] == new_vertex_index);
			}
			else
			{
				real_point3d *split_point = reached_end ? &sector_vertex_get(pf_data, link_vertex_index)->point : &new_point;

				bsp2d_node_split_environment_surface(
					&point,
					split_point,
					surface_index,
					reversed ? link->sectors[1] : link->sectors[0],
					reversed ? link->sectors[0] : link->sectors[1]);
			}

			if (new_vertex_index == NONE || new_vertex_index != end_vertex_index)
			{
				if (reached_end)
				{
					if (new_edge_index != NONE && (fabs(distance_to_end) < 0.005 || new_vertex_index != NONE))
					{
						edge_indices[link_vertex_index] = new_edge_index;
					}
					else
					{
						surface_indices[link_vertex_index] = surface_index;
					}
				}
				else if (new_vertex_index != NONE || new_surface_index != NONE)
				{
					recursive_create_edge_refs(pf_data, link, plane_normal, plane_point, edge_normal, direction, new_vertex_index, new_surface_index, NONE, new_point, depth + 1, vertex_indices, surface_indices, edge_indices, reversed);
				}
			}
		}
	}
}

/* A link along an edge: the surfaces on both sides lie in one sector each. */
void bsp2d_node_split_edge(sector_link *link, small_collision_edge *edge, bool reversed)
{
	long surface_index0 = edge->surface_indices[reversed];
	long surface_index1 = edge->surface_indices[!reversed];
	long sector_index0 = link->sectors[0];
	long sector_index1 = link->sectors[1];
	bsp2d_ref *ref0 = TAG_BLOCK_GET_ELEMENT(&global_pathfinding_data->bsp2d_refs, edge->surface_indices[reversed], bsp2d_ref);
	bsp2d_ref *ref1 = TAG_BLOCK_GET_ELEMENT(&global_pathfinding_data->bsp2d_refs, edge->surface_indices[!reversed], bsp2d_ref);

	if (!BIT_VECTOR_TEST_FLAG(sector_valid_flags, surface_index0))
	{
		ref0->index = sector_index0;
		BIT_VECTOR_SET_FLAG(sector_valid_flags, surface_index0, true);
	}

	if (!BIT_VECTOR_TEST_FLAG(sector_valid_flags, surface_index1))
	{
		ref1->index = sector_index1;
		BIT_VECTOR_SET_FLAG(sector_valid_flags, surface_index1, true);
	}
}

void bsp2d_node_split_environment_surface(real_point3d *point0, real_point3d *point1, long surface_index, long sector_index0, long sector_index1)
{
	small_collision_surface *surface = collision_surface_get(global_sector_bsp, surface_index);
	real_plane3d plane;

	small_bsp3d_get_plane_from_designator(&global_sector_bsp->bsp3d, surface->plane_designator, &plane);
	bsp2d_node_split_surface(point0, point1, surface_index, sector_index0, sector_index1, &plane, TAG_BLOCK_GET_ELEMENT(&global_pathfinding_data->bsp2d_refs, surface_index, bsp2d_ref));
}

/* Adds an edge to the list of the edges on a surface. */
void bsp2d_node_split_surface(real_point3d *point0, real_point3d *point1, long surface_index, long sector_index0, long sector_index1, real_plane3d *plane, bsp2d_ref *ref)
{
	short projection = projection_from_vector3d(&plane->n);
	bool projection_sign = projection_sign_from_vector3d(&plane->n, projection);
	long node_index = dynamic_array_add_element(&bsp2d_node_array);
	bsp2d_node_constructor *node = bsp2d_node_constructor_get(node_index);

	project_point3d(point0, projection, projection_sign, &node->points[0]);
	project_point3d(point1, projection, projection_sign, &node->points[1]);
	node->sector_indices[0] = sector_index0;
	node->sector_indices[1] = sector_index1;

	if (surface_index != NONE && !BIT_VECTOR_TEST_FLAG(sector_valid_flags, surface_index))
	{
		ref->index = node_index | BSP2D_NODE_FLAG;
		node->next_node_index = NONE;
		BIT_VECTOR_SET_FLAG(sector_valid_flags, surface_index, true);
	}
	else
	{
		if (ref->index & BSP2D_NODE_FLAG)
		{
			node->next_node_index = ref->index & ~BSP2D_NODE_FLAG;
		}
		else
		{
			node->next_node_index = NONE;
		}
		ref->index = node_index | BSP2D_NODE_FLAG;
	}
}

/* Turns the list of edges on a surface into a bsp. */
static void create_surface_2dbsp(long surface_index)
{
	bsp2d_ref *ref = TAG_BLOCK_GET_ELEMENT(&global_pathfinding_data->bsp2d_refs, surface_index, bsp2d_ref);

	if (ref->index & BSP2D_NODE_FLAG)
	{
		ref->index = create_surface_bsp2d_node(ref->index & ~BSP2D_NODE_FLAG) | BSP2D_NODE_FLAG;
	}
}

static void create_2dbsps(bool verbose)
{
	short surface_count = 0;
	long surface_index;

	progress_new("Creating collision-surface -> sector mapping (bsp2d creation)");

	for (surface_index = 0; surface_index < global_sector_bsp->surfaces.count; surface_index++)
	{
		progress_update(surface_index, global_sector_bsp->surfaces.count);

		if (BIT_VECTOR_TEST_FLAG(sector_valid_flags, surface_index))
		{
			surface_count++;
			create_surface_2dbsp(surface_index);
		}
	}

	progress_done();

	if (verbose)
	{
		printf("%i surfaces with valid sector refs ...\n", surface_count);
		printf("Total sector bsp2d nodes: %i\n", global_pathfinding_data->bsp2d_nodes.count);
	}
}

long create_surface_bsp2d_node(long first_node_index)
{
	short best_cost = SHORT_MAX;
	long best_node_index;
	long above_node_index;
	long below_node_index;
	long above_child_index;
	long below_child_index;
	long index;
	large_bsp2d_node *bsp2d_node;
	bsp2d_node_constructor *node;
	real_plane2d plane;
	long node_index;
	long next_node_index;
	long child_index;

	/* the edge that divides the others best */
	node_index = first_node_index;
	while (node_index != NONE)
	{
		short cost;

		node = bsp2d_node_constructor_get(node_index);
		cost = estimate_cost(node, first_node_index);
		if (cost < best_cost)
		{
			best_cost = cost;
			best_node_index = node_index;
		}

		node_index = node->next_node_index;
	}

	node = bsp2d_node_constructor_get(best_node_index);
	plane2d_from_points(&plane, &node->points[1], &node->points[0]);

	if (distance2d(&node->points[0], &node->points[1]) < 0.0001)
	{
		/* too short: go on without it */
		long remaining_node_index = NONE;

		node_index = first_node_index;
		while (node_index != NONE)
		{
			node = bsp2d_node_constructor_get(node_index);
			next_node_index = node->next_node_index;
			if (node_index != best_node_index)
			{
				node->next_node_index = remaining_node_index;
				remaining_node_index = node_index;
			}

			node_index = next_node_index;
		}

		if (remaining_node_index != NONE)
		{
			return create_surface_bsp2d_node(remaining_node_index);
		}

		return NONE;
	}

	above_node_index = NONE;
	below_node_index = NONE;

	next_node_index = first_node_index;
	while (next_node_index != NONE)
	{
		node_index = next_node_index;
		node = bsp2d_node_constructor_get(node_index);
		next_node_index = node->next_node_index;

		if (node_index != best_node_index)
		{
			if (plane_above(&plane.n, plane.d, node))
			{
				node->next_node_index = above_node_index;
				above_node_index = node_index;
			}
			else if (plane_below(&plane.n, plane.d, node))
			{
				node->next_node_index = below_node_index;
				below_node_index = node_index;
			}
			else
			{
				/* on both sides: split it */
				long new_node_index = dynamic_array_add_element(&bsp2d_node_array);
				bsp2d_node_constructor *new_node = bsp2d_node_constructor_get(new_node_index);
				real_point2d intersection;

				node = bsp2d_node_constructor_get(node_index);
				new_node->sector_indices[0] = node->sector_indices[0];
				new_node->sector_indices[1] = node->sector_indices[1];

				if (plane_line_segment_intersection2d(&plane, &node->points[0], &node->points[1], &intersection))
				{
					if (plane2d_distance_to_point(&plane, &node->points[0]) > 0.0f)
					{
						new_node->points[0] = intersection;
						new_node->points[1] = node->points[1];
						node->points[1] = intersection;
					}
					else
					{
						new_node->points[0] = node->points[0];
						new_node->points[1] = intersection;
						node->points[0] = intersection;
					}
				}
				else
				{
					new_node->points[0] = node->points[0];
					new_node->points[1] = node->points[1];
				}

				node->next_node_index = above_node_index;
				above_node_index = node_index;
				new_node->next_node_index = below_node_index;
				below_node_index = new_node_index;
			}
		}
		else
		{
			node->next_node_index = NONE;
		}
	}

	node = bsp2d_node_constructor_get(best_node_index);

	if (above_node_index != NONE && (child_index = create_surface_bsp2d_node(above_node_index)) != NONE)
	{
		above_child_index = child_index | BSP2D_NODE_FLAG;
	}
	else
	{
		above_child_index = node->sector_indices[0];
	}

	if (below_node_index != NONE && (child_index = create_surface_bsp2d_node(below_node_index)) != NONE)
	{
		below_child_index = child_index | BSP2D_NODE_FLAG;
	}
	else
	{
		below_child_index = node->sector_indices[1];
	}

	index = tag_block_add_element(&global_pathfinding_data->bsp2d_nodes);
	bsp2d_node = TAG_BLOCK_GET_ELEMENT(&global_pathfinding_data->bsp2d_nodes, index, large_bsp2d_node);
	bsp2d_node->plane = plane;
	bsp2d_node->child_indices[0] = above_child_index;
	bsp2d_node->child_indices[1] = below_child_index;

	return index;
}

/* How unevenly the edges lie around the line through one of them. */
static short estimate_cost(bsp2d_node_constructor *node, long first_node_index)
{
	short above_count = 0;
	short below_count = 0;
	long node_index = first_node_index;
	real_vector2d normal;
	real distance;

	normal.i = node->points[0].y - node->points[1].y;
	normal.j = node->points[1].x - node->points[0].x;
	normalize2d(&normal);
	distance = dot_product2d(&normal, (real_vector2d *)&node->points[0]);

	while (node_index != NONE)
	{
		bsp2d_node_constructor *other_node = bsp2d_node_constructor_get(node_index);

		if (other_node != node)
		{
			if (plane_above(&normal, distance, other_node))
			{
				above_count++;
			}
			else if (plane_below(&normal, distance, other_node))
			{
				below_count++;
			}
		}

		node_index = other_node->next_node_index;
	}

	return (short)abs(above_count - below_count);
}

bool plane_above(real_vector2d *normal, real distance, bsp2d_node_constructor *node)
{
	real distance0 = dot_product2d(normal, (real_vector2d *)&node->points[0]) - distance;
	real distance1 = dot_product2d(normal, (real_vector2d *)&node->points[1]) - distance;

	return (distance0 >= 0.0f && distance1 >= -0.0001) || (distance0 >= -0.0001 && distance1 >= 0.0f);
}

bool plane_below(real_vector2d *normal, real distance, bsp2d_node_constructor *node)
{
	real distance0 = dot_product2d(normal, (real_vector2d *)&node->points[0]) - distance;
	real distance1 = dot_product2d(normal, (real_vector2d *)&node->points[1]) - distance;

	return (distance0 <= 0.0f && distance1 <= 0.0001) || (distance0 <= 0.0001 && distance1 <= 0.0);
}

/* Surfaces without an edge of a sector take the sector of a neighbor. */
static void flood_fill_untouched_surfaces(bool verbose, pathfinding_data *pf_data)
{
	long surface_index;

	number_of_flood_filled_surfaces = 0;
	progress_new("Flood-filling untouched surfaces");

	for (surface_index = 0; surface_index < global_sector_bsp->surfaces.count; surface_index++)
	{
		if (!BIT_VECTOR_TEST_FLAG(sector_valid_flags, surface_index))
		{
			progress_update(surface_index, global_sector_bsp->surfaces.count);

			if (flood_fill_untouched_surface(pf_data, surface_index, NONE, NONE, global_collision_bsp_get()) == NONE)
			{
				if (ai_debug.pathfinding_generation_verbose)
				{
					error(_error_silent, "### WARNING: No suitable sector found for flood-filled surface (setting sector-ref to 0)\n");
				}
				TAG_BLOCK_GET_ELEMENT(&global_pathfinding_data->bsp2d_refs, surface_index, bsp2d_ref)->index = 0;
			}
		}
	}

	progress_done();

	if (verbose)
	{
		printf("Flood-filled %i untouched surfaces\n", number_of_flood_filled_surfaces);
	}
}

static long flood_fill_untouched_surface(pathfinding_data *pf_data, long surface_index, long object_index, unsigned long bsp_reference, collision_bsp const *bsp)
{
	long sector_index;
	collision_surface_edge_iterator iterator;
	small_collision_edge *edge;
	real_point3d point;

	BIT_VECTOR_SET_FLAG(building_sector_flags, surface_index, true);

	collision_surface_edge_iterator_new(&iterator, surface_index);
	sector_index = NONE;
	while ((edge = collision_surface_edge_iterator_next(&iterator)) != NULL)
	{
		long other_surface_index = edge->surface_indices[0] == surface_index ? edge->surface_indices[1] : edge->surface_indices[0];

		if (!BIT_VECTOR_TEST_FLAG(building_sector_flags, other_surface_index))
		{
			if (BIT_VECTOR_TEST_FLAG(sector_valid_flags, other_surface_index))
			{
				small_collision_vertex *vertex0 = collision_vertex_get(bsp, edge->vertex_indices[0]);
				small_collision_vertex *vertex1 = collision_vertex_get(bsp, edge->vertex_indices[1]);
				real_vector3d edge_vector;
				real_vector3d inward;
				real_plane3d plane;

				/* a point on the other surface, close to the edge */
				add_vectors3d((real_vector3d *)&vertex0->point, (real_vector3d *)&vertex1->point, (real_vector3d *)&point);
				scale_vector3d((real_vector3d *)&point, 0.5f, (real_vector3d *)&point);
				small_bsp3d_get_plane_from_designator(&global_sector_bsp->bsp3d, collision_surface_get(global_sector_bsp, other_surface_index)->plane_designator, &plane);
				vector_from_points3d(&vertex0->point, &vertex1->point, &edge_vector);
				if (edge->surface_indices[1] == other_surface_index)
				{
					cross_product3d(&plane.n, &edge_vector, &inward);
				}
				else
				{
					cross_product3d(&edge_vector, &plane.n, &inward);
				}
				normalize3d(&inward);
				scale_vector3d(&inward, 0.5f, &inward);
				add_vectors3d((real_vector3d *)&point, &inward, (real_vector3d *)&point);

				sector_index = collision_surface_get_sector(other_surface_index, object_index, bsp_reference, &point);
				if (sector_index == NONE)
				{
					if (ai_debug.pathfinding_generation_verbose)
					{
						error(_error_silent, "AI ERROR: Invalid sector index in sector bsp flood fill");
					}
				}
				else
				{
					break;
				}
			}
			else
			{
				sector_index = flood_fill_untouched_surface(pf_data, other_surface_index, object_index, bsp_reference, bsp);
				if (sector_index != NONE)
				{
					break;
				}
			}
		}
	}

	if (sector_index != NONE)
	{
		bsp2d_ref *ref = (bsp2d_ref *)pathfinding_find_bsp2d_ref(pf_data, surface_index, object_index, bsp_reference);

		match_assert(THIS_FILE, 1389, ref);
		ref->index = sector_index;
		BIT_VECTOR_SET_FLAG(sector_valid_flags, surface_index, true);
		number_of_flood_filled_surfaces++;
	}

	BIT_VECTOR_SET_FLAG(building_sector_flags, surface_index, false);

	return sector_index;
}
