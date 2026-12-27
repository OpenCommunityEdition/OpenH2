/*
TEXTURE_ATLAS.CPP

The lightmap textures: the triangles of a section are laid out in charts, the charts are cut into subcharts whose
triangles do not overlap, the light of every pixel is computed, and the subcharts are packed into one bitmap.
*/

/* ---------- headers */

#include "tool/lightmaps/texture_atlas.h"

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "cseries/sort.h"
#include "geometry/geometry_definitions_new.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/parametrized_geometry.h"

#include <algorithm>
#include <queue>

/* ---------- constants */

#define THIS_FILE "lightmaps\\texture_atlas.cpp"

/* The directions in which a box is moved until it meets the bounds or another box. */
enum
{
	_packing_direction_positive_y = 0,
	_packing_direction_negative_y,
	_packing_direction_positive_x,
	_packing_direction_negative_x
};

/* The pixels that no triangle covers are not opaque: they may be used by other subcharts. */
#define PIXEL32_IS_OPAQUE(pixel) (PIXEL32_ALPHA_BITS(pixel) == 0xff000000)

enum
{
	k_empty_subbox_seed_count = 9,
};

/* ---------- types */

struct packable_box
{
	static bool sort_by_area(packable_box const &a, packable_box const &b)
	{
		return a.bounds.x1 - a.bounds.x0 > b.bounds.x1 - b.bounds.x0;
	}

	rectangle2d placed_rectangle() const
	{
		rectangle2d rectangle;

		rectangle.x0 = bounds.x0 + offset.x;
		rectangle.x1 = bounds.x1 + offset.x;
		rectangle.y0 = bounds.y0 + offset.y;
		rectangle.y1 = bounds.y1 + offset.y;

		return rectangle;
	}

	void rotate()
	{
		rectangle2d old_bounds = bounds;

		rotated = !rotated;
		bounds.x1 = bounds.x0 + old_bounds.y1 - old_bounds.y0;
		bounds.y1 = bounds.y0 + old_bounds.x1 - old_bounds.x0;
	}

	bool move(long direction, std::list<packable_box *> *placed_boxes, point2d *bounds);

	rectangle2d bounds;
	point2d offset;
	long chart_index;
	long subchart_index;
	bool rotated;
};

struct s_sorted_triangle_entry
{
	long chart_index;
	long triangle_index;
};

struct s_get_pixel_color_data
{
	std::vector<c_texture_chart_triangle_fragment> fragments;
	real_rectangle2d bounds;
};

struct s_find_neighbor_fragments_helper
{
	/* the fragment beside which the triangle lies, NONE for the first ones */
	long fragment_index;

	long parameterized_triangle_index;
};

/* A vertex of the section can have several places on the texture: one for each subchart it belongs to. */
struct vertex_lookup_datum
{
	long chart_index;
	long subchart_index;
	long parameterized_vertex_index;
	long raw_vertex_index;
};

struct s_textured_lightmap_vertex_info
{
	real_point2d point;
	real_vector3d incident_direction;
	real incident_intensity;
	real_rgb_color color;
};

/* ---------- code */

void c_texture_chart_triangle_fragment::build(long parameterized_triangle_index, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2)
{
	m_parameterized_triangle_index = parameterized_triangle_index;
	m_clipped_point_count = 3;
	m_clipped_points[0] = *p0;
	m_clipped_points[1] = *p1;
	m_clipped_points[2] = *p2;
	m_points[0] = *p0;
	m_points[1] = *p1;
	m_points[2] = *p2;
}

static bool triangles_intersect2d(real_point2d const *triangle0, real_point2d const *triangle1)
{
	real_point2d const *triangles[2];
	short triangle_index;

	triangles[0] = triangle0;
	triangles[1] = triangle1;

	for (triangle_index = 0; triangle_index < 2; triangle_index++)
	{
		real_point2d const *triangle = triangles[triangle_index];
		short edge_index = 0;
		real_point2d const *other_triangle = triangles[!triangle_index];

		for (; edge_index < 3; edge_index++)
		{
			real_vector2d edge_normal;
			real distance;
			short point_index;
			long current_index = edge_index;
			long next_index = edge_index == 2 ? 0 : current_index + 1;

			edge_normal.i = triangle[next_index].y - triangle[current_index].y;
			edge_normal.j = triangle[current_index].x - triangle[next_index].x;
			normalize2d(&edge_normal);
			distance = dot_product2d((real_vector2d const *)&triangle[current_index], &edge_normal);

			for (point_index = 0; point_index < 3; point_index++)
			{
				if (dot_product2d((real_vector2d const *)&other_triangle[point_index], &edge_normal) - distance > _valid_real_epsilon)
				{
					break;
				}
			}

			if (point_index == 3)
			{
				return false;
			}
		}
	}

	return true;
}

bool c_texture_chart_triangle_fragment::clip_by_rectangle(real_rectangle2d const *bounds)
{
	bool result = true;
	c_texture_chart_triangle_fragment storage;
	c_texture_chart_triangle_fragment *fragment_a = this;
	c_texture_chart_triangle_fragment *fragment_b = &storage;
	long side_index;

	for (side_index = 0; result && side_index < 4; side_index++)
	{
		c_texture_chart_triangle_fragment *swap;
		real_plane2d side_plane;

		switch (side_index)
		{
		case 0:
			side_plane.n.i = 1.0f;
			side_plane.n.j = 0.0f;
			side_plane.d = bounds->x1;
			break;
		case 1:
			side_plane.n.i = -1.0f;
			side_plane.n.j = 0.0f;
			side_plane.d = -bounds->x0;
			break;
		case 2:
			side_plane.n.i = 0.0f;
			side_plane.n.j = 1.0f;
			side_plane.d = bounds->y1;
			break;
		case 3:
			side_plane.n.i = 0.0f;
			side_plane.n.j = -1.0f;
			side_plane.d = -bounds->y0;
			break;
		}

		fragment_b->m_clipped_point_count = plane2d_clip_polygon(&side_plane, false, _real_epsilon, fragment_a->m_clipped_point_count, fragment_a->m_clipped_points, k_maximum_clipped_triangle_points, fragment_b->m_clipped_points);
		if (fragment_b->m_clipped_point_count < 3)
		{
			result = false;
		}

		swap = fragment_a;
		fragment_a = fragment_b;
		fragment_b = swap;
	}

	return result;
}

inline bool c_texture_chart_subchart::pixel_is_empty(long x, long y)
{
	bool empty = true;
	long width = m_bounds.x1 - m_bounds.x0;
	long height = m_bounds.y1 - m_bounds.y0;
	long subbox_count = m_empty_subboxes.size();
	long subbox_index;

	if (x < 0 || x >= width || y < 0 || y >= height)
	{
		empty = false;
	}

	for (subbox_index = 0; empty && subbox_index < subbox_count; subbox_index++)
	{
		rectangle2d const *subbox = &m_empty_subboxes[subbox_index];

		if (subbox->x0 <= x && subbox->x1 > x && subbox->y0 <= y && subbox->y1 > y)
		{
			empty = false;
			break;
		}
	}

	if (empty)
	{
		empty = PIXEL32_ALPHA_BITS(m_pixels[x + y * width]) != 0xFF000000;
	}

	return empty;
}

void c_texture_chart::get_flattened_triangle_neighbors(long triangle_index, long *neighbors)
{
	long parameterized_triangle_index;
	c_parameterized_triangle const *parameterized_triangle;
	long edge_index;

	match_assert(THIS_FILE, 358, m_parameterized_geometry);
	match_assert(THIS_FILE, 359, neighbors);

	parameterized_triangle_index = m_triangles[triangle_index].m_parameterized_triangle_index;
	parameterized_triangle = &m_parameterized_geometry->m_triangles[parameterized_triangle_index];

	for (edge_index = 0; edge_index < 3; edge_index++)
	{
		c_parameterized_edge const *parameterized_edge = &m_parameterized_geometry->m_edges[parameterized_triangle->m_edge_indices[edge_index]];
		long neighbor_index = NONE;
		long parameterized_neighbor_index;

		if (parameterized_edge->m_triangle_indices[0] == parameterized_triangle_index)
		{
			parameterized_neighbor_index = parameterized_edge->m_triangle_indices[1];
		}
		else
		{
			match_assert(THIS_FILE, 377, parameterized_edge->m_triangle_indices[1]==parameterized_triangle_index);
			parameterized_neighbor_index = parameterized_edge->m_triangle_indices[0];
		}

		if (parameterized_neighbor_index != NONE)
		{
			neighbor_index = m_flattened_triangle_indices[parameterized_neighbor_index];
		}

		neighbors[edge_index] = neighbor_index;
	}
}

