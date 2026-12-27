/*
TEXTURE_ATLAS.CPP

The lightmap textures: the triangles of a section are laid out in charts, the charts are cut into subcharts whose
triangles do not overlap, the light of every pixel is computed, and the subcharts are packed into one bitmap.
*/

/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "tool/lightmaps/texture_atlas.h"
#include "tool/lightmaps/lightmap_light.h"

#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "cseries/sort.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_proxy.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/parametrized_geometry.h"

#include <algorithm>
#include <math.h>
#include <queue>
#include <stdio.h>
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include <stdlib.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\texture_atlas.cpp"

/* The directions in which a box is moved until it meets the bounds or another box. */
enum
{
	_packing_direction_positive_y = 0,
	_packing_direction_negative_y,
	_packing_direction_positive_x,
	_packing_direction_negative_x
};

/* the red of a pixel that no triangle covers */
#define NO_RADIANCE -1.0f

/* the green of a pixel whose samples all lie inside of the geometry: it gets the light of a pixel beside it */
#define SOLID_PIXEL_GREEN 42.0f

/* triangles that are nearer to each other than this many pixels do not go into one subchart */
#define MINIMUM_TRIANGLE_SEPARATION 1.0f

/* a subchart is made smaller as long as the colors of the pixels that become one differ less than this */
#define MAXIMUM_COLOR_DIFFERENCE 0.015625f

#define MAXIMUM_ATLAS_SIZE 1024.0f

enum
{
	k_empty_subbox_seed_count = 9,
	k_sample_offset_count = 17,
	k_pixels_per_smaller_pixel = 2,
	k_neighbor_pixel_count = 8
};

/* ---------- types */

struct packable_box
{
	packable_box(long_rectangle2d const *bounds, long chart_index, long subchart_index, bool rotated)
	{
		this->bounds = *bounds;
		this->chart_index = chart_index;
		this->subchart_index = subchart_index;
		this->rotated = rotated;
	}

	/* the wider ones first */
	static bool sort_by_area(packable_box const &a, packable_box const &b)
	{
		return a.get_width() > b.get_width();
	}

	long get_width() const
	{
		return bounds.x1 - bounds.x0;
	}

	void placed_rectangle(long_rectangle2d *rectangle) const
	{
		rectangle->x0 = bounds.x0 + offset.x;
		rectangle->x1 = bounds.x1 + offset.x;
		rectangle->y0 = bounds.y0 + offset.y;
		rectangle->y1 = bounds.y1 + offset.y;
	}

	void set_location(long_point2d const *location)
	{
		offset.x = location->x - bounds.x0;
		offset.y = location->y - bounds.y0;
	}

	void translate(long_point2d const *displacement)
	{
		offset.x += displacement->x;
		offset.y += displacement->y;
	}

	bool move(long direction, std::list<packable_box *> *placed_boxes, long_point2d *bounds);

	long_rectangle2d bounds;
	long_point2d offset;
	long chart_index;
	long subchart_index;
	bool rotated;
};

struct s_get_pixel_color_data
{
	std::vector<c_texture_chart_triangle_fragment, c_lightmap_allocator<c_texture_chart_triangle_fragment > > fragments;
	real_rectangle2d bounds;
};

/* A triangle of a subchart, sorted by the row where it begins. */
struct s_sorted_triangle_entry
{
	long triangle_index;
};

struct s_find_neighbor_fragments_helper
{
	/* the fragment beside which the triangle lies, NONE for the first ones */
	long fragment_index;

	long parameterized_triangle_index;
};

/* ---------- prototypes */

static void place_adjascent_triangle(c_parameterized_geometry const *geometry, long triangle_index, real_point2d const *points, long side_index, long adjascent_triangle_index, real_point2d *adjascent_points, long adjascent_side_index);
static void pack_boxes(long_point2d *bounds, std::list<packable_box *> *boxes, std::list<packable_box *> *placed_boxes);
static bool compare_triangle_indices(void const *p1, void const *p2, void const *compare_data);
static bool triangles_intersect2d(real_point2d const *triangle0, real_point2d const *triangle1);
static bool triangles_touch2d(real_point2d const *triangle0, real_point2d const *triangle1);
void radiance_to_pixel_color(real_rgb_radiance const *radiance, real_rgb_color *color);
word real_to_half(real value);

/* lightmaps_util.cpp */
void radiance_to_output_color(real_rgb_radiance const *radiance, real_linear_rgb_color *color);

/* ---------- globals */

static long sampled_pixel_count;

/* ---------- code */

/* Not called in this build; the name is ours. */
void c_texture_chart::compute_triangle_bounds(long triangle_index)
{
	c_texture_chart_triangle *triangle = &m_triangles[triangle_index];

	triangle->m_bounds = *global_null_rectangle2d;

	for (long point_index = 0; point_index < 3; point_index++)
	{
		real_rectangle2d_enclose_point(&triangle->m_bounds, &m_vertices[triangle->m_vertex_indices[point_index]].point);
	}

	triangle->m_bounds.x0 -= 1.0f;
	triangle->m_bounds.x1 += 1.0f;
	triangle->m_bounds.y0 -= 1.0f;
	triangle->m_bounds.y1 += 1.0f;
}

void c_texture_chart_triangle_fragment::get_center(real_point2d *center) const
{
	*center = *global_origin2d;
	for (long point_index = 0; point_index < m_clipped_point_count; point_index++)
	{
		center->x += m_clipped_points[point_index].x;
		center->y += m_clipped_points[point_index].y;
	}
	center->x /= m_clipped_point_count;
	center->y /= m_clipped_point_count;
}

/* s and t: how far the point is from the first corner to the second and to the third */
bool c_texture_chart_triangle_fragment::point_inside(real_point2d const *point, real *s, real *t) const
{
	return point_in_triangle2d(point, &m_points[0], &m_points[1], &m_points[2], s, t) || point_in_triangle2d(point, &m_points[0], &m_points[2], &m_points[1], t, s);
}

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

bool c_texture_chart_triangle_fragment::clip_by_rectangle(real_rectangle2d const *bounds)
{
	bool unused = true; // the original has a variable here that is not used
	c_texture_chart_triangle_fragment storage;
	c_texture_chart_triangle_fragment *fragment_a;
	c_texture_chart_triangle_fragment *fragment_b;
	long side_index;
	bool result = true;

	fragment_a = this;
	fragment_b = &storage;

	for (side_index = 0; result && side_index < 4; side_index++)
	{
		real_plane2d side_plane;

		switch (side_index)
		{
		case 0:
			set_real_vector2d(&side_plane.n, 1.0f, 0.0f);
			side_plane.d = bounds->x1;
			break;
		case 1:
			set_real_vector2d(&side_plane.n, -1.0f, 0.0f);
			side_plane.d = -bounds->x0;
			break;
		case 2:
			set_real_vector2d(&side_plane.n, 0.0f, 1.0f);
			side_plane.d = bounds->y1;
			break;
		case 3:
			set_real_vector2d(&side_plane.n, 0.0f, -1.0f);
			side_plane.d = -bounds->y0;
			break;
		}

		fragment_b->m_clipped_point_count = plane2d_clip_polygon(&side_plane, false, _real_epsilon, fragment_a->m_clipped_point_count, fragment_a->m_clipped_points, k_maximum_clipped_triangle_points, fragment_b->m_clipped_points);
		if (fragment_b->m_clipped_point_count < 3)
		{
			result = false;
		}

		std::swap(fragment_a, fragment_b);
	}

	return result;
}

void c_texture_chart_subchart::compute_bounds(c_texture_chart const *chart)
{
	long triangle_count = m_triangle_indices.size();

	m_real_bounds = *global_null_rectangle2d;

	for (long index = 0; index < triangle_count; index++)
	{
		long triangle_index = m_triangle_indices[index];
		c_texture_chart_triangle const *triangle = &chart->m_triangles[triangle_index];

		for (long point_index = 0; point_index < 3; point_index++)
		{
			long vertex_index = triangle->m_vertex_indices[point_index];
			s_texture_chart_vertex const *vertex = &chart->m_vertices[vertex_index];

			real_rectangle2d_enclose_point(&m_real_bounds, &vertex->point);
		}
	}

	m_bounds.x0 = (long)(floor(m_real_bounds.x0) - 2.0f);
	m_bounds.x1 = (long)(ceil(m_real_bounds.x1) + 2.0f);
	m_bounds.y0 = (long)(floor(m_real_bounds.y0) - 2.0f);
	m_bounds.y1 = (long)(ceil(m_real_bounds.y1) + 2.0f);

	m_size.x = m_bounds.x1 - m_bounds.x0;
	m_size.y = m_bounds.y1 - m_bounds.y0;

	m_real_bounds.x0 = m_bounds.x0;
	m_real_bounds.x1 = m_bounds.x1;
	m_real_bounds.y0 = m_bounds.y0;
	m_real_bounds.y1 = m_bounds.y1;
	m_pixels.resize(m_size.x * m_size.y);
}

void c_texture_chart_subchart::packed_bounds_changed()
{
}

void c_texture_chart::get_triangle_vertices(long triangle_index, real_point2d *points)
{
	c_texture_chart_triangle const *triangle = &m_triangles[triangle_index];

	points[0] = m_vertices[triangle->m_vertex_indices[0]].point;
	points[1] = m_vertices[triangle->m_vertex_indices[1]].point;
	points[2] = m_vertices[triangle->m_vertex_indices[2]].point;
}

/* true if the triangles have a vertex in common, however it is laid out */
bool c_texture_chart::triangles_share_vertex(long triangle_index0, long triangle_index1)
{
	c_texture_chart_triangle const *triangle0 = &m_triangles[triangle_index0];
	c_texture_chart_triangle const *triangle1 = &m_triangles[triangle_index1];
	bool result = false;

	for (long index0 = 0; index0 < k_vertices_per_triangle_count && !result; index0++)
	{
		long parameterized_vertex_index0 = m_vertices[triangle0->m_vertex_indices[index0]].parameterized_vertex_index;

		for (long index1 = 0; index1 < k_vertices_per_triangle_count && !result; index1++)
		{
			long parameterized_vertex_index1 = m_vertices[triangle1->m_vertex_indices[index1]].parameterized_vertex_index;

			if (parameterized_vertex_index0 == parameterized_vertex_index1)
			{
				result = true;
			}
		}
	}

	return result;
}

