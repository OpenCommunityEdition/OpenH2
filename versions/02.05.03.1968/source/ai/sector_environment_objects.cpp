/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/sector_environment_objects.h"
#ifdef TAG_BUILD
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/sector.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "models/model_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\sector_environment_objects.cpp"

#define POINT_ON_PLANE_EPSILON 0.01
#define POINT_ON_LINK_EPSILON 0.001
#define VERTEX_WELD_DISTANCE 0.002f
#define MAXIMUM_INTERSECTION_ERROR 0.004f

/* ---------- macros */

#define bsp2d_ref_leaf(ref_index) (!TEST_FLAG(ref_index, LONG_BITS - 1))

/* ---------- prototypes */

static long scenario_num_environment_objects(scenario *scenario, short structure_bsp_index);
static void set_environment_object_pathfinding_ref_index(long scenery_index, short pathfinding_object_index);
static bool environment_object_bsp_iterator_new(scenario *scenario, short scenery_index, collision_model_bsp_iterator *iterator);
void generate_pathfinding_hints(pathfinding_data *pf_data);
static bool environment_object_get_bounding_sphere(scenario *scenario, pathfinding_data *pf_data, short object_ref_index, real_point3d *center, real *radius);
static void environment_object_transform_vertex(scenario *scenario, short scenery_index, short node_index, real_point3d *point, real_point3d *result);
static void environment_objects_fix_runtime_references(pathfinding_data *pf_data, short structure_bsp_index);
static bool calculate_sector_normal(long sector_index, real_vector3d *normal);
static bool test_environment_object(scenario *scenario, long scenery_index, long structure_bsp_index, collision_model_bsp_iterator *iterator);

/* ---------- globals */

static bool stop_generating_intersections;

/* ---------- code */

/* Makes sectors, links and vertices from the collision models of the scenery that actors can walk on. */
bool generate_sectors_from_environment_objects(scenario *scenario, short structure_bsp_index)
{
	short object_ref_count = 0;
	pathfinding_data *pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, structure_bsp_index, pathfinding_data);
	short scenery_count = (short)scenario_num_environment_objects(scenario, structure_bsp_index);
	short scenery_index;

	tag_block_resize(&pf_data->object_refs, scenery_count);

	for (scenery_index = 0; scenery_index < scenery_count; scenery_index++)
	{
		collision_model_bsp_iterator iterator;

		if (test_environment_object(scenario, scenery_index, structure_bsp_index, &iterator))
		{
			environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_count, environment_object_reference);

			set_environment_object_pathfinding_ref_index(scenery_index, object_ref_count);
			object_ref->scenery_index = scenery_index;
			object_ref_count++;

			tag_block_resize(&object_ref->bsps, 0);

			while (collision_model_bsp_iterator_next(&iterator))
			{
				collision_bsp const *bsp = iterator.bsp;
				long first_sector_index = global_num_sectors;
				long first_link_index = global_num_links;
				long first_vertex_index = global_num_vertices;
				long bsp_index = tag_block_add_element(&object_ref->bsps);

				if (bsp_index != NONE)
				{
					environment_object_bsp_reference *bsp_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->bsps, bsp_index, environment_object_bsp_reference);

					bsp_ref->bsp_reference = iterator.bsp_reference;

					if (tag_block_resize(&bsp_ref->bsp2d_refs, bsp->surfaces.count))
					{
						short vertex_index;
						short edge_index;
						short surface_index;

						for (vertex_index = 0; vertex_index < bsp->vertices.count; vertex_index++)
						{
							long new_vertex_index = create_vertex();
							sector_vertex *new_vertex = vertex_constructor_get(new_vertex_index);
							small_collision_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, vertex_index, small_collision_vertex);
							environment_object_transform_vertex(scenario, scenery_index, (short)bsp_index, &vertex->point, &new_vertex->point);
						}

						for (edge_index = 0; edge_index < bsp->edges.count; edge_index++)
						{
							long new_link_index = create_link(edge_index);
							link_constructor *new_link = link_constructor_get(new_link_index);
							small_collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);

							new_link->index = edge->vertex_indices[0] + first_vertex_index;
							new_link->index2 = edge->vertex_indices[1] + first_vertex_index;
							new_link->sectors[0] = edge->surface_indices[0] + first_sector_index;
							new_link->sectors[1] = edge->surface_indices[1] + first_sector_index;
							new_link->links[0] = edge->edge_indices[0] + first_link_index;
							new_link->links[1] = edge->edge_indices[1] + first_link_index;
							new_link->hint_index = NONE;
							new_link->flags = 0;
						}

						for (surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
						{
							small_collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, small_collision_surface);
							long sector_index = create_sector(surface_index);
							sector_constructor *new_sector = sector_constructor_get(sector_index);
							real_vector3d normal;

							new_sector->first_link_index = surface->first_edge_index + first_link_index;
							new_sector->flags = 0;

							if (calculate_sector_normal(sector_index, &normal))
							{
								characterize_sector_constructor(new_sector, &normal);
							}

							TAG_BLOCK_GET_ELEMENT(&bsp_ref->bsp2d_refs, surface_index, bsp2d_ref)->index = sector_index;
						}
					}
					else if (ai_debug.pathfinding_generation_verbose)
					{
						error(_error_silent, "### ERROR unable to create surfaces for environment object's pathfinding data (too many surfaces?)");
					}
				}
				else if (ai_debug.pathfinding_generation_verbose)
				{
					error(_error_silent, "### ERROR unable to add bsp to environment object's pathfinding data (too many bsps?)");
				}
			}
		}
		else
		{
			set_environment_object_pathfinding_ref_index(scenery_index, NONE);
		}
	}

	tag_block_resize(&pf_data->object_refs, object_ref_count);
	environment_objects_fix_runtime_references(pf_data, structure_bsp_index);

	return true;
}

long first_sector_index(pathfinding_data const *pf_data, short object_ref_index)
{
	long sector_index = NONE;
	environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_index, environment_object_reference);

	if (object_ref->bsps.count > 0)
	{
		environment_object_bsp_reference *bsp_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->bsps, 0, environment_object_bsp_reference);

		if (bsp_ref->bsp2d_refs.count > 0)
		{
			bsp2d_ref *ref = TAG_BLOCK_GET_ELEMENT(&bsp_ref->bsp2d_refs, 0, bsp2d_ref);

			match_assert(THIS_FILE, 253, bsp2d_ref_leaf(ref->index));
			sector_index = ref->index;
		}
	}

	return sector_index;
}