void c_texture_chart::get_packed_triangle_vertices(long triangle_index, real_point2d *points)
{
	c_texture_chart_triangle const *triangle = &m_triangles[triangle_index];
	c_texture_chart_subchart const *subchart;
	long point_index;

	match_assert(THIS_FILE, 443, triangle->m_subchart_index!=NONE);
	match_assert(THIS_FILE, 444, points);

	subchart = &m_subcharts[triangle->m_subchart_index];

	for (point_index = 0; point_index < 3; point_index++)
	{
		points[point_index] = m_vertices[triangle->m_vertex_indices[point_index]].m_point;
	}

	for (point_index = 0; point_index < 3; point_index++)
	{
		points[point_index].x -= subchart->m_real_bounds.x0;
		points[point_index].y -= subchart->m_real_bounds.y0;
	}

	do
	{
		if (subchart->m_rotated)
		{
			long swap_index;

			for (swap_index = 0; swap_index < 3; swap_index++)
			{
				std::swap(points[swap_index].x, points[swap_index].y);
			}
		}

		for (point_index = 0; point_index < 3; point_index++)
		{
			points[point_index].x += subchart->m_packed_bounds.x0;
			points[point_index].y += subchart->m_packed_bounds.y0;
		}

		subchart = subchart->m_parent;
	}
	while (subchart);
}

void c_texture_chart::get_subchart_relative_triangle_vertices(long triangle_index, real_point2d *points)
{
	c_texture_chart_triangle const *triangle = &m_triangles[triangle_index];
	c_texture_chart_subchart const *subchart;

	match_assert(THIS_FILE, 492, triangle->m_subchart_index!=NONE);
	match_assert(THIS_FILE, 493, points);

	subchart = &m_subcharts[triangle->m_subchart_index];

	points[0].x = m_vertices[triangle->m_vertex_indices[0]].m_point.x - subchart->m_real_bounds.x0;
	points[0].y = m_vertices[triangle->m_vertex_indices[0]].m_point.y - subchart->m_real_bounds.y0;
	points[1].x = m_vertices[triangle->m_vertex_indices[1]].m_point.x - subchart->m_real_bounds.x0;
	points[1].y = m_vertices[triangle->m_vertex_indices[1]].m_point.y - subchart->m_real_bounds.y0;
	points[2].x = m_vertices[triangle->m_vertex_indices[2]].m_point.x - subchart->m_real_bounds.x0;
	points[2].y = m_vertices[triangle->m_vertex_indices[2]].m_point.y - subchart->m_real_bounds.y0;
}

/* Unfolds the triangle on the other side of an edge onto the plane of the first one. */
static void place_adjascent_triangle(c_parameterized_geometry const *geometry, long triangle_index, real_point2d const *points, long side_index, long adjascent_triangle_index, real_point2d *adjascent_points, long adjascent_side_index)
{
	c_parameterized_triangle const *triangle = &geometry->m_triangles[triangle_index];
	c_parameterized_triangle const *adjascent_triangle = &geometry->m_triangles[adjascent_triangle_index];
	real scale = geometry->m_edges[triangle->m_edge_indices[side_index]].m_length / geometry->m_edges[adjascent_triangle->m_edge_indices[adjascent_side_index]].m_length;
	bool flipped = false;
	long opposite_vertex_index = (adjascent_side_index + 2) % 3;
	real_point2d dest_transformed_point_2d = geometry->m_vertices[adjascent_triangle->m_vertex_indices[opposite_vertex_index]].m_point;
	real_matrix4x3 source_to_world;
	real_matrix4x3 dest_to_world;
	real_vector2d a;
	real_vector2d b;
	real_point3d dest_transformed_point;
	long pass_index;
	real area;

	vector_from_points2d(&points[0], &points[1], &a);
	vector_from_points2d(&points[0], &points[2], &b);
	area = cross_product2d(&b, &a);
	set_real_point3d(&dest_transformed_point, dest_transformed_point_2d.x, dest_transformed_point_2d.y, 0.0f);

	if (area < _real_epsilon)
	{
		flipped = true;
	}

	for (pass_index = 0; pass_index < 2; pass_index++)
	{
		c_parameterized_triangle const *current_triangle = pass_index ? triangle : adjascent_triangle;
		real_matrix4x3 *current_matrix = pass_index ? &source_to_world : &dest_to_world;
		long index0 = pass_index ? side_index : (adjascent_side_index + 1) % 3;
		long index1 = pass_index ? (side_index + 1) % 3 : adjascent_side_index;
		real_point2d v0_2d = pass_index ? points[index0] : geometry->m_vertices[current_triangle->m_vertex_indices[index0]].m_point;
		real_point2d v1_2d = pass_index ? points[index1] : geometry->m_vertices[current_triangle->m_vertex_indices[index1]].m_point;
		real_point3d v0;
		real_vector3d v0_to_v1;
		real_vector3d up;

		set_real_point3d(&v0, v0_2d.x, v0_2d.y, 0.0f);
		up = *global_up3d;
		if (pass_index && flipped)
		{
			up = *global_down3d;
		}

		set_real_vector3d(&v0_to_v1, v1_2d.x - v0_2d.x, v1_2d.y - v0_2d.y, 0.0f);
		normalize3d(&v0_to_v1);
		matrix4x3_from_point_and_vectors(current_matrix, &v0, &v0_to_v1, &up);
	}

	matrix4x3_inverse_transform_point(&dest_to_world, &dest_transformed_point, &dest_transformed_point);
	dest_transformed_point.x *= scale;
	dest_transformed_point.y *= scale;
	matrix4x3_transform_point(&source_to_world, &dest_transformed_point, &dest_transformed_point);
	set_real_point2d(&dest_transformed_point_2d, dest_transformed_point.x, dest_transformed_point.y);

	adjascent_points[adjascent_side_index] = points[(side_index + 1) % 3];
	adjascent_points[(adjascent_side_index + 1) % 3] = points[side_index];
	adjascent_points[opposite_vertex_index] = dest_transformed_point_2d;
}

void c_texture_atlas::prepare_for_rasterization()
{
	long chart_count = m_charts.size();
	long chart_index;

	for (chart_index = 0; chart_index < chart_count; chart_index++)
	{
		c_texture_chart *chart = &m_charts[chart_index];
		long triangle_count = chart->m_triangles.size();
		long triangle_index;

		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			c_texture_chart_triangle *triangle = &chart->m_triangles[triangle_index];
			real_point2d subchart_relative_vertices[3];

			chart->get_subchart_relative_triangle_vertices(triangle_index, subchart_relative_vertices);
			csmemcpy(triangle->m_subchart_relative_vertices, subchart_relative_vertices, sizeof(subchart_relative_vertices));

			triangle->m_ymin = MIN(subchart_relative_vertices[0].y, MIN(subchart_relative_vertices[1].y, subchart_relative_vertices[2].y));
			triangle->m_ymax = MAX(subchart_relative_vertices[0].y, MAX(subchart_relative_vertices[1].y, subchart_relative_vertices[2].y));

			match_assert(THIS_FILE, 1273, triangle->m_ymin<=subchart_relative_vertices[0].y);
			match_assert(THIS_FILE, 1274, triangle->m_ymin<=subchart_relative_vertices[1].y);
			match_assert(THIS_FILE, 1275, triangle->m_ymin<=subchart_relative_vertices[2].y);
			match_assert(THIS_FILE, 1276, triangle->m_ymax>=subchart_relative_vertices[0].y);
			match_assert(THIS_FILE, 1277, triangle->m_ymax>=subchart_relative_vertices[1].y);
			match_assert(THIS_FILE, 1278, triangle->m_ymax>=subchart_relative_vertices[2].y);
		}
	}
}

static bool compare_sorted_triangle_entries(void const *p1, void const *p2, void const *compare_data)
{
	s_sorted_triangle_entry const *entry1 = (s_sorted_triangle_entry const *)p1;
	s_sorted_triangle_entry const *entry2 = (s_sorted_triangle_entry const *)p2;
	c_texture_atlas const *atlas = (c_texture_atlas const *)compare_data;

	return atlas->m_charts[entry1->chart_index].m_triangles[entry1->triangle_index].m_ymin > atlas->m_charts[entry2->chart_index].m_triangles[entry2->triangle_index].m_ymin;
}