/* Floods over the neighbors: a triangle that would cover one of the subchart is left for another one. */
void c_texture_chart::build_subcharts()
{
	std::vector<bool, c_lightmap_allocator<bool> > triangles_visited(m_triangles.size(), false);
	bool done = false;

	while (!done)
	{
		long triangle_index;
		long triangle_count = m_triangles.size();

		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			if (!triangles_visited[triangle_index])
			{
				break;
			}
		}

		if (triangle_index == triangle_count)
		{
			done = true;
		}
		else
		{
			c_texture_chart_subchart curr_subchart;
			std::queue<long> triangles_to_visit;

			triangles_to_visit.push(triangle_index);
			curr_subchart.m_material_index = m_material_index;
			curr_subchart.m_parent = NULL;
			curr_subchart.m_rotated = false;
			curr_subchart.m_reduction_count = 0;

			while (!triangles_to_visit.empty())
			{
				long curr_index = triangles_to_visit.front();
				c_texture_chart_triangle const *triangle = &m_triangles[curr_index];
				bool fits = true;

				triangles_to_visit.pop();

				long subchart_triangle_count = curr_subchart.m_triangle_indices.size();
				long index;
				real_point2d curr_triangle_vertices[3];

				get_triangle_vertices(curr_index, curr_triangle_vertices);

				for (index = 0; index < subchart_triangle_count; index++)
				{
					real_point2d tested_triangle_vertices[3];

					get_triangle_vertices(curr_subchart.m_triangle_indices[index], tested_triangle_vertices);

					if (triangles_intersect2d(curr_triangle_vertices, tested_triangle_vertices))
					{
						fits = false;
						break;
					}
					else if (!triangles_share_vertex(curr_index, curr_subchart.m_triangle_indices[index]) && triangles_touch2d(curr_triangle_vertices, tested_triangle_vertices))
					{
						fits = false;
						break;
					}
				}

				if (fits)
				{
					long neighbor_index;
					long neighbor_indices[3];

					get_flattened_triangle_neighbors(curr_index, neighbor_indices);
					curr_subchart.m_triangle_indices.push_back(curr_index);
					m_triangles[curr_index].m_subchart_index = m_subcharts.size();
					triangles_visited[curr_index] = true;

					for (neighbor_index = 0; neighbor_index < 3; neighbor_index++)
					{
						long other_triangle_index = neighbor_indices[neighbor_index];

						if (other_triangle_index != NONE)
						{
							if (!triangles_visited[other_triangle_index])
							{
								triangles_to_visit.push(other_triangle_index);
							}
						}
					}
				}
			}

			curr_subchart.compute_bounds(this);
			m_subcharts.push_back(curr_subchart);
		}
	}
}

void c_texture_chart::get_flattened_triangle_neighbors(long triangle_index, long *neighbors)
{
	match_assert(THIS_FILE, 385, m_parameterized_geometry);
	match_assert(THIS_FILE, 386, neighbors);

	long parameterized_triangle_index = m_triangles[triangle_index].m_parameterized_triangle_index;
	c_parameterized_triangle const *parameterized_triangle = &m_parameterized_geometry->m_triangles[parameterized_triangle_index];

	for (long edge_index = 0; edge_index < 3; edge_index++)
	{
		long parameterized_neighbor_index = NONE;
		long neighbor_index = NONE;
		c_parameterized_edge const *parameterized_edge = &m_parameterized_geometry->m_edges[parameterized_triangle->m_edge_indices[edge_index]];

		if (parameterized_edge->m_triangle_indices[0] == parameterized_triangle_index)
		{
			parameterized_neighbor_index = parameterized_edge->m_triangle_indices[1];
		}
		else
		{
			match_assert(THIS_FILE, 404, parameterized_edge->m_triangle_indices[1]==parameterized_triangle_index);
			parameterized_neighbor_index = parameterized_edge->m_triangle_indices[0];
		}

		if (parameterized_neighbor_index != NONE)
		{
			neighbor_index = m_parameterized_triangle_triangle_indices[parameterized_neighbor_index];
		}

		neighbors[edge_index] = neighbor_index;
	}
}

/* The neighbors in the intermediate geometry, also those behind a cut of the texture. Nobody calls it. */
void c_texture_chart::get_intermediate_triangle_neighbors(long triangle_index, long *neighbors)
{
	match_assert(THIS_FILE, 420, neighbors);

	if (triangle_index >= 0 && triangle_index < m_triangles.size())
	{
		c_texture_chart_triangle const *triangle = &m_triangles[triangle_index];
		long parameterized_triangle_index = triangle->m_parameterized_triangle_index;

		if (parameterized_triangle_index >= 0 && parameterized_triangle_index < m_parameterized_geometry->m_triangles.size())
		{
			c_parameterized_triangle const *parameterized_triangle = &m_parameterized_geometry->m_triangles[parameterized_triangle_index];
			long intermediate_triangle_index = parameterized_triangle->m_intermediate_triangle_index;

			if (intermediate_triangle_index >= 0 && intermediate_triangle_index < m_parameterized_geometry->m_intermediate_geometry->m_triangles.size())
			{
				c_lightmap_triangle const *intermediate_triangle = &m_parameterized_geometry->m_intermediate_geometry->m_triangles[intermediate_triangle_index];

				for (long side_index = 0; side_index < 3; side_index++)
				{
					long edge_designator = intermediate_triangle->m_edge_designators[side_index];
					bool edge_side = TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator);
					long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
					c_lightmap_edge const *edge = &m_parameterized_geometry->m_intermediate_geometry->m_edges[edge_index];
					long triangle_designator = edge->m_triangle_designators[edge_side ? 0 : 1];

					if (triangle_designator != NONE)
					{
						long neighbor_intermediate_triangle_index = triangle_designator & 0x1FFFFFFF;

						match_assert(THIS_FILE, 448, neighbor_intermediate_triangle_index!=intermediate_triangle_index);

						long neighbor_parameterized_triangle_index = m_parameterized_geometry->m_intermediate_triangle_triangle_indices[neighbor_intermediate_triangle_index];

						match_assert(THIS_FILE, 450, neighbor_parameterized_triangle_index!=NONE);

						c_parameterized_triangle const *neighbor_parameterized_triangle = &m_parameterized_geometry->m_triangles[neighbor_parameterized_triangle_index];
						long neighbor_index = m_parameterized_triangle_triangle_indices[neighbor_parameterized_triangle_index];

						neighbors[side_index] = neighbor_index;
					}
				}
			}
		}
	}
}

void c_texture_chart::get_packed_triangle_vertices(long triangle_index, real_point2d *points)
{
	c_texture_chart_triangle const *triangle = &m_triangles[triangle_index];

	match_assert(THIS_FILE, 470, triangle->m_subchart_index!=NONE);
	match_assert(THIS_FILE, 471, points);

	c_texture_chart_subchart const *subchart = &m_subcharts[triangle->m_subchart_index];
	long point_index;

	for (point_index = 0; point_index < 3; point_index++)
	{
		points[point_index] = m_vertices[triangle->m_vertex_indices[point_index]].point;
	}

	for (point_index = 0; point_index < 3; point_index++)
	{
		points[point_index].x -= subchart->m_real_bounds.x0;
		points[point_index].y -= subchart->m_real_bounds.y0;
	}

	if (subchart->m_reduction_count)
	{
		for (point_index = 0; point_index < 3; point_index++)
		{
			points[point_index].x = 1.0f + points[point_index].x / (1 << subchart->m_reduction_count);
			points[point_index].y = 1.0f + points[point_index].y / (1 << subchart->m_reduction_count);
		}
	}

	while (subchart)
	{
		if (subchart->m_rotated)
		{
			for (point_index = 0; point_index < 3; point_index++)
			{
				std::swap(points[point_index].x, points[point_index].y);
			}
		}

		for (point_index = 0; point_index < 3; point_index++)
		{
			points[point_index].x += subchart->m_packed_bounds.x0;
			points[point_index].y += subchart->m_packed_bounds.y0;
		}

		subchart = subchart->m_parent;
	}
}

void c_texture_chart::get_subchart_relative_triangle_vertices(long triangle_index, real_point2d *points)
{
	c_texture_chart_triangle const *triangle = &m_triangles[triangle_index];

	match_assert(THIS_FILE, 530, triangle->m_subchart_index!=NONE);
	match_assert(THIS_FILE, 531, points);

	c_texture_chart_subchart const *subchart = &m_subcharts[triangle->m_subchart_index];

	for (long point_index = 0; point_index < 3; point_index++)
	{
		points[point_index].x = m_vertices[triangle->m_vertex_indices[point_index]].point.x - subchart->m_real_bounds.x0;
		points[point_index].y = m_vertices[triangle->m_vertex_indices[point_index]].point.y - subchart->m_real_bounds.y0;
	}
}

/* Grows the fragments of a pixel by the triangles around them, as far as they reach into its bounds. */
void c_texture_chart::find_neighbor_fragments(s_get_pixel_color_data *data)
{
	c_lightmap_geometry *intermediate_geometry = m_parameterized_geometry->m_intermediate_geometry;
	std::vector<s_find_neighbor_fragments_helper, c_lightmap_allocator<s_find_neighbor_fragments_helper > > triangles_to_visit;
	long fragment_count = data->fragments.size();
	long index;
	long pending_helper_index;
	long helper_index;

	triangles_to_visit.reserve(10);

	for (index = 0; index < fragment_count; index++)
	{
		c_texture_chart_triangle_fragment const *fragment = &data->fragments[index];
		long parameterized_triangle_index = fragment->get_parameterized_triangle_index();
		s_find_neighbor_fragments_helper new_helper;

		new_helper.fragment_index = NONE;
		new_helper.parameterized_triangle_index = parameterized_triangle_index;
		triangles_to_visit.push_back(new_helper);
	}

	for (index = 0; index < fragment_count; index++)
	{
		c_texture_chart_triangle_fragment const *fragment = &data->fragments[index];
		long intermediate_neighbor_indices[3];
		long fragment_triangle_index = fragment->get_parameterized_triangle_index();
		long intermediate_triangle_index = m_parameterized_geometry->m_triangles[fragment_triangle_index].m_intermediate_triangle_index;
		long helper_count = triangles_to_visit.size();

		intermediate_geometry->get_triangle_neighbors(intermediate_triangle_index, intermediate_neighbor_indices);

		for (long neighbor_index = 0; neighbor_index < 3; neighbor_index++)
		{
			if (intermediate_neighbor_indices[neighbor_index] != NONE)
			{
				long parameterized_triangle_index = m_parameterized_geometry->m_intermediate_triangle_triangle_indices[intermediate_neighbor_indices[neighbor_index]];

				for (helper_index = 0; helper_index < helper_count; helper_index++)
				{
					if (triangles_to_visit[helper_index].parameterized_triangle_index == parameterized_triangle_index)
					{
						break;
					}
				}

				if (helper_index == helper_count && m_parameterized_geometry->m_triangles[parameterized_triangle_index].m_valid)
				{
					s_find_neighbor_fragments_helper new_fragment;

					new_fragment.fragment_index = index;
					new_fragment.parameterized_triangle_index = parameterized_triangle_index;
					triangles_to_visit.push_back(new_fragment);
				}
			}
		}
	}

	for (pending_helper_index = fragment_count; pending_helper_index < triangles_to_visit.size(); pending_helper_index++)
	{
		c_texture_chart_triangle_fragment const *fragment = &data->fragments[triangles_to_visit[pending_helper_index].fragment_index];
		long triangle_index = fragment->get_parameterized_triangle_index();
		long intermediate_triangle_index = m_parameterized_geometry->m_triangles[triangle_index].m_intermediate_triangle_index;
		c_lightmap_triangle const *intermediate_triangle = &intermediate_geometry->m_triangles[intermediate_triangle_index];
		long adjascent_triangle_index = triangles_to_visit[pending_helper_index].parameterized_triangle_index;
		long adjascent_intermediate_triangle_index = m_parameterized_geometry->m_triangles[adjascent_triangle_index].m_intermediate_triangle_index;
		c_lightmap_triangle const *adjascent_intermediate_triangle = &intermediate_geometry->m_triangles[adjascent_intermediate_triangle_index];
		c_lightmap_mesh_triangle const *adjascent_mesh_triangle = &intermediate_geometry->m_mesh_triangles[adjascent_intermediate_triangle_index];

		if (adjascent_mesh_triangle->is_valid())
		{
			long source_side;
			long dest_side;
			long pass_index;
			long side_index;
			real_point2d new_points[3];
			c_texture_chart_triangle_fragment new_fragment;

			for (pass_index = 0; pass_index < 2; pass_index++)
			{
				long this_triangle_index = pass_index ? adjascent_intermediate_triangle_index : intermediate_triangle_index;
				long other_triangle_index = pass_index ? intermediate_triangle_index : adjascent_intermediate_triangle_index;
				c_lightmap_triangle const *this_triangle = pass_index ? adjascent_intermediate_triangle : intermediate_triangle;
				long *result = pass_index ? &dest_side : &source_side;

				for (side_index = 0; side_index < k_edges_per_triangle_count; side_index++)
				{
					long edge_designator = this_triangle->m_edge_designators[side_index];

					match_assert(THIS_FILE, 731, edge_designator!=NONE);

					long edge_index = TRIANGLE_EDGE_DESIGNATOR_INDEX(edge_designator);
					c_lightmap_edge const *edge = &intermediate_geometry->m_edges[edge_index];
					long neighbor_triangle_index = intermediate_geometry->other_triangle_index_from_edge(edge_index, this_triangle_index, TRIANGLE_EDGE_DESIGNATOR_SIDE(edge_designator));

					if (neighbor_triangle_index == other_triangle_index)
					{
						*result = side_index;
						break;
					}
				}

				match_assert(THIS_FILE, 745, side_index!=k_edges_per_triangle_count);
			}

			place_adjascent_triangle(m_parameterized_geometry, triangle_index, fragment->get_points(), source_side, adjascent_triangle_index, new_points, dest_side);
			new_fragment.build(adjascent_triangle_index, &new_points[0], &new_points[1], &new_points[2]);

			if (new_fragment.clip_by_rectangle(&data->bounds))
			{
				long new_fragment_index = data->fragments.size();
				long intermediate_neighbor_indices[3];
				long new_triangle_index = new_fragment.get_parameterized_triangle_index();
				long new_intermediate_triangle_index = m_parameterized_geometry->m_triangles[new_triangle_index].m_intermediate_triangle_index;
				long helper_count = triangles_to_visit.size();

				data->fragments.push_back(new_fragment);
				intermediate_geometry->get_triangle_neighbors(new_intermediate_triangle_index, intermediate_neighbor_indices);

				for (long neighbor_index = 0; neighbor_index < 3; neighbor_index++)
				{
					if (intermediate_neighbor_indices[neighbor_index] != NONE)
					{
						long parameterized_triangle_index = m_parameterized_geometry->m_intermediate_triangle_triangle_indices[intermediate_neighbor_indices[neighbor_index]];

						for (helper_index = 0; helper_index < helper_count; helper_index++)
						{
							if (triangles_to_visit[helper_index].parameterized_triangle_index == parameterized_triangle_index)
							{
								break;
							}
						}

						if (helper_index == helper_count)
						{
							s_find_neighbor_fragments_helper local_new_fragment;

							local_new_fragment.fragment_index = new_fragment_index;
							local_new_fragment.parameterized_triangle_index = parameterized_triangle_index;
							triangles_to_visit.push_back(local_new_fragment);
						}
					}
				}
			}
		}
	}
}