long last_sector_index(pathfinding_data const *pf_data, short object_ref_index)
{
	long sector_index = NONE;
	environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_index, environment_object_reference);

	if (object_ref->bsps.count > 0)
	{
		environment_object_bsp_reference *bsp_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->bsps, object_ref->bsps.count - 1, environment_object_bsp_reference);

		if (bsp_ref->bsp2d_refs.count > 0)
		{
			bsp2d_ref *ref = TAG_BLOCK_GET_ELEMENT(&bsp_ref->bsp2d_refs, bsp_ref->bsp2d_refs.count - 1, bsp2d_ref);

			match_assert(THIS_FILE, 276, bsp2d_ref_leaf(ref->index));
			sector_index = ref->index;
		}
	}

	return sector_index;
}

/* Tests the sphere against the bounding box of the sector. */
bool quick_sphere_sector_intersection(real_point3d *center, real radius, long sector_index)
{
	sector_link_iterator iterator;
	real x0;
	real x1;
	real y0;
	real y1;
	real z0;
	real z1;

	sector_link_iterator_new(&iterator, sector_index, NONE);
	x0 = REAL_MAX;
	x1 = -REAL_MAX;
	y0 = REAL_MAX;
	y1 = -REAL_MAX;
	z0 = REAL_MAX;
	z1 = -REAL_MAX;

	while (sector_link_iterator_next(&iterator))
	{
		sector_vertex *vertex = vertex_constructor_get(iterator.vertex_index);

		x0 = MIN(x0, vertex->point.x);
		x1 = MAX(x1, vertex->point.x);
		y0 = MIN(y0, vertex->point.y);
		y1 = MAX(y1, vertex->point.y);
		z0 = MIN(z0, vertex->point.z);
		z1 = MAX(z1, vertex->point.z);
	}

	if (center->x + radius + 0.1f < x0 || center->x - radius - 0.1f > x1 ||
		center->y + radius + 0.1f < y0 || center->y - radius - 0.1f > y1 ||
		center->z + radius + 0.1f < z0 || center->z - radius - 0.1f > z1)
	{
		return false;
	}

	return true;
}