static __forceinline void add_light_to_vertices(s_texture_chart_vertex *const *vertices, c_lightmap_intermediate_vertex const *vertex0, c_lightmap_intermediate_vertex const *vertex1, c_lightmap_intermediate_vertex const *vertex2)
{
	real_plane3d plane;
	real_vector3d normal;
	real_point3d center;
	real_vector3d incident_direction;
	real incident_intensity;
	real_rgb_color radiance;
	long index;

	plane3d_from_points(&plane, &vertex0->m_position, &vertex1->m_position, &vertex2->m_position);
	normal = plane.n;

	add_vectors3d((real_vector3d const *)&vertex0->m_position, (real_vector3d const *)&vertex1->m_position, (real_vector3d *)&center);
	add_vectors3d((real_vector3d const *)&center, (real_vector3d const *)&vertex2->m_position, (real_vector3d *)&center);
	scale_vector3d((real_vector3d const *)&center, 1.0f / 3.0f, (real_vector3d *)&center);

	compute_incident_radiosity_at_point(&center, &normal, &incident_direction, &incident_intensity);
	scale_vector3d(&incident_direction, incident_intensity, &incident_direction);
	compute_dynamic_direct_radiance_at_point(&center, &normal, &radiance);

	for (index = 0; index < 3; index++)
	{
		s_texture_chart_vertex *vertex = vertices[index];

		add_vectors3d(&vertex->m_incident_direction, &incident_direction, &vertex->m_incident_direction);
		add_real_rgb_colors(&vertex->m_color, &radiance, &vertex->m_color);
		vertex->m_sample_count++;
	}

	/* original bugs: the point near the first vertex is taken for all three, and the light of the center is scaled again instead of the new one */
	for (index = 0; index < 3; index++)
	{
		s_texture_chart_vertex *vertex;
		real_vector3d center_to_vertex;
		real_point3d point;
		real_vector3d vertex_incident_direction;
		real vertex_incident_intensity;

		vector_from_points3d(&center, &vertex0->m_position, &center_to_vertex);
		point_from_line3d(&center, &center_to_vertex, 0.75f, &point);
		compute_incident_radiosity_at_point(&point, &normal, &vertex_incident_direction, &vertex_incident_intensity);
		scale_vector3d(&incident_direction, incident_intensity, &incident_direction);
		vertex = vertices[index];
		add_vectors3d(&vertex->m_incident_direction, &vertex_incident_direction, &vertex->m_incident_direction);
		vertex->m_sample_count++;
	}
}

void c_texture_atlas::compute_per_vertex_info()
{
	long chart_count = m_charts.size();
	long chart_index;

	for (chart_index = 0; chart_index < chart_count; chart_index++)
	{
		c_texture_chart *chart = &m_charts[chart_index];
		long vertex_count = chart->m_vertices.size();
		long triangle_count = chart->m_triangles.size();
		long triangle_index;
		long vertex_index;

		for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			s_texture_chart_vertex *vertex = &chart->m_vertices[vertex_index];

			vertex->m_sample_count = 0;
			vertex->m_incident_direction = *global_zero_vector3d;
			vertex->m_color = *global_real_rgb_black;
		}

		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			c_texture_chart_triangle const *triangle = &chart->m_triangles[triangle_index];
			s_texture_chart_vertex *vertices[3];
			c_parameterized_vertex const *parameterized_vertices[3];
			long intermediate_vertex_indices[3];
			c_lightmap_intermediate_vertex const *intermediate_vertices[3];
			long index;

			for (index = 0; index < 3; index++)
			{
				vertices[index] = &chart->m_vertices[triangle->m_vertex_indices[index]];
			}

			for (index = 0; index < 3; index++)
			{
				parameterized_vertices[index] = &m_parameterized_geometry->m_vertices[vertices[index]->m_parameterized_vertex_index];
			}

			for (index = 0; index < 3; index++)
			{
				intermediate_vertex_indices[index] = parameterized_vertices[index]->m_intermediate_vertex_index;
			}

			for (index = 0; index < 3; index++)
			{
				intermediate_vertices[index] = &m_parameterized_geometry->m_intermediate_geometry->m_vertices[intermediate_vertex_indices[index]];
			}

			add_light_to_vertices(vertices, intermediate_vertices[0], intermediate_vertices[1], intermediate_vertices[2]);
		}

		for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			s_texture_chart_vertex *vertex = &chart->m_vertices[vertex_index];

			scale_vector3d(&vertex->m_incident_direction, 1.0f / vertex->m_sample_count, &vertex->m_incident_direction);
			vertex->m_incident_intensity = normalize3d(&vertex->m_incident_direction);

			scale_real_rgb_color(&vertex->m_color, 1.0f / (vertex->m_sample_count / 2), &vertex->m_color);
			radiance_to_color(&vertex->m_color, &vertex->m_color);
			vertex->m_color.red = PIN(vertex->m_color.red, 0.0f, 1.0f);
			vertex->m_color.green = PIN(vertex->m_color.green, 0.0f, 1.0f);
			vertex->m_color.blue = PIN(vertex->m_color.blue, 0.0f, 1.0f);
		}
	}
}

bool packable_box::move(long direction, std::list<packable_box *> *placed_boxes, point2d *bounds)
{
	std::vector<packable_box *> intersecting_boxes;
	rectangle2d initial_box = placed_rectangle();
	rectangle2d expanded_box = initial_box;
	std::list<packable_box *>::iterator iter;
	long distance;
	point2d displacement_vector;

	switch (direction)
	{
	case _packing_direction_positive_y:
		distance = bounds->y - initial_box.y1;
		expanded_box.y1 = bounds->y;
		break;
	case _packing_direction_negative_y:
		distance = -initial_box.y0;
		expanded_box.y0 = 0;
		break;
	case _packing_direction_positive_x:
		distance = bounds->x - initial_box.x1;
		expanded_box.x1 = bounds->x;
		break;
	case _packing_direction_negative_x:
		distance = -initial_box.x0;
		expanded_box.x0 = 0;
		break;
	default:
		match_unreachable(THIS_FILE, 880);
	}

	for (iter = placed_boxes->begin(); iter != placed_boxes->end(); ++iter)
	{
		rectangle2d box_rectangle = (*iter)->placed_rectangle();

		if (MAX(box_rectangle.x0, expanded_box.x0) < MIN(box_rectangle.x1, expanded_box.x1) && MAX(box_rectangle.y0, expanded_box.y0) < MIN(box_rectangle.y1, expanded_box.y1))
		{
			switch (direction)
			{
			case _packing_direction_positive_y:
				distance = MIN(distance, box_rectangle.y0 - initial_box.y1);
				break;
			case _packing_direction_negative_y:
				distance = MAX(distance, box_rectangle.y1 - initial_box.y0);
				break;
			case _packing_direction_positive_x:
				distance = MIN(distance, box_rectangle.x0 - initial_box.x1);
				break;
			case _packing_direction_negative_x:
				distance = MAX(distance, box_rectangle.x1 - initial_box.x0);
				break;
			default:
				match_unreachable(THIS_FILE, 910);
			}
		}
	}

	if (distance == 0)
	{
		return false;
	}

	displacement_vector.x = 0;
	displacement_vector.y = 0;
	switch (direction)
	{
	case _packing_direction_positive_y:
	case _packing_direction_negative_y:
		displacement_vector.y = distance;
		break;
	case _packing_direction_positive_x:
	case _packing_direction_negative_x:
		displacement_vector.x = distance;
		break;
	default:
		match_unreachable(THIS_FILE, 934);
	}
	offset.x += displacement_vector.x;
	offset.y += displacement_vector.y;

	return true;
}

/* Drops the boxes one after the other into the corner of a rectangle: from the right to the left, and up as long as there is room. */
static void pack_boxes(point2d *bounds, std::list<packable_box *> *boxes, std::list<packable_box *> *placed_boxes)
{
	while (true)
	{
		std::list<packable_box *>::iterator best_box = boxes->end();
		long pass_index;

		for (pass_index = 0; pass_index < 2 && best_box == boxes->end(); pass_index++)
		{
			std::list<packable_box *>::iterator current_box;

			for (current_box = boxes->begin(); current_box != boxes->end(); ++current_box)
			{
				packable_box box = **current_box;
				rectangle2d final_box_location;
				point2d initial_box_location;
				bool moved_x;
				bool moved_y;

				if (pass_index == 1)
				{
					box.rotate();
				}

				initial_box_location.x = bounds->x;
				initial_box_location.y = 0;
				box.offset.x = initial_box_location.x - box.bounds.x0;
				box.offset.y = initial_box_location.y - box.bounds.y0;

				do
				{
					moved_x = box.move(_packing_direction_negative_x, placed_boxes, bounds);
					moved_y = box.move(_packing_direction_positive_y, placed_boxes, bounds);
				}
				while (moved_y || moved_x);

				final_box_location = box.placed_rectangle();
				if (final_box_location.x0 >= 0 && final_box_location.x1 <= bounds->x && final_box_location.y0 >= 0 && final_box_location.y1 <= bounds->y)
				{
					**current_box = box;
					best_box = current_box;
					break;
				}
			}
		}

		if (best_box == boxes->end())
		{
			break;
		}

		placed_boxes->push_back(*best_box);
		boxes->erase(best_box);
	}
}

