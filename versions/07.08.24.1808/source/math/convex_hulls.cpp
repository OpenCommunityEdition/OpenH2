/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "math/convex_hulls.h"

/* ---------- constants */

#define THIS_FILE "..\\math\\convex_hulls.cpp"

enum
{
	GEOSPHERE_PRIMITIVE_TRIANGLE_COUNT = 8,
	GEOSPHERE_PRIMITIVE_VERTEX_COUNT = 6,
	GEOSPHERE_PRIMITIVE_EDGE_COUNT = 12,
	MAXIMUM_GEOSPHERE_PRIMITIVE_VERTEX_COUNT = 8,
};

enum
{
	CLIP_BUFFER_SIZE = 512,
};

enum
{
	k_vertices_per_triangle_count = 3,
};

/* ---------- prototypes */

static void subdivide_triangle(geosphere *sphere, short v1, short v2, short v3, short *vertex_index, short *triangle_strip_vertex_indices_index, short *vertex_subdivision_indices);
static short get_face_vertex(geosphere *sphere, short v1, short v2, short v3, short s1, short s2, short *vertex_index, short *vertex_subdivision_indices, short *vertex_face_indices);
static short get_edge_vertex(geosphere *sphere, short v1, short v2, short segment_index, short *vertex_index, short *vertex_subdivision_indices);
static void calculate_vertex(geosphere *sphere, short new_vertex, short parent1, short parent2, short subdivision_count, short subdivision_index);
static short points_dimension2d(short count, real_point2d const *points);

/* ---------- globals */

real global_convex_hull3d_delta = 0.01f;
real global_convex_hull3d_epsilon = 0.001f;

static real_point3d const geosphere_primitive_vertices[GEOSPHERE_PRIMITIVE_VERTEX_COUNT] =
{
	{ 0.0f, 0.0f, 1.0f },
	{ 0.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 0.0f, -1.0f, 0.0f },
	{ -1.0f, 0.0f, 0.0f },
	{ 0.0f, 0.0f, -1.0f },
};

static short const geosphere_primitive_triangles[GEOSPHERE_PRIMITIVE_TRIANGLE_COUNT][k_vertices_per_triangle_count] =
{
	{ 0, 1, 2 },
	{ 0, 2, 3 },
	{ 0, 3, 4 },
	{ 0, 4, 1 },
	{ 5, 1, 4 },
	{ 5, 4, 3 },
	{ 5, 3, 2 },
	{ 5, 2, 1 },
};

static profile_section convex_hull2d_intersect_section = { "convex_hull2d_intersect", NONE, true };
static profile_section convex_hull2d_intersect_new_section = { "convex_hull2d_intersect", NONE, true };

/* ---------- code */

geosphere *geosphere_new(short segment_count)
{
	geosphere *result = NULL;
	bool success = true;

	result = (geosphere *)match_malloc(THIS_FILE, 65, sizeof(geosphere));
	if (result != NULL)
	{
		result->segment_count = segment_count;
		result->triangle_count = GEOSPHERE_PRIMITIVE_TRIANGLE_COUNT * segment_count * segment_count;
		result->vertex_count = GEOSPHERE_PRIMITIVE_VERTEX_COUNT
			+ GEOSPHERE_PRIMITIVE_EDGE_COUNT * (segment_count - 1)
			+ GEOSPHERE_PRIMITIVE_TRIANGLE_COUNT * (segment_count - 2) * (segment_count - 1) / 2;
		result->vertices = (real_point3d *)match_malloc(THIS_FILE, 73, result->vertex_count * sizeof(real_point3d));
		result->triangle_strip_vertex_indices = (short *)match_malloc(THIS_FILE, 74, (k_vertices_per_triangle_count + 1) * result->triangle_count * sizeof(short));
		result->triangle_strip_count = 0;

		short *vertex_subdivision_indices = (short *)match_malloc(THIS_FILE, 76, MAXIMUM_GEOSPHERE_PRIMITIVE_VERTEX_COUNT * MAXIMUM_GEOSPHERE_PRIMITIVE_VERTEX_COUNT * sizeof(short));

		if (result->vertices != NULL && result->triangle_strip_vertex_indices != NULL && vertex_subdivision_indices != NULL)
		{
			short triangle_strip_vertex_indices_index = 0;
			short vertex_index = 0;
			short primitive_vertex_index;
			short primitive_triangle_index;
			long si_index;

			for (si_index = 0; si_index < MAXIMUM_GEOSPHERE_PRIMITIVE_VERTEX_COUNT * MAXIMUM_GEOSPHERE_PRIMITIVE_VERTEX_COUNT; si_index++)
			{
				vertex_subdivision_indices[si_index] = NONE;
			}

			for (primitive_vertex_index = 0; primitive_vertex_index < GEOSPHERE_PRIMITIVE_VERTEX_COUNT; primitive_vertex_index++)
			{
				result->vertices[vertex_index] = geosphere_primitive_vertices[primitive_vertex_index];
				vertex_index++;
			}

			for (primitive_triangle_index = 0; primitive_triangle_index < GEOSPHERE_PRIMITIVE_TRIANGLE_COUNT; primitive_triangle_index++)
			{
				subdivide_triangle(
					result,
					geosphere_primitive_triangles[primitive_triangle_index][0],
					geosphere_primitive_triangles[primitive_triangle_index][1],
					geosphere_primitive_triangles[primitive_triangle_index][2],
					&vertex_index,
					&triangle_strip_vertex_indices_index,
					vertex_subdivision_indices);
			}

			match_assert(THIS_FILE, 105, triangle_strip_vertex_indices_index < (k_vertices_per_triangle_count + 1) * result->triangle_count);
			match_assert(THIS_FILE, 106, vertex_index == result->vertex_count);
		}
		else
		{
			success = false;
		}

		if (vertex_subdivision_indices != NULL)
		{
			match_free(THIS_FILE, 115, vertex_subdivision_indices);
		}
	}
	else
	{
		success = false;
	}

	if (!success && result != NULL)
	{
		if (result->vertices != NULL)
		{
			match_free(THIS_FILE, 129, result->vertices);
		}

		if (result->triangle_strip_vertex_indices != NULL)
		{
			match_free(THIS_FILE, 134, result->triangle_strip_vertex_indices);
		}

		match_free(THIS_FILE, 137, result);
		result = NULL;
	}

	return result;
}

void geosphere_dispose(geosphere *sphere)
{
	match_assert(THIS_FILE, 149, sphere);
	match_assert(THIS_FILE, 150, sphere->vertices);
	match_assert(THIS_FILE, 151, sphere->triangle_strip_vertex_indices);

	match_free(THIS_FILE, 153, sphere->vertices);
	match_free(THIS_FILE, 154, sphere->triangle_strip_vertex_indices);
	match_free(THIS_FILE, 155, sphere);
}