/* Unfolds the triangle on the other side of an edge onto the plane of the first one. */
static void place_adjascent_triangle(c_parameterized_geometry const *geometry, long triangle_index, real_point2d const *points, long side_index, long adjascent_triangle_index, real_point2d *adjascent_points, long adjascent_side_index)
{
	c_parameterized_triangle const *triangle = &geometry->m_triangles[triangle_index];
	c_parameterized_triangle const *adjascent_triangle = &geometry->m_triangles[adjascent_triangle_index];
	c_parameterized_edge const *edge = &geometry->m_edges[triangle->m_edge_indices[side_index]];
	c_parameterized_edge const *adjascent_edge = &geometry->m_edges[adjascent_triangle->m_edge_indices[adjascent_side_index]];
	real scale = adjascent_edge->m_length == 0.0f ? 0.0f : edge->m_length / adjascent_edge->m_length;
	real_matrix4x3 dest_to_world;
	real_matrix4x3 source_to_world;
	long pass_index;
	long opposite_vertex_index = (adjascent_side_index + 2) % 3;
	real_point2d dest_transformed_point_2d = geometry->m_vertices[adjascent_triangle->m_vertex_indices[opposite_vertex_index]].m_point;
	real_point3d dest_transformed_point;
	bool flipped;
	real area;
	real_vector2d a;
	real_vector2d b;

	dest_transformed_point.x = dest_transformed_point_2d.x;
	dest_transformed_point.y = dest_transformed_point_2d.y;
	dest_transformed_point.z = 0.0f;
	flipped = false;
	vector_from_points2d(&points[0], &points[1], &a);
	vector_from_points2d(&points[0], &points[2], &b);
	area = cross_product2d(&b, &a);

	if (area < _real_epsilon)
	{
		flipped = true;
	}

	for (pass_index = 0; pass_index < 2; pass_index++)
	{
		c_parameterized_triangle const *current_triangle = pass_index ? triangle : adjascent_triangle;
		real_matrix4x3 *current_matrix = pass_index ? &source_to_world : &dest_to_world;
		long current_side_index = pass_index ? side_index : adjascent_side_index;
		long index0 = pass_index ? current_side_index : (current_side_index + 1) % 3;
		long index1 = pass_index ? (current_side_index + 1) % 3 : current_side_index;
		real_point2d v0_2d = pass_index ? points[index0] : geometry->m_vertices[current_triangle->m_vertex_indices[index0]].m_point;
		real_point2d v1_2d = pass_index ? points[index1] : geometry->m_vertices[current_triangle->m_vertex_indices[index1]].m_point;
		real_point3d v0;
		real_point3d v1;
		real_vector3d v0_to_v1;
		real_vector3d up;

		v0.x = v0_2d.x;
		v0.y = v0_2d.y;
		v0.z = 0.0f;
		v1.x = v1_2d.x;
		v1.y = v1_2d.y;
		v1.z = 0.0f;
		up = *global_up3d;
		if (pass_index && flipped)
		{
			up = *global_down3d;
		}

		vector_from_points3d(&v0, &v1, &v0_to_v1);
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
	adjascent_points[(adjascent_side_index + 2) % 3] = dest_transformed_point_2d;
}

void c_texture_atlas::pack(long unused)
{
	std::vector<packable_box, c_lightmap_allocator<packable_box > > boxes;
	std::list<packable_box *> texture_boxes;
	real total_area = 0.0f;
	real area_scale = 1.2f; // not used
	long chart_count = m_charts.size();

	for (long chart_index = 0; chart_index < chart_count; chart_index++)
	{
		c_texture_chart *chart = m_charts[chart_index];
		long subchart_count = chart->m_subcharts.size();

		for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
		{
			c_texture_chart_subchart *subchart = &chart->m_subcharts[subchart_index];
			long_rectangle2d box_bounds;
			bool rotated = false;

			box_bounds.x0 = box_bounds.y0 = 0;
			box_bounds.x1 = subchart->m_size.x;
			box_bounds.y1 = subchart->m_size.y;
			total_area += real_rectangle2d_area(&subchart->m_real_bounds);

			/* the high ones lie */
			if (box_bounds.y1 - box_bounds.y0 > box_bounds.x1 - box_bounds.x0)
			{
				box_bounds.x1 = subchart->m_size.y;
				box_bounds.y1 = subchart->m_size.x;
				rotated = true;
			}

			boxes.push_back(packable_box(&box_bounds, chart_index, subchart_index, rotated));
		}
	}

	std::sort(boxes.begin(), boxes.end(), packable_box::sort_by_area);

	long box_count = boxes.size();

	for (long box_index = 0; box_index < box_count; box_index++)
	{
		texture_boxes.push_back(&boxes[box_index]);
	}

	/* small subcharts go into the empty places of large ones */
	{
		std::list<packable_box *>::iterator texture_box_iter;

		for (texture_box_iter = texture_boxes.begin(); texture_box_iter != texture_boxes.end(); ++texture_box_iter)
		{
			packable_box *texture_box = *texture_box_iter;
			c_texture_chart_subchart *subchart = &m_charts[texture_box->chart_index]->m_subcharts[texture_box->subchart_index];
			long subbox_count = subchart->m_empty_subboxes.size();

			for (long subbox_index = 0; subbox_index < subbox_count; subbox_index++)
			{
				long_rectangle2d const *subbox = &subchart->m_empty_subboxes[subbox_index];
				std::list<packable_box *> working_boxes;
				std::list<packable_box *> packed_boxes;
				std::list<packable_box *>::iterator build_test_iter;
				long_point2d box_size;

				box_size.x = subbox->x1 - subbox->x0;
				box_size.y = subbox->y1 - subbox->y0;

				for (build_test_iter = texture_boxes.begin(); build_test_iter != texture_boxes.end(); ++build_test_iter)
				{
					if (*build_test_iter != *texture_box_iter)
					{
						working_boxes.push_back(*build_test_iter);
					}
				}

				pack_boxes(&box_size, &working_boxes, &packed_boxes);

				if (!packed_boxes.empty())
				{
					std::list<packable_box *>::iterator packed_iter;

					for (packed_iter = packed_boxes.begin(); packed_iter != packed_boxes.end(); ++packed_iter)
					{
						packable_box *packed_box = *packed_iter;
						c_texture_chart_subchart *placed_subchart = &m_charts[packed_box->chart_index]->m_subcharts[packed_box->subchart_index];
						long_rectangle2d packed_bounds;

						packed_box->placed_rectangle(&packed_bounds);
						packed_bounds.x0 += subbox->x0;
						packed_bounds.x1 += subbox->x0;
						packed_bounds.y0 += subbox->y0;
						packed_bounds.y1 += subbox->y0;

						placed_subchart->m_packed_bounds.x0 = packed_bounds.x0;
						placed_subchart->m_packed_bounds.x1 = packed_bounds.x1;
						placed_subchart->m_packed_bounds.y0 = packed_bounds.y0;
						placed_subchart->m_packed_bounds.y1 = packed_bounds.y1;
						placed_subchart->m_rotated = packed_box->rotated;
						placed_subchart->packed_bounds_changed();
						placed_subchart->m_parent = subchart;
						texture_boxes.remove(packed_box);
					}
				}
			}
		}
	}

	{
		long_point2d texture_attempt;

		texture_attempt.x = 8;
		texture_attempt.y = 8;

		for (;;)
		{
			long best_index = NONE; // not used, nor is the next one
			long_point2d insertion_point;

			insertion_point.x = 0;
			insertion_point.y = 0;

			std::list<packable_box *> working_boxes;
			std::list<packable_box *> packed_boxes;
			std::list<packable_box *>::iterator texture_boxes_iter;

			for (texture_boxes_iter = texture_boxes.begin(); texture_boxes_iter != texture_boxes.end(); ++texture_boxes_iter)
			{
				working_boxes.push_back(*texture_boxes_iter);
			}

			pack_boxes(&texture_attempt, &working_boxes, &packed_boxes);

			if (!working_boxes.empty())
			{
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
			else
			{
				m_texture_bounds.x = texture_attempt.x;
				m_texture_bounds.y = texture_attempt.y;
				break;
			}
		}
	}

	if (m_texture_bounds.x > MAXIMUM_ATLAS_SIZE || m_texture_bounds.y > MAXIMUM_ATLAS_SIZE)
	{
		if (m_object_index != NONE)
		{
			error(_error_silent, c_string_resource(3873).c_str(), m_object_index, (long)m_texture_bounds.x, (long)m_texture_bounds.y);
		}
		else
		{
			error(_error_silent, c_string_resource(0x139a).c_str(), m_section_index, (long)m_texture_bounds.x, (long)m_texture_bounds.y);
		}
	}

	{
		std::list<packable_box *>::iterator iter;

		for (iter = texture_boxes.begin(); iter != texture_boxes.end(); ++iter)
		{
			packable_box const *box = *iter;
			long_rectangle2d packed_bounds;

			box->placed_rectangle(&packed_bounds);
			m_charts[box->chart_index]->m_subcharts[box->subchart_index].m_packed_bounds.x0 = packed_bounds.x0;
			m_charts[box->chart_index]->m_subcharts[box->subchart_index].m_packed_bounds.x1 = packed_bounds.x1;
			m_charts[box->chart_index]->m_subcharts[box->subchart_index].m_packed_bounds.y0 = packed_bounds.y0;
			m_charts[box->chart_index]->m_subcharts[box->subchart_index].m_packed_bounds.y1 = packed_bounds.y1;
			m_charts[box->chart_index]->m_subcharts[box->subchart_index].m_rotated = box->rotated;
			m_charts[box->chart_index]->m_subcharts[box->subchart_index].packed_bounds_changed();
		}
	}
}

/* Drops the boxes one after the other into the corner of a rectangle: from the right to the left, and up as long as there is room. */
static void pack_boxes(long_point2d *bounds, std::list<packable_box *> *boxes, std::list<packable_box *> *placed_boxes)
{
	bool done = false;

	while (!done)
	{
		long const pass_count = 2;
		long pass_index;
		std::list<packable_box *>::iterator best_box = boxes->end();

		for (pass_index = 0; pass_index < pass_count && best_box == boxes->end(); pass_index++)
		{
			std::list<packable_box *>::iterator current_box;

			for (current_box = boxes->begin(); current_box != boxes->end(); ++current_box)
			{
				packable_box box = **current_box;

				if (pass_index == 1)
				{
					long_rectangle2d old_bounds = box.bounds;

					box.rotated = !box.rotated;
					box.bounds.x1 = old_bounds.y1 - old_bounds.y0 + box.bounds.x0;
					box.bounds.y1 = old_bounds.x1 - old_bounds.x0 + box.bounds.y0;
				}

				long_point2d initial_box_location;
				bool moved;
				bool outside;
				long_rectangle2d final_box_location;

				initial_box_location.x = bounds->x;
				initial_box_location.y = 0;
				box.set_location(&initial_box_location);

				for (;;)
				{
					moved = false;
					moved = box.move(_packing_direction_negative_x, placed_boxes, bounds);
					moved = box.move(_packing_direction_positive_y, placed_boxes, bounds) || moved;
					if (!moved)
					{
						break;
					}
				}

				outside = false;
				box.placed_rectangle(&final_box_location);
				if (final_box_location.x0 < 0 || final_box_location.x1 > bounds->x || final_box_location.y0 < 0 || final_box_location.y1 > bounds->y)
				{
					outside = true;
				}

				if (!outside)
				{
					**current_box = box;
					best_box = current_box;
					break;
				}
			}
		}

		if (best_box == boxes->end())
		{
			done = true;
		}
		else
		{
			placed_boxes->push_back(*best_box);
			boxes->erase(best_box);
		}
	}
}

bool packable_box::move(long direction, std::list<packable_box *> *placed_boxes, long_point2d *bounds)
{
	std::vector<long, c_lightmap_allocator<long > > intersecting_boxes; // not used
	long_rectangle2d initial_box;
	long_rectangle2d expanded_box;
	long movement_amount;
	std::list<packable_box *>::iterator iter;

	placed_rectangle(&initial_box);
	expanded_box = initial_box;
	switch (direction)
	{
	case _packing_direction_positive_y:
		movement_amount = bounds->y - initial_box.y1;
		expanded_box.y1 = bounds->y;
		break;
	case _packing_direction_negative_y:
		movement_amount = -initial_box.y0;
		expanded_box.y0 = 0;
		break;
	case _packing_direction_positive_x:
		movement_amount = bounds->x - initial_box.x1;
		expanded_box.x1 = bounds->x;
		break;
	case _packing_direction_negative_x:
		movement_amount = -initial_box.x0;
		expanded_box.x0 = 0;
		break;
	default:
		match_unreachable(THIS_FILE, 922);
	}

	for (iter = placed_boxes->begin(); iter != placed_boxes->end(); ++iter)
	{
		packable_box const *box = *iter;
		long_rectangle2d box_rectangle;

		box->placed_rectangle(&box_rectangle);

		if (MAX(box_rectangle.x0, expanded_box.x0) < MIN(box_rectangle.x1, expanded_box.x1) && MAX(box_rectangle.y0, expanded_box.y0) < MIN(box_rectangle.y1, expanded_box.y1))
		{
			switch (direction)
			{
			case _packing_direction_positive_y:
				movement_amount = MIN(movement_amount, box_rectangle.y0 - initial_box.y1);
				break;
			case _packing_direction_negative_y:
				movement_amount = MAX(movement_amount, box_rectangle.y1 - initial_box.y0);
				break;
			case _packing_direction_positive_x:
				movement_amount = MIN(movement_amount, box_rectangle.x0 - initial_box.x1);
				break;
			case _packing_direction_negative_x:
				movement_amount = MAX(movement_amount, box_rectangle.x1 - initial_box.x0);
				break;
			default:
				match_unreachable(THIS_FILE, 952);
			}
		}
	}

	if (movement_amount == 0)
	{
		return false;
	}
	else
	{
		long_point2d displacement_vector;
		long_rectangle2d final_box;

		displacement_vector.x = 0;
		displacement_vector.y = 0;
		switch (direction)
		{
		case _packing_direction_positive_y:
		case _packing_direction_negative_y:
			displacement_vector.y = movement_amount;
			break;
		case _packing_direction_positive_x:
		case _packing_direction_negative_x:
			displacement_vector.x = movement_amount;
			break;
		default:
			match_unreachable(THIS_FILE, 976);
		}
		translate(&displacement_vector);
		placed_rectangle(&final_box);

		return true;
	}
}

void c_texture_chart::prepare_for_rasterization()
{
	long triangle_count = m_triangles.size();
	long triangle_index;

	for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
	{
		c_texture_chart_triangle *triangle = &m_triangles[triangle_index];
		real_point2d subchart_relative_vertices[3];

		get_subchart_relative_triangle_vertices(triangle_index, subchart_relative_vertices);
		csmemcpy(triangle->m_subchart_relative_vertices, subchart_relative_vertices, sizeof(subchart_relative_vertices));

		triangle->m_ymin = MIN(subchart_relative_vertices[0].y, MIN(subchart_relative_vertices[1].y, subchart_relative_vertices[2].y));
		triangle->m_ymax = MAX(subchart_relative_vertices[0].y, MAX(subchart_relative_vertices[1].y, subchart_relative_vertices[2].y));

		match_assert(THIS_FILE, 1324, triangle->m_ymin<=subchart_relative_vertices[0].y);
		match_assert(THIS_FILE, 1325, triangle->m_ymin<=subchart_relative_vertices[1].y);
		match_assert(THIS_FILE, 1326, triangle->m_ymin<=subchart_relative_vertices[2].y);
		match_assert(THIS_FILE, 1327, triangle->m_ymax>=subchart_relative_vertices[0].y);
		match_assert(THIS_FILE, 1328, triangle->m_ymax>=subchart_relative_vertices[1].y);
		match_assert(THIS_FILE, 1329, triangle->m_ymax>=subchart_relative_vertices[2].y);
	}
}

/* Cuts away the rows and columns without light at the sides of the subcharts. */
void c_texture_atlas::analyze_subcharts(bool reduce)
{
	long chart_index;
	long chart_count = m_charts.size();

	for (chart_index = 0; chart_index < chart_count; chart_index++)
	{
		c_texture_chart *chart = m_charts[chart_index];
		long subchart_count = chart->m_subcharts.size();

		for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
		{
			c_texture_chart_subchart *subchart = &chart->m_subcharts[subchart_index];
			long width = subchart->m_size.x;
			long height = subchart->m_size.y;
			long y0 = 0;
			long y1 = height - 1;
			long x0 = 0;
			long x1 = width - 1;

			while (true)
			{
				long x;

				for (x = 0; x < width; x++)
				{
					if (!subchart->pixel_has_no_radiance(x, y0))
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
				long x;

				for (x = 0; x < width; x++)
				{
					if (!subchart->pixel_has_no_radiance(x, y1))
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
				long y;

				for (y = 0; y < height; y++)
				{
					if (!subchart->pixel_has_no_radiance(x0, y))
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
				long y;

				for (y = 0; y < height; y++)
				{
					if (!subchart->pixel_has_no_radiance(x1, y))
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
			if (reduce && global_lightmap_control.role != _lightmap_role_slave)
			{
				subchart->reduce(MAXIMUM_COLOR_DIFFERENCE);
			}
			subchart->find_empty_subboxes();
		}
	}
}

bool c_texture_chart_subchart::pixel_has_no_radiance(long x, long y)
{
	bool result = true;
	long width = m_size.x;
	long height = m_size.y;
	long subbox_count = m_empty_subboxes.size(); // not used

	if (x < 0 || x >= width || y < 0 || y >= height)
	{
		result = false;
	}

	if (result)
	{
		result = get_pixel(x, y)->red < 0.0f;
	}

	return result;
}

/* Cuts the subchart down to the rows and columns that hold light. */
void c_texture_chart_subchart::adjust(long y0, long y1, long x0, long x1)
{
	long old_width = m_bounds.x1 - m_bounds.x0;
	long old_height = m_bounds.y1 - m_bounds.y0;
	long new_width = x1 - x0 + 1;
	long new_height = y1 - y0 + 1;

	if (old_width == new_width && old_height == new_height)
	{
	}
	else
	{
		std::vector<real_rgb_radiance, c_lightmap_allocator<real_rgb_radiance > > old_pixels(m_pixels);
		long x;
		long y;

		m_pixels.resize(new_width * new_height);

		for (y = 0; y < new_height; y++)
		{
			for (x = 0; x < new_width; x++)
			{
				m_pixels[x + y * new_width] = old_pixels[(y + y0) * old_width + (x + x0)];
			}
		}

		m_bounds.x0 += x0;
		m_bounds.y0 += y0;
		m_bounds.x1 -= old_width - x1 - 1;
		m_bounds.y1 -= old_height - y1 - 1;

		m_real_bounds.x0 = m_bounds.x0;
		m_real_bounds.y0 = m_bounds.y0;
		m_real_bounds.x1 = m_bounds.x1;
		m_real_bounds.y1 = m_bounds.y1;
	}

	m_size.x = m_bounds.x1 - m_bounds.x0;
	m_size.y = m_bounds.y1 - m_bounds.y0;
}

/* Makes one pixel of four as long as they have about the same color, then puts a border of one pixel around the subchart. */
void c_texture_chart_subchart::reduce(real maximum_difference)
{
	while (true)
	{
		long_point2d new_size;

		new_size.x = (m_size.x >> 1) + (m_size.x & 1);
		new_size.y = (m_size.y >> 1) + (m_size.y & 1);
		if (new_size.x + 2 >= m_size.x || new_size.y + 2 >= m_size.y)
		{
			break;
		}
		else
		{
			std::vector<real_rgb_radiance, c_lightmap_allocator<real_rgb_radiance > > new_pixels;
			long y;
			bool similar = true;

			new_pixels.resize(new_size.x * new_size.y);

			for (y = 0; similar && y < new_size.y; y++)
			{
				for (long x = 0; similar && x < new_size.x; x++)
				{
					real_rgb_radiance *new_pixel = &new_pixels[x + y * new_size.x];
					real_rgb_radiance original_radiances[k_pixels_per_smaller_pixel * k_pixels_per_smaller_pixel];
					long old_pixel_count = 0;

					new_pixel->red = new_pixel->green = new_pixel->blue = 0.0f;
					for (long offset_y = 0; offset_y < k_pixels_per_smaller_pixel; offset_y++)
					{
						for (long offset_x = 0; offset_x < k_pixels_per_smaller_pixel; offset_x++)
						{
							long old_x = 2 * x + offset_x;
							long old_y = 2 * y + offset_y;

							if (old_x < m_size.x && old_y < m_size.y)
							{
								real_rgb_radiance const *old_pixel = get_pixel(old_x, old_y);

								if (old_pixel->red >= 0.0f)
								{
									original_radiances[old_pixel_count++] = *old_pixel;
									new_pixel->red += old_pixel->red;
									new_pixel->green += old_pixel->green;
									new_pixel->blue += old_pixel->blue;
								}
							}
						}
					}

					if (old_pixel_count > 0)
					{
						real scale = 1.0f / old_pixel_count;
						real largest_difference = 0.0f;
						real_rgb_color gamma_average_color;

						new_pixel->red *= scale;
						new_pixel->green *= scale;
						new_pixel->blue *= scale;
						radiance_to_pixel_color(new_pixel, &gamma_average_color);

						for (long old_pixel_index = 0; old_pixel_index < old_pixel_count; old_pixel_index++)
						{
							real_rgb_color old_gamma_color;
							real difference;

							radiance_to_pixel_color(&original_radiances[old_pixel_index], &old_gamma_color);
							difference = MAX(fabs(old_gamma_color.red - gamma_average_color.red), MAX(fabs(old_gamma_color.green - gamma_average_color.green), fabs(old_gamma_color.blue - gamma_average_color.blue)));
							largest_difference = MAX(largest_difference, difference);
						}

						if (largest_difference > maximum_difference)
						{
							similar = false;
						}
					}
					else
					{
						new_pixel->red = new_pixel->green = new_pixel->blue = NO_RADIANCE;
					}
				}
			}

			if (similar)
			{
				m_pixels.resize(0);
				m_pixels.insert(m_pixels.end(), new_pixels.begin(), new_pixels.end());
				m_reduction_count++;
				m_size = new_size;
			}
			else
			{
				break;
			}
		}
	}

	if (m_reduction_count)
	{
		std::vector<real_rgb_radiance, c_lightmap_allocator<real_rgb_radiance > > new_pixels;
		long_point2d new_size;

		new_size.x = m_size.x + 2;
		new_size.y = m_size.y + 2;
		new_pixels.resize(new_size.x * new_size.y);

		for (long y = 0; y < new_size.y; y++)
		{
			long old_y = y - 1;

			for (long x = 0; x < new_size.x; x++)
			{
				long old_x = x - 1;
				bool found = false;
				real_rgb_radiance *new_pixel = &new_pixels[x + y * new_size.x];

				if (old_x >= 0 && old_x < m_size.x && old_y >= 0 && old_y < m_size.y)
				{
					real_rgb_radiance const *old_pixel = get_pixel(old_x, old_y);

					if (old_pixel->red >= 0.0f)
					{
						*new_pixel = *old_pixel;
						found = true;
					}
				}

				if (!found)
				{
					long const try_count = k_neighbor_pixel_count;
					long_point2d tries[k_neighbor_pixel_count] =
					{
						{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}
					};
					long neighbor_index;

					for (neighbor_index = 0; neighbor_index < try_count; neighbor_index++)
					{
						long neighbor_x = old_x + tries[neighbor_index].x;
						long neighbor_y = old_y + tries[neighbor_index].y;

						if (neighbor_x >= 0 && neighbor_x < m_size.x && neighbor_y >= 0 && neighbor_y < m_size.y)
						{
							real_rgb_radiance const *neighbor = get_pixel(neighbor_x, neighbor_y);

							if (neighbor->red >= 0.0f)
							{
								*new_pixel = *neighbor;
								break;
							}
						}
					}

					if (neighbor_index == try_count)
					{
						new_pixel->red = new_pixel->green = new_pixel->blue = NO_RADIANCE;
					}
				}
			}
		}

		m_pixels.resize(0);
		m_pixels.insert(m_pixels.end(), new_pixels.begin(), new_pixels.end());
		m_size = new_size;
	}
}

/* Grows a box from each of nine points of the subchart, then from the middles of the sides of the boxes that it found. */
void c_texture_chart_subchart::find_empty_subboxes()
{
	long width = m_size.x;
	long height = m_size.y;
	long_point2d temp_test_points[k_empty_subbox_seed_count] =
	{
		{0, 0},
		{width - 1, 0},
		{width - 1, height - 1},
		{0, height - 1},
		{width / 2, height / 2},
		{width / 2, 0},
		{width - 1, height / 2},
		{width / 2, height - 1},
		{0, height / 2}
	};
	std::vector<long_point2d, c_lightmap_allocator<long_point2d > > test_points;
	long seed_count = k_empty_subbox_seed_count;
	long index;

	for (index = 0; index < seed_count; index++)
	{
		test_points.push_back(temp_test_points[index]);
	}

	for (index = 0; index < test_points.size(); index++)
	{
		long_point2d const *seed = &test_points[index];

		if (pixel_is_empty(seed->x, seed->y))
		{
			long_rectangle2d curr_box;
			bool grown = true;
			long x;
			long y;

			curr_box.x0 = seed->x;
			curr_box.x1 = seed->x + 1;
			curr_box.y0 = seed->y;
			curr_box.y1 = seed->y + 1;

			while (grown)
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
					grown = true;
					curr_box.x1++;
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
					grown = true;
					curr_box.x0--;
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
					grown = true;
					curr_box.y1++;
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
					grown = true;
					curr_box.y0--;
				}
			}

			m_empty_subboxes.push_back(curr_box);

			long_point2d above;
			long_point2d below;
			long_point2d right;
			long_point2d left;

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
		}
	}
}

bool c_texture_chart_subchart::pixel_is_empty(long x, long y)
{
	bool result = true;
	long subbox_count = m_empty_subboxes.size();

	for (long subbox_index = 0; result && subbox_index < subbox_count; subbox_index++)
	{
		long_rectangle2d const *subbox = &m_empty_subboxes[subbox_index];

		if (subbox->x0 <= x && subbox->x1 > x && subbox->y0 <= y && subbox->y1 > y)
		{
			result = false;
			break;
		}
	}

	if (result)
	{
		result = pixel_has_no_radiance(x, y);
	}

	return result;
}

void c_texture_chart::rasterize_subcharts(long *progress, long total_pixel_count, real_matrix4x3 const *transform, bool unrasterized)
{
	real filter_radius = 1.0f;
	long subchart_count = m_subcharts.size();

	prepare_for_rasterization();

	for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
	{
		c_texture_chart_subchart *subchart = &m_subcharts[subchart_index];
		std::vector<s_sorted_triangle_entry, c_lightmap_allocator<s_sorted_triangle_entry > > triangles_by_ymin;
		std::list<s_sorted_triangle_entry *> relevant_triangles;
		long next_triangle_index = 0;
		long triangle_count = subchart->m_triangle_indices.size();
		long height = subchart->m_size.y;
		long width = subchart->m_size.x;
		long x;
		long y;

		triangles_by_ymin.resize(triangle_count);

		long index_count = subchart->m_triangle_indices.size();

		for (long index = 0; index < index_count; index++)
		{
			long triangle_index = subchart->m_triangle_indices[index];

			triangles_by_ymin[index].triangle_index = triangle_index;
		}
		qsort_elements(&triangles_by_ymin[0], triangles_by_ymin.size(), sizeof(s_sorted_triangle_entry), compare_triangle_indices, this);

		for (y = 0; y < height; y++)
		{
			real maximum_y = y + 0.5f + filter_radius;

			while (next_triangle_index < triangle_count)
			{
				s_sorted_triangle_entry *element = &triangles_by_ymin[next_triangle_index];
				c_texture_chart_triangle const *triangle = &m_triangles[element->triangle_index];

				if (triangle->m_ymin < maximum_y)
				{
					relevant_triangles.push_back(element);
					next_triangle_index++;
				}
				else
				{
					break;
				}
			}

			{
				std::list<s_sorted_triangle_entry *>::iterator triangle_iter = relevant_triangles.begin();
				real minimum_y = y + 0.5f - filter_radius;

				while (triangle_iter != relevant_triangles.end())
				{
					s_sorted_triangle_entry const *element = *triangle_iter;
					c_texture_chart_triangle const *triangle = &m_triangles[element->triangle_index];

					if (triangle->m_ymax < minimum_y)
					{
						triangle_iter = relevant_triangles.erase(triangle_iter);
					}
					else
					{
						++triangle_iter;
					}
				}
			}

			for (x = 0; x < width; x++)
			{
				real_point2d texture_point;
				real_rgb_radiance *pixel;

				texture_point.x = x + 0.5f;
				texture_point.y = y + 0.5f;
				pixel = subchart->get_pixel(x, y);
				get_pixel_radiance(&texture_point, &relevant_triangles, pixel, transform, unrasterized);
			}

			*progress += width;
			lightmap_progress_update(*progress, total_pixel_count);
		}

		/* the pixels inside of the geometry get the light of a pixel beside them, but not of one that got it the same way in this pass */
		long pass_index = 2;

		while (pass_index--)
		{
			std::vector<long, c_lightmap_allocator<long > > slammed_pixel_bitvector;

			slammed_pixel_bitvector.resize(BIT_VECTOR_SIZE_IN_LONGS(height * width), 0);

			for (y = 0; y < height; y++)
			{
				for (x = 0; x < width; x++)
				{
					real_rgb_radiance *pixel = subchart->get_pixel(x, y);

					if (pixel->red == 0.0f && pixel->green == SOLID_PIXEL_GREEN && pixel->blue == 0.0f)
					{
						bool filled = false;

						for (long offset_y = -1; offset_y <= 1; offset_y++)
						{
							for (long offset_x = -1; offset_x <= 1; offset_x++)
							{
								long neighbor_x = x + offset_x;
								long neighbor_y = y + offset_y;

								if ((offset_x || offset_y) &&
									neighbor_x >= 0 && neighbor_x < width &&
									neighbor_y >= 0 && neighbor_y < height &&
									!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1961, &slammed_pixel_bitvector[0]), neighbor_y * width + neighbor_x))
								{
									real_rgb_radiance const *neighbor = subchart->get_pixel(neighbor_x, neighbor_y);

									if ((neighbor->red == 0.0f && neighbor->green == SOLID_PIXEL_GREEN && neighbor->blue == 0.0f) ||
										(neighbor->red <= 0.0f && neighbor->green <= 0.0f && neighbor->blue <= 0.0f))
									{
									}
									else
									{
										*pixel = *neighbor;
										BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1974, &slammed_pixel_bitvector[0]), y * width + x, true);
										filled = true;
									}
								}
							}
						}

						if (!filled && pass_index == 0)
						{
							pixel->red = pixel->green = pixel->blue = 0.0f;
						}
					}
				}
			}
		}
	}
}

static bool compare_triangle_indices(void const *p1, void const *p2, void const *compare_data)
{
	long const *triangle_index1 = (long const *)p1;
	long const *triangle_index2 = (long const *)p2;
	c_texture_chart *chart = (c_texture_chart *)compare_data;
	c_texture_chart_triangle const *triangle1 = &chart->m_triangles[*triangle_index1];
	c_texture_chart_triangle const *triangle2 = &chart->m_triangles[*triangle_index2];

	return triangle1->m_ymin > triangle2->m_ymin;
}

/* Copies the subcharts into a new bitmap. A slave writes the light itself, for the program that puts the parts together. */
long c_texture_atlas::rasterize(long bitmap_group_index)
{
	long bitmap_index = NONE;
	long chart_count = m_charts.size();
	long chart_index;
	bool write_radiance = global_lightmap_control.slave_index != NONE;

	if (bitmap_group_index != NONE)
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
		long width = (long)m_texture_bounds.x;
		long height = (long)m_texture_bounds.y;

		if (!write_radiance)
		{
			bitmap_index = bitmap_group_add_bitmap(bitmap_group, (short)width, (short)height, 1, _bitmap_type_2d, _bitmap_format_a8r8g8b8, 0);
		}
		else
		{
			bitmap_index = bitmap_group_add_bitmap(bitmap_group, (short)width, (short)height, 1, _bitmap_type_2d, _bitmap_format_rgbfp16, 0);
		}
		if (bitmap_index != NONE)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2020, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
			long x;
			long y;

			for (y = 0; y < height; y++)
			{
				for (x = 0; x < width; x++)
				{
					if (!write_radiance)
					{
						byte odd = (byte)((x + y) & 1);
						unsigned long *destination = (unsigned long *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

						*destination = odd ? 0x00804040 : 0x00808040;
					}
					else
					{
						byte odd = (byte)((x + y) & 1);
						real_argb_color *destination = (real_argb_color *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

						destination->alpha = 0.0f;
						destination->red = 0.5f;
						destination->green = odd ? 0.5f : 0.25f;
						destination->blue = 0.25f;
					}
				}
			}

			for (chart_index = 0; chart_index < chart_count; chart_index++)
			{
				c_texture_chart *chart = m_charts[chart_index];
				long subchart_count = chart->m_subcharts.size();

				for (long subchart_index = 0; subchart_index < subchart_count; subchart_index++)
				{
					c_texture_chart_subchart *subchart = &chart->m_subcharts[subchart_index];
					std::vector<s_sorted_triangle_entry, c_lightmap_allocator<s_sorted_triangle_entry > > triangles_by_ymin; // not used, nor are the next two
					long next_triangle_index = 0;
					long triangle_count = subchart->m_triangle_indices.size();
					long subchart_height = subchart->m_size.y;
					long subchart_width = subchart->m_size.x;
					long subchart_x;
					long subchart_y;
					long_point2d subchart_origin;
					bool rotated;
					c_texture_chart_subchart const *parent;

					subchart_origin.x = 0;
					subchart_origin.y = 0;
					rotated = false;
					parent = subchart;
					while (parent)
					{
						rotated ^= parent->m_rotated;
						if (parent->m_rotated)
						{
							std::swap(subchart_origin.x, subchart_origin.y);
						}
						subchart_origin.x = (long)(subchart_origin.x + parent->m_packed_bounds.x0);
						subchart_origin.y = (long)(subchart_origin.y + parent->m_packed_bounds.y0);
						parent = parent->m_parent;
					}

					for (subchart_y = 0; subchart_y < subchart_height; subchart_y++)
					{
						for (subchart_x = 0; subchart_x < subchart_width; subchart_x++)
						{
							if (write_radiance)
							{
								bool opaque;
								real_argb_color *destination;
								real_rgb_radiance const *pixel = subchart->get_pixel(subchart_x, subchart_y);

								if (pixel->red == NO_RADIANCE)
								{
									opaque = false;
								}
								else
								{
									opaque = true;
								}

								if (rotated)
								{
									destination = (real_argb_color *)bitmap_2d_address(bitmap, (short)(subchart_y + subchart_origin.x), (short)(subchart_x + subchart_origin.y), 0);
								}
								else
								{
									destination = (real_argb_color *)bitmap_2d_address(bitmap, (short)(subchart_x + subchart_origin.x), (short)(subchart_y + subchart_origin.y), 0);
								}

								if (opaque)
								{
									destination->red = pixel->red;
									destination->green = pixel->green;
									destination->blue = pixel->blue;
									destination->alpha = 1.0f;
								}
							}
							else
							{
								bool opaque;
								unsigned long pixel_color = 0x008080FF;
								unsigned long *destination;
								real_rgb_color gamma_color;
								real_rgb_radiance const *pixel = subchart->get_pixel(subchart_x, subchart_y);

								if (pixel->red == NO_RADIANCE)
								{
									opaque = false;
								}
								else
								{
									opaque = true;
									radiance_to_pixel_color(pixel, &gamma_color);
									pixel_color = real_rgb_color_to_pixel32(&gamma_color);
									pixel_color = (pixel_color & 0x00FFFFFF) | 0xFF000000;
								}

								if (rotated)
								{
									destination = (unsigned long *)bitmap_2d_address(bitmap, (short)(subchart_y + subchart_origin.x), (short)(subchart_x + subchart_origin.y), 0);
								}
								else
								{
									destination = (unsigned long *)bitmap_2d_address(bitmap, (short)(subchart_x + subchart_origin.x), (short)(subchart_y + subchart_origin.y), 0);
								}

								/* a pixel that no triangle covers may be used by other subcharts */
								if (opaque)
								{
									*destination = pixel_color;
								}
								else if ((*destination >> 24) != 255)
								{
									*destination = (*destination & 0x00FFFFFF) | 0x80000000;
								}
							}
						}
					}

					/* the pixels are not needed any more */
					subchart->m_pixels.clear();
				}
			}
		}
		else
		{
			wprintf(c_string_resource(3796).c_str());
			exit(-1);
		}
	}

	return bitmap_index;
}

/* The light of a part of a pixel. If its center lies on no triangle, other points in it and around it are tried. */
bool c_texture_chart::get_sample_radiance(s_get_pixel_color_data *data, bool *hit_unrasterized, bool unrasterized, real_rectangle2d const *sample_bounds, real_rgb_radiance *radiance, real_matrix4x3 const *transform, bool *solid)
{
	long fragment_count = data->fragments.size();
	long fragment_index;
	bool found = false;
	real_point2d tries[k_sample_offset_count] =
	{
		{0.5f, 0.5f},
		{0.75f, 0.75f},
		{1.0f, 0.75f},
		{0.75f, 1.0f},
		{1.0f, 1.0f},
		{0.5f, 0.5f},
		{0.75f, 0.5f},
		{1.0f, 0.5f},
		{1.25f, 0.5f},
		{0.5f, 0.75f},
		{1.25f, 0.75f},
		{0.5f, 1.0f},
		{1.25f, 1.0f},
		{0.5f, 1.25f},
		{0.75f, 1.25f},
		{1.0f, 1.25f},
		{1.25f, 1.25f}
	};
	real width = sample_bounds->x1 - sample_bounds->x0;
	real height = sample_bounds->y1 - sample_bounds->y0;
	long const try_count = k_sample_offset_count;

	radiance->red = radiance->green = radiance->blue = 0.0f;

	for (long offset_index = 0; offset_index < try_count; offset_index++)
	{
		real_point2d subsample_location;

		set_real_point2d(&subsample_location, width * tries[offset_index].x + sample_bounds->x0, height * tries[offset_index].y + sample_bounds->y0);

		for (fragment_index = 0; fragment_index < fragment_count; fragment_index++)
		{
			c_texture_chart_triangle_fragment const *fragment = &data->fragments[fragment_index];
			real s;
			real t;

			if (fragment->point_inside(&subsample_location, &s, &t))
			{
				real_point3d world_position;
				real_vector3d world_smooth_normal;
				real_vector3d world_geometry_normal;
				bool triangle_is_checkerboard;
				long parameterized_triangle_index = fragment->get_parameterized_triangle_index();
				long intermediate_triangle_index = m_parameterized_geometry->m_triangles[parameterized_triangle_index].m_intermediate_triangle_index;

				m_parameterized_geometry->get_worldspace_data(parameterized_triangle_index, s, t, &world_position, &world_smooth_normal, &world_geometry_normal, transform, &triangle_is_checkerboard);
				found = true;

				if (triangle_is_checkerboard || unrasterized)
				{
					*hit_unrasterized = true;
				}

				if (!*hit_unrasterized)
				{
					if (lightmap_point_is_outside_geometry(&world_position, &world_smooth_normal, &world_geometry_normal))
					{
						real_vector3d i_r_v;
						real_xyz_radiance radiance_xyz;

						compute_light_value(intermediate_triangle_index, &world_position, &world_smooth_normal, &world_geometry_normal, radiance, false, &i_r_v);

						c_parameterized_triangle const *parameterized_triangle = &m_parameterized_geometry->m_triangles[parameterized_triangle_index];
						c_lightmap_mesh_triangle const *triangle = &m_parameterized_geometry->m_intermediate_geometry->m_mesh_triangles[parameterized_triangle->m_intermediate_triangle_index];
						long vertex_indices[k_vertices_per_triangle_count] = {triangle->m_vertex_indices[0], triangle->m_vertex_indices[1], triangle->m_vertex_indices[2]};
						real vertex_scales[k_vertices_per_triangle_count] = {(1.0f - s + t) * 0.5f + 0.5f, s * 0.5f + 0.5f, t * 0.5f + 0.5f};

						/* the proxy that is being lit gets to know the light, too */
						rgb_radiance_to_xyz(radiance, &radiance_xyz);
						if (global_lightmap_control.current_proxy)
						{
							global_lightmap_control.current_proxy->add_light_sample(&i_r_v, radiance_xyz.y, vertex_indices, vertex_scales);
						}
						*solid = false;
						break;
					}
					else
					{
						*solid = true;
					}
				}
			}
		}

		if (fragment_index != fragment_count)
		{
			break;
		}
	}

	return found;
}

/* The mean light of a grid of samples in the pixel. */
void c_texture_chart::get_pixel_radiance(real_point2d const *point, std::list<s_sorted_triangle_entry *> *active_triangles, real_rgb_radiance *radiance, real_matrix4x3 const *transform, bool unrasterized)
{
	s_get_pixel_color_data data;
	bool unused = false; // the original has a variable here that is not used
	std::list<s_sorted_triangle_entry *>::iterator relevant_triangle_iterator = active_triangles->begin();

	set_real_rectangle2d(&data.bounds, point->x - 1.0f, point->x + 1.0f, point->y - 1.0f, point->y + 1.0f);

	while (relevant_triangle_iterator != active_triangles->end())
	{
		s_sorted_triangle_entry const *element = *relevant_triangle_iterator;
		c_texture_chart_triangle const *triangle = &m_triangles[element->triangle_index];

		if (triangle->m_parameterized_triangle_index >= 0 &&
			triangle->m_parameterized_triangle_index < m_parameterized_geometry->m_triangles.size() &&
			m_parameterized_geometry->m_triangles[triangle->m_parameterized_triangle_index].m_valid)
		{
			data.fragments.push_back(c_texture_chart_triangle_fragment());

			c_texture_chart_triangle_fragment *fragment = &data.fragments[data.fragments.size() - 1];

			fragment->build(triangle->m_parameterized_triangle_index, &triangle->m_subchart_relative_vertices[0], &triangle->m_subchart_relative_vertices[1], &triangle->m_subchart_relative_vertices[2]);
			if (fragment->clip_by_rectangle(&data.bounds))
			{
			}
			else
			{
				data.fragments.pop_back();
			}
		}
		++relevant_triangle_iterator;
	}

	if (data.fragments.empty())
	{
		radiance->red = radiance->green = radiance->blue = NO_RADIANCE;
	}
	else
	{
		bool sample_pixel = false;

		/* every slave lights its share of the pixels */
		if (global_lightmap_control.slave_index == NONE)
		{
			sample_pixel = true;
		}
		else if ((sampled_pixel_count + global_lightmap_control.slave_index) % global_lightmap_control.slave_count == 0)
		{
			sample_pixel = true;
		}
		else
		{
			radiance->red = radiance->green = radiance->blue = 0.0f;
		}
		sampled_pixel_count++;

		if (sample_pixel)
		{
			long samples_per_side = global_lightmap_control.pixel_sample_count;
			real half_sample_size = 1.0f / (samples_per_side * 2.0f);
			long y;
			long sample_count = 0;
			long solid_sample_count = 0;
			long fragment_index;
			long fragment_count;
			bool single_fragment;
			real_rgb_radiance summed_radiance;
			bool pixel_should_be_checkerboarded = false;

			summed_radiance.red = summed_radiance.green = summed_radiance.blue = 0.0f;

			find_neighbor_fragments(&data);
			fragment_count = data.fragments.size();
			single_fragment = fragment_count == 1;

			for (y = 0; y < samples_per_side; y++)
			{
				real sample_y = (real)y / samples_per_side + half_sample_size;

				for (long x = 0; x < samples_per_side; x++)
				{
					real sample_x = (real)x / samples_per_side + half_sample_size;
					real_rectangle2d subsample_rectangle;
					bool sample_outside_world;
					real_rgb_radiance sample_radiance;
					bool found;

					set_real_rectangle2d(&subsample_rectangle, point->x - 0.5f + sample_x - half_sample_size, point->x - 0.5f + sample_x + half_sample_size, point->y - 0.5f + sample_y - half_sample_size, point->y - 0.5f + sample_y + half_sample_size);
					sample_outside_world = false;
					found = get_sample_radiance(&data, &pixel_should_be_checkerboarded, unrasterized, &subsample_rectangle, &sample_radiance, transform, &sample_outside_world);
					if (pixel_should_be_checkerboarded)
					{
						sample_count = 1;
					}
					else if (found)
					{
						if (sample_outside_world)
						{
							solid_sample_count++;
						}
						else
						{
							summed_radiance.red += sample_radiance.red;
							summed_radiance.green += sample_radiance.green;
							summed_radiance.blue += sample_radiance.blue;
							sample_count++;
						}
					}
				}
			}

			/* the triangles are smaller than the distance of the points: use their centers */
			if (sample_count == 0 && !pixel_should_be_checkerboarded)
			{
				for (fragment_index = 0; fragment_index < fragment_count; fragment_index++)
				{
					c_texture_chart_triangle_fragment const *fragment = &data.fragments[fragment_index];
					real_point2d centroid;
					real s;
					real t;

					fragment->get_center(&centroid);
					if (fragment->point_inside(&centroid, &s, &t))
					{
						real_point3d world_position;
						real_vector3d world_smooth_normal;
						real_vector3d world_geometry_normal;
						real_rgb_radiance sample_radiance;
						long parameterized_triangle_index = fragment->get_parameterized_triangle_index();
						long intermediate_triangle_index = m_parameterized_geometry->m_triangles[parameterized_triangle_index].m_intermediate_triangle_index;
						bool triangle_is_checkerboard;

						m_parameterized_geometry->get_worldspace_data(parameterized_triangle_index, s, t, &world_position, &world_smooth_normal, &world_geometry_normal, transform, &triangle_is_checkerboard);
						if (triangle_is_checkerboard || unrasterized)
						{
							pixel_should_be_checkerboarded = true;
						}

						if (!pixel_should_be_checkerboarded)
						{
							if (lightmap_point_is_outside_geometry(&world_position, &world_smooth_normal, &world_geometry_normal))
							{
								real_vector3d i_r_v;
								real_xyz_radiance radiance_xyz;

								compute_light_value(intermediate_triangle_index, &world_position, &world_smooth_normal, &world_geometry_normal, &sample_radiance, single_fragment, &i_r_v);

								c_parameterized_triangle const *parameterized_triangle = &m_parameterized_geometry->m_triangles[parameterized_triangle_index];
								c_lightmap_mesh_triangle const *triangle = &m_parameterized_geometry->m_intermediate_geometry->m_mesh_triangles[parameterized_triangle->m_intermediate_triangle_index];
								long vertex_indices[k_vertices_per_triangle_count] = {triangle->m_vertex_indices[0], triangle->m_vertex_indices[1], triangle->m_vertex_indices[2]};
								real vertex_scales[k_vertices_per_triangle_count] = {(1.0f - s + t) * 0.5f + 0.5f, s * 0.5f + 0.5f, t * 0.5f + 0.5f};

								/* the proxy that is being lit gets to know the light, too */
								rgb_radiance_to_xyz(&sample_radiance, &radiance_xyz);
								if (global_lightmap_control.current_proxy)
								{
									global_lightmap_control.current_proxy->add_light_sample(&i_r_v, radiance_xyz.y, vertex_indices, vertex_scales);
								}
								match_assert(THIS_FILE, 2490, sample_radiance.red>=0.f && sample_radiance.green>=0.f && sample_radiance.blue>=0.f);
								sample_count++;
								summed_radiance.red += sample_radiance.red;
								summed_radiance.green += sample_radiance.green;
								summed_radiance.blue += sample_radiance.blue;
							}
							else
							{
								solid_sample_count++;
								sample_radiance.red = sample_radiance.blue = sample_radiance.green = 0.0f;
							}
						}
					}
				}
			}

			if (sample_count == 0)
			{
				if (solid_sample_count > 0)
				{
					radiance->red = radiance->green = radiance->blue = 0.0f;
					radiance->green = SOLID_PIXEL_GREEN;
				}
				else
				{
					radiance->red = radiance->green = radiance->blue = 0.0f;
				}
			}
			else if (global_lightmap_control.checkerboard || pixel_should_be_checkerboarded)
			{
				static bool build_checkerboard = true;
				static real_rgb_radiance dark_radiance;
				static real_rgb_radiance light_radiance;
				byte odd = (byte)(((long)floor(point->x) + (long)floor(point->y)) & 1);

				if (build_checkerboard)
				{
					real_rgb_color temp_color;
					real_linear_rgb_color temp_linear_color;

					build_checkerboard = false;
					temp_color.red = temp_color.green = temp_color.blue = 0.4f;
					color_degamma(&temp_color, &temp_linear_color);
					color_to_radiance(&temp_linear_color, &light_radiance, global_lightmap_control.output.white_reference, global_lightmap_control.output.black_reference, global_lightmap_control.output.schlick_parameter);
					temp_color.red = temp_color.green = temp_color.blue = 0.2f;
					color_degamma(&temp_color, &temp_linear_color);
					color_to_radiance(&temp_linear_color, &dark_radiance, global_lightmap_control.output.white_reference, global_lightmap_control.output.black_reference, global_lightmap_control.output.schlick_parameter);
				}
				*radiance = odd ? light_radiance : dark_radiance;
			}
			else
			{
				match_assert(THIS_FILE, 2556, summed_radiance.red>=0.f && summed_radiance.green>=0.f && summed_radiance.blue>=0.f);
				summed_radiance.red /= sample_count;
				summed_radiance.green /= sample_count;
				summed_radiance.blue /= sample_count;
				*radiance = summed_radiance;
			}
		}
	}
}

/* Empty in this build and not called: neither its name nor its class is certain. */
void c_texture_chart::radiance_changed()
{
}

void c_texture_chart::read_in_radiance_bitmaps(long bitmap_group_index, long *bitmap_index)
{
	bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
	bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2739, bitmap_group)->bitmaps, *bitmap_index, bitmap_data);

	if (!bitmap)
	{
		wprintf(c_string_resource(3877).c_str(), *bitmap_index);
		exit(-1);
	}

	long subchart_count = m_subcharts.size();
	long subchart_index;
	long total_valid_pixel_count = 0;
	long remaining_pixel_count;
	long subchart_pixel_count;
	long x;
	long y;
	long read_pixel_count;
	long pixel_index;

	for (subchart_index = 0; subchart_index < subchart_count; subchart_index++)
	{
		total_valid_pixel_count += m_subcharts[subchart_index].get_valid_pixel_count();
	}

	subchart_index = 0;
	remaining_pixel_count = m_subcharts[subchart_index].get_valid_pixel_count();
	subchart_pixel_count = m_subcharts[subchart_index].m_pixels.size();
	read_pixel_count = 0;
	pixel_index = 0;

	for (y = 0; y < bitmap->height; y++)
	{
		for (x = 0; x < bitmap->width; x++)
		{
			real_rgb_radiance const *source = (real_rgb_radiance const *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

			if (source->red < 0.0f)
			{
				break;
			}
			else
			{
				real_rgb_radiance *destination = &m_subcharts[subchart_index].m_pixels[pixel_index];

				while (destination->red < 0.0f)
				{
					if (pixel_index > subchart_pixel_count)
					{
						wprintf(c_string_resource(3878).c_str(), *bitmap_index);
						exit(-1);
					}
					pixel_index++;
					destination = &m_subcharts[subchart_index].m_pixels[pixel_index];
				}

				destination->red = source->red;
				destination->green = source->green;
				destination->blue = source->blue;
				pixel_index++;
				read_pixel_count++;

				if (--remaining_pixel_count == 0)
				{
					subchart_index++;
					if (subchart_index == subchart_count)
					{
						break;
					}
					else
					{
						remaining_pixel_count = m_subcharts[subchart_index].get_valid_pixel_count();
						subchart_pixel_count = m_subcharts[subchart_index].m_pixels.size();
						pixel_index = 0;
					}
				}
			}
		}
	}

	if (read_pixel_count != total_valid_pixel_count)
	{
		wprintf(c_string_resource(3879).c_str(), *bitmap_index, read_pixel_count, total_valid_pixel_count);
		exit(-1);
	}
	(*bitmap_index)++;
}