long c_texture_atlas::rasterize(long bitmap_group_index)
{
	long chart_count = m_charts.size();
	long bitmap_index;

	if (bitmap_group_index != NONE)
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
		long width = (long)m_width;
		long height = (long)m_height;

		bitmap_index = bitmap_group_add_bitmap(bitmap_group, (short)width, (short)height, 1, _bitmap_type_2d, _bitmap_format_a8r8g8b8, 0);
		if (bitmap_index != NONE)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);

			for (long y = 0; y < height; y++)
			{
				for (long x = 0; x < width; x++)
				{
					bool odd = ((x + y) & 1) != 0;

					*(unsigned long *)bitmap_2d_address(bitmap, (short)x, (short)y, 0) = odd ? 0x00804040 : 0x00808040;
				}
			}

			for (long chart_index = 0; chart_index < chart_count; chart_index++)
			{
				c_texture_chart *chart = &m_charts[chart_index];
				long subchart_count = chart->m_subcharts.size();

				for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
				{
					c_texture_chart_subchart *subchart = &chart->m_subcharts[subchart_index];
					c_texture_chart_subchart *parent = subchart;
					std::vector<unsigned long> rotated_pixels;
					long subchart_height = subchart->m_bounds.y1 - subchart->m_bounds.y0;
					long subchart_width = subchart->m_bounds.x1 - subchart->m_bounds.x0;
					point2d subchart_origin;
					bool rotated;

					subchart_origin.x = 0;
					subchart_origin.y = 0;
					rotated = false;
					do
					{
						rotated ^= parent->m_rotated;
						if (parent->m_rotated)
						{
							short swap = subchart_origin.x;

							subchart_origin.x = subchart_origin.y;
							subchart_origin.y = swap;
						}
						subchart_origin.x = (short)(subchart_origin.x + parent->m_packed_bounds.x0);
						subchart_origin.y = (short)(subchart_origin.y + parent->m_packed_bounds.y0);
						parent = parent->m_parent;
					}
					while (parent);

					for (long y = 0; y < subchart_height; y++)
					{
						for (long x = 0; x < subchart_width; x++)
						{
							unsigned long pixel = subchart->m_pixels[y * subchart_width + x];
							unsigned long *destination;

							if (rotated)
							{
								destination = (unsigned long *)bitmap_2d_address(bitmap, (short)(y + subchart_origin.x), (short)(x + subchart_origin.y), 0);
							}
							else
							{
								destination = (unsigned long *)bitmap_2d_address(bitmap, (short)(x + subchart_origin.x), (short)(y + subchart_origin.y), 0);
							}

							if (PIXEL32_IS_OPAQUE(pixel))
							{
								*destination = pixel;
							}
							else if (!PIXEL32_IS_OPAQUE(*destination))
							{
								((byte *)destination)[3] = 0x80;
							}
						}
					}
				}
			}
		}
	}

	return bitmap_index;
}

void c_texture_chart_subchart::compute_bounds(c_texture_chart const *chart)
{
	long triangle_count = m_triangle_indices.size();
	long index;

	m_real_bounds = *global_null_rectangle2d;

	for (index = 0; index < triangle_count; index++)
	{
		c_texture_chart_triangle const *triangle = &chart->m_triangles[m_triangle_indices[index]];
		long vertex_index;

		for (vertex_index = 0; vertex_index < 3; vertex_index++)
		{
			real_rectangle2d_enclose_point(&m_real_bounds, &chart->m_vertices[triangle->m_vertex_indices[vertex_index]].m_point);
		}
	}

	m_bounds.x0 = (short)(floor(m_real_bounds.x0) - 2.0);
	m_bounds.x1 = (short)(ceil(m_real_bounds.x1) + 2.0);
	m_bounds.y0 = (short)(floor(m_real_bounds.y0) - 2.0);
	m_bounds.y1 = (short)(ceil(m_real_bounds.y1) + 2.0);

	m_real_bounds.x0 = m_bounds.x0;
	m_real_bounds.x1 = m_bounds.x1;
	m_real_bounds.y0 = m_bounds.y0;
	m_real_bounds.y1 = m_bounds.y1;

	m_pixels.resize((m_bounds.x1 - m_bounds.x0) * (m_bounds.y1 - m_bounds.y0), 0);
}

/* Grows the fragments of a pixel by the triangles around them, as far as they reach into its bounds. */
void c_texture_atlas::find_neighbor_fragments(s_get_pixel_color_data *data)
{
	c_lightmap_intermediate_geometry *intermediate_geometry = m_parameterized_geometry->m_intermediate_geometry;
	std::vector<s_find_neighbor_fragments_helper> helpers;
	long fragment_count = data->fragments.size();
	long helper_index;
	long index;

	helpers.reserve(10);

	for (index = 0; index < fragment_count; index++)
	{
		s_find_neighbor_fragments_helper helper;

		helper.fragment_index = NONE;
		helper.parameterized_triangle_index = data->fragments[index].m_parameterized_triangle_index;
		helpers.push_back(helper);
	}

	for (index = 0; index < fragment_count; index++)
	{
		long intermediate_triangle_index = m_parameterized_geometry->m_triangles[data->fragments[index].m_parameterized_triangle_index].m_intermediate_triangle_index;
		long helper_count = helpers.size();
		long neighbor_indices[3];
		long neighbor_index;

		intermediate_geometry->get_triangle_neighbors(intermediate_triangle_index, neighbor_indices);

		for (neighbor_index = 0; neighbor_index < 3; neighbor_index++)
		{
			if (neighbor_indices[neighbor_index] != NONE)
			{
				long parameterized_triangle_index = m_parameterized_geometry->m_intermediate_triangle_triangle_indices[neighbor_indices[neighbor_index]];

				for (helper_index = 0; helper_index < helper_count; helper_index++)
				{
					if (helpers[helper_index].parameterized_triangle_index == parameterized_triangle_index)
					{
						break;
					}
				}

				if (helper_index == helper_count && m_parameterized_geometry->m_triangles[parameterized_triangle_index].m_valid)
				{
					s_find_neighbor_fragments_helper helper;

					helper.fragment_index = index;
					helper.parameterized_triangle_index = parameterized_triangle_index;
					helpers.push_back(helper);
				}
			}
		}
	}

	for (long pending_helper_index = fragment_count; pending_helper_index < helpers.size(); pending_helper_index++)
	{
		long helper_count = helpers.size();
		c_texture_chart_triangle_fragment const *fragment = &data->fragments[helpers[pending_helper_index].fragment_index];
		long triangle_index = fragment->m_parameterized_triangle_index;
		long intermediate_triangle_index = m_parameterized_geometry->m_triangles[triangle_index].m_intermediate_triangle_index;
		c_lightmap_intermediate_triangle const *intermediate_triangle = &intermediate_geometry->m_triangles[intermediate_triangle_index];
		long adjascent_triangle_index = helpers[pending_helper_index].parameterized_triangle_index;
		long adjascent_intermediate_triangle_index = m_parameterized_geometry->m_triangles[adjascent_triangle_index].m_intermediate_triangle_index;
		c_lightmap_intermediate_triangle const *adjascent_intermediate_triangle = &intermediate_geometry->m_triangles[adjascent_intermediate_triangle_index];

		if (adjascent_intermediate_triangle->m_valid)
		{
			c_texture_chart_triangle_fragment new_fragment;
			real_point2d points[3];
			long shared_side_index;
			long adjascent_shared_side_index;
			long pass_index;

			for (pass_index = 0; pass_index < 2; pass_index++)
			{
				long this_triangle_index = pass_index ? adjascent_intermediate_triangle_index : intermediate_triangle_index;
				long other_triangle_index = pass_index ? intermediate_triangle_index : adjascent_intermediate_triangle_index;
				c_lightmap_intermediate_triangle const *this_triangle = pass_index ? adjascent_intermediate_triangle : intermediate_triangle;
				long *result = pass_index ? &adjascent_shared_side_index : &shared_side_index;
				long side_index;

				for (side_index = 0; side_index < k_edges_per_triangle_count; side_index++)
				{
					long edge_designator = this_triangle->m_edge_designators[side_index];

					match_assert(THIS_FILE, 692, edge_designator!=NONE);

					long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);

					if (intermediate_geometry->other_triangle_index_from_edge(edge_index, this_triangle_index, TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator)) == other_triangle_index)
					{
						*result = side_index;
						break;
					}
				}

				match_assert(THIS_FILE, 706, side_index!=k_edges_per_triangle_count);
			}

			place_adjascent_triangle(m_parameterized_geometry, triangle_index, fragment->m_points, shared_side_index, adjascent_triangle_index, points, adjascent_shared_side_index);
			new_fragment.build(adjascent_triangle_index, &points[0], &points[1], &points[2]);

			if (new_fragment.clip_by_rectangle(&data->bounds))
			{
				long new_fragment_index = data->fragments.size();
				long new_intermediate_triangle_index = m_parameterized_geometry->m_triangles[new_fragment.m_parameterized_triangle_index].m_intermediate_triangle_index;
				long neighbor_indices[3];
				long neighbor_index;

				data->fragments.push_back(new_fragment);
				intermediate_geometry->get_triangle_neighbors(new_intermediate_triangle_index, neighbor_indices);

				for (neighbor_index = 0; neighbor_index < 3; neighbor_index++)
				{
					if (neighbor_indices[neighbor_index] != NONE)
					{
						long parameterized_triangle_index = m_parameterized_geometry->m_intermediate_triangle_triangle_indices[neighbor_indices[neighbor_index]];

						for (helper_index = 0; helper_index < helper_count; helper_index++)
						{
							if (helpers[helper_index].parameterized_triangle_index == parameterized_triangle_index)
							{
								break;
							}
						}

						if (helper_index == helper_count)
						{
							s_find_neighbor_fragments_helper helper;

							helper.fragment_index = new_fragment_index;
							helper.parameterized_triangle_index = parameterized_triangle_index;
							helpers.push_back(helper);
						}
					}
				}
			}
		}
	}
}