/* Cuts the sectors of the structure where the sectors of environment objects go through them. */
bool generate_intersection_links(scenario *scenario, short structure_bsp_index)
{
	char buffer[72];
	pathfinding_data *pf_data;
	short object_ref_index;

	progress_new(csprintf(buffer, "Bsp %i: Stitching in pathfindable environment objects", structure_bsp_index));

	pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, structure_bsp_index, pathfinding_data);
	for (object_ref_index = 0; object_ref_index < pf_data->object_refs.count; object_ref_index++)
	{
		long first_sector;
		long last_sector;

		progress_update(object_ref_index, pf_data->object_refs.count);

		first_sector = first_sector_index(pf_data, object_ref_index);
		last_sector = last_sector_index(pf_data, object_ref_index);

		if (first_sector != NONE && last_sector != NONE)
		{
			long sector_count = global_num_sectors;
			long sector_index;
			real_vector3d normal2;
			real_vector3d normal1;

			match_assert(THIS_FILE, 368, g_sector_array.count == global_num_sectors);

			for (sector_index = 0; sector_index < sector_count; sector_index++)
			{
				sector_constructor *sector2 = sector_constructor_get(sector_index);

				if (sector_index < first_sector || TEST_FLAG(sector2->flags, _sector_source_environment))
				{
					real_point3d center;
					real radius;

					if (environment_object_get_bounding_sphere(scenario, pf_data, object_ref_index, &center, &radius))
					{
						if (quick_sphere_sector_intersection(&center, radius, sector_index) && calculate_sector_normal(sector_index, &normal2))
						{
							long first_new_sector_index = global_num_sectors;
							long object_sector_index;

							for (object_sector_index = first_sector; object_sector_index <= last_sector; object_sector_index++)
							{
								sector_constructor *sector1 = sector_constructor_get(object_sector_index);

								match_assert(THIS_FILE, 425, !TEST_FLAG(sector1->flags, _sector_source_environment));

								if (calculate_sector_normal(object_sector_index, &normal1))
								{
									long new_sector_count = global_num_sectors;
									long new_sector_index;

									match_assert(THIS_FILE, 436, g_sector_array.count == global_num_sectors);

									/* the sector itself, then the sectors that were cut from it */
									for (new_sector_index = sector_index; new_sector_index < new_sector_count; new_sector_index++)
									{
										sectors_generate_intersection(pf_data, object_ref_index, object_sector_index, &normal1, new_sector_index, &normal2);

										if (stop_generating_intersections)
										{
											goto done;
										}

										if (new_sector_index == sector_index)
										{
											new_sector_index = first_new_sector_index - 1;
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

done:
	progress_done();

	return true;
}

bool sectors_generate_intersection(pathfinding_data *pf_data, short object_ref_index, long sector1_index, real_vector3d *normal1, long sector2_index, real_vector3d *normal2)
{
	real_point3d intersection_point1;
	real_point3d intersection_point2;
	bool sector1_edge1 = false;
	bool sector1_edge2 = false;
	bool sector2_edge1 = false;
	bool sector2_edge2 = false;
	long incident_link_sector1_index;
	long incident_link_sector2_index;
	short incident_link_count_sector1;
	short incident_link_count_sector2;
	real_vector3d left_vector;
	bool result;

	result = intersect_sectors(
		sector1_index,
		sector2_index,
		normal1,
		normal2,
		&intersection_point1,
		&intersection_point2,
		&sector1_edge1,
		&sector1_edge2,
		&sector2_edge1,
		&sector2_edge2,
		&incident_link_sector1_index,
		&incident_link_count_sector1,
		&incident_link_sector2_index,
		&incident_link_count_sector2);

	if (!result)
	{
		return result;
	}

	if (incident_link_sector2_index == NONE)
	{
		sector_constructor *sector2 = sector_constructor_get(sector2_index);
		real_vector3d vector;

		if (TEST_FLAG(sector2->flags, _sector_source_environment))
		{
			real_plane3d cutting_plane;
			long new_link_index2;

			vector_from_points3d(&intersection_point1, &intersection_point2, &vector);
			cross_product3d(normal2, &vector, &left_vector);
			normalize3d(&left_vector);
			if (dot_product3d(&left_vector, normal1) < 0.0f)
			{
				scale_vector3d(&left_vector, -1.0f, &left_vector);
			}

			cutting_plane.n = left_vector;
			cutting_plane.d = dot_product3d(&left_vector, (real_vector3d *)&intersection_point1);

			if (split_sector2(sector2_index, normal2, &cutting_plane, &new_link_index2, sector2_edge1, sector2_edge2, &intersection_point1, &intersection_point2))
			{
				break_intersection_links(pf_data, sector2_index, normal2, new_link_index2, 1, &intersection_point1, &intersection_point2, sector2_edge1, sector2_edge2, sector1_index, incident_link_sector1_index != NONE);
			}
		}
		else
		{
			/* a link that hangs in the air: it belongs to both sectors, but no other link leads to it */
			long vertex1_index = create_vertex();
			long vertex2_index = create_vertex();
			sector_vertex *vertex1 = vertex_constructor_get(vertex1_index);
			sector_vertex *vertex2 = vertex_constructor_get(vertex2_index);
			long new_link_index2;
			link_constructor *link;
			real cross_size;
			real direction;
			bool reversed;
			long hint_index;

			vertex1->point = intersection_point1;
			vertex2->point = intersection_point2;

			new_link_index2 = create_link(vertex1_index);
			link = link_constructor_get(new_link_index2);
			link->index = vertex1_index;
			link->index2 = vertex2_index;
			link->links[0] = NONE;
			link->links[1] = NONE;
			SET_FLAG(link->flags, _sector_link_environment_edge, false);
			SET_FLAG(link->flags, _sector_link_intersection_edge, true);
			SET_FLAG(link->flags, _sector_link_both_sectors_walkable, true);
			SET_FLAG(link->flags, _sector_link_magic_hanging_link, true);

			vector_from_points3d(&intersection_point1, &intersection_point2, &vector);
			normalize3d(&vector);
			cross_product3d(normal1, &vector, &left_vector);
			cross_size = normalize3d(&left_vector);
			match_assert(THIS_FILE, 612, cross_size > 1.0e-4);

			direction = dot_product3d(&left_vector, normal2);
			if (fabs(direction) < 0.0001)
			{
				real_point3d centroid1;
				real_point3d centroid2;

				sector_centroid(sector1_index, &centroid1);
				sector_centroid(sector2_index, &centroid2);
				reversed = dot_product3d(&left_vector, (real_vector3d *)&centroid2) > dot_product3d(&left_vector, (real_vector3d *)&centroid1);
			}
			else
			{
				reversed = direction < 0.0f;
			}

			link = link_constructor_get(new_link_index2);
			if (!reversed)
			{
				link->sectors[0] = sector1_index;
				link->sectors[1] = sector2_index;
			}
			else
			{
				link->sectors[0] = sector2_index;
				link->sectors[1] = sector1_index;
			}

			hint_index = create_hint();
			if (hint_index != NONE)
			{
				pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);

				hint->unknown4 = NONE;
				hint->type = _hint_type_intersection;
				hint->intersection.link_index = link->sectors[1];
				hint->intersection.link_vector = vector;
				hint->next_hint = NONE;
				link->hint_index = (short)hint_index;
			}
		}
	}
	else
	{
		long next_link_index;
		short link_count;

		match_assert(THIS_FILE, 669, incident_link_count_sector2 > 0);

		next_link_index = incident_link_sector2_index;
		for (link_count = 0; link_count < incident_link_count_sector2; link_count++)
		{
			long this_link_index = next_link_index;
			link_constructor *link = link_constructor_get(this_link_index);
			bool link_reversed = link->sectors[1] == sector2_index;
			real_vector3d vector;
			real direction;
			bool reversed;

			next_link_index = link->links[link_reversed];
			match_assert(THIS_FILE, 689, (link_count==0) || (this_link_index != incident_link_sector2_index));

			vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &vector);
			cross_product3d(normal2, &vector, &left_vector);
			normalize3d(&left_vector);

			direction = dot_product3d(&left_vector, normal1);
			if (fabs(direction) < 0.0001)
			{
				real_point3d centroid1;
				real_point3d centroid2;

				sector_centroid(link->sectors[0], &centroid1);
				sector_centroid(link->sectors[1], &centroid2);
				reversed = dot_product3d(&left_vector, (real_vector3d *)&centroid2) > dot_product3d(&left_vector, (real_vector3d *)&centroid1);
				SET_FLAG(link->flags, _sector_link_both_sectors_walkable, true);
			}
			else
			{
				reversed = direction < 0.0f;
			}

			if (reversed)
			{
				long temp;

				temp = link->index;
				link->index = link->index2;
				link->index2 = temp;
				temp = link->sectors[0];
				link->sectors[0] = link->sectors[1];
				link->sectors[1] = temp;
				temp = link->links[0];
				link->links[0] = link->links[1];
				link->links[1] = temp;
			}
		}

		break_intersection_links(pf_data, sector2_index, normal2, incident_link_sector2_index, incident_link_count_sector2, &intersection_point1, &intersection_point2, sector2_edge1, sector2_edge2, sector1_index, incident_link_sector1_index != NONE);
	}

	return false;
}

/* Marks the links of a sector between two points as intersections with another sector, and breaks the first and the last where
   the points are inside of them. */
bool break_intersection_links(pathfinding_data *pf_data, long sector_index, real_vector3d *normal, long first_link_index, short link_count, real_point3d *intersection_point1, real_point3d *intersection_point2, bool point1_bounded, bool point2_bounded, long other_sector_index, bool other_sector_incident)
{
	link_constructor *first_link = link_constructor_get(first_link_index);
	long first_broken_link_index = NONE;
	long last_broken_link_index = NONE;
	sector_link_iterator iterator;
	real_vector3d link_direction;
	short link_number;

	if (first_link->sectors[1] != sector_index)
	{
		vector_from_points3d(&vertex_constructor_get(first_link->index)->point, &vertex_constructor_get(first_link->index2)->point, &link_direction);
	}
	else
	{
		vector_from_points3d(&vertex_constructor_get(first_link->index2)->point, &vertex_constructor_get(first_link->index)->point, &link_direction);
	}

	if (dot_product3d(&link_direction, (real_vector3d *)intersection_point1) > dot_product3d(&link_direction, (real_vector3d *)intersection_point2))
	{
		real_point3d *temp_point;
		bool temp_bounded;

		temp_point = intersection_point1;
		intersection_point1 = intersection_point2;
		intersection_point2 = temp_point;

		temp_bounded = point1_bounded;
		point1_bounded = point2_bounded;
		point2_bounded = temp_bounded;
	}

	sector_link_iterator_new(&iterator, sector_index, first_link_index);
	for (link_number = 0; link_number < link_count; link_number++)
	{
		link_constructor *link = sector_link_iterator_next(&iterator);
		long link_index;
		bool reversed;
		real_point3d *start;
		real length;
		real origin;
		real t1;
		real t2;
		long hint_index;

		if (!link)
		{
			break;
		}

		link_index = iterator.link_index;
		reversed = link->sectors[1] == sector_index;

		if (!reversed)
		{
			vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
		}
		else
		{
			vector_from_points3d(&vertex_constructor_get(link->index2)->point, &vertex_constructor_get(link->index)->point, &link_direction);
		}

		length = normalize3d(&link_direction);
		start = !reversed ? &vertex_constructor_get(link->index)->point : &vertex_constructor_get(link->index2)->point;
		origin = dot_product3d(&link_direction, (real_vector3d *)start);
		t1 = dot_product3d(&link_direction, (real_vector3d *)intersection_point1) - origin;
		t2 = dot_product3d(&link_direction, (real_vector3d *)intersection_point2) - origin;

		if (first_broken_link_index == NONE)
		{
			if (point1_bounded || fabs(t1) < VERTEX_WELD_DISTANCE)
			{
				first_broken_link_index = link_index;
			}
			else if (fabs(t1 - length) < VERTEX_WELD_DISTANCE)
			{
				continue;
			}
			else if (t1 < length && t1 > -VERTEX_WELD_DISTANCE)
			{
				if (!test_collinearity(&vertex_constructor_get(link->index)->point, intersection_point1, &vertex_constructor_get(link->index2)->point))
				{
					test_collinearity(&vertex_constructor_get(link->index)->point, intersection_point1, &vertex_constructor_get(link->index2)->point);
				}
				else
				{
					break_link(link_index, intersection_point1);
					if (!reversed)
					{
						link_index = get_ccw_link(link_index, sector_index);
					}
					first_broken_link_index = link_index;
				}
			}
			else
			{
				continue;
			}
		}

		link = link_constructor_get(link_index);

		if (!point2_bounded)
		{
			if (fabs(length - t2) < VERTEX_WELD_DISTANCE)
			{
				last_broken_link_index = link_index;
			}
			else if (t2 < length && t2 > -VERTEX_WELD_DISTANCE)
			{
				if (!test_collinearity(&vertex_constructor_get(link->index)->point, intersection_point2, &vertex_constructor_get(link->index2)->point))
				{
					test_collinearity(&vertex_constructor_get(link->index)->point, intersection_point2, &vertex_constructor_get(link->index2)->point);
				}
				else
				{
					break_link(link_index, intersection_point2);
					if (reversed)
					{
						link_index = cw_link(link_index, sector_index);
					}
					last_broken_link_index = link_index;
				}
			}
		}

		link = link_constructor_get(link_index);
		SET_FLAG(link->flags, _sector_link_intersection_edge, true);

		if (other_sector_incident)
		{
			real_point3d centroid;
			real_plane3d sector_plane;

			sector_centroid(other_sector_index, &centroid);
			plane3d_from_point_and_normal(&sector_plane, intersection_point1, normal);
			SET_FLAG(link->flags, _sector_link_both_sectors_walkable, plane3d_distance_to_point(&sector_plane, &centroid) < 0.0f);
		}
		else
		{
			SET_FLAG(link->flags, _sector_link_both_sectors_walkable, false);
		}

		hint_index = create_hint();
		if (hint_index != NONE)
		{
			pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);

			hint->type = _hint_type_intersection;
			hint->unknown4 = NONE;
			hint->intersection.link_index = other_sector_index;
			hint->intersection.link_vector = link_direction;
			hint->next_hint = link->hint_index;
			link->hint_index = (short)hint_index;
		}

		if (last_broken_link_index != NONE)
		{
			break;
		}
	}

	return true;
}

/* Sectors of the structure behind intersections with environment objects are inside of the objects. */
void mark_interior_sectors(void)
{
	long link_index;

	for (link_index = 0; link_index < global_num_links; link_index++)
	{
		link_constructor *link = link_constructor_get(link_index);

		if (TEST_FLAG(link->flags, _sector_link_intersection_edge) && !TEST_FLAG(link->flags, _sector_link_both_sectors_walkable) && link->sectors[1] != NONE)
		{
			sector_constructor *sector = sector_constructor_get(link->sectors[1]);

			if (TEST_FLAG(sector->flags, _sector_source_environment))
			{
				SET_FLAG(sector->flags, _sector_walkable, false);
			}
		}
	}
}

/* Splits each hint of an intersection into two, one for each of the sectors that meet there, and finds the links beside it. */
void generate_pathfinding_hints(pathfinding_data *pf_data)
{
	long link_count = global_num_links;
	long link_index;

	for (link_index = 0; link_index < link_count; link_index++)
	{
		link_constructor *link = link_constructor_get(link_index);
		short next_hint_index = link->hint_index;

		while (next_hint_index != NONE)
		{
			pathfinding_hint_data *hint0 = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, next_hint_index, pathfinding_hint_data);
			short hint_index = next_hint_index;

			next_hint_index = hint0->next_hint;

			if (TEST_FLAG(link->flags, _sector_link_intersection_edge))
			{
				match_assert(THIS_FILE, 1103, _hint_type_intersection == hint0->type);

				long sector_index0 = link->sectors[0];
				long sector_index1 = hint0->intersection.link_index;
				sector_constructor *sector0 = sector_constructor_get(sector_index0);
				sector_constructor *sector1 = sector_constructor_get(sector_index1);
				long new_hint_index = create_hint();

				if (new_hint_index != NONE)
				{
					pathfinding_hint_data *hint1 = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, new_hint_index, pathfinding_hint_data);
					long new_link_index;
					link_constructor *new_link;

					if (!TEST_FLAG(link->flags, _sector_link_magic_hanging_link))
					{
						new_link_index = create_link(link->index);
					}
					else
					{
						new_link_index = link_index;
					}

					new_link = link_constructor_get(new_link_index);
					*new_link = *link;
					match_assert(THIS_FILE, 1132, new_link->sectors[0] == sector_index0);
					new_link->sectors[1] = sector_index1;
					SET_FLAG(new_link->flags, _sector_link_environment_edge, false);
					new_link->hint_index = NONE;
					new_link->links[0] = link_index;
					new_link->links[1] = NONE;

					hint0->intersection.link_index = new_link_index;
					*hint1 = *hint0;
					if (!TEST_FLAG(link->flags, _sector_link_magic_hanging_link))
					{
						hint1->intersection.environment_link_index = link_index;
					}
					else
					{
						hint1->intersection.environment_link_index = NONE;
					}

					hint0->next_hint = sector0->hint_index;
					sector0->hint_index = hint_index;
					hint1->next_hint = sector1->hint_index;
					sector1->hint_index = (short)new_hint_index;

					if (!TEST_FLAG(link->flags, _sector_link_magic_hanging_link))
					{
						real_vector3d normal;
						real_vector3d temp;
						real_vector3d internal_vector;
						real_plane3d special_plane;
						sector_link_iterator iterator;
						link_constructor *sector_link;

						calculate_sector_normal(sector_index1, &normal);

						long vertex_index1 = new_link->index2;
						long vertex_index0 = new_link->index;
						real distance1 = 0.01f;
						real distance0 = 0.01f;

						vector_from_points3d(&vertex_constructor_get(vertex_index1)->point, &vertex_constructor_get(vertex_index0)->point, &temp);
						cross_product3d(&normal, &temp, &internal_vector);
						plane3d_from_point_and_normal(&special_plane, &vertex_constructor_get(vertex_index1)->point, &internal_vector);

						hint1->intersection.adjacent_object_links[0] = NONE;
						hint1->intersection.adjacent_object_links[1] = NONE;

						sector_link_iterator_new(&iterator, sector_index1, NONE);
						while ((sector_link = sector_link_iterator_next(&iterator)) != NULL)
						{
							real_point3d *start;
							real_point3d *end;

							if (iterator.reversed)
							{
								start = &vertex_constructor_get(sector_link->index2)->point;
								end = &vertex_constructor_get(sector_link->index)->point;
							}
							else
							{
								start = &vertex_constructor_get(sector_link->index)->point;
								end = &vertex_constructor_get(sector_link->index2)->point;
							}

							if (plane3d_distance_to_point(&special_plane, end) * plane3d_distance_to_point(&special_plane, start) < 0.0f)
							{
								real_plane3d link_plane;
								real distance;

								vector_from_points3d(start, end, &temp);
								cross_product3d(&normal, &temp, &internal_vector);
								normalize3d(&internal_vector);
								link_plane.n = internal_vector;
								link_plane.d = dot_product3d(&link_plane.n, (real_vector3d *)start);

								distance = fabs(plane3d_distance_to_point(&link_plane, &vertex_constructor_get(vertex_index1)->point));
								if (distance < distance1)
								{
									distance1 = distance;
									hint1->intersection.adjacent_object_links[1] = iterator.link_index;
								}

								distance = fabs(plane3d_distance_to_point(&link_plane, &vertex_constructor_get(vertex_index0)->point));
								if (distance < distance0)
								{
									distance0 = distance;
									hint1->intersection.adjacent_object_links[0] = iterator.link_index;
								}
							}
						}
					}
					else
					{
						hint1->intersection.adjacent_object_links[0] = NONE;
						hint1->intersection.adjacent_object_links[1] = NONE;
					}
				}
			}
		}
	}
}

/* Gives the references of the environment objects and the hints the final indices of the sectors. */
void environment_objects_fix_sector_indices(pathfinding_data *pf_data, long *sector_indices)
{
	short object_ref_index;
	long hint_index;

	for (object_ref_index = 0; object_ref_index < pf_data->object_refs.count; object_ref_index++)
	{
		environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_index, environment_object_reference);
		short bsp_index;

		for (bsp_index = 0; bsp_index < object_ref->bsps.count; bsp_index++)
		{
			environment_object_bsp_reference *bsp_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->bsps, bsp_index, environment_object_bsp_reference);
			short surface_index;

			for (surface_index = 0; surface_index < bsp_ref->bsp2d_refs.count; surface_index++)
			{
				bsp2d_ref *ref = TAG_BLOCK_GET_ELEMENT(&bsp_ref->bsp2d_refs, surface_index, bsp2d_ref);

				ref->index = sector_indices[ref->index];
			}
		}
	}

	for (hint_index = 0; hint_index < global_num_hints; hint_index++)
	{
		pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);

		if (hint->type == _hint_type_intersection)
		{
			hint->intersection.link_index = sector_indices[hint->intersection.link_index];
		}
	}
}

/* The normal of the largest triangle that a long link forms with the other vertices. */
static bool calculate_sector_normal(long sector_index, real_vector3d *normal)
{
	sector_link_iterator iterator;
	link_constructor *link;
	long longest_link_index = NONE;
	real longest_length = 0.0f;

	sector_link_iterator_new(&iterator, sector_index, NONE);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		real_vector3d vector;
		real length;

		vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &vector);
		length = magnitude3d(&vector);
		if (length > 0.5f)
		{
			longest_length = length;
			longest_link_index = iterator.link_index;
			break;
		}

		if (length > longest_length)
		{
			longest_length = length;
			longest_link_index = iterator.link_index;
		}
	}

	if (longest_link_index != NONE && !(longest_length < VERTEX_WELD_DISTANCE))
	{
		link_constructor *longest_link;
		real_point3d *origin;
		real_point3d *end;
		real_vector3d link_vector;
		real largest_size = 0.0f;
		long best_vertex_index = NONE;

		longest_link = link_constructor_get(longest_link_index);
		if (longest_link->sectors[1] == sector_index)
		{
			origin = &vertex_constructor_get(longest_link->index2)->point;
			end = &vertex_constructor_get(longest_link->index)->point;
		}
		else
		{
			origin = &vertex_constructor_get(longest_link->index)->point;
			end = &vertex_constructor_get(longest_link->index2)->point;
		}

		vector_from_points3d(origin, end, &link_vector);
		normalize3d(&link_vector);

		sector_link_iterator_new(&iterator, sector_index, longest_link_index);
		while ((link = sector_link_iterator_next(&iterator)) != NULL)
		{
			if (link != longest_link)
			{
				long vertex_index = iterator.vertex_index;

				if (longest_link->index != vertex_index && longest_link->index2 != vertex_index)
				{
					real_vector3d vector;

					vector_from_points3d(origin, &vertex_constructor_get(vertex_index)->point, &vector);
					if (normalize3d(&vector) >= VERTEX_WELD_DISTANCE)
					{
						real_vector3d cross;
						real size;

						cross_product3d(&link_vector, &vector, &cross);
						size = normalize3d(&cross);
						if (size > largest_size)
						{
							largest_size = size;
							*normal = cross;
							best_vertex_index = vertex_index;
						}
					}
				}
			}
		}

		if (best_vertex_index != NONE && largest_size > 0.01)
		{
			return true;
		}
	}

	return false;
}