static void subdivide_triangle(geosphere *sphere, short v1, short v2, short v3, short *vertex_index, short *triangle_strip_vertex_indices_index, short *vertex_subdivision_indices)
{
	short segment_index1;
	short segment_index2;
	short *face_vertices;
	short face_index;
	short face_area = (sphere->segment_count + 1) * (sphere->segment_count + 1);

	match_assert(THIS_FILE, 177, sphere);
	match_assert(THIS_FILE, 178, vertex_index);
	match_assert(THIS_FILE, 179, triangle_strip_vertex_indices_index);
	match_assert(THIS_FILE, 180, vertex_subdivision_indices);
	match_assert(THIS_FILE, 181, v1 >= 0 && v1 < sphere->vertex_count);
	match_assert(THIS_FILE, 182, v2 >= 0 && v2 < sphere->vertex_count);
	match_assert(THIS_FILE, 183, v3 >= 0 && v3 < sphere->vertex_count);
	match_assert(THIS_FILE, 184, *triangle_strip_vertex_indices_index < (k_vertices_per_triangle_count + 1) * sphere->triangle_count);

	face_vertices = (short *)match_malloc(THIS_FILE, 186, face_area * sizeof(short));
	if (face_vertices != NULL)
	{
		for (face_index = 0; face_index < face_area; face_index++)
		{
			face_vertices[face_index] = NONE;
		}

		for (segment_index1 = 1; segment_index1 <= sphere->segment_count; segment_index1++)
		{
			sphere->triangle_strip_vertex_indices[(*triangle_strip_vertex_indices_index)++] = 2 * segment_index1 + 1;
			sphere->triangle_strip_count++;

			for (segment_index2 = 1; segment_index2 <= segment_index1; segment_index2++)
			{
				short top_vertex = get_face_vertex(sphere, v1, v2, v3, segment_index1 - 1, segment_index2 - 1, vertex_index, vertex_subdivision_indices, face_vertices);
				short left_vertex = get_face_vertex(sphere, v1, v2, v3, segment_index1, segment_index2 - 1, vertex_index, vertex_subdivision_indices, face_vertices);
				short right_vertex = get_face_vertex(sphere, v1, v2, v3, segment_index1, segment_index2, vertex_index, vertex_subdivision_indices, face_vertices);
				match_assert(THIS_FILE, 208, top_vertex >= 0 && top_vertex <= sphere->vertex_count);
				match_assert(THIS_FILE, 209, left_vertex >= 0 && left_vertex <= sphere->vertex_count);
				match_assert(THIS_FILE, 210, right_vertex >= 0 && right_vertex <= sphere->vertex_count);

				if (segment_index2 == 1)
				{
					sphere->triangle_strip_vertex_indices[(*triangle_strip_vertex_indices_index)++] = left_vertex;
					sphere->triangle_strip_vertex_indices[(*triangle_strip_vertex_indices_index)++] = top_vertex;
				}

				sphere->triangle_strip_vertex_indices[(*triangle_strip_vertex_indices_index)++] = right_vertex;

				if (segment_index2 < segment_index1)
				{
					short topright_vertex = get_face_vertex(sphere, v1, v2, v3, segment_index1 - 1, segment_index2, vertex_index, vertex_subdivision_indices, face_vertices);

					match_assert(THIS_FILE, 226, topright_vertex >= 0 && topright_vertex <= sphere->vertex_count);

					sphere->triangle_strip_vertex_indices[(*triangle_strip_vertex_indices_index)++] = topright_vertex;
				}
			}
		}

		match_free(THIS_FILE, 232, face_vertices);
	}
}

static short get_face_vertex(geosphere *sphere, short v1, short v2, short v3, short s1, short s2, short *vertex_index, short *vertex_subdivision_indices, short *vertex_face_indices)
{
	short face_vertex_index = s1 * (sphere->segment_count + 1) + s2;

	match_assert(THIS_FILE, 254, v1 >=0 && v1 <= sphere->vertex_count);
	match_assert(THIS_FILE, 255, v2 >=0 && v2 <= sphere->vertex_count);
	match_assert(THIS_FILE, 256, v3 >=0 && v3 <= sphere->vertex_count);

	if (vertex_face_indices[face_vertex_index] == NONE)
	{
		if (s2 == 0)
		{
			vertex_face_indices[face_vertex_index] = get_edge_vertex(sphere, v1, v3, s1, vertex_index, vertex_subdivision_indices);
		}
		else if (s1 == sphere->segment_count)
		{
			vertex_face_indices[face_vertex_index] = get_edge_vertex(sphere, v3, v2, s2, vertex_index, vertex_subdivision_indices);
		}
		else if (s2 == s1)
		{
			vertex_face_indices[face_vertex_index] = get_edge_vertex(sphere, v1, v2, s1, vertex_index, vertex_subdivision_indices);
		}
		else
		{
			short new_vertex_index = (*vertex_index)++;
			short parent1 = get_edge_vertex(sphere, v1, v3, s1, vertex_index, vertex_subdivision_indices);
			short parent2 = get_edge_vertex(sphere, v1, v2, s1, vertex_index, vertex_subdivision_indices);

			vertex_face_indices[face_vertex_index] = new_vertex_index;
			calculate_vertex(sphere, new_vertex_index, parent1, parent2, s1, s2);
		}
	}

	return vertex_face_indices[face_vertex_index];
}

static short get_edge_vertex(geosphere *sphere, short v1, short v2, short segment_index, short *vertex_index, short *vertex_subdivision_indices)
{
	short va = MIN(v1, v2);
	short vb = MAX(v1, v2);
	bool invert = v1 > v2;
	short result;
	short new_segment_index;

	match_assert(THIS_FILE, 301, sphere);
	match_assert(THIS_FILE, 302, va >= 0 && va < sphere->vertex_count);
	match_assert(THIS_FILE, 303, vb >= 0 && vb < sphere->vertex_count);
	match_assert(THIS_FILE, 304, vb != va);

	if (segment_index == 0)
	{
		result = v1;
	}
	else if (segment_index == sphere->segment_count)
	{
		result = v2;
	}
	else
	{
		if (vertex_subdivision_indices[va * MAXIMUM_GEOSPHERE_PRIMITIVE_VERTEX_COUNT + vb] == NONE)
		{
			vertex_subdivision_indices[va * MAXIMUM_GEOSPHERE_PRIMITIVE_VERTEX_COUNT + vb] = *vertex_index;

			for (new_segment_index = 1; new_segment_index < sphere->segment_count; new_segment_index++)
			{
				calculate_vertex(sphere, (*vertex_index)++, va, vb, sphere->segment_count, new_segment_index);
			}
		}

		result = vertex_subdivision_indices[va * MAXIMUM_GEOSPHERE_PRIMITIVE_VERTEX_COUNT + vb]
			+ (invert ? sphere->segment_count - segment_index : segment_index) - 1;
	}

	return result;
}

static void calculate_vertex(geosphere *sphere, short new_vertex, short parent1, short parent2, short subdivision_count, short subdivision_index)
{
	real w2 = (real)subdivision_index / (real)subdivision_count;
	real w1 = 1.0f - w2;

	match_assert(THIS_FILE, 347, subdivision_index > 0 && subdivision_index < subdivision_count);
	match_assert(THIS_FILE, 348, parent1 >=0 && parent1 <= sphere->vertex_count);
	match_assert(THIS_FILE, 349, parent2 >=0 && parent2 <= sphere->vertex_count);
	match_assert(THIS_FILE, 350, new_vertex >=0 && new_vertex <= sphere->vertex_count);

	set_real_point3d(
		&sphere->vertices[new_vertex],
		w1 * sphere->vertices[parent1].x + w2 * sphere->vertices[parent2].x,
		w1 * sphere->vertices[parent1].y + w2 * sphere->vertices[parent2].y,
		w1 * sphere->vertices[parent1].z + w2 * sphere->vertices[parent2].z);
	normalize3d((real_vector3d *)&sphere->vertices[new_vertex]);
}