void c_texture_atlas::pack(long unused)
{
	std::vector<packable_box> boxes;
	std::list<packable_box *> texture_boxes;
	long chart_count = m_charts.size();

	for (long chart_index = 0; chart_index < chart_count; chart_index++)
	{
		c_texture_chart *chart = &m_charts[chart_index];
		long subchart_count = chart->m_subcharts.size();

		for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
		{
			c_texture_chart_subchart *subchart = &chart->m_subcharts[subchart_index];
			rectangle2d box_bounds = subchart->m_bounds;
			bool rotated = false;
			real area = real_rectangle2d_area(&subchart->m_real_bounds);
			packable_box box;

			/* the wide ones lie */
			if (box_bounds.y1 - box_bounds.y0 > box_bounds.x1 - box_bounds.x0)
			{
				box_bounds.x1 = (short)(subchart->m_real_bounds.y1 - subchart->m_real_bounds.y0 + subchart->m_real_bounds.x0);
				box_bounds.y1 = (short)(subchart->m_real_bounds.x1 - subchart->m_real_bounds.x0 + subchart->m_real_bounds.y0);
				rotated = true;
			}

			box.bounds = box_bounds;
			box.chart_index = chart_index;
			box.subchart_index = subchart_index;
			box.rotated = rotated;
			boxes.push_back(box);
		}
	}

	std::sort(boxes.begin(), boxes.end(), packable_box::sort_by_area);

	long box_count = boxes.size();
	for (long box_index = 0; box_index < box_count; box_index++)
	{
		texture_boxes.push_back(&boxes[box_index]);
	}

	/* small subcharts go into the empty places of large ones */
	for (std::list<packable_box *>::iterator iterator = texture_boxes.begin(); iterator != texture_boxes.end(); ++iterator)
	{
		c_texture_chart_subchart *subchart = &m_charts[(*iterator)->chart_index].m_subcharts[(*iterator)->subchart_index];
		long subbox_count = subchart->m_empty_subboxes.size();

		for (long subbox_index = 0; subbox_index < subbox_count; subbox_index++)
		{
			rectangle2d const *subbox = &subchart->m_empty_subboxes[subbox_index];
			std::list<packable_box *> working_boxes;
			std::list<packable_box *> packed_boxes;
			point2d box_size;

			box_size.x = subbox->x1 - subbox->x0;
			box_size.y = subbox->y1 - subbox->y0;

			for (std::list<packable_box *>::iterator box_iterator = texture_boxes.begin(); box_iterator != texture_boxes.end(); ++box_iterator)
			{
				if (*box_iterator != *iterator)
				{
					working_boxes.push_back(*box_iterator);
				}
			}

			pack_boxes(&box_size, &working_boxes, &packed_boxes);

			if (packed_boxes.size() != 0)
			{
				for (std::list<packable_box *>::iterator box_iterator = packed_boxes.begin(); box_iterator != packed_boxes.end(); ++box_iterator)
				{
					packable_box *box = *box_iterator;
					c_texture_chart_subchart *placed_subchart = &m_charts[box->chart_index].m_subcharts[box->subchart_index];
					rectangle2d packed_bounds;

					packed_bounds.x0 = box->bounds.x0 + box->offset.x;
					packed_bounds.x1 = box->bounds.x1 + box->offset.x;
					packed_bounds.y0 = box->bounds.y0 + box->offset.y;
					packed_bounds.y1 = box->bounds.y1 + box->offset.y;
					packed_bounds.x0 += subbox->x0;
					packed_bounds.x1 += subbox->x0;
					packed_bounds.y0 += subbox->y0;
					packed_bounds.y1 += subbox->y0;

					placed_subchart->m_packed_bounds.x0 = packed_bounds.x0;
					placed_subchart->m_packed_bounds.x1 = packed_bounds.x1;
					placed_subchart->m_packed_bounds.y0 = packed_bounds.y0;
					placed_subchart->m_packed_bounds.y1 = packed_bounds.y1;
					placed_subchart->m_rotated = box->rotated;
					placed_subchart->m_parent = subchart;
					texture_boxes.remove(box);
				}
			}
		}
	}

	{
		point2d texture_attempt;

		texture_attempt.x = 8;
		texture_attempt.y = 8;

		while (true)
		{
			std::list<packable_box *> working_boxes;
			std::list<packable_box *> packed_boxes;

			for (std::list<packable_box *>::iterator iterator = texture_boxes.begin(); iterator != texture_boxes.end(); ++iterator)
			{
				working_boxes.push_back(*iterator);
			}

			pack_boxes(&texture_attempt, &working_boxes, &packed_boxes);

			if (working_boxes.size() == 0)
			{
				m_width = texture_attempt.x;
				m_height = texture_attempt.y;
				break;
			}

			if (texture_attempt.x > texture_attempt.y)
			{
				texture_attempt.y *= 2;
			}
			else if (texture_attempt.x < texture_attempt.y)
			{
				texture_attempt.x *= 2;
			}
			else
			{
				texture_attempt.y *= 2;
			}
		}
	}

	if (m_width > 4096.0f || m_height > 4096.0f)
	{
		error(_error_immediate, "atlas tried to build a %dx%d texture - this is too big!\nlower luminels per world unit", (long)m_width, (long)m_height);
	}

	for (std::list<packable_box *>::iterator iterator = texture_boxes.begin(); iterator != texture_boxes.end(); ++iterator)
	{
		packable_box const *box = *iterator;
		rectangle2d packed_bounds;
		rectangle2d const *box_bounds = &box->bounds;

		packed_bounds.x0 = box_bounds->x0 + box->offset.x;
		packed_bounds.x1 = box_bounds->x1 + box->offset.x;
		packed_bounds.y0 = box_bounds->y0 + box->offset.y;
		packed_bounds.y1 = box_bounds->y1 + box->offset.y;

		m_charts[box->chart_index].m_subcharts[box->subchart_index].m_packed_bounds.x0 = packed_bounds.x0;
		m_charts[box->chart_index].m_subcharts[box->subchart_index].m_packed_bounds.x1 = packed_bounds.x1;
		m_charts[box->chart_index].m_subcharts[box->subchart_index].m_packed_bounds.y0 = packed_bounds.y0;
		m_charts[box->chart_index].m_subcharts[box->subchart_index].m_packed_bounds.y1 = packed_bounds.y1;
		m_charts[box->chart_index].m_subcharts[box->subchart_index].m_rotated = box->rotated;
	}
}