static long scenario_num_environment_objects(scenario *scenario, short structure_bsp_index)
{
	return scenario->scenery.count;
}

static void set_environment_object_pathfinding_ref_index(long scenery_index, short pathfinding_object_index)
{
	TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->scenery, scenery_index, s_scenario_scenery)->scenery.pathfinding_object_index = pathfinding_object_index;
}

static bool environment_object_bsp_iterator_new(scenario *scenario, short scenery_index, collision_model_bsp_iterator *iterator)
{
	s_scenario_scenery *scenery = TAG_BLOCK_GET_ELEMENT(&scenario->scenery, scenery_index, s_scenario_scenery);
	short palette_entry_index = scenery->header.palette_entry_index;
	scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->scenery_palette, palette_entry_index, scenario_object_palette_entry);
	scenery_definition *scenery_definition = scenery_definition_get(palette_entry->reference.index);
	bool success = false;

	if (scenery_definition->object.model.index != NONE)
	{
		s_model_definition *model = model_definition_get(scenery_definition->object.model.index);

		if (model->collision_model.index != NONE)
		{
			collision_model_definition *collision_model = collision_model_definition_get(model->collision_model.index);

			collision_model_bsp_iterator_new(iterator, model, collision_model, NULL);
			success = true;
		}
	}

	return success;
}