void build_torus(real_matrix4x3 const *matrix, short *vertex_count_reference, short *triangle_strip_count_reference, real_point3d *points, real_point2d *texture_uvs, short *triangle_strip_vertex_indices, short ring_segment_count, real ring_radius, short cylinder_segment_count, real cylinder_radius)
{
	short triangle_strip_count = 0;
	short vertex_count = 0;
	short ring_segment_index;

	match_assert(THIS_FILE, 378, ring_segment_count>2);
	match_assert(THIS_FILE, 379, cylinder_segment_count>2);

	for (ring_segment_index = 0; ring_segment_index <= ring_segment_count; ring_segment_index++)
	{
		real v = (real)ring_segment_index / (real)ring_segment_count;
		real ring_angle = k_full_circle * v;

		real_point3d cylinder_center;
		set_real_point3d(&cylinder_center, ring_radius * cosine(ring_angle), ring_radius * sine(ring_angle), 0.0f);

		real_point3d cylinder_first_point;
		real_vector3d cylinder_rotation_axis;
		cross_product3d((real_vector3d const *)&cylinder_center, global_up3d, &cylinder_rotation_axis);
		normalize3d(&cylinder_rotation_axis);

		set_real_point3d(&cylinder_first_point, cylinder_radius * cosine(ring_angle), cylinder_radius * sine(ring_angle), 0.0f);

		short cylinder_segment_index;
		for (cylinder_segment_index = 0; cylinder_segment_index <= cylinder_segment_count; cylinder_segment_index++)
		{
			texture_uvs->y = 2.0f * v;

			if (ring_segment_index > 0)
			{
				if (cylinder_segment_index == 0)
				{
					*triangle_strip_vertex_indices++ = 2 * (cylinder_segment_count + 1);
					triangle_strip_count += 1;
				}

				*triangle_strip_vertex_indices++ = vertex_count;
				*triangle_strip_vertex_indices++ = vertex_count - (cylinder_segment_count + 1);
			}

			if (ring_segment_index == ring_segment_count)
			{
				*points = points[-ring_segment_count * (cylinder_segment_count + 1)];
				texture_uvs->x = texture_uvs[-ring_segment_count * (cylinder_segment_count + 1)].x;
			}
			else
			{
				real u = (real)cylinder_segment_index / (real)cylinder_segment_count;

				texture_uvs->x = 2.0f * u;

				if (cylinder_segment_index == cylinder_segment_count)
				{
					*points = points[-cylinder_segment_count];
				}
				else
				{
					real cylinder_angle = k_full_circle * u;

					*points = cylinder_first_point;
					rotate_vector_about_axis((real_vector3d *)points, &cylinder_rotation_axis, sine(cylinder_angle), cosine(cylinder_angle));
					add_vectors3d((real_vector3d const *)&cylinder_center, (real_vector3d const *)points, (real_vector3d *)points);
					matrix4x3_transform_point(matrix, points, points);
				}
			}

			points++;
			texture_uvs++;
			vertex_count += 1;
		}
	}

	*vertex_count_reference = vertex_count;
	*triangle_strip_count_reference = triangle_strip_count;
}

long convex_hull2d_create_from_points3d(long incoming_point_count, real_point3d const *input_points, real_point2d *output_points)
{
	long const k_max_points = 48;
	real_point2d temp_points[k_max_points];
	long pinned_incoming_point_count = MIN(incoming_point_count, k_max_points);
	long result;

	match_assert(THIS_FILE, 604, incoming_point_count <= k_max_points);

	for (long index = 0; index < pinned_incoming_point_count; index++)
	{
		temp_points[index].x = input_points[index].x;
		temp_points[index].y = input_points[index].y;
	}

	result = convex_hull2d_create_from_points2d(pinned_incoming_point_count, temp_points, output_points);

	return result;
}

long convex_hull2d_create_from_points2d(long incoming_point_count, real_point2d const *input_points, real_point2d *output_points)
{
	long const k_max_points = 48;
	short indices[k_max_points];
	short output_point_count;
	long count;
	long other_count;
	short removed_duplicate_point_count = (short)incoming_point_count;
	real_point2d removed_duplicate_points[k_max_points];
	long pinned_incoming_point_count = MIN(incoming_point_count, k_max_points);

	match_assert(THIS_FILE, 635, incoming_point_count <= k_max_points);
	match_assert(THIS_FILE, 636, input_points);
	match_assert(THIS_FILE, 637, output_points);

	csmemcpy(removed_duplicate_points, input_points, pinned_incoming_point_count * sizeof(real_point2d));

	for (count = 0; count < removed_duplicate_point_count - 1; count++)
	{
		for (other_count = count + 1; other_count < removed_duplicate_point_count; other_count++)
		{
			if (realcmp(removed_duplicate_points[count].x, removed_duplicate_points[other_count].x)
				&& realcmp(removed_duplicate_points[count].y, removed_duplicate_points[other_count].y))
			{
				removed_duplicate_points[other_count] = removed_duplicate_points[removed_duplicate_point_count - 1];
				removed_duplicate_point_count--;
			}
		}
	}

	output_point_count = convex_hull2d(removed_duplicate_point_count, removed_duplicate_points, indices);

	if (output_point_count >= 3)
	{
		for (count = 0; count < output_point_count; count++)
		{
			match_assert(THIS_FILE, 663, indices[count] < pinned_incoming_point_count);
			output_points[count] = removed_duplicate_points[indices[count]];
		}
	}
	else
	{
		output_point_count = 0;
	}

	return output_point_count;
}

short convex_hull2d(short vertex_count, real_point2d const *points, short *hull_vertex_indices)
{
	short hull_vertex_count = 0;

	if (points_dimension2d(vertex_count, points) == 2)
	{
		real last_angle = 0.0f;
		bool outside = false;
		short last_vertex_index = NONE;
		short vertex_index;

		{
			real minimum_y = k_real_max;
			real minimum_x = k_real_max;

			for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
			{
				if (points[vertex_index].y < minimum_y - k_real_epsilon
					|| (points[vertex_index].y < minimum_y && points[vertex_index].x < minimum_x + k_real_epsilon)
					|| (points[vertex_index].y < minimum_y + k_real_epsilon && points[vertex_index].x < minimum_x - k_real_epsilon))
				{
					last_vertex_index = vertex_index;
					minimum_x = points[vertex_index].x;
					minimum_y = points[vertex_index].y;
				}
			}

			match_assert(THIS_FILE, 722, vertex_index != -1);
		}

		do
		{
			if (hull_vertex_count >= vertex_count)
			{
				short start_vertex_index;
				short end_vertex_index;

				for (end_vertex_index = 0; end_vertex_index < hull_vertex_count; end_vertex_index++)
				{
					for (start_vertex_index = 0; start_vertex_index < end_vertex_index; start_vertex_index++)
					{
						if (hull_vertex_indices[start_vertex_index] == hull_vertex_indices[end_vertex_index])
						{
							match_assert(THIS_FILE, 754, start_vertex_index>=0 && start_vertex_index<end_vertex_index && end_vertex_index<vertex_count);

							hull_vertex_count = end_vertex_index - start_vertex_index;
							memmove_guarded(
								hull_vertex_indices,
								&hull_vertex_indices[start_vertex_index],
								hull_vertex_count * sizeof(short),
								hull_vertex_indices,
								vertex_count * sizeof(short));
							break;
						}
					}

					if (start_vertex_index < end_vertex_index)
					{
						break;
					}
				}

				break;
			}

			real best_distance;
			real best_angle;
			real best_angle_difference;
			short best_vertex_index;

			hull_vertex_indices[hull_vertex_count++] = last_vertex_index;

			best_distance = k_real_min;
			best_angle = k_real_max;
			best_angle_difference = k_real_max;
			best_vertex_index = NONE;

			for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
			{
				real distance = distance2d(&points[vertex_index], &points[last_vertex_index]);

				if (distance > 1.0f / 4096.0f)
				{
					real angle = arctangent(points[vertex_index].y - points[last_vertex_index].y, points[vertex_index].x - points[last_vertex_index].x);
					real angle_difference = angle - last_angle;
					bool new_best_vertex;

					while (angle_difference < -k_real_epsilon)
					{
						angle_difference += k_full_circle;
					}

					if (angle_difference < best_angle_difference - k_real_epsilon)
					{
						new_best_vertex = true;
					}
					else if (angle_difference > best_angle_difference + k_real_epsilon)
					{
						new_best_vertex = false;
					}
					else if (vertex_index == hull_vertex_indices[0])
					{
						new_best_vertex = true;
					}
					else if (best_vertex_index == hull_vertex_indices[0])
					{
						new_best_vertex = false;
					}
					else
					{
						new_best_vertex = distance > best_distance;
					}

					if (new_best_vertex)
					{
						best_distance = distance;
						best_angle = angle;
						best_angle_difference = angle_difference;
						best_vertex_index = vertex_index;
					}
				}
			}

			last_vertex_index = best_vertex_index;
			last_angle = best_angle;

			if (last_vertex_index != NONE && !outside)
			{
				outside = !(realcmp(points[best_vertex_index].x, points[hull_vertex_indices[0]].x)
					&& realcmp(points[best_vertex_index].y, points[hull_vertex_indices[0]].y));
			}
		}
		while (last_vertex_index != NONE
			&& last_vertex_index != hull_vertex_indices[0]
			&& (!outside
				|| !realcmp(points[last_vertex_index].x, points[hull_vertex_indices[0]].x)
				|| !realcmp(points[last_vertex_index].y, points[hull_vertex_indices[0]].y)));
	}

	return hull_vertex_count;
}