/* Cuts the subchart down to the rows and columns that hold light. */
void c_texture_chart_subchart::adjust(long y0, long y1, long x0, long x1)
{
	long old_width = m_bounds.x1 - m_bounds.x0;
	long old_height = m_bounds.y1 - m_bounds.y0;
	long new_width = x1 - x0 + 1;
	long new_height = y1 - y0 + 1;

	if (old_width != new_width || old_height != new_height)
	{
		std::vector<unsigned long> old_pixels = m_pixels;
		long x;
		long y;

		m_pixels.resize(new_height * new_width, 0);

		for (y = 0; y < new_height; y++)
		{
			for (x = 0; x < new_width; x++)
			{
				m_pixels[x + y * new_width] = old_pixels[x + x0 + (y + y0) * old_width];
			}
		}

		m_bounds.x0 += (short)x0;
		m_bounds.y0 += (short)y0;
		m_bounds.x1 += (short)(x1 - old_width + 1);
		m_bounds.y1 += (short)(y1 - old_height + 1);

		m_real_bounds.x0 = m_bounds.x0;
		m_real_bounds.y0 = m_bounds.y0;
		m_real_bounds.x1 = m_bounds.x1;
		m_real_bounds.y1 = m_bounds.y1;
	}
}

/* Grows a box from each of nine points of the subchart, then from the middles of the sides of the boxes that it found. */
void c_texture_chart_subchart::find_empty_subboxes()
{
	long width = m_bounds.x1 - m_bounds.x0;
	long height = m_bounds.y1 - m_bounds.y0;
	point2d temp_test_points[k_empty_subbox_seed_count];

	temp_test_points[0].x = 0;
	temp_test_points[0].y = 0;
	temp_test_points[1].x = (short)(width - 1);
	temp_test_points[1].y = 0;
	temp_test_points[2].x = (short)(width - 1);
	temp_test_points[2].y = (short)(height - 1);
	temp_test_points[3].x = 0;
	temp_test_points[3].y = (short)(height - 1);
	temp_test_points[4].x = (short)(width / 2);
	temp_test_points[4].y = (short)(height / 2);
	temp_test_points[5].x = (short)(width / 2);
	temp_test_points[5].y = 0;
	temp_test_points[6].x = (short)(width - 1);
	temp_test_points[6].y = (short)(height / 2);
	temp_test_points[7].x = (short)(width / 2);
	temp_test_points[7].y = (short)(height - 1);
	temp_test_points[8].x = 0;
	temp_test_points[8].y = (short)(height / 2);

	std::vector<point2d> test_points;
	unsigned long index;

	for (index = 0; index < k_empty_subbox_seed_count; index++)
	{
		test_points.push_back(temp_test_points[index]);
	}

	for (index = 0; index < test_points.size(); index++)
	{
		short seed_y = test_points[index].y;
		short seed_x = test_points[index].x;

		if (pixel_is_empty(seed_x, seed_y))
		{
			rectangle2d curr_box;
			point2d below;
			point2d above;
			point2d left;
			point2d right;
			bool grown;
			long x;
			long y;

			curr_box.x0 = seed_x;
			curr_box.y0 = seed_y;
			curr_box.x1 = seed_x + 1;
			curr_box.y1 = seed_y + 1;

			do
			{
				grown = false;

				for (y = curr_box.y0; y < curr_box.y1; y++)
				{
					if (!pixel_is_empty(curr_box.x1, y))
					{
						break;
					}
				}
				if (y == curr_box.y1)
				{
					curr_box.x1++;
					grown = true;
				}

				for (y = curr_box.y0; y < curr_box.y1; y++)
				{
					if (!pixel_is_empty(curr_box.x0 - 1, y))
					{
						break;
					}
				}
				if (y == curr_box.y1)
				{
					curr_box.x0--;
					grown = true;
				}

				for (x = curr_box.x0; x < curr_box.x1; x++)
				{
					if (!pixel_is_empty(x, curr_box.y1))
					{
						break;
					}
				}
				if (x == curr_box.x1)
				{
					curr_box.y1++;
					grown = true;
				}

				for (x = curr_box.x0; x < curr_box.x1; x++)
				{
					if (!pixel_is_empty(x, curr_box.y0 - 1))
					{
						break;
					}
				}
				if (x == curr_box.x1)
				{
					curr_box.y0--;
					grown = true;
				}
			}
			while (grown);

			m_empty_subboxes.push_back(curr_box);

			above.x = (curr_box.x0 + curr_box.x1) / 2;
			above.y = curr_box.y1;
			below.x = (curr_box.x0 + curr_box.x1) / 2;
			below.y = curr_box.y0 - 1;
			right.x = curr_box.x1;
			right.y = (curr_box.y0 + curr_box.y1) / 2;
			left.x = curr_box.x0 - 1;
			left.y = (curr_box.y0 + curr_box.y1) / 2;
			test_points.push_back(above);
			test_points.push_back(below);
			test_points.push_back(right);
			test_points.push_back(left);

			/* mark the pixels as used, with an alpha that shows the box in the bitmap */
			{
				byte box_alphas[] = { 0x40, 0x60, 0xa0, 0xc0, 0xdc };
				byte alpha = box_alphas[m_empty_subboxes.size() % NUMBEROF(box_alphas)];

				for (y = curr_box.y0; y < curr_box.y1; y++)
				{
					for (x = curr_box.x0; x < curr_box.x1; x++)
					{
						m_pixels[y * width + x] = alpha << 24;
					}
				}
			}
		}
	}
}

/* The mean light of a grid of points in the pixel. */
unsigned long c_texture_atlas::get_pixel_color(real_point2d const *point, std::list<s_sorted_triangle_entry *> *active_triangles)
{
	s_get_pixel_color_data data;
	std::list<s_sorted_triangle_entry *>::iterator iterator = active_triangles->begin();
	unsigned long pixel;

	data.bounds.x0 = point->x - 1.0f;
	data.bounds.x1 = point->x + 1.0f;
	data.bounds.y0 = point->y - 1.0f;
	data.bounds.y1 = point->y + 1.0f;

	for (; iterator != active_triangles->end(); ++iterator)
	{
		c_texture_chart_triangle const *triangle = &m_charts[(*iterator)->chart_index].m_triangles[(*iterator)->triangle_index];

		if (triangle->m_parameterized_triangle_index >= 0 &&
			triangle->m_parameterized_triangle_index < m_parameterized_geometry->m_triangles.size() &&
			m_parameterized_geometry->m_triangles[triangle->m_parameterized_triangle_index].m_valid)
		{
			c_texture_chart_triangle_fragment new_fragment;
			c_texture_chart_triangle_fragment *fragment;

			data.fragments.push_back(new_fragment);
			fragment = &data.fragments[data.fragments.size() - 1];
			fragment->build(triangle->m_parameterized_triangle_index, &triangle->m_subchart_relative_vertices[0], &triangle->m_subchart_relative_vertices[1], &triangle->m_subchart_relative_vertices[2]);
			if (!fragment->clip_by_rectangle(&data.bounds))
			{
				data.fragments.pop_back();
			}
		}
	}

	if (data.fragments.empty())
	{
		bool odd = (((long)(point->y - 0.5f) + (long)(point->x - 0.5f)) & 1) != 0;

		pixel = odd ? 0x80804040 : 0x80808040;
	}
	else
	{
		long samples_per_side = global_lightmap_control.pixel_sample_count;
		real half_sample_size = 1.0f / (2 * samples_per_side);
		long sample_count = 0;
		real_rgb_color total_color = *global_real_rgb_black;
		long fragment_count;
		long fragment_index;

		find_neighbor_fragments(&data);
		fragment_count = data.fragments.size();

		for (long y = 0; y < samples_per_side; y++)
		{
			real sample_y = (real)y / samples_per_side + half_sample_size;

			for (long x = 0; x < samples_per_side; x++)
			{
				real sample_x = (real)x / samples_per_side + half_sample_size;
				real_point2d sample_point;
				real u;
				real v;

				sample_point.x = point->x - 0.5f + sample_x;
				sample_point.y = point->y - 0.5f + sample_y;

				for (fragment_index = 0; fragment_index < fragment_count; fragment_index++)
				{
					c_texture_chart_triangle_fragment const *fragment = &data.fragments[fragment_index];

					if (point_in_triangle2d(&sample_point, &fragment->m_points[0], &fragment->m_points[1], &fragment->m_points[2], &u, &v) ||
						point_in_triangle2d(&sample_point, &fragment->m_points[0], &fragment->m_points[2], &fragment->m_points[1], &v, &u))
					{
						real_point3d position;
						real_vector3d geometric_normal;
						real_vector3d normal;
						real_rgb_color color;

						m_parameterized_geometry->get_worldspace_data(fragment->m_parameterized_triangle_index, u, v, &position, &normal, &geometric_normal);
						compute_light_value(&position, &normal, &geometric_normal, &color);
						total_color.red += color.red;
						total_color.green += color.green;
						total_color.blue += color.blue;
						sample_count++;
						break;
					}
				}
			}
		}

		/* the triangles are smaller than the distance of the points: use their centers */
		if (sample_count == 0)
		{
			for (fragment_index = 0; fragment_index < fragment_count; fragment_index++)
			{
				c_texture_chart_triangle_fragment const *fragment = &data.fragments[fragment_index];
				real_point2d center = *global_origin2d;
				real u;
				real v;

				for (long point_index = 0; point_index < fragment->m_clipped_point_count; point_index++)
				{
					center.x += fragment->m_clipped_points[point_index].x;
					center.y += fragment->m_clipped_points[point_index].y;
				}
				center.x /= fragment->m_clipped_point_count;
				center.y /= fragment->m_clipped_point_count;

				if (point_in_triangle2d(&center, &fragment->m_points[0], &fragment->m_points[1], &fragment->m_points[2], &u, &v) ||
					point_in_triangle2d(&center, &fragment->m_points[0], &fragment->m_points[2], &fragment->m_points[1], &v, &u))
				{
					real_point3d position;
					real_vector3d geometric_normal;
					real_vector3d normal;
					real_rgb_color color;

					m_parameterized_geometry->get_worldspace_data(fragment->m_parameterized_triangle_index, u, v, &position, &normal, &geometric_normal);
					compute_light_value(&position, &normal, &geometric_normal, &color);
					total_color.red += color.red;
					total_color.green += color.green;
					total_color.blue += color.blue;
					sample_count++;
				}
			}
		}

		if (sample_count == 0)
		{
			pixel = 0xff0000ff;
		}
		else
		{
			real scale = 1.0f / sample_count;

			total_color.red *= scale;
			total_color.green *= scale;
			total_color.blue *= scale;
			total_color.red = PIN(total_color.red, 0.0f, 1.0f);
			total_color.green = PIN(total_color.green, 0.0f, 1.0f);
			total_color.blue = PIN(total_color.blue, 0.0f, 1.0f);

			pixel = real_rgb_color_to_pixel32(&total_color) | 0xff000000;
		}
	}

	return pixel;
}