/* The pixels of all subcharts lie one after the other in the bitmap, without those that no triangle covers. */
void c_texture_chart::create_radiance_bitmap(long bitmap_group_index, long expected_bitmap_index)
{
	long subchart_count = m_subcharts.size();
	long subchart_index;
	long total_valid_pixel_count = 0;

	for (subchart_index = 0; subchart_index < subchart_count; subchart_index++)
	{
		total_valid_pixel_count += m_subcharts[subchart_index].get_valid_pixel_count();
	}

	bitmap_group *group = bitmap_group_get(bitmap_group_index);
	long output_width = (long)MAX(1.0f, ceil(sqrt((real)total_valid_pixel_count)));
	long output_height = total_valid_pixel_count / output_width + 1;

	match_assert(THIS_FILE, 2849, output_width*output_height>=total_valid_pixel_count);

	long bitmap_index = bitmap_group_add_bitmap_without_pixels(group, (short)output_width, (short)output_height, 1, _bitmap_type_2d, _bitmap_format_rgbfp32, 0);

	if (bitmap_index == NONE)
	{
		wprintf(c_string_resource(3796).c_str());
		exit(-1);
	}
	match_assert(THIS_FILE, 2858, bitmap_index==expected_bitmap_index);
}

void c_texture_chart::write_out_radiance_bitmap(long bitmap_group_index, long bitmap_index)
{
	long subchart_count = m_subcharts.size();
	long subchart_index;
	long total_valid_pixel_count = 0;

	for (subchart_index = 0; subchart_index < subchart_count; subchart_index++)
	{
		total_valid_pixel_count += m_subcharts[subchart_index].get_valid_pixel_count();
	}

	bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
	long output_width = (long)MAX(1.0f, ceil(sqrt((real)total_valid_pixel_count)));
	long output_height = total_valid_pixel_count / output_width + 1;
	bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2880, bitmap_group)->bitmaps, bitmap_index, bitmap_data);
	long dest_u = 0;
	long dest_v = 0;

	for (subchart_index = 0; subchart_index < subchart_count; subchart_index++)
	{
		c_texture_chart_subchart *subchart = &m_subcharts[subchart_index];
		long width = subchart->m_bounds.x1 - subchart->m_bounds.x0;
		long height = subchart->m_bounds.y1 - subchart->m_bounds.y0;
		long x;
		long y;

		for (y = 0; y < height; y++)
		{
			for (x = 0; x < width; x++)
			{
				real_rgb_radiance const *pixel = &subchart->m_pixels[y * width + x];

				if (pixel->red >= 0.0f)
				{
					/* half reals are switched off */
					if (false)
					{
						word *destination = (word *)bitmap_2d_address(bitmap, (short)dest_u, (short)dest_v, 0);

						destination[0] = real_to_half(pixel->red);
						destination[1] = real_to_half(pixel->green);
						destination[2] = real_to_half(pixel->blue);
					}
					else
					{
						real_rgb_radiance *destination = (real_rgb_radiance *)bitmap_2d_address(bitmap, (short)dest_u, (short)dest_v, 0);

						destination->red = pixel->red;
						destination->green = pixel->green;
						destination->blue = pixel->blue;
					}

					dest_u++;
					if (dest_u == output_width)
					{
						dest_u = 0;
						dest_v++;
					}
				}
			}
		}
	}
	match_assert(THIS_FILE, 2932, dest_v*output_width + dest_u==total_valid_pixel_count);

	/* an original bug: the rest of the bitmap is filled with half reals, but its pixels are reals */
	for (; dest_v < output_height; dest_v++)
	{
		for (; dest_u < output_width; dest_u++)
		{
			word *destination = (word *)bitmap_2d_address(bitmap, (short)dest_u, (short)dest_v, 0);

			destination[0] = real_to_half(NO_RADIANCE);
			destination[1] = real_to_half(NO_RADIANCE);
			destination[2] = real_to_half(NO_RADIANCE);
		}
		dest_u = 0;
	}
}