static short points_dimension2d(short count, real_point2d const *points)
{
	short dimension = NONE;
	real_point2d dimension0_point;
	real_plane2d dimension1_plane;
	short point_index;

	for (point_index = 0; dimension < 2 && point_index < count; point_index++)
	{
		switch (dimension)
		{
			case NONE:
				dimension0_point = points[point_index];
				dimension = 0;
				break;
			case 0:
				if (plane2d_from_points(&dimension1_plane, &points[point_index], &dimension0_point))
				{
					dimension = 1;
				}
				break;
			case 1:
				if (!realcmp(plane2d_distance_to_point(&dimension1_plane, &points[point_index]), 0.0f))
				{
					dimension = 2;
				}
				break;
		}
	}

	return dimension;
}

bool convex_hull2d_verify(short point_count, real_point2d const *points, short hull_count, short const *hull_indices, real epsilon)
{
	real winding = 0.0f;
	short hull_index;

	for (hull_index = 0; hull_index < hull_count; hull_index++)
	{
		real_point2d const *point0 = &points[hull_indices[hull_index - 1 >= 0 ? hull_index - 1 : hull_count - 1]];
		real_point2d const *point1 = &points[hull_indices[hull_index]];
		real_point2d const *point2 = &points[hull_indices[hull_index + 1 < hull_count ? hull_index + 1 : 0]];

		real_vector2d edge0;
		real_vector2d edge1;

		vector_from_points2d(point0, point1, &edge0);
		vector_from_points2d(point1, point2, &edge1);

		if (cross_product2d(&edge0, &edge1) < -epsilon)
		{
			return false;
		}

		winding += angle_between_vectors2d(&edge0, &edge1);
	}

	return fabs(winding - k_full_circle) < 0.001f;
}

bool convex_hull2d_test_circle(short count, real_point2d const *points, real_point2d const *p, real radius)
{
	bool inside = true;
	real radius_squared = radius * radius;

	for (short point_index = 0; point_index < count; point_index++)
	{
		real_point2d const *p0 = &points[point_index];
		real_point2d const *p1 = &points[(point_index + 1 < count) ? point_index + 1 : 0];
		real_vector2d p0p1;
		real_vector2d p0p;

		vector_from_points2d(p0, p1, &p0p1);
		vector_from_points2d(p0, p, &p0p);

		real magnitude_squared = magnitude_squared2d(&p0p1);

		if (magnitude_squared != 0.0f)
		{
			real cross = cross_product2d(&p0p, &p0p1);

			if (cross > 0.0f && cross * cross > radius_squared * magnitude_squared)
			{
				inside = false;
				break;
			}
		}
	}

	return inside;
}

bool convex_hull2d_test_point(short count, real_point2d const *points, real_point2d const *point, real epsilon)
{
	bool inside = true;

	for (short point_index = 0; point_index < count; point_index++)
	{
		real_point2d const *point0 = &points[point_index];
		real_point2d const *point1 = &points[(point_index + 1 < count) ? point_index + 1 : 0];
		real_vector2d edge_vector;
		real_vector2d test_vector;

		vector_from_points2d(point0, point1, &edge_vector);
		vector_from_points2d(point0, point, &test_vector);

		if (cross_product2d(&edge_vector, &test_vector) < -epsilon)
		{
			inside = false;
			break;
		}
	}

	return inside;
}

bool convex_hull2d_test_point_indexed(short count, short const *indices, real_point2d const *points, real_point2d const *point, real epsilon)
{
	bool inside = true;

	for (short point_index = 0; point_index < count; point_index++)
	{
		real_point2d const *point0 = &points[indices[point_index]];
		real_point2d const *point1 = &points[indices[(point_index + 1 < count) ? point_index + 1 : 0]];
		real_vector2d edge_vector;
		real_vector2d test_vector;

		vector_from_points2d(point0, point1, &edge_vector);
		vector_from_points2d(point0, point, &test_vector);

		if (cross_product2d(&edge_vector, &test_vector) < -epsilon)
		{
			inside = false;
			break;
		}
	}

	return inside;
}

short convex_hull2d_intersect(short p_count, real_point2d const *p, short q_count, real_point2d const *q, short maximum_count, real_point2d *result, real epsilon)
{
	short result_count = q_count;
	real_point2d const *points = q;
	real_point2d storage[2][CLIP_BUFFER_SIZE];
	short vertex_index;

	profile_enter(convex_hull2d_intersect_section);

	match_assert(THIS_FILE, 1164, maximum_count<=CLIP_BUFFER_SIZE);
	match_assert(THIS_FILE, 1165, p);
	match_assert(THIS_FILE, 1166, p_count);
	match_assert(THIS_FILE, 1167, q);
	match_assert(THIS_FILE, 1168, q_count);
	match_assert(THIS_FILE, 1169, result);
	match_assert(THIS_FILE, 1170, p!=result && q!=result);

	for (vertex_index = 0; vertex_index < p_count && result_count > 0; vertex_index++)
	{
		short vertex_index1 = vertex_index != 0 ? vertex_index - 1 : p_count - 1;
		real_plane2d edge;
		real_point2d *out = vertex_index == p_count - 1 ? result : storage[vertex_index & 1];

		if (plane2d_from_points(&edge, &p[vertex_index], &p[vertex_index1]) != NULL)
		{
			result_count = convex_polygon2d_clip_to_plane(result_count, points, &edge, maximum_count, out, NULL, NULL, epsilon);

			if (result_count == NONE)
			{
				/* An original bug, here and in convex_hull2d_intersect_new: the profile section stays open. */
				return NONE;
			}
		}
		else
		{
			match_assert(THIS_FILE, 1185, result_count>=0 && result_count<=maximum_count);
			csmemcpy(out, points, result_count * sizeof(real_point2d));
		}

		points = out;
	}

	profile_exit(convex_hull2d_intersect_section);

	return result_count;
}

short convex_hull2d_intersect_new(short p_count, real_point2d const *p, short q_count, real_point2d const *q, short maximum_count, real_point2d *result, real epsilon)
{
	short result_count = q_count;
	real_point2d const *points = q;
	real_point2d storage[2][CLIP_BUFFER_SIZE];
	short vertex_index;

	profile_enter(convex_hull2d_intersect_new_section);

	match_assert(THIS_FILE, 1213, maximum_count<=CLIP_BUFFER_SIZE);
	match_assert(THIS_FILE, 1214, p);
	match_assert(THIS_FILE, 1215, p_count);
	match_assert(THIS_FILE, 1216, q);
	match_assert(THIS_FILE, 1217, q_count);
	match_assert(THIS_FILE, 1218, result);
	match_assert(THIS_FILE, 1219, p!=result && q!=result);

	for (vertex_index = 0; vertex_index < p_count && result_count > 0; vertex_index++)
	{
		short vertex_index1 = vertex_index != 0 ? vertex_index - 1 : p_count - 1;
		real_plane2d edge;
		real_point2d *out = vertex_index == p_count - 1 ? result : storage[vertex_index & 1];

		if (plane2d_from_points(&edge, &p[vertex_index], &p[vertex_index1]) != NULL)
		{
			result_count = convex_polygon2d_clip_to_plane_new(result_count, points, &edge, maximum_count, out, epsilon);

			if (result_count == NONE)
			{
				return NONE;
			}
		}
		else
		{
			match_assert(THIS_FILE, 1234, result_count>=0 && result_count<=maximum_count);
			csmemcpy(out, points, result_count * sizeof(real_point2d));
		}

		points = out;
	}

	profile_exit(convex_hull2d_intersect_new_section);

	return result_count;
}