static bool environment_object_get_bounding_sphere(scenario *scenario, pathfinding_data *pf_data, short object_ref_index, real_point3d *center, real *radius)
{
	bool success = false;
	environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_index, environment_object_reference);
	s_scenario_scenery *scenery = TAG_BLOCK_GET_ELEMENT(&scenario->scenery, object_ref->scenery_index, s_scenario_scenery);

	if (scenery->scenery.object_index != NONE && object_try_and_get(scenery->scenery.object_index))
	{
		success = true;

		if (center && radius)
		{
			object_get_bounding_sphere(scenery->scenery.object_index, center, radius);
		}
	}

	return success;
}

/* From the space of a node of an environment object to the world; the point stays as it was when the object does not exist. */
static void environment_object_transform_vertex(scenario *scenario, short scenery_index, short node_index, real_point3d *point, real_point3d *result)
{
	long object_index = TAG_BLOCK_GET_ELEMENT(&scenario->scenery, scenery_index, s_scenario_scenery)->scenery.object_index;

	if (object_index != NONE)
	{
		real_matrix4x3 *node_matrices = object_get_node_matrices(object_index);

		matrix4x3_transform_points(&node_matrices[node_index], 1, point, result);
	}
}

static void environment_objects_fix_runtime_references(pathfinding_data *pf_data, short structure_bsp_index)
{
	scenario *scenario = global_scenario_get();
	long scenery_index;

	for (scenery_index = 0; scenery_index < scenario->scenery.count; scenery_index++)
	{
		s_scenario_scenery *scenery = TAG_BLOCK_GET_ELEMENT(&scenario->scenery, scenery_index, s_scenario_scenery);

		if (scenery->scenery.object_index != NONE)
		{
			scenery_datum *object = (scenery_datum *)object_try_and_get(scenery->scenery.object_index);

			if (object)
			{
				match_assert(THIS_FILE, 1591, object->object.type == _object_type_scenery);
				object->scenery.pathfinding_object_index = scenery->scenery.pathfinding_object_index;
			}
		}
	}
}

