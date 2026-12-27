#ifndef __TEXTURE_ATLAS_H__
#define __TEXTURE_ATLAS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_memory.h"

#include <list>

/* ---------- constants */

enum
{
	k_maximum_clipped_triangle_points = 12
};

/* ---------- types */

class c_parameterized_geometry;
class c_texture_atlas;
class c_texture_chart;
struct s_get_pixel_color_data;
struct s_sorted_triangle_entry;

struct s_texture_chart_vertex
{
	real_point2d point;
	long parameterized_vertex_index;
};

/* ---------- classes */

class c_texture_chart_triangle
{
public:
	c_texture_chart_triangle()
	{
		m_neighbor_indices[0] = NONE;
		m_neighbor_indices[1] = NONE;
		m_neighbor_indices[2] = NONE;
	}

	long m_parameterized_triangle_index;
	long m_strip_index;
	long m_section_solid_triangle_index;
	long m_subchart_index;

	/* into the vertices of the chart */
	long m_vertex_indices[k_vertices_per_triangle_count];
	long m_neighbor_indices[k_vertices_per_triangle_count];

	/* one more than the vertices reach in every direction; compute_triangle_bounds fills them, which nobody calls */
	real_rectangle2d m_bounds;

	/* the points on the texture of the subchart, and how far they reach */
	real_point2d m_subchart_relative_vertices[k_vertices_per_triangle_count];
	real m_ymax;
	real m_ymin;
};

/* Triangles of a chart that do not overlap each other on the texture. */
class c_texture_chart_subchart
{
public:
	void compute_bounds(c_texture_chart const *chart);
	long get_valid_pixel_count();
	bool pixel_is_empty(long x, long y);

	bool pixel_has_no_radiance(long x, long y);

	real_rgb_radiance *get_pixel(long x, long y)
	{
		long width = m_size.x;
		long height = m_size.y;

		return &m_pixels[x + y * width];
	}

	real_rgb_radiance const *get_pixel(long x, long y) const
	{
		long width = m_size.x;
		long height = m_size.y;

		return &m_pixels[x + y * width];
	}

	/* empty in this build */
	void packed_bounds_changed();

	void adjust(long y0, long y1, long x0, long x1);
	void reduce(real maximum_difference);
	void find_empty_subboxes();
	long report_memory_usage(long depth) const;

	std::vector<long, c_lightmap_allocator<long > > m_triangle_indices;
	long_rectangle2d m_bounds;
	real_rectangle2d m_real_bounds;
	real_rectangle2d m_packed_bounds;
	long m_material_index;
	std::vector<real_rgb_radiance, c_lightmap_allocator<real_rgb_radiance > > m_pixels;
	std::vector<long_rectangle2d, c_lightmap_allocator<long_rectangle2d > > m_empty_subboxes;

	/* the subchart in whose empty subbox this one lies */
	c_texture_chart_subchart *m_parent;

	/* x and y are swapped on the atlas */
	bool m_rotated;

	/* how often the pixels were made half as many in each direction */
	long m_reduction_count;

	long_point2d m_size;
};

/* What is left of a triangle within the bounds of a pixel. */
class c_texture_chart_triangle_fragment
{
public:
	void build(long parameterized_triangle_index, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2);
	bool clip_by_rectangle(real_rectangle2d const *bounds);
	void get_center(real_point2d *center) const;
	bool point_inside(real_point2d const *point, real *s, real *t) const;

	long get_parameterized_triangle_index() const
	{
		return m_parameterized_triangle_index;
	}

	real_point2d const *get_points() const
	{
		return m_points;
	}

private:
	real_point2d m_clipped_points[k_maximum_clipped_triangle_points];
	real_point2d m_points[3];
	long m_clipped_point_count;
	long m_parameterized_triangle_index;
};

/* The triangles of a part of a section on the texture. */
class c_texture_chart
{
public:
	void compute_triangle_bounds(long triangle_index);
	void get_flattened_triangle_neighbors(long triangle_index, long *neighbors);
	void get_intermediate_triangle_neighbors(long triangle_index, long *neighbors);
	void get_triangle_vertices(long triangle_index, real_point2d *points);
	void get_packed_triangle_vertices(long triangle_index, real_point2d *points);
	void get_subchart_relative_triangle_vertices(long triangle_index, real_point2d *points);
	bool triangles_share_vertex(long triangle_index0, long triangle_index1);
	void build_subcharts();
	void prepare_for_rasterization();
	void rasterize_subcharts(long *progress, long total_pixel_count, real_matrix4x3 const *transform, bool unrasterized);
	void radiance_changed();
	void create_radiance_bitmap(long bitmap_group_index, long expected_bitmap_index);
	void write_out_radiance_bitmap(long bitmap_group_index, long bitmap_index);
	void read_in_radiance_bitmaps(long bitmap_group_index, long *bitmap_index);
	long report_memory_usage(long depth);

	s_texture_chart_vertex *get_vertex(long vertex_index)
	{
		return &m_vertices[vertex_index];
	}

	s_texture_chart_vertex const *get_vertex(long vertex_index) const
	{
		return &m_vertices[vertex_index];
	}

	c_texture_chart_triangle *get_triangle(long triangle_index)
	{
		return &m_triangles[triangle_index];
	}

	c_texture_chart_triangle const *get_triangle(long triangle_index) const
	{
		return &m_triangles[triangle_index];
	}

	c_lightmap_block_array<c_texture_chart_subchart> m_subcharts;
	c_lightmap_block_array<s_texture_chart_vertex> m_vertices;
	c_lightmap_block_array<c_texture_chart_triangle> m_triangles;
	c_texture_atlas *m_atlas;
	long m_material_index;
	c_parameterized_geometry *m_parameterized_geometry;

	/* for every triangle of the parameterized geometry */
	std::vector<long, c_lightmap_allocator<long > > m_parameterized_triangle_triangle_indices;

private:
	void find_neighbor_fragments(s_get_pixel_color_data *data);
	bool get_sample_radiance(s_get_pixel_color_data *data, bool *hit_unrasterized, bool unrasterized, real_rectangle2d const *sample_bounds, real_rgb_radiance *radiance, real_matrix4x3 const *transform, bool *solid);
	void get_pixel_radiance(real_point2d const *point, std::list<s_sorted_triangle_entry *> *active_triangles, real_rgb_radiance *radiance, real_matrix4x3 const *transform, bool unrasterized);
};

/* The charts of a section. */
class c_texture_atlas
{
public:
	c_texture_atlas()
	{
		m_section_index = NONE;
		m_parameterized_geometry = NULL;
	}

	void analyze_subcharts(bool reduce);
	void pack(long unused);
	long rasterize(long bitmap_group_index);
	long report_memory_usage(long depth);

	std::vector<c_texture_chart *, c_lightmap_allocator<c_texture_chart * > > m_charts;
	real_point2d m_texture_bounds;
	c_parameterized_geometry *m_parameterized_geometry;
	long m_object_index;
	long m_section_index;
	long m_palette_index;
	long m_bitmap_index;
};

#endif // __TEXTURE_ATLAS_H__