bool convex_hull2d_intersects_box2d(long convex_hull_point_count, real_point2d *convex_hull_points, real_rectangle2d *bounds)
{
	bool intersect = false;
	long count;
	long const k_vertices_per_box_count = 4;
	long const box_indices[k_vertices_per_box_count][2] = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 } };

	for (count = 0; count < convex_hull_point_count && !intersect; count++)
	{
		intersect |= point_in_rectangle2d(&convex_hull_points[count], bounds);
	}

	for (count = 0; count < k_vertices_per_box_count && !intersect; count++)
	{
		real_point2d point;

		point.x = bounds->n[box_indices[count][0]];
		point.y = bounds->n[box_indices[count][1]];

		intersect |= convex_hull2d_test_point((short)convex_hull_point_count, convex_hull_points, &point, k_real_epsilon);
	}

	for (count = 0; count < convex_hull_point_count && !intersect; count++)
	{
		real_vector2d vec;

		vector_from_points2d(&convex_hull_points[count], &convex_hull_points[(count + 1) % convex_hull_point_count], &vec);

		intersect |= vector_intersects_rectangle2d(&convex_hull_points[count], &vec, bounds);
	}

	return intersect;
}

bool convex_hull2d_test_vector(short count, real_point2d const *points, real_point2d const *point, real_vector2d const *vector, real *t_in_reference, real *t_out_reference)
{
	bool hit = true;
	real t_in = k_real_min;
	real t_out = k_real_max;

	for (short point_index = 0; point_index < count; point_index++)
	{
		real_point2d const *point0 = &points[point_index];
		real_point2d const *point1 = &points[point_index + 1 < count ? point_index + 1 : 0];

		real_vector2d edge_vector;
		real_vector2d test_vector;

		vector_from_points2d(point0, point1, &edge_vector);
		vector_from_points2d(point0, point, &test_vector);

		real vector_cross_edge = cross_product2d(vector, &edge_vector);
		real edge_cross_test = cross_product2d(&edge_vector, &test_vector);

		if (!realcmp(vector_cross_edge, 0.0f))
		{
			real t = edge_cross_test / vector_cross_edge;

			if (vector_cross_edge > 0.0f)
			{
				if (t_in < t)
				{
					t_in = t;
				}
			}
			else if (t_out > t)
			{
				t_out = t;
			}

			if (t_in > t_out)
			{
				hit = false;
				break;
			}
		}
		else if (edge_cross_test < k_real_epsilon)
		{
			hit = false;
			break;
		}
	}

	if (hit)
	{
		if (t_in_reference != NULL)
		{
			*t_in_reference = t_in;
		}

		if (t_out_reference != NULL)
		{
			*t_out_reference = t_out;
		}
	}

	return hit;
}

short convex_polygon2d_clip_to_plane_new(short count, real_point2d const *points, real_plane2d const *plane, short maximum_count, real_point2d *outputs, real epsilon)
{
	enum inout_flag
	{
		e_p_in = 1,
		e_p_out = 0,
		e_p_boundary = -1,
	};

	long const MAX_COUNT = 128;
	real_point2d storage[MAX_COUNT];
	long positive;
	long negative;
	inout_flag inouts[MAX_COUNT];

	match_assert(THIS_FILE, 1578, count < MAX_COUNT);
	match_assert(THIS_FILE, 1579, maximum_count >= count+1);

	if (points == outputs)
	{
		match_assert(THIS_FILE, 1585, count<=MAX_COUNT);
		csmemcpy(storage, points, sizeof(real_point2d) * count);
		points = storage;
	}

	positive = 0;
	negative = 0;

	for (long a = 0; a < count; a++)
	{
		real d = plane2d_distance_to_point(plane, &points[a]);

		if (d > epsilon)
		{
			inouts[a] = e_p_in;
			positive++;
		}
		else if (d < -epsilon)
		{
			inouts[a] = e_p_out;
			negative++;
		}
		else
		{
			inouts[a] = e_p_boundary;
		}
	}

	long out_count = 0;

	if (negative == 0)
	{
		out_count = count;
		csmemcpy(outputs, points, sizeof(real_point2d) * out_count);
		return (short)out_count;
	}
	else if (positive == 0)
	{
		return 0;
	}

	long previous = count - 1;

	for (long index = 0; index < count; index++)
	{
		long loc = inouts[index];

		if (loc == e_p_out)
		{
			if (inouts[previous] == e_p_in)
			{
				real_point2d const *v1 = &points[previous];
				real_point2d const *v2 = &points[index];
				real_vector2d dv;

				vector_from_points2d(v1, v2, &dv);

				real dot = dot_product2d(&plane->n, &dv);

				if ((dot < -k_real_epsilon || dot > k_real_epsilon) && out_count < maximum_count)
				{
					real t = plane2d_distance_to_point(plane, v2) / dot;

					outputs[out_count].x = v2->x - dv.i * t;
					outputs[out_count].y = v2->y - dv.j * t;
					out_count++;
				}
			}
		}
		else
		{
			real_point2d const *v1 = &points[index];

			if (loc == e_p_in && inouts[previous] == e_p_out)
			{
				real_point2d const *v2 = &points[previous];
				real_vector2d dv;

				vector_from_points2d(v1, v2, &dv);

				real dot = dot_product2d(&plane->n, &dv);

				if ((dot < -k_real_epsilon || dot > k_real_epsilon) && out_count < maximum_count)
				{
					real t = plane2d_distance_to_point(plane, v2) / dot;

					outputs[out_count].x = v2->x - dv.i * t;
					outputs[out_count].y = v2->y - dv.j * t;
					out_count++;
				}
			}

			if (out_count < maximum_count)
			{
				outputs[out_count] = *v1;
				out_count++;
			}
		}

		previous = index;
	}

	return (short)out_count;
}

short convex_polygon2d_clip_to_plane(short count, real_point2d const *points, real_plane2d const *plane, short maximum_count, real_point2d *result, unsigned long *clip_flags, bool *clipped, real epsilon)
{
	short result_count = 0;
	bool found_in_vertex = false;
	bool found_out_vertex = false;
	real_point2d storage[CLIP_BUFFER_SIZE];
	real_point2d const *last_vertex;
	bool last_in;
	unsigned long clip_flags_out = 0;
	short vertex_index;

	match_assert(THIS_FILE, 1707, count>=k_vertices_per_triangle_count);

	if (clipped != NULL)
	{
		*clipped = false;
	}

	if (points == result)
	{
		match_assert(THIS_FILE, 1714, count<=CLIP_BUFFER_SIZE);
		csmemcpy(storage, points, sizeof(real_point2d) * count);
		points = storage;
	}

	last_vertex = &points[count - 1];
	last_in = plane2d_distance_to_point(plane, last_vertex) >= 0.0f;

	for (vertex_index = 0; vertex_index < count; vertex_index++)
	{
		real_point2d const *vertex = &points[vertex_index];
		real d = plane2d_distance_to_point(plane, vertex);
		bool in = d >= 0.0f;

		if (d > epsilon)
		{
			found_in_vertex = true;
		}
		else if (d < -epsilon)
		{
			found_out_vertex = true;
		}

		if (in != last_in)
		{
			if (result_count == maximum_count)
			{
				result_count = NONE;
				break;
			}

			if (clipped != NULL)
			{
				*clipped = true;
			}

			real_vector2d v;

			vector_from_points2d(vertex, last_vertex, &v);

			real t = vector_intersect_plane2d(vertex, &v, plane);

			point_from_line2d(vertex, &v, CLAMP(t, 0.0f, 1.0f), &result[result_count]);
			SET_FLAG(clip_flags_out, result_count++, true);

			if (result_count != 1)
			{
				if ((_realcmp(result[result_count - 1].x, result[0].x, epsilon) && _realcmp(result[result_count - 1].y, result[0].y, epsilon))
					|| (_realcmp(result[result_count - 1].x, result[result_count - 2].x, epsilon) && _realcmp(result[result_count - 1].y, result[result_count - 2].y, epsilon)))
				{
					result_count--;
				}
			}
		}

		if (in)
		{
			if (result_count == maximum_count)
			{
				result_count = NONE;
				break;
			}

			result[result_count] = *vertex;
			SET_FLAG(clip_flags_out, result_count++, clip_flags != NULL ? TEST_FLAG(*clip_flags, vertex_index) : false);

			if (result_count != 1)
			{
				if ((_realcmp(result[result_count - 1].x, result[0].x, epsilon) && _realcmp(result[result_count - 1].y, result[0].y, epsilon))
					|| (_realcmp(result[result_count - 1].x, result[result_count - 2].x, epsilon) && _realcmp(result[result_count - 1].y, result[result_count - 2].y, epsilon)))
				{
					result_count--;
				}
			}
		}

		last_vertex = vertex;
		last_in = in;
	}

	if (result_count != NONE)
	{
		if (result_count < k_vertices_per_triangle_count)
		{
			result_count = 0;
		}

		if (!found_in_vertex)
		{
			result_count = 0;
		}
		else if (!found_out_vertex)
		{
			match_assert(THIS_FILE, 1797, count>=0 && count<=maximum_count);
			csmemcpy(result, points, sizeof(real_point2d) * count);
			result_count = count;
		}
	}
	else
	{
		match_assert(THIS_FILE, 1804, count>=0 && count<=maximum_count);
		csmemcpy(result, points, sizeof(real_point2d) * count);
	}

	if (clip_flags != NULL)
	{
		*clip_flags = clip_flags_out;
	}

	return result_count;
}