static bool test_environment_object(scenario *scenario, long scenery_index, long structure_bsp_index, collision_model_bsp_iterator *iterator)
{
	bool valid = false;
	s_scenario_scenery *scenery = TAG_BLOCK_GET_ELEMENT(&scenario->scenery, scenery_index, s_scenario_scenery);

	if (scenery->scenery.object_index != NONE)
	{
		if (object_try_and_get(scenery->scenery.object_index))
		{
			if (scenery_pathfindable(scenario, scenery) && environment_object_bsp_iterator_new(scenario, (short)scenery_index, iterator))
			{
				valid = true;
			}
		}
		else
		{
			scenery->scenery.object_index = NONE;
		}
	}

	return valid;
}

void test_link(pathfinding_data *pf_data, long link_index)
{
	link_constructor *link = link_constructor_get(link_index);
	sector_vertex *vertex0 = vertex_constructor_get(link->index);
	sector_vertex *vertex1 = vertex_constructor_get(link->index2);
}

bool test_collinearity(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2)
{
	real_vector3d v1;
	real_vector3d v2;
	real_vector3d cross;

	vector_from_points3d(point0, point1, &v1);
	vector_from_points3d(point1, point2, &v2);
	normalize3d(&v1);
	normalize3d(&v2);

	if (magnitude3d(cross_product3d(&v1, &v2, &cross)) < 0.05 && dot_product3d(&v1, &v2) > 0.0f)
	{
		return true;
	}

	return false;
}

/* Cuts a triangle from a sector: the first vertex of the link is connected with a new vertex inside of the sector. */
bool create_sector_cap(long sector_index, long link_index, real_point3d *point, long *new_vertex_index, long *new_link_index)
{
	sector_constructor *sector = sector_constructor_get(sector_index);
	long vertex_index = create_vertex();
	long cap_sector_index = create_sector(sector->index);
	long link1_index = create_link(0);
	long link2_index = create_link(0);
	link_constructor *link;
	bool reversed;
	long ccw_vertex_index;
	long cw_vertex_index;
	long previous_link_index;
	link_constructor *previous_link;
	long next_link_index;
	sector_vertex *vertex;
	sector_constructor *cap_sector;
	link_constructor *link1;
	link_constructor *link2;

	sector = sector_constructor_get(sector_index);
	link = link_constructor_get(link_index);
	reversed = link->sectors[1] == sector_index;
	ccw_vertex_index = get_ccw_vertex(link_index, sector);
	cw_vertex_index = get_cw_vertex(link_index, sector);
	previous_link_index = cw_link(link_index, sector_index);
	previous_link = link_constructor_get(previous_link_index);
	next_link_index = get_ccw_link(link_index, sector_index);
	vertex = vertex_constructor_get(vertex_index);
	cap_sector = sector_constructor_get(cap_sector_index);
	link1 = link_constructor_get(link1_index);
	link2 = link_constructor_get(link2_index);

	vertex->point = *point;

	link2->index = vertex_index;
	link2->index2 = ccw_vertex_index;
	link2->links[0] = next_link_index;
	link2->links[1] = link1_index;
	link2->sectors[1] = cap_sector_index;
	link2->sectors[0] = sector_index;
	link2->flags = 0;
	SET_FLAG(link2->flags, _sector_link_environment_edge, TEST_FLAG(sector->flags, _sector_source_environment));
	link->links[reversed] = link2_index;

	link1->index = cw_vertex_index;
	link1->index2 = vertex_index;
	link1->links[1] = link_index;
	link1->sectors[1] = cap_sector_index;
	link1->links[0] = link2_index;
	link1->sectors[0] = sector_index;
	link1->flags = 0;
	SET_FLAG(link1->flags, _sector_link_environment_edge, TEST_FLAG(sector->flags, _sector_source_environment));

	bool previous_reversed = previous_link->sectors[1] == sector_index;
	previous_link->links[previous_reversed] = link1_index;
	link->sectors[reversed] = cap_sector_index;

	cap_sector->flags = sector->flags;
	cap_sector->first_link_index = link_index;
	sector->first_link_index = link2_index;

	if (new_vertex_index)
	{
		*new_vertex_index = vertex_index;
	}
	if (new_link_index)
	{
		*new_link_index = link1_index;
	}

	return true;
}