/* A sign, 10 bits of the mantissa and the exponent, from the highest bit to the lowest. */
word real_to_half(real value)
{
	long const exponent_bias = 15;
	long sign = *(long *)&value >> 31;
	long mantissa = *(long *)&value & 0x7FFFFF;
	long exponent = ((*(long *)&value & 0x7FFFFFFF) >> 23) - 127;

	exponent = PIN(exponent, -15, 16);

	long half_sign = sign;
	long half_mantissa = mantissa >> 13;
	long half_exponent = exponent + exponent_bias;
	word half = (word)((half_sign << 15) | (half_mantissa << 5) | half_exponent);

	return half;
}

long c_texture_chart_subchart::get_valid_pixel_count()
{
	long width = m_bounds.x1 - m_bounds.x0;
	long height = m_bounds.y1 - m_bounds.y0;
	long x;
	long y;
	long valid_pixel_count = 0;

	for (y = 0; y < height; y++)
	{
		for (x = 0; x < width; x++)
		{
			real_rgb_radiance const *pixel = &m_pixels[y * width + x];

			if (pixel->red < 0.0f)
			{
			}
			else
			{
				valid_pixel_count++;
			}
		}
	}

	return valid_pixel_count;
}

static bool triangles_intersect2d(real_point2d const *triangle0, real_point2d const *triangle1)
{
	real_point2d const *triangles[2] = {triangle0, triangle1};
	short triangle_index;

	for (triangle_index = 0; triangle_index < 2; triangle_index++)
	{
		for (short edge_index = 0; edge_index < 3; edge_index++)
		{
			real_point2d const *p0 = &triangles[triangle_index][edge_index];
			real_point2d const *p1 = &triangles[triangle_index][edge_index == 2 ? 0 : edge_index + 1];
			real_vector2d edge_normal;
			real distance;
			short point_index;

			edge_normal.i = p1->y - p0->y;
			edge_normal.j = p0->x - p1->x;
			normalize2d(&edge_normal);
			distance = p0->x * edge_normal.i + p0->y * edge_normal.j;

			for (point_index = 0; point_index < 3; point_index++)
			{
				real_point2d const *point = &triangles[!triangle_index][point_index];

				if (point->x * edge_normal.i + point->y * edge_normal.j - distance > _valid_real_epsilon)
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

/* true if a corner of one of the triangles is near an edge of the other */
static bool triangles_touch2d(real_point2d const *triangle0, real_point2d const *triangle1)
{
	bool result = false;
	long edge_index;
	long point_index;
	long pass_index;

	for (pass_index = 0; pass_index < 2; pass_index++)
	{
		real_point2d const *triangle = pass_index ? triangle0 : triangle1;
		real_point2d const *other_triangle = pass_index ? triangle1 : triangle0;

		for (edge_index = 0; edge_index < 3; edge_index++)
		{
			for (point_index = 0; point_index < 3; point_index++)
			{
				real_point2d const *point0 = &triangle[edge_index];
				real_point2d const *point1 = &triangle[(edge_index + 1) % 3];
				real_point2d const *point = &other_triangle[point_index];
				real_vector2d edge;

				vector_from_points2d(point0, point1, &edge);

				if (magnitude_squared2d(&edge) > _real_epsilon)
				{
					real_vector2d edge_to_point;
					real t;

					vector_from_points2d(point0, point, &edge_to_point);
					t = dot_product2d(&edge_to_point, &edge) / magnitude_squared2d(&edge);
					point_from_line2d((real_point2d *)&edge_to_point, &edge, -PIN(t, 0.0f, 1.0f), (real_point2d *)&edge_to_point);
					if (MAX(fabs(edge_to_point.i), fabs(edge_to_point.j)) <= MINIMUM_TRIANGLE_SEPARATION)
					{
						result = true;
						goto done;
					}
				}
			}
		}
	}

done:
	return result;
}

void radiance_to_pixel_color(real_rgb_radiance const *radiance, real_rgb_color *color)
{
	real_linear_rgb_color linear_color;

	radiance_to_output_color(radiance, &linear_color);
	color_regamma(&linear_color, color);
	color->red = PIN(color->red, 0.0f, 1.0f);
	color->green = PIN(color->green, 0.0f, 1.0f);
	color->blue = PIN(color->blue, 0.0f, 1.0f);
}

/* An original bug in all three: + where * is meant. */
long c_texture_chart_subchart::report_memory_usage(long depth) const
{
	long total_size = 0;
	long base_size = sizeof(*this);

	total_size += base_size;

	long triangle_indices_size = m_triangle_indices.size() + sizeof(long);

	total_size += triangle_indices_size;

	long pixels_size = m_pixels.size() + sizeof(real_rgb_radiance);

	total_size += pixels_size;

	long empty_subboxes_size = m_empty_subboxes.size() + 8;

	total_size += empty_subboxes_size;

	lightmap_report_memory_usage("c_texture_chart_subchart (TOTAL)", total_size, depth);
	lightmap_report_memory_usage("c_texture_chart_subchart (base)", base_size, depth + 1);
	lightmap_report_memory_usage("c_texture_chart_subchart (pixels)", pixels_size, depth + 1);
	lightmap_report_memory_usage("c_texture_chart_subchart (empty boxes)", empty_subboxes_size, depth + 1);

	return total_size;
}

long c_texture_chart::report_memory_usage(long depth)
{
	long total_size = 0;
	long base_size = sizeof(*this);

	total_size += base_size;

	long subchart_count = m_subcharts.size();
	long subchart_index;
	long subcharts_size = 0;

	for (subchart_index = 0; subchart_index < subchart_count; subchart_index++)
	{
		long subchart_size = m_subcharts[subchart_index].report_memory_usage(depth + 1);

		subcharts_size += subchart_size;
	}
	total_size += subcharts_size;

	long vertices_size = m_vertices.size() + sizeof(s_texture_chart_vertex);

	total_size += vertices_size;

	long triangles_size = m_triangles.size() + sizeof(c_texture_chart_triangle);

	total_size += triangles_size;

	lightmap_report_memory_usage("c_texture_chart (TOTAL)", total_size, depth);
	lightmap_report_memory_usage("c_texture_chart (subcharts)", subcharts_size, depth + 1);
	lightmap_report_memory_usage("c_texture_chart (vertices)", vertices_size, depth + 1);
	lightmap_report_memory_usage("c_texture_chart (triangles)", triangles_size, depth + 1);

	return total_size;
}

long c_texture_atlas::report_memory_usage(long depth)
{
	long total_size = 0;
	long base_size = sizeof(c_texture_chart); // of a chart, not of the atlas

	total_size += base_size;

	long chart_count = m_charts.size();
	long chart_index;
	long charts_size = 0;

	for (chart_index = 0; chart_index < chart_count; chart_index++)
	{
		long chart_size = m_charts[chart_index]->report_memory_usage(depth + 1);

		charts_size += chart_size;
	}
	total_size += charts_size;

	lightmap_report_memory_usage("c_texture_atlas (TOTAL)", total_size, depth);
	lightmap_report_memory_usage("c_texture_atlas (charts)", charts_size, depth + 1);

	return total_size;
}