bool convex_polygon2d_verify(short count, real_point2d const *points)
{
	for (short vertex_index = 0; vertex_index < count; vertex_index++)
	{
		if (!valid_real_point2d(&points[vertex_index]))
		{
			return false;
		}
	}

	return true;
}

short convex_polygon3d_clip_to_plane(short count, real_point3d const *points, real_plane3d const *plane, short maximum_count, real_point3d *result, bool *clipped, real epsilon, bool keep_coplanar)
{
	short result_count = 0;
	bool found_in_vertex = false;
	bool found_out_vertex = false;
	real_point3d storage[CLIP_BUFFER_SIZE];
	real_point3d const *last_vertex;
	bool last_in;
	short vertex_index;

	match_assert(THIS_FILE, 1989, count>=k_vertices_per_triangle_count);

	if (clipped != NULL)
	{
		*clipped = false;
	}

	if (points == result)
	{
		match_assert(THIS_FILE, 1996, count<=CLIP_BUFFER_SIZE);
		csmemcpy(storage, points, sizeof(real_point3d) * count);
		points = storage;
	}

	last_vertex = &points[count - 1];
	last_in = plane3d_distance_to_point(plane, last_vertex) >= 0.0f;

	for (vertex_index = 0; vertex_index < count; vertex_index++)
	{
		real_point3d const *vertex = &points[vertex_index];
		real d = plane3d_distance_to_point(plane, vertex);
		bool in = d >= 0.0f;

		if (d > epsilon)
		{
			found_in_vertex = true;
		}
		else if (d < -epsilon)
		{
			found_out_vertex = true;
		}

		if (in != last_in)
		{
			if (result_count == maximum_count)
			{
				result_count = NONE;
				break;
			}

			if (clipped != NULL)
			{
				*clipped = true;
			}

			real_vector3d v;

			vector_from_points3d(vertex, last_vertex, &v);

			real t = vector_intersect_plane3d(vertex, &v, plane);

			point_from_line3d(vertex, &v, CLAMP(t, 0.0f, 1.0f), &result[result_count++]);

			if (result_count != 1)
			{
				if ((_realcmp(result[result_count - 1].x, result[0].x, epsilon) && _realcmp(result[result_count - 1].y, result[0].y, epsilon) && _realcmp(result[result_count - 1].z, result[0].z, epsilon))
					|| (_realcmp(result[result_count - 1].x, result[result_count - 2].x, epsilon) && _realcmp(result[result_count - 1].y, result[result_count - 2].y, epsilon) && _realcmp(result[result_count - 1].z, result[result_count - 2].z, epsilon)))
				{
					result_count--;
				}
			}
		}

		if (in)
		{
			if (result_count >= maximum_count)
			{
				result_count = NONE;
				break;
			}

			result[result_count++] = *vertex;

			if (result_count != 1)
			{
				if ((_realcmp(result[result_count - 1].x, result[0].x, epsilon) && _realcmp(result[result_count - 1].y, result[0].y, epsilon) && _realcmp(result[result_count - 1].z, result[0].z, epsilon))
					|| (_realcmp(result[result_count - 1].x, result[result_count - 2].x, epsilon) && _realcmp(result[result_count - 1].y, result[result_count - 2].y, epsilon) && _realcmp(result[result_count - 1].z, result[result_count - 2].z, epsilon)))
				{
					result_count--;
				}
			}
		}

		last_vertex = vertex;
		last_in = in;
	}

	if (result_count != NONE)
	{
		if (result_count < k_vertices_per_triangle_count)
		{
			result_count = 0;
		}

		if (!found_in_vertex && (found_out_vertex || !keep_coplanar))
		{
			result_count = 0;
		}
		else if (!found_out_vertex)
		{
			match_assert(THIS_FILE, 2080, count>=0 && count<=maximum_count);
			csmemcpy(result, points, sizeof(real_point3d) * count);
			result_count = count;
		}
	}
	else
	{
		match_assert(THIS_FILE, 2087, count>=0 && count<=maximum_count);
		csmemcpy(result, points, sizeof(real_point3d) * count);
	}

	return result_count;
}

bool convex_polygon3d_verify(short count, real_point3d const *points)
{
	short vertex_index;
	real_vector3d cross;
	real_vector3d v1v0;
	real_vector3d v1v2;

	vector_from_points3d(&points[1], &points[0], &v1v0);
	vector_from_points3d(&points[1], &points[2], &v1v2);
	cross_product3d(&v1v0, &v1v2, &cross);

	for (vertex_index = 0; vertex_index < count; vertex_index++)
	{
		real_point3d const *v0 = vertex_index == 0 ? &points[count - 1] : &points[vertex_index - 1];
		real_point3d const *v1 = &points[vertex_index];
		real_point3d const *v2 = vertex_index == count - 1 ? &points[0] : &points[vertex_index + 1];

		if (!valid_real_point3d(v1))
		{
			return false;
		}

		real_vector3d v1v0;
		real_vector3d v1v2;
		real_vector3d my_cross;

		vector_from_points3d(v1, v0, &v1v0);
		vector_from_points3d(v1, v2, &v1v2);
		cross_product3d(&v1v0, &v1v2, &my_cross);

		if (dot_product3d(&my_cross, &cross) < -0.000001f)
		{
			return false;
		}
	}

	return true;
}