void c_texture_atlas::analyze_subcharts()
{
	long chart_count = m_charts.size();
	long chart_index;

	for (chart_index = 0; chart_index < chart_count; chart_index++)
	{
		c_texture_chart *chart = &m_charts[chart_index];
		long subchart_count = chart->m_subcharts.size();
		long subchart_index;

		for (subchart_index = 0; subchart_index < subchart_count; subchart_index++)
		{
			c_texture_chart_subchart *subchart = &chart->m_subcharts[subchart_index];
			long width = subchart->m_bounds.x1 - subchart->m_bounds.x0;
			long height = subchart->m_bounds.y1 - subchart->m_bounds.y0;
			long y0 = 0;
			long y1 = height - 1;
			long x0 = 0;
			long x1 = width - 1;
			long x;
			long y;

			while (true)
			{
				for (x = 0; x < width; x++)
				{
					if (PIXEL32_ALPHA_BITS(subchart->get_pixel(x, y0)) == 0xFF000000)
					{
						break;
					}
				}
				if (x != width)
				{
					break;
				}
				y0++;
			}

			while (true)
			{
				for (x = 0; x < width; x++)
				{
					if (PIXEL32_ALPHA_BITS(subchart->get_pixel(x, y1)) == 0xFF000000)
					{
						break;
					}
				}
				if (x != width)
				{
					break;
				}
				y1--;
			}

			while (true)
			{
				for (y = 0; y < height; y++)
				{
					if (PIXEL32_ALPHA_BITS(subchart->get_pixel(x0, y)) == 0xFF000000)
					{
						break;
					}
				}
				if (y != height)
				{
					break;
				}
				x0++;
			}

			while (true)
			{
				for (y = 0; y < height; y++)
				{
					if (PIXEL32_ALPHA_BITS(subchart->get_pixel(x1, y)) == 0xFF000000)
					{
						break;
					}
				}
				if (y != height)
				{
					break;
				}
				x1--;
			}

			subchart->adjust(y0, y1, x0, x1);
			subchart->find_empty_subboxes();
		}
	}
}

void c_texture_atlas::rasterize_subcharts(long *progress, long total_pixel_count)
{
	long chart_count = m_charts.size();

	prepare_for_rasterization();

	for (long chart_index = 0; chart_index < chart_count; chart_index++)
	{
		c_texture_chart *chart = &m_charts[chart_index];
		long subchart_count = chart->m_subcharts.size();

		for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
		{
			c_texture_chart_subchart *subchart = &chart->m_subcharts[subchart_index];
			std::vector<s_sorted_triangle_entry> sorted_triangles;
			std::list<s_sorted_triangle_entry *> active_triangles;
			long next_triangle_index = 0;
			long triangle_count = subchart->m_triangle_indices.size();
			long height = subchart->m_bounds.y1 - subchart->m_bounds.y0;
			long width = subchart->m_bounds.x1 - subchart->m_bounds.x0;

			sorted_triangles.resize(triangle_count);
			long index_count = subchart->m_triangle_indices.size();
			for (long triangle_index = 0; triangle_index < index_count; triangle_index++)
			{
				long chart_triangle_index = subchart->m_triangle_indices[triangle_index];

				sorted_triangles[triangle_index].chart_index = chart_index;
				sorted_triangles[triangle_index].triangle_index = chart_triangle_index;
			}
			qsort_elements(&sorted_triangles[0], sorted_triangles.size(), sizeof(s_sorted_triangle_entry), compare_sorted_triangle_entries, this);

			for (long y = 0; y < height; y++)
			{
				real row_y = (real)y;
				real center_y;
				real maximum_y = row_y + 1.5f;
				real minimum_y;
				real_point2d point;

				while (next_triangle_index < triangle_count)
				{
					s_sorted_triangle_entry *entry = &sorted_triangles[next_triangle_index];

					if (m_charts[entry->chart_index].m_triangles[entry->triangle_index].m_ymin < maximum_y)
					{
						active_triangles.push_back(entry);
						next_triangle_index++;
					}
					else
					{
						break;
					}
				}

				std::list<s_sorted_triangle_entry *>::iterator iterator = active_triangles.begin();
				center_y = row_y + 0.5f;
				minimum_y = center_y - 1.0f;
				while (iterator != active_triangles.end())
				{
					if (m_charts[(*iterator)->chart_index].m_triangles[(*iterator)->triangle_index].m_ymax < minimum_y)
					{
						iterator = active_triangles.erase(iterator);
					}
					else
					{
						++iterator;
					}
				}

				for (long x = 0; x < width; x++)
				{
					point.x = x + 0.5f;
					point.y = center_y;
					subchart->m_pixels[y * width + x] = get_pixel_color(&point, &active_triangles);
				}

				*progress += width;
				progress_update(*progress, total_pixel_count);
			}
		}
	}
}

/* Floods over the neighbors: a triangle that would cover one of the subchart is left for another one. */
void c_texture_chart::build_subcharts()
{
	std::vector<bool> triangles_visited(m_triangles.size(), false);

	while (true)
	{
		long triangle_count = m_triangles.size();
		long triangle_index;

		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			if (!triangles_visited[triangle_index])
			{
				break;
			}
		}

		if (triangle_index == triangle_count)
		{
			break;
		}

		c_texture_chart_subchart curr_subchart;
		std::queue<long> triangles_to_visit;

		triangles_to_visit.push(triangle_index);
		curr_subchart.m_material_index = m_material_index;
		curr_subchart.m_parent = NULL;
		curr_subchart.m_rotated = false;

		while (!triangles_to_visit.empty())
		{
			c_texture_chart_triangle const *triangle;
			real_point2d curr_triangle_vertices[3];
			long subchart_triangle_count;
			long index;

			triangle_index = triangles_to_visit.front();
			triangles_to_visit.pop();

			subchart_triangle_count = curr_subchart.m_triangle_indices.size();
			triangle = &m_triangles[triangle_index];
			curr_triangle_vertices[0] = m_vertices[triangle->m_vertex_indices[0]].m_point;
			curr_triangle_vertices[1] = m_vertices[triangle->m_vertex_indices[1]].m_point;
			curr_triangle_vertices[2] = m_vertices[triangle->m_vertex_indices[2]].m_point;

			bool fits = true;

			for (index = 0; index < subchart_triangle_count; index++)
			{
				c_texture_chart_triangle const *other_triangle = &m_triangles[curr_subchart.m_triangle_indices[index]];
				real_point2d tested_triangle_vertices[3];

				tested_triangle_vertices[0] = m_vertices[other_triangle->m_vertex_indices[0]].m_point;
				tested_triangle_vertices[1] = m_vertices[other_triangle->m_vertex_indices[1]].m_point;
				tested_triangle_vertices[2] = m_vertices[other_triangle->m_vertex_indices[2]].m_point;

				if (triangles_intersect2d(curr_triangle_vertices, tested_triangle_vertices))
				{
					fits = false;
					break;
				}
			}

			if (fits)
			{
				long neighbor_indices[3];
				long neighbor_index;

				get_flattened_triangle_neighbors(triangle_index, neighbor_indices);
				curr_subchart.m_triangle_indices.push_back(triangle_index);
				m_triangles[triangle_index].m_subchart_index = m_subcharts.size();
				triangles_visited[triangle_index] = true;

				for (neighbor_index = 0; neighbor_index < 3; neighbor_index++)
				{
					long other_triangle_index = neighbor_indices[neighbor_index];

					if (other_triangle_index != NONE && !triangles_visited[other_triangle_index])
					{
						triangles_to_visit.push(other_triangle_index);
					}
				}
			}
		}

		curr_subchart.compute_bounds(this);
		m_subcharts.push_back(curr_subchart);
	}
}

