#ifndef __TEXTURE_ATLAS_H__
#define __TEXTURE_ATLAS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"

#include <list>
#include <vector>

/* ---------- constants */

enum
{
	k_maximum_clipped_triangle_points = 12
};

/* ---------- types */

struct geometry_section;
struct s_get_pixel_color_data;
struct s_sorted_triangle_entry;
struct structure_lightmap_section;
class c_parameterized_geometry;
class c_texture_chart;

struct s_texture_chart_vertex
{
	real_point2d m_point;

	/* filled for the lighting of the vertices */
	real_vector3d m_incident_direction;
	real m_incident_intensity;
	real_rgb_color m_color;

	long m_parameterized_vertex_index;
	long m_sample_count;
};

class c_texture_chart_triangle
{
public:
	c_texture_chart_triangle()
	{
		unknown_1C[0] = NONE;
		unknown_1C[1] = NONE;
		unknown_1C[2] = NONE;
	}

	long m_parameterized_triangle_index;
	long m_strip_index;
	long m_section_solid_triangle_index;
	long m_subchart_index;

	/* into the vertices of the chart */
	long m_vertex_indices[3];

	long unknown_1C[3];
	byte unknown_28[0x10];
	real_plane3d m_plane;

	/* the points on the texture of the subchart, and how far they reach */
	real_point2d m_subchart_relative_vertices[3];
	real m_ymax;
	real m_ymin;
};

/* Triangles of a chart that do not overlap each other on the texture. */
class c_texture_chart_subchart
{
public:
	void compute_bounds(c_texture_chart const *chart);
	bool pixel_is_empty(long x, long y);

	unsigned long get_pixel(long x, long y) const
	{
		return m_pixels[x + y * (m_bounds.x1 - m_bounds.x0)];
	}

	void adjust(long y0, long y1, long x0, long x1);
	void find_empty_subboxes();

	std::vector<long> m_triangle_indices;
	rectangle2d m_bounds;
	real_rectangle2d m_real_bounds;
	real_rectangle2d m_packed_bounds;
	long m_material_index;
	std::vector<unsigned long> m_pixels;
	std::vector<rectangle2d> m_empty_subboxes;

	/* the subchart in whose empty subbox this one lies */
	c_texture_chart_subchart *m_parent;

	/* x and y are swapped on the atlas */
	bool m_rotated;
};

/* The triangles of a part that are connected on the texture. */
class c_texture_chart
{
public:
	void get_flattened_triangle_neighbors(long triangle_index, long *neighbors);
	void get_packed_triangle_vertices(long triangle_index, real_point2d *points);
	void get_subchart_relative_triangle_vertices(long triangle_index, real_point2d *points);
	void build_subcharts();

	std::vector<c_texture_chart_subchart> m_subcharts;
	std::vector<s_texture_chart_vertex> m_vertices;
	std::vector<c_texture_chart_triangle> m_triangles;
	long m_material_index;
	c_parameterized_geometry *m_parameterized_geometry;

	/* for every triangle of the parameterized geometry, its index in this chart */
	std::vector<long> m_flattened_triangle_indices;
};

/* What is left of a triangle within the bounds of a pixel. */
class c_texture_chart_triangle_fragment
{
public:
	void build(long parameterized_triangle_index, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2);
	bool clip_by_rectangle(real_rectangle2d const *bounds);

	real_point2d m_clipped_points[k_maximum_clipped_triangle_points];
	real_point2d m_points[3];
	long m_clipped_point_count;
	long m_parameterized_triangle_index;
};

/* The lightmap texture of a section. */
class c_texture_atlas
{
public:
	c_texture_atlas() :
		m_unknown_18(0),
		m_section_index(NONE),
		m_parameterized_geometry(NULL)
	{
	}

	void pack(long unused);
	void prepare_for_rasterization();
	void rasterize_subcharts(long *progress, long total_pixel_count);
	void analyze_subcharts();
	long rasterize(long bitmap_group_index);
	void compute_per_vertex_info();
	void find_neighbor_fragments(s_get_pixel_color_data *data);
	void write_to_tag(geometry_section const *section, structure_lightmap_section *lightmap_section);

	std::vector<c_texture_chart> m_charts;
	real m_width;
	real m_height;
	long m_unknown_18;
	long m_object_index;
	long m_section_index;
	c_parameterized_geometry *m_parameterized_geometry;

private:
	unsigned long get_pixel_color(real_point2d const *point, std::list<s_sorted_triangle_entry *> *active_triangles);
};

#endif // __TEXTURE_ATLAS_H__