bool convex_hull3d_begin(short point_count, real_point3d const *points, short vertex_count, vertex3d *vertices, short edge_count, edge3d *edges, short surface_count, surface3d *surfaces)
{
	short point0_index = NONE;
	short point1_index = NONE;
	short point2_index = NONE;
	short point3_index = NONE;

	match_assert(THIS_FILE, 2211, points);
	match_assert(THIS_FILE, 2212, vertices);
	match_assert(THIS_FILE, 2213, edges);
	match_assert(THIS_FILE, 2214, surfaces);

	if (vertex_count < 4 || edge_count < 6 || surface_count < 4)
	{
		return false;
	}

	{
		real x = k_real_max;
		short point_index;

		for (point_index = 0; point_index < point_count; point_index++)
		{
			if (points[point_index].x < x)
			{
				x = points[point_index].x;
				point0_index = point_index;
			}
		}
	}

	if (point0_index == NONE)
	{
		return false;
	}

	{
		real d = 0.0f;
		short point_index;

		for (point_index = 0; point_index < point_count; point_index++)
		{
			if (distance_squared3d(&points[point_index], &points[point0_index]) > d)
			{
				d = distance_squared3d(&points[point_index], &points[point0_index]);
				point1_index = point_index;
			}
		}

		if (point1_index == NONE || d < global_convex_hull3d_delta)
		{
			return false;
		}
	}

	{
		real_vector3d v;
		real d = 0.0f;
		short point_index;

		vector_from_points3d(&points[point0_index], &points[point1_index], &v);

		for (point_index = 0; point_index < point_count; point_index++)
		{
			real_vector3d v0 = v;
			real_vector3d v1;
			real d2;

			vector_from_points3d(&points[point0_index], &points[point_index], &v1);
			scale_vector3d(&v0, dot_product3d(&v1, &v0) / magnitude_squared3d(&v0), &v0);
			d2 = distance_squared3d((real_point3d const *)&v0, (real_point3d const *)&v1);

			if (d2 > d)
			{
				d = d2;
				point2_index = point_index;
			}
		}

		if (point2_index == NONE || d < global_convex_hull3d_delta)
		{
			return false;
		}
	}

	{
		real_plane3d p;
		real d = 0.0f;
		short point_index;

		plane3d_from_points(&p, &points[point0_index], &points[point1_index], &points[point2_index]);

		for (point_index = 0; point_index < point_count; point_index++)
		{
			real d2 = plane3d_distance_to_point(&p, &points[point_index]);

			if (fabs(d2) > fabs(d))
			{
				d = d2;
				point3_index = point_index;
			}
		}

		if (point3_index == NONE || fabs(d) < global_convex_hull3d_delta)
		{
			return false;
		}

		if (d > 0.0f)
		{
			point_index = point1_index;
			point1_index = point2_index;
			point2_index = point_index;
		}
	}

	vertices[0].extant = true;
	vertices[0].point_index = point0_index;
	vertices[0].edge_index = 0;
	vertices[1].extant = true;
	vertices[1].point_index = point1_index;
	vertices[1].edge_index = 0;
	vertices[2].extant = true;
	vertices[2].point_index = point2_index;
	vertices[2].edge_index = 1;
	vertices[3].extant = true;
	vertices[3].point_index = point3_index;
	vertices[3].edge_index = 3;

	edges[0].extant = true;
	edges[0].vertex_indices[0] = 0;
	edges[0].vertex_indices[1] = 1;
	edges[0].edge_indices[0] = 1;
	edges[0].edge_indices[1] = 3;
	edges[0].surface_indices[0] = 0;
	edges[0].surface_indices[1] = 1;
	edges[1].extant = true;
	edges[1].vertex_indices[0] = 1;
	edges[1].vertex_indices[1] = 2;
	edges[1].edge_indices[0] = 2;
	edges[1].edge_indices[1] = 4;
	edges[1].surface_indices[0] = 0;
	edges[1].surface_indices[1] = 2;
	edges[2].extant = true;
	edges[2].vertex_indices[0] = 2;
	edges[2].vertex_indices[1] = 0;
	edges[2].edge_indices[0] = 0;
	edges[2].edge_indices[1] = 5;
	edges[2].surface_indices[0] = 0;
	edges[2].surface_indices[1] = 3;
	edges[3].extant = true;
	edges[3].vertex_indices[0] = 0;
	edges[3].vertex_indices[1] = 3;
	edges[3].edge_indices[0] = 4;
	edges[3].edge_indices[1] = 2;
	edges[3].surface_indices[0] = 1;
	edges[3].surface_indices[1] = 3;
	edges[4].extant = true;
	edges[4].vertex_indices[0] = 3;
	edges[4].vertex_indices[1] = 1;
	edges[4].edge_indices[0] = 0;
	edges[4].edge_indices[1] = 5;
	edges[4].surface_indices[0] = 1;
	edges[4].surface_indices[1] = 2;
	edges[5].extant = true;
	edges[5].vertex_indices[0] = 3;
	edges[5].vertex_indices[1] = 2;
	edges[5].edge_indices[0] = 1;
	edges[5].edge_indices[1] = 3;
	edges[5].surface_indices[0] = 2;
	edges[5].surface_indices[1] = 3;

	surfaces[0].extant = true;
	plane3d_from_points(&surfaces[0].plane, &points[point0_index], &points[point1_index], &points[point2_index]);
	surfaces[0].edge_index = 0;
	surfaces[1].extant = true;
	plane3d_from_points(&surfaces[1].plane, &points[point0_index], &points[point3_index], &points[point1_index]);
	surfaces[1].edge_index = 0;
	surfaces[2].extant = true;
	plane3d_from_points(&surfaces[2].plane, &points[point1_index], &points[point3_index], &points[point2_index]);
	surfaces[2].edge_index = 1;
	surfaces[3].extant = true;
	plane3d_from_points(&surfaces[3].plane, &points[point0_index], &points[point2_index], &points[point3_index]);
	surfaces[3].edge_index = 2;

	for (short vertex_index = 4; vertex_index < vertex_count; vertex_index++)
	{
		vertices[vertex_index].extant = false;
	}

	for (short edge_index = 6; edge_index < edge_count; edge_index++)
	{
		edges[edge_index].extant = false;
	}

	for (short surface_index = 4; surface_index < surface_count; surface_index++)
	{
		surfaces[surface_index].extant = false;
	}

	return true;
}