void c_texture_atlas::write_to_tag(geometry_section const *section, structure_lightmap_section *lightmap_section)
{
	long section_vertex_count = section->raw_vertices.count;
	std::vector<std::vector<vertex_lookup_datum> > vertex_lookup;
	std::vector<word> raw_indices;
	std::vector<s_textured_lightmap_vertex_info> vertices;
	std::vector<s_textured_lightmap_vertex_info> added_vertices;
	std::vector<long> raw_vertex_map;
	long last_solid_triangle_index = NONE;
	long chart_count = m_charts.size();
	long chart_index;

	vertices.resize(section_vertex_count);
	vertex_lookup.resize(section_vertex_count);

	for (chart_index = 0; chart_index < chart_count; chart_index++)
	{
		c_texture_chart *chart = &m_charts[chart_index];
		long triangle_count = chart->m_triangles.size();
		long triangle_index;

		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			c_texture_chart_triangle const *triangle = &chart->m_triangles[triangle_index];
			long subchart_index = triangle->m_subchart_index;
			c_lightmap_intermediate_triangle const *intermediate_triangle;
			real_point2d points[3];
			long raw_vertex_indices[3];
			long index;

			chart->get_packed_triangle_vertices(triangle_index, points);
			intermediate_triangle = &chart->m_parameterized_geometry->m_intermediate_geometry->m_triangles[chart->m_parameterized_geometry->m_triangles[triangle->m_parameterized_triangle_index].m_intermediate_triangle_index];
			match_assert(THIS_FILE, 2360, last_solid_triangle_index+1==intermediate_triangle->m_section_solid_triangle_index);
			last_solid_triangle_index++;

			raw_vertex_indices[0] = chart->m_parameterized_geometry->m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[0]].m_section_vertex_index;
			raw_vertex_indices[1] = chart->m_parameterized_geometry->m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[1]].m_section_vertex_index;
			raw_vertex_indices[2] = chart->m_parameterized_geometry->m_intermediate_geometry->m_vertices[intermediate_triangle->m_vertex_indices[2]].m_section_vertex_index;

			for (index = 0; index < 3; index++)
			{
				s_texture_chart_vertex const *vertex = &chart->m_vertices[triangle->m_vertex_indices[index]];
				std::vector<vertex_lookup_datum> &lookup = vertex_lookup[raw_vertex_indices[index]];
				long lookup_count = lookup.size();

				if (lookup_count == 0)
				{
					vertex_lookup_datum datum;
					s_textured_lightmap_vertex_info info;

					datum.chart_index = chart_index;
					datum.subchart_index = subchart_index;
					datum.parameterized_vertex_index = vertex->m_parameterized_vertex_index;
					datum.raw_vertex_index = raw_vertex_indices[index];

					raw_indices.push_back((word)raw_vertex_indices[index]);
					lookup.push_back(datum);

					info.point = points[index];
					info.incident_direction = vertex->m_incident_direction;
					info.incident_intensity = vertex->m_incident_intensity;
					info.color = vertex->m_color;
					vertices[raw_vertex_indices[index]] = info;
				}
				else
				{
					long lookup_index;

					for (lookup_index = 0; lookup_index < lookup_count; lookup_index++)
					{
						vertex_lookup_datum const *datum = &lookup[lookup_index];

						if (datum->chart_index == chart_index
							&& datum->subchart_index == subchart_index
							&& datum->parameterized_vertex_index == vertex->m_parameterized_vertex_index)
						{
							word raw_vertex_index = (word)datum->raw_vertex_index;

							raw_indices.push_back(raw_vertex_index);
							break;
						}
					}

					/* the texture is cut at this vertex: it becomes another one */
					if (lookup_index == lookup_count)
					{
						vertex_lookup_datum datum;
						s_textured_lightmap_vertex_info info;
						long added_vertex_index = raw_vertex_map.size() + section_vertex_count;

						datum.chart_index = chart_index;
						datum.subchart_index = subchart_index;
						datum.parameterized_vertex_index = vertex->m_parameterized_vertex_index;
						datum.raw_vertex_index = added_vertex_index;

						raw_vertex_map.push_back(raw_vertex_indices[index]);
						lookup.push_back(datum);
						raw_indices.push_back((word)added_vertex_index);

						info.point = points[index];
						info.incident_direction = vertex->m_incident_direction;
						info.incident_intensity = vertex->m_incident_intensity;
						info.color = vertex->m_color;
						added_vertices.push_back(info);
					}
				}
			}
		}
	}

	lightmap_section->section_index = m_section_index;
	lightmap_section->type = _structure_lightmap_section_raw;

	if (tag_block_resize(&lightmap_section->section_data, 1))
	{
		structure_lightmap_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&lightmap_section->section_data, 0, structure_lightmap_section_data);

		if (tag_block_resize(&section_data->raw_texcoords, section_vertex_count + added_vertices.size())
			&& tag_block_resize(&section_data->raw_incident_radiosity, section_vertex_count + added_vertices.size())
			&& tag_block_resize(&section_data->raw_fake_direct_illumination, section_vertex_count + added_vertices.size()))
		{
			real_point2d *texcoord = (real_point2d *)section_data->raw_texcoords.address;
			unsigned long *incident_radiosity = (unsigned long *)section_data->raw_incident_radiosity.address;
			word *fake_direct_illumination = (word *)section_data->raw_fake_direct_illumination.address;
			long vertex_index;
			long added_vertex_index;

			for (vertex_index = 0; vertex_index < section_vertex_count; vertex_index++)
			{
				s_textured_lightmap_vertex_info const *info = &vertices[vertex_index];
				unsigned long pixel = real_rgb_color_to_pixel32(&info->color);
				real_vector3d incident_vector;

				*fake_direct_illumination++ = PIXEL32_TO_PIXEL16_1555(pixel);
				scale_vector3d(&info->incident_direction, info->incident_intensity, &incident_vector);
				*incident_radiosity++ = compress_real_vector3d_to_int32_clamp(&incident_vector);
				texcoord->x = info->point.x / m_width;
				texcoord->y = info->point.y / m_height;
				texcoord++;
			}

			for (added_vertex_index = 0; added_vertex_index < added_vertices.size(); added_vertex_index++)
			{
				s_textured_lightmap_vertex_info const *info = &added_vertices[added_vertex_index];
				unsigned long pixel = real_rgb_color_to_pixel32(&info->color);
				real_vector3d incident_vector;

				*fake_direct_illumination++ = PIXEL32_TO_PIXEL16_1555(pixel);
				scale_vector3d(&info->incident_direction, info->incident_intensity, &incident_vector);
				*incident_radiosity++ = compress_real_vector3d_to_int32_clamp(&incident_vector);
				texcoord->x = info->point.x / m_width;
				texcoord->y = info->point.y / m_height;
				texcoord++;
			}
		}

		if (tag_block_resize(&section_data->raw_indices, raw_indices.size()))
		{
			word *section_indices = (word *)section_data->raw_indices.address;

			csmemcpy(section_indices, &raw_indices[0], raw_indices.size() * sizeof(word));
		}

		if (tag_block_resize(&section_data->raw_vertex_map, raw_vertex_map.size()))
		{
			long *section_vertex_map = (long *)section_data->raw_vertex_map.address;

			csmemcpy(section_vertex_map, &raw_vertex_map[0], raw_vertex_map.size() * sizeof(long));
		}
	}
}