/* Cuts a sector in two along a plane. Where a point does not lie on the border of the sector, a cap connects it with the border. */
bool split_sector2(long sector_index, real_vector3d const *normal, real_plane3d const *cutting_plane, long *new_link_index, bool point1_bounded, bool point2_bounded, real_point3d *intersection_point1, real_point3d *intersection_point2)
{
	bool temptemp;
	long start_vertex_index = NONE;
	long end_vertex_index = NONE;
	real min_extent = -REAL_MAX;
	real max_extent = REAL_MAX;
	real_point3d start_intersection;
	real_point3d end_intersection;
	sector_constructor *sector = sector_constructor_get(sector_index);
	real_point3d anchor = *intersection_point1;
	real_vector3d vector;
	long link1_index;
	long link2_index;
	sector_link_iterator iterator;
	link_constructor *link;

	vector_from_points3d(intersection_point1, intersection_point2, &vector);
	normalize3d(&vector);

	link1_index = NONE;
	link2_index = NONE;
	sector_link_iterator_new(&iterator, sector_index, NONE);
	while ((link = sector_link_iterator_next(&iterator)) != NULL)
	{
		real old_t_start = min_extent;
		real old_t_end = max_extent;
		short clip = clip_line_against_link(&anchor, &vector, sector, link, normal, &min_extent, &max_extent, &temptemp);

		if (clip == _clip_line_start || clip == _clip_line_touches_start)
		{
			if (min_extent > old_t_start || link1_index == NONE)
			{
				real_point3d intersection_point;
				real_vector3d link_direction;
				real length;
				real distance;

				point_from_line3d(&anchor, &vector, min_extent, &intersection_point);
				vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
				length = normalize3d(&link_direction);
				real start = dot_product3d(&link_direction, (real_vector3d *)&vertex_constructor_get(link->index)->point);
				distance = dot_product3d(&link_direction, (real_vector3d *)&intersection_point) - start;
				if (distance > -POINT_ON_LINK_EPSILON && distance < length + POINT_ON_LINK_EPSILON)
				{
					link1_index = iterator.link_index;
				}
			}
		}
		else if (clip == _clip_line_end || clip == _clip_line_touches_end)
		{
			if (max_extent < old_t_end || link2_index == NONE)
			{
				real_point3d intersection_point;
				real_vector3d link_direction;
				real length;
				real distance;

				point_from_line3d(&anchor, &vector, max_extent, &intersection_point);
				vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_direction);
				length = normalize3d(&link_direction);
				real start = dot_product3d(&link_direction, (real_vector3d *)&vertex_constructor_get(link->index)->point);
				distance = dot_product3d(&link_direction, (real_vector3d *)&intersection_point) - start;
				if (distance > -POINT_ON_LINK_EPSILON && distance < length + POINT_ON_LINK_EPSILON)
				{
					link2_index = iterator.link_index;
				}
			}
		}
	}

	if (link1_index != NONE && link2_index != NONE)
	{
		real_vector3d split_vector;
		real_vector3d left_vector;
		link_constructor *links[2];
		bool break_start;
		bool break_end;

		point_from_line3d(&anchor, &vector, min_extent, &start_intersection);
		point_from_line3d(&anchor, &vector, max_extent, &end_intersection);

		links[0] = link_constructor_get(link1_index);
		if (distance3d(&start_intersection, &vertex_constructor_get(links[0]->index)->point) < VERTEX_WELD_DISTANCE)
		{
			start_vertex_index = links[0]->index;
		}
		else if (distance3d(&start_intersection, &vertex_constructor_get(links[0]->index2)->point) < VERTEX_WELD_DISTANCE)
		{
			start_vertex_index = links[0]->index2;
		}

		links[1] = link_constructor_get(link2_index);
		if (distance3d(&end_intersection, &vertex_constructor_get(links[1]->index)->point) < VERTEX_WELD_DISTANCE)
		{
			end_vertex_index = links[1]->index;
		}
		else if (distance3d(&end_intersection, &vertex_constructor_get(links[1]->index2)->point) < VERTEX_WELD_DISTANCE)
		{
			end_vertex_index = links[1]->index2;
		}

		match_assert(THIS_FILE, 1906, fabs(plane3d_distance_to_point(cutting_plane, &start_intersection)) < POINT_ON_PLANE_EPSILON);
		match_assert(THIS_FILE, 1907, fabs(plane3d_distance_to_point(cutting_plane, &end_intersection)) < POINT_ON_PLANE_EPSILON);

		if (start_vertex_index != NONE && get_ccw_vertex(link1_index, sector) != start_vertex_index)
		{
			link1_index = cw_link(link1_index, sector_index);
		}
		if (end_vertex_index != NONE && get_ccw_vertex(link2_index, sector) != end_vertex_index)
		{
			link2_index = cw_link(link2_index, sector_index);
		}

		vector_from_points3d(&start_intersection, &end_intersection, &split_vector);
		normalize3d(&split_vector);

		/* the new sector is on the front of the cutting plane */
		cross_product3d(normal, &split_vector, &left_vector);
		real dot = dot_product3d(&left_vector, &cutting_plane->n);
		if (dot < 0.0f)
		{
			real_point3d temp_point;
			long temp_index;

			scale_vector3d(&split_vector, -1.0f, &split_vector);

			temp_point = start_intersection;
			start_intersection = end_intersection;
			end_intersection = temp_point;

			temp_index = link1_index;
			link1_index = link2_index;
			link2_index = temp_index;

			temp_index = start_vertex_index;
			start_vertex_index = end_vertex_index;
			end_vertex_index = temp_index;
		}

		if (dot_product3d(&split_vector, (real_vector3d *)intersection_point1) > dot_product3d(&split_vector, (real_vector3d *)intersection_point2))
		{
			real_point3d *temp_point;
			bool temp_bounded;

			temp_bounded = point1_bounded;
			point1_bounded = point2_bounded;
			point2_bounded = temp_bounded;

			temp_point = intersection_point1;
			intersection_point1 = intersection_point2;
			intersection_point2 = temp_point;
		}

		links[0] = link_constructor_get(link1_index);
		links[1] = link_constructor_get(link2_index);

		bool exists = link1_index == link2_index ||
			(start_vertex_index != NONE && end_vertex_index != NONE &&
			((links[0]->index == start_vertex_index && links[0]->index2 == end_vertex_index) ||
			(links[0]->index2 == start_vertex_index && links[0]->index == end_vertex_index) ||
			(links[1]->index == start_vertex_index && links[1]->index2 == end_vertex_index) ||
			(links[1]->index2 == start_vertex_index && links[1]->index == end_vertex_index)));
		if (exists)
		{
			if (ai_debug.pathfinding_generation_verbose)
			{
				error(_error_silent, "### ERROR: Tried to split a sector along an already existing link");
			}

			return false;
		}

		break_start = false;
		break_end = false;

		if (!point1_bounded)
		{
			real_vector3d vtemp;
			real_vector3d internal_vector;

			if (links[0]->sectors[1] == sector_index)
			{
				vector_from_points3d(&vertex_constructor_get(links[0]->index2)->point, &vertex_constructor_get(links[0]->index)->point, &vtemp);
			}
			else
			{
				vector_from_points3d(&vertex_constructor_get(links[0]->index)->point, &vertex_constructor_get(links[0]->index2)->point, &vtemp);
			}

			cross_product3d(normal, &vtemp, &internal_vector);
			if (magnitude3d(&internal_vector) > 0.001)
			{
				real_plane3d internal_plane;

				plane3d_from_point_and_normal(&internal_plane, &vertex_constructor_get(links[0]->index)->point, &internal_vector);
				match_assert(THIS_FILE, 2012, plane3d_distance_to_point(&internal_plane, intersection_point1) > 0.0f);
				match_assert(THIS_FILE, 2013, plane3d_distance_to_point(&internal_plane, intersection_point2) > 0.0f);
			}
		}
		else if (distance3d(&start_intersection, intersection_point1) > MAXIMUM_INTERSECTION_ERROR)
		{
			return false;
		}

		if (start_vertex_index == NONE)
		{
			if (point1_bounded)
			{
				if (!test_collinearity(&vertex_constructor_get(links[0]->index)->point, &start_intersection, &vertex_constructor_get(links[0]->index2)->point))
				{
					test_collinearity(&vertex_constructor_get(links[0]->index)->point, &start_intersection, &vertex_constructor_get(links[0]->index2)->point);

					return false;
				}

				start_vertex_index = break_link(link1_index, &start_intersection);
				if (get_ccw_vertex(link1_index, sector) != start_vertex_index)
				{
					match_assert(THIS_FILE, 2054, get_cw_vertex(link1_index, sector) == start_vertex_index);
					link1_index = cw_link(link1_index, sector_index);
				}
			}
			else
			{
				create_sector_cap(sector_index, link1_index, intersection_point1, &start_vertex_index, &link1_index);
			}
		}
		else if (!point1_bounded)
		{
			break_start = true;
		}

		links[0] = link_constructor_get(link1_index);
		links[1] = link_constructor_get(link2_index);
		sector = sector_constructor_get(sector_index);
		match_assert(THIS_FILE, 2081, start_vertex_index != NONE);
		match_assert(THIS_FILE, 2082, get_ccw_vertex(link1_index, sector) == start_vertex_index);

		if (!point2_bounded)
		{
			real_vector3d vtemp;
			real_vector3d internal_vector;

			if (links[1]->sectors[1] == sector_index)
			{
				vector_from_points3d(&vertex_constructor_get(links[1]->index2)->point, &vertex_constructor_get(links[1]->index)->point, &vtemp);
			}
			else
			{
				vector_from_points3d(&vertex_constructor_get(links[1]->index)->point, &vertex_constructor_get(links[1]->index2)->point, &vtemp);
			}

			cross_product3d(normal, &vtemp, &internal_vector);
			if (magnitude3d(&internal_vector) > 0.001)
			{
				real_plane3d internal_plane;

				plane3d_from_point_and_normal(&internal_plane, &vertex_constructor_get(links[1]->index)->point, &internal_vector);
				match_assert(THIS_FILE, 2099, plane3d_distance_to_point(&internal_plane, intersection_point1) > 0.0f);
				match_assert(THIS_FILE, 2100, plane3d_distance_to_point(&internal_plane, intersection_point2) > 0.0f);
			}
		}
		else if (distance3d(&end_intersection, intersection_point2) > MAXIMUM_INTERSECTION_ERROR)
		{
			return false;
		}

		if (end_vertex_index == NONE)
		{
			if (point2_bounded)
			{
				if (!test_collinearity(&vertex_constructor_get(links[1]->index)->point, &end_intersection, &vertex_constructor_get(links[1]->index2)->point))
				{
					test_collinearity(&vertex_constructor_get(links[1]->index)->point, &end_intersection, &vertex_constructor_get(links[1]->index2)->point);

					return false;
				}

				end_vertex_index = break_link(link2_index, &end_intersection);
				if (get_ccw_vertex(link2_index, sector) != end_vertex_index)
				{
					match_assert(THIS_FILE, 2139, get_cw_vertex(link2_index, sector) == end_vertex_index);
					link2_index = cw_link(link2_index, sector_index);
				}
			}
			else
			{
				create_sector_cap(sector_index, link2_index, intersection_point2, &end_vertex_index, &link2_index);
			}
		}
		else if (!point2_bounded)
		{
			break_end = true;
		}

		links[0] = link_constructor_get(link1_index);
		links[1] = link_constructor_get(link2_index);
		sector = sector_constructor_get(sector_index);
		match_assert(THIS_FILE, 2164, end_vertex_index != NONE);
		match_assert(THIS_FILE, 2165, get_ccw_vertex(link2_index, sector) == end_vertex_index);

		long split_link_index = create_link(0);
		long new_sector_index = create_sector(sector->index);
		link_constructor *split_link;
		sector_constructor *new_sector;
		long post_link1_index;
		long post_link2_index;
		long cur_link_index;

		links[0] = link_constructor_get(link1_index);
		links[1] = link_constructor_get(link2_index);
		sector = sector_constructor_get(sector_index);
		split_link = link_constructor_get(split_link_index);
		split_link->flags = 0;
		SET_FLAG(split_link->flags, _sector_link_environment_edge, TEST_FLAG(sector->flags, _sector_source_environment));

		new_sector = sector_constructor_get(new_sector_index);
		new_sector->flags = sector->flags;
		new_sector->first_link_index = split_link_index;
		new_sector->index = sector->index;

		split_link->sectors[0] = sector_index;
		split_link->sectors[1] = new_sector_index;
		split_link->index = start_vertex_index;
		split_link->index2 = end_vertex_index;

		post_link1_index = get_ccw_link(link1_index, sector_index);
		post_link2_index = get_ccw_link(link2_index, sector_index);
		match_assert(THIS_FILE, 2202, get_cw_vertex(post_link1_index, sector) == start_vertex_index);
		match_assert(THIS_FILE, 2203, get_cw_vertex(post_link2_index, sector) == end_vertex_index);

		set_ccw_link(link1_index, sector, split_link_index);
		split_link->links[1] = post_link1_index;
		split_link->links[0] = post_link2_index;
		set_ccw_link(link2_index, sector, split_link_index);
		sector->first_link_index = post_link2_index;

		cur_link_index = post_link1_index;
		do
		{
			link_constructor *cur_link = link_constructor_get(cur_link_index);
			bool rev = cur_link->sectors[1] == sector_index;

			match_assert(THIS_FILE, 2223, cur_link->sectors[rev]== sector_index);
			cur_link->sectors[rev] = new_sector_index;
			cur_link_index = cur_link->links[rev];
		}
		while (cur_link_index != split_link_index);

		if (break_start)
		{
			break_link(split_link_index, intersection_point1);
			split_link_index = get_ccw_link(split_link_index, sector_index);
		}
		if (break_end)
		{
			break_link(split_link_index, intersection_point2);
		}

		links[0] = link_constructor_get(link1_index);
		links[1] = link_constructor_get(link2_index);
		split_link = link_constructor_get(split_link_index);

		if (new_link_index)
		{
			*new_link_index = split_link_index;
		}

		test_link(global_pathfinding_data, split_link_index);

		return true;
	}
	else if (ai_debug.pathfinding_generation_verbose)
	{
		error(_error_silent, "### WARNING: Was unable to find clip bounds for sector splitting");
	}

	return false;
}

#endif

bool console_intersect_sectors(long sector_index0, long sector_index1)
{
	bool result = false;

	return result;
}