bool convex_hull3d_expand(short point_count, real_point3d const *points, short vertex_count, vertex3d *vertices, short edge_count, edge3d *edges, short surface_count, surface3d *surfaces, short point_index)
{
	match_assert(THIS_FILE, 2474, points);
	match_assert(THIS_FILE, 2475, vertices);
	match_assert(THIS_FILE, 2476, edges);
	match_assert(THIS_FILE, 2477, surfaces);

	if (point_index < 0 || point_index >= point_count)
	{
		return false;
	}
	else
	{
		real_point3d const *point = &points[point_index];
		short first_boundary_edge_index = NONE;

		{
			bool inside = true;

			for (short surface_index = 0; surface_index < surface_count; surface_index++)
			{
				surface3d const *surface = &surfaces[surface_index];

				if (surface->extant && plane3d_distance_to_point(&surface->plane, point) > global_convex_hull3d_delta)
				{
					inside = false;
					break;
				}
			}

			if (inside)
			{
				return true;
			}
		}

		for (short surface_index = 0; surface_index < surface_count; surface_index++)
		{
			surface3d *surface = &surfaces[surface_index];

			if (surface->extant)
			{
				surface->extant = !(plane3d_distance_to_point(&surface->plane, point) > -global_convex_hull3d_epsilon);
			}
		}

		for (short edge_index = 0; edge_index < edge_count; edge_index++)
		{
			edge3d *edge = &edges[edge_index];

			if (edge->extant)
			{
				surface3d const *surface0 = &surfaces[edge->surface_indices[0]];
				surface3d const *surface1 = &surfaces[edge->surface_indices[1]];

				if (edge->surface_indices[0] < 0 || edge->surface_indices[0] >= surface_count || edge->surface_indices[1] < 0 || edge->surface_indices[1] >= surface_count)
				{
					return false;
				}

				edge->extant = surface0->extant || surface1->extant;

				if (edge->extant && surface0->extant != surface1->extant)
				{
					if (!surface0->extant)
					{
						edge->surface_indices[0] = NONE;
					}
					else
					{
						edge->surface_indices[1] = NONE;
					}

					if (first_boundary_edge_index == NONE)
					{
						first_boundary_edge_index = edge_index;
					}
				}
			}
		}

		match_assert(THIS_FILE, 2574, first_boundary_edge_index!=NONE);

		for (short vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			vertex3d *vertex = &vertices[vertex_index];

			if (vertex->extant)
			{
				short first_good_edge_index = NONE;
				short last_good_edge_index = NONE;
				short edge_index = (short)vertex->edge_index;

				do
				{
					edge3d const *edge = &edges[edge_index];

					match_assert(THIS_FILE, 2596, edge_index>=0 && edge_index<edge_count);
					match_assert(THIS_FILE, 2597, edge->vertex_indices[0]==vertex_index || edge->vertex_indices[1]==vertex_index);

					if (edge->extant)
					{
						if (last_good_edge_index == NONE)
						{
							first_good_edge_index = edge_index;
						}
						else
						{
							edge3d *last_good_edge = &edges[last_good_edge_index];

							last_good_edge->edge_indices[last_good_edge->vertex_indices[0] == vertex_index] = edge_index;
						}

						last_good_edge_index = edge_index;
					}

					edge_index = (short)edge->edge_indices[edge->vertex_indices[0] == vertex_index];
				}
				while (edge_index != vertex->edge_index);

				if (last_good_edge_index == NONE)
				{
					vertex->extant = false;
				}
				else
				{
					edge3d *last_good_edge = &edges[last_good_edge_index];

					vertex->edge_index = first_good_edge_index;
					last_good_edge->edge_indices[last_good_edge->vertex_indices[0] == vertex_index] = first_good_edge_index;
				}
			}
		}

		{
			short new_vertex_index;
			short first_new_edge_index = NONE;
			short last_new_edge_index = NONE;
			short edge_index = first_boundary_edge_index;

			for (new_vertex_index = 0; new_vertex_index < vertex_count; new_vertex_index++)
			{
				if (!vertices[new_vertex_index].extant)
				{
					break;
				}
			}

			if (new_vertex_index >= vertex_count)
			{
				return false;
			}

			do
			{
				edge3d *edge = &edges[edge_index];
				short new_surface_index;
				short new_edge_index;

				match_assert(THIS_FILE, 2665, edge_index>=0 && edge_index<edge_count);
				match_assert(THIS_FILE, 2666, edge->extant);
				match_assert(THIS_FILE, 2667, edge->vertex_indices[0]>=0 && edge->vertex_indices[0]<vertex_count);
				match_assert(THIS_FILE, 2668, edge->vertex_indices[1]>=0 && edge->vertex_indices[1]<vertex_count);
				match_assert(THIS_FILE, 2669, (edge->surface_indices[0]==NONE)!=(edge->surface_indices[1]==NONE));

				for (new_surface_index = 0; new_surface_index < surface_count; new_surface_index++)
				{
					if (!surfaces[new_surface_index].extant)
					{
						break;
					}
				}

				if (new_surface_index >= surface_count)
				{
					return false;
				}

				for (new_edge_index = 0; new_edge_index < edge_count; new_edge_index++)
				{
					if (!edges[new_edge_index].extant)
					{
						break;
					}
				}

				if (new_edge_index >= edge_count)
				{
					return false;
				}

				{
					surface3d *new_surface = &surfaces[new_surface_index];
					vertex3d const *vertex1 = &vertices[edge->vertex_indices[edge->surface_indices[0] != NONE]];
					vertex3d const *vertex2 = &vertices[edge->vertex_indices[edge->surface_indices[1] != NONE]];

					match_assert(THIS_FILE, 2704, vertex1->extant);
					match_assert(THIS_FILE, 2705, vertex1->point_index>=0 && vertex1->point_index<point_count);
					match_assert(THIS_FILE, 2707, vertex2->extant);
					match_assert(THIS_FILE, 2708, vertex2->point_index>=0 && vertex2->point_index<point_count);

					new_surface->extant = true;
					plane3d_from_points(&new_surface->plane, &points[point_index], &points[vertex1->point_index], &points[vertex2->point_index]);
					new_surface->edge_index = edge_index;

					{
						edge3d *new_edge = &edges[new_edge_index];

						new_edge->extant = true;
						new_edge->vertex_indices[0] = edge->vertex_indices[edge->surface_indices[1] != NONE];
						new_edge->vertex_indices[1] = new_vertex_index;
						new_edge->edge_indices[0] = last_new_edge_index;
						new_edge->edge_indices[1] = edge->edge_indices[edge->surface_indices[0] != NONE];
						new_edge->surface_indices[0] = new_surface_index;
						new_edge->surface_indices[1] = NONE;

						edge->edge_indices[edge->surface_indices[0] != NONE] = new_edge_index;
						edge->surface_indices[edge->surface_indices[0] != NONE] = new_surface_index;

						if (last_new_edge_index == NONE)
						{
							first_new_edge_index = new_edge_index;
						}
						else
						{
							edge3d *last_new_edge = &edges[last_new_edge_index];

							last_new_edge->surface_indices[1] = new_surface_index;
						}

						last_new_edge_index = new_edge_index;
						edge_index = (short)new_edge->edge_indices[1];
					}
				}
			}
			while (edge_index != first_boundary_edge_index);

			{
				vertex3d *new_vertex = &vertices[new_vertex_index];

				new_vertex->extant = true;
				new_vertex->point_index = point_index;
				new_vertex->edge_index = first_new_edge_index;
			}

			{
				edge3d *first_new_edge = &edges[first_new_edge_index];
				edge3d *last_new_edge = &edges[last_new_edge_index];

				first_new_edge->edge_indices[0] = last_new_edge_index;
				last_new_edge->surface_indices[1] = first_new_edge->surface_indices[0];
			}
		}
	}

	return true;
}

bool convex_hull3d(short point_count, real_point3d const *points, short vertex_count, vertex3d *vertices, short edge_count, edge3d *edges, short surface_count, surface3d *surfaces)
{
	match_assert(THIS_FILE, 2782, points);
	match_assert(THIS_FILE, 2783, vertices);
	match_assert(THIS_FILE, 2784, edges);
	match_assert(THIS_FILE, 2785, surfaces);

	if (!convex_hull3d_begin(point_count, points, vertex_count, vertices, edge_count, edges, surface_count, surfaces))
	{
		return false;
	}

	for (short point_index = 0; point_index < point_count; point_index++)
	{
		if (!convex_hull3d_expand(point_count, points, vertex_count, vertices, edge_count, edges, surface_count, surfaces, point_index))
		{
			return false;
		}
	}

	return true;
}

bool convex_hull3d_verify(short point_count, real_point3d const *points, short vertex_count, vertex3d const *vertices, short edge_count, edge3d const *edges, short surface_count, surface3d const *surfaces)
{
	return true;
}

bool convex_hull3d_test_point(short point_count, real_point3d const *points, short vertex_count, vertex3d const *vertices, short edge_count, edge3d const *edges, short surface_count, surface3d const *surfaces, real_point3d const *point)
{
	bool inside = true;

	for (short surface_index = 0; surface_index < surface_count; surface_index++)
	{
		surface3d const *surface = &surfaces[surface_index];

		if (surface->extant && plane3d_distance_to_point(&surface->plane, point) > global_convex_hull3d_epsilon)
		{
			inside = false;
			break;
		}
	}

	return inside;
}

bool convex_hull3d_test_vector(short point_count, real_point3d const *points, short vertex_count, vertex3d const *vertices, short edge_count, edge3d const *edges, short surface_count, surface3d const *surfaces, real_point3d const *point, real_vector3d const *vector, real *t_in_reference, real *t_out_reference)
{
	bool hit = true;
	real t_in = k_real_min;
	real t_out = k_real_max;

	for (short surface_index = 0; surface_index < surface_count; surface_index++)
	{
		surface3d const *surface = &surfaces[surface_index];

		if (surface->extant)
		{
			real distance = plane3d_distance_to_point(&surface->plane, point);
			real vector_dot_normal = dot_product3d(vector, &surface->plane.n);

			if (!realcmp(vector_dot_normal, 0.0f))
			{
				real t = -distance / vector_dot_normal;

				if (vector_dot_normal > 0.0f)
				{
					if (t_in < t)
					{
						t_in = t;
					}
				}
				else if (t_out > t)
				{
					t_out = t;
				}

				if (t_in > t_out)
				{
					hit = false;
					break;
				}
			}
			else if (distance > global_convex_hull3d_epsilon)
			{
				hit = false;
				break;
			}
		}
	}

	if (hit)
	{
		if (t_in_reference != NULL)
		{
			*t_in_reference = t_in;
		}

		if (t_out_reference != NULL)
		{
			*t_out_reference = t_out;
		}
	}

	return hit;
}
