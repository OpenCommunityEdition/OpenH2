/* ---------- headers */

#include "stdafx.h"

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/tiff_file.h"
#include "cseries/cseries_errors.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_windows.h"
#include "sapien/game_view_message.h"
#include "scenario/scenario.h"
#include "shell/shell_xbox.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

#include <boost/scoped_ptr.hpp>
#include <boost/shared_ptr.hpp>
#include <algorithm>
#include <map>
#include <shlwapi.h>

/* ---------- constants */

#define THIS_FILE ".\\structure_paint_game_view_message_handler.cpp"

enum
{
	STRUCTURE_PAINT_NODE_TAG = 'hehe',

	MINIMUM_STRUCTURE_PAINT_PEN_WIDTH = 1,
	DEFAULT_STRUCTURE_PAINT_PEN_WIDTH = 2,
	MAXIMUM_STRUCTURE_PAINT_PEN_WIDTH = 20,

	STRUCTURE_PAINT_TRANSPARENT_COLOR = RGB(255, 255, 255),
	STRUCTURE_PAINT_PEN_COLOR = RGB(255, 0, 0)
};

/* ---------- prototypes/BITMAP_EXTRACT.CPP */

void extract_pixels_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);

/* ---------- prototypes/RASTERIZER_DEBUG.CPP */

bool rasterizer_debug_get_cluster_vertex_position(structure_cluster_data const *cluster_data, long vertex_index, real_point3d *position);
bool rasterizer_debug_get_cluster_texture_coordinate(structure_cluster_data const *cluster_data, long vertex_index, real_point2d *texcoord);

/* ---------- prototypes */

void structure_cluster_get_triangle(long cluster_index, long part_index, long strip_index, real_point3d *points, real_point2d *texcoords);
void shade_vector2d(real_vector2d const *vector0, real_vector2d const *vector1, real_vector2d const *vector2, real s, real t, real_vector2d *result);
bool point_get_triangle_coordinates(real_point3d const *point, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real *s, real *t);
bool vector_clip_to_plane(real_plane3d const *plane, real_point3d const *point, real_vector3d const *vector, real_point3d *end);

/* ---------- inline functions */

static inline real fast_abs(real x)
{
	*(unsigned long *)&x &= 0x7fffffff;

	return x;
}

static inline real shade_real(real value0, real value1, real value2, real s, real t)
{
	return (value1 - value0) * s + (value2 - value0) * t + value0;
}

/* ---------- classes */

/* A bitmap tag whose pixels GDI can draw on. */
class c_paint_surface
{
public:
	c_paint_surface(char const *name, bitmap_data *source_bitmap, bool copy_pixels);
	~c_paint_surface();

	void copy_to(c_paint_surface *destination)
	{
		bitmap_data const *bitmap = bitmap_group_try_and_get_bitmap(m_tag_index, 0);
		long width = bitmap_mipmap_get_width(bitmap, 0);
		long height = bitmap_mipmap_get_height(bitmap, 0);

		::BitBlt(destination->m_dc, 0, 0, width, height, m_dc, 0, 0, SRCCOPY);
	}

	void copy_transparent_to(c_paint_surface *destination, COLORREF transparent_color)
	{
		bitmap_data const *bitmap = bitmap_group_try_and_get_bitmap(m_tag_index, 0);
		long width = bitmap_mipmap_get_width(bitmap, 0);
		long height = bitmap_mipmap_get_height(bitmap, 0);

		::TransparentBlt(destination->m_dc, 0, 0, width, height, m_dc, 0, 0, width, height, transparent_color);
	}

	void set_pen(COLORREF color, unsigned long width)
	{
		LOGBRUSH lb;
		HGDIOBJ old_pen;

		if (!m_pen.IsNull())
		{
			m_pen.DeleteObject();
		}

		if (!m_brush.IsNull())
		{
			m_brush.DeleteObject();
		}

		lb.lbColor = color;
		lb.lbStyle = BS_SOLID;
		lb.lbHatch = 0;
		m_pen.CreatePen(PS_GEOMETRIC, width, &lb);
		m_brush.CreateSolidBrush(color);
		m_dc.SelectBrush(m_brush);
		old_pen = m_dc.SelectPen(m_pen);

		if (old_pen)
		{
			::DeleteObject(old_pen);
		}
	}

	/* Bitmaps repeat: a line that leaves the bitmap is drawn at both sides. */
	void draw_line(real_point2d const *start, real_point2d const *end)
	{
		bitmap_data const *bitmap = bitmap_group_try_and_get_bitmap(m_tag_index, 0);
		long width = bitmap_mipmap_get_width(bitmap, 0);
		long height = bitmap_mipmap_get_height(bitmap, 0);
		long start_x = real_to_long_round(width * start->x);
		long start_y = real_to_long_round(height * start->y);
		long end_x = real_to_long_round(width * end->x);
		long end_y = real_to_long_round(height * end->y);
		long wrapped_start_x = (width + start_x % width) % width;
		long wrapped_start_y = (height + start_y % height) % height;
		long wrapped_end_x = (width + end_x % width) % width;
		long wrapped_end_y = (height + end_y % height) % height;
		long start_tile_x = start_x - wrapped_start_x;
		long end_tile_x = end_x - wrapped_end_x;
		long start_tile_y = start_y - wrapped_start_y;
		long end_tile_y = end_y - wrapped_end_y;

		if (start_tile_x == end_tile_x && start_tile_y == end_tile_y)
		{
			m_dc.MoveTo(wrapped_start_x, wrapped_start_y);
			m_dc.LineTo(wrapped_end_x, wrapped_end_y);
		}
		else
		{
			m_dc.MoveTo(wrapped_start_x, wrapped_start_y);
			m_dc.LineTo(end_x - start_tile_x, end_y - start_tile_y);
			m_dc.MoveTo(start_x - end_tile_x, start_y - end_tile_y);
			m_dc.LineTo(wrapped_end_x, wrapped_end_y);
		}
	}

	void draw_point(real_point2d const *point, COLORREF color, unsigned long width)
	{
		bitmap_data const *bitmap = bitmap_group_try_and_get_bitmap(m_tag_index, 0);
		long bitmap_width = bitmap_mipmap_get_width(bitmap, 0);
		long bitmap_height = bitmap_mipmap_get_height(bitmap, 0);
		long x = real_to_long_round(bitmap_width * point->x);
		long y = real_to_long_round(bitmap_height * point->y);

		x = (bitmap_width + x % bitmap_width) % bitmap_width;
		y = (bitmap_height + y % bitmap_height) % bitmap_height;
		set_pen(color, width);
		m_dc.Ellipse(x - 1, y - 1, x + 1, y + 1);
	}

	void export_bitmap(char const *directory)
	{
		char const *name = tag_get_name(m_tag_index);
		s_file_reference file;

		if (!directory)
		{
			directory = ".";
		}

		file_reference_create_from_path(&file, csnzprintf(temporary, sizeof(temporary), "%s\\%s.tif", directory, tag_name_strip_path(name)), false);
		file_create_parent_directories_if_not_present(&file);
		tiff_export(&file, bitmap_group_try_and_get_bitmap(m_tag_index, 0));
	}

	WTL::CPen m_pen;
	WTL::CBrush m_brush;
	WTL::CDC m_dc;
	WTL::CBitmap m_dib_section;
	bitmap_data *m_bitmap;
	long m_tag_index;
};

/* What is painted over the diffuse map of a material. */
class c_structure_material_canvas
{
public:
	c_structure_material_canvas(char const *name, bitmap_data *source_bitmap);

	static c_structure_material_canvas *create(long bitmap_group_index);

	void swap_bitmaps(long bitmap_group_index);

	void compose()
	{
		m_original.copy_to(&m_composite);
		m_overlay.copy_transparent_to(&m_composite, STRUCTURE_PAINT_TRANSPARENT_COLOR);
		GdiFlush();
	}

	/* Shows the pen without painting. */
	void draw_cursor(real_point2d const *point)
	{
		compose();
		m_composite.draw_point(point, m_pen_color, m_pen_width);
		GdiFlush();
		rasterizer_bitmap_changed(m_composite.m_bitmap);
	}

	void set_pen(COLORREF color, unsigned long width)
	{
		m_pen_width = width;
		m_pen_color = color;
		m_overlay.set_pen(color, m_pen_width);
	}

	void draw_line(real_point2d const *start, real_point2d const *end)
	{
		m_overlay.draw_line(start, end);
		update();
		m_modified = true;
	}

	void update()
	{
		compose();
		rasterizer_bitmap_changed(m_composite.m_bitmap);
	}

	bool m_modified;
	c_paint_surface m_original;
	c_paint_surface m_composite;
	c_paint_surface m_overlay;
	unsigned long m_pen_width;
	COLORREF m_pen_color;
};

/* The canvases of all materials that were painted on, by the index of their diffuse map. */
class c_structure_painter
{
public:
	c_structure_painter() :
		m_structure_bsp_tag_index(global_structure_bsp_tag_index_get())
	{
	}

	~c_structure_painter();

	boost::shared_ptr<c_structure_material_canvas> get_canvas(long material_index)
	{
		material_index = get_diffuse_map_index(material_index);

		boost::shared_ptr<c_structure_material_canvas> &canvas = m_canvases[material_index];

		if (!canvas.get())
		{
			canvas.reset(c_structure_material_canvas::create(material_index));
			canvas->swap_bitmaps(material_index);
		}

		return canvas;
	}

	void save_overlays()
	{
		char scenario_name[256];
		char base_directory[256];
		s_file_reference directory_reference;
		char *name;

		csstrnzcpy(scenario_name, tag_get_name(global_scenario_index), sizeof(scenario_name));

		if (PathRemoveFileSpec(scenario_name) && (name = strstr(scenario_name, "scenarios\\")) != NULL && (name += sizeof("scenarios\\") - 1) != NULL && *name)
		{
			csnzprintf(base_directory, sizeof(base_directory), "data\\scenarios\\bitmaps\\%s\\overlays", name);
		}
		else
		{
			csnzprintf(base_directory, sizeof(base_directory), "data\\scenarios\\bitmaps\\misc\\%s\\overlays", tag_name_strip_path(tag_get_name(global_scenario_index)));
		}

		file_reference_create_from_path(&directory_reference, base_directory, true);

		if (!file_delete(&directory_reference))
		{
			if (shell_ask_user(csnzprintf(temporary, sizeof(temporary), "Would you like to overwrite the existing structure overlays in:\n\t%s", base_directory), "Overwrite?", _shell_query_yes_no) != _shell_user_yes)
			{
				return;
			}

			directory_create_or_delete_contents(base_directory);
		}

		canvas_map::iterator end = m_canvases.end();

		for (canvas_map::iterator iter = m_canvases.begin(); iter != end; ++iter)
		{
			boost::shared_ptr<c_structure_material_canvas> material_canvas = iter->second;

			if (material_canvas.get() && material_canvas->m_modified)
			{
				material_canvas->m_overlay.export_bitmap(base_directory);
				material_canvas->m_modified = false;
			}
		}
	}

	bool modified()
	{
		bool result = false;
		canvas_map::iterator end = m_canvases.end();

		for (canvas_map::iterator iter = m_canvases.begin(); iter != end; ++iter)
		{
			boost::shared_ptr<c_structure_material_canvas> material_canvas = iter->second;

			if (material_canvas.get() && material_canvas->m_modified)
			{
				result = true;
				break;
			}
		}

		return result;
	}

private:
	typedef std::map<long, boost::shared_ptr<c_structure_material_canvas> > canvas_map;

	long get_diffuse_map_index(long material_index)
	{
		structure_bsp *structure = (struct structure_bsp *)tag_get('sbsp', m_structure_bsp_tag_index);
		geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&structure->materials, material_index, geometry_material);
		long diffuse_map_index = geometry_material_get_diffuse_map_index(material);

		return diffuse_map_index;
	}

	long m_structure_bsp_tag_index;
	canvas_map m_canvases;
};

/* Where the mouse points to in the structure. */
struct s_structure_paint_location
{
	bool set(game_view_message const &message, long *material_index, long *diffuse_map_index, real_point2d *texcoord)
	{
		ray_origin = message.ray_origin;
		ray_vector = message.ray_vector;

		bool result = false;
		collision_result collision;

		if (collision_test_vector(
			FLAG(_collision_test_front_facing_surfaces_bit) |
			FLAG(_collision_test_ignore_two_sided_surfaces_bit) |
			FLAG(_collision_test_ignore_invisible_surfaces_bit) |
			FLAG(_collision_test_instanced_geometry_bit) |
			FLAG(_collision_test_structure_bit), &message.ray_origin, &message.ray_vector, NONE, NONE, &collision))
		{
			geometry_lightmap_lookup geometry;

			result = structure_render_surface_from_point_and_leaf(&collision, &geometry, false);
			cluster_index = geometry.cluster_index;
			part_index = geometry.part_index;
			strip_index = geometry.strip_index;
			s = geometry.s;
			t = geometry.t;

			if (result)
			{
				structure_bsp *structure = global_structure_bsp_get();
				structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster));
				geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.parts, part_index, geometry_part);
				long bitmap_group_index = geometry_material_get_diffuse_map_index(TAG_BLOCK_GET_ELEMENT(&structure->materials, part->material_index, geometry_material));

				structure_cluster_get_triangle(cluster_index, part_index, strip_index, points, texcoords);
				real_point2d const *point0 = &texcoords[0];
				real_point2d diffuse_uv;
				real point_t = t;
				real point_s = s;

				{
					real base = point0->x;

					diffuse_uv.x = (texcoords[1].x - base) * point_s + (texcoords[2].x - base) * point_t + base;
				}
				{
					real base = point0->y;

					diffuse_uv.y = (texcoords[1].y - base) * point_s + (texcoords[2].y - base) * point_t + base;
				}
				*texcoord = diffuse_uv;
				*material_index = part->material_index;
				*diffuse_map_index = bitmap_group_index;
			}
		}

		return result;
	}

	/* Finds where the way from this location to the ray leaves the triangle. */
	bool get_edge_texcoord(real_point3d const *point, real_vector3d const *vector, real_point2d *texcoord) const
	{
		real_plane3d triangle_plane;
		real_point3d projected_point;
		real other_s;
		real other_t;
		bool result = false;

		if (plane3d_from_points(&triangle_plane, &points[0], &points[1], &points[2]) &&
			vector_clip_to_plane(&triangle_plane, point, vector, &projected_point) &&
			point_get_triangle_coordinates(&projected_point, &points[0], &points[1], &points[2], &other_s, &other_t))
		{
			if (other_s <= 0.0f)
			{
				if (!realcmp(s, other_s))
				{
					real fraction = normalize_and_clamp_linear(s, other_s, 0.0f, true);

					shade_vector2d((real_vector2d const *)&texcoords[0], (real_vector2d const *)&texcoords[1], (real_vector2d const *)&texcoords[2], 0.0f, interpolate_linear(t, other_t, fraction), (real_vector2d *)texcoord);
					result = true;
				}
			}
			else if (other_t <= 0.0f)
			{
				if (!realcmp(t, other_t))
				{
					real fraction = normalize_and_clamp_linear(t, other_t, 0.0f, true);

					shade_vector2d((real_vector2d const *)&texcoords[0], (real_vector2d const *)&texcoords[1], (real_vector2d const *)&texcoords[2], interpolate_linear(s, other_s, fraction), 0.0f, (real_vector2d *)texcoord);
					result = true;
				}
			}
			else
			{
				real delta_s = other_s - s;
				real delta_t = other_t - t;
				real delta = delta_t + delta_s;

				if (delta > _real_epsilon)
				{
					real fraction = (1.0f - (s + t)) / delta;

					shade_vector2d((real_vector2d const *)&texcoords[0], (real_vector2d const *)&texcoords[1], (real_vector2d const *)&texcoords[2], fraction * delta_s + s, delta_t * fraction + t, (real_vector2d *)texcoord);
					result = true;
				}
			}
		}

		return result;
	}

	real_point3d ray_origin;
	real_vector3d ray_vector;
	long cluster_index;
	long part_index;
	long strip_index;
	real s;
	real t;
	real_point3d points[3];
	real_point2d texcoords[3];
};

class c_structure_paint_game_view_message_handler : public self_registered_game_view_message_handler
{
public:
	c_structure_paint_game_view_message_handler() :
		m_material_index(NONE),
		m_pen_width(DEFAULT_STRUCTURE_PAINT_PEN_WIDTH)
	{
	}

private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		bool can_handle = global_editor_facade->get_current_node_tag() == STRUCTURE_PAINT_NODE_TAG;

		if (can_handle)
		{
			m_painter.reset(new c_structure_painter);
		}

		return can_handle;
	}

	virtual void process_post(game_view_message const &message)
	{
		s_structure_paint_location paint_collision;
		real_point2d diffuse_uv;
		real_point2d edge_uv;
		long material_index;
		long diffuse_map_index;

		switch (message.type)
		{
		case _game_view_message_key_down:
			switch (message.key)
			{
			case 'T':
				if (editor_is_key_down(VK_CONTROL))
				{
					m_painter->save_overlays();
				}
				break;

			case 'B':
			case 'V':
				switch (message.key)
				{
				case 'B':
					m_pen_width = MIN(m_pen_width + 1, MAXIMUM_STRUCTURE_PAINT_PEN_WIDTH);
					break;

				case 'V':
					m_pen_width = MAX(m_pen_width - 1, MINIMUM_STRUCTURE_PAINT_PEN_WIDTH);
					break;

				default:
					match_vassert(THIS_FILE, 1046, false, "unreachable");
					break;
				}

				if (paint_collision.set(message, &material_index, &diffuse_map_index, &m_texcoord) && m_material_index == material_index)
				{
					select_material(m_material_index);
					m_canvas->draw_cursor(&m_texcoord);
				}
				break;
			}
			break;

		case _game_view_message_left_button_down:
			m_painting = true;

			if (m_location.set(message, &material_index, &diffuse_map_index, &m_texcoord))
			{
				select_material(material_index);
			}
			else
			{
				select_material(NONE);
			}
			break;

		case _game_view_message_left_button_up:
			m_painting = false;
			break;

		case _game_view_message_mouse_move:
			if (paint_collision.set(message, &material_index, &diffuse_map_index, &diffuse_uv))
			{
				if (m_material_index == material_index &&
					m_location.cluster_index == paint_collision.cluster_index &&
					m_location.part_index == paint_collision.part_index &&
					m_location.strip_index == paint_collision.strip_index)
				{
					if (m_painting)
					{
						m_canvas->draw_line(&m_texcoord, &diffuse_uv);
					}
					else if (m_material_index != NONE)
					{
						m_canvas->draw_cursor(&diffuse_uv);
					}
				}
				else if (m_painting)
				{
					/* to the edge of the last triangle, and from the edge of the new one */
					if (m_material_index != NONE && m_location.get_edge_texcoord(&paint_collision.ray_origin, &paint_collision.ray_vector, &edge_uv))
					{
						m_canvas->draw_line(&m_texcoord, &edge_uv);
					}

					select_material(material_index);

					if (material_index != NONE && paint_collision.get_edge_texcoord(&m_location.ray_origin, &m_location.ray_vector, &edge_uv))
					{
						m_canvas->draw_line(&edge_uv, &diffuse_uv);
					}
				}
				else
				{
					if (material_index != m_material_index)
					{
						if (m_material_index != NONE)
						{
							m_canvas->update();
						}

						select_material(material_index);
					}

					if (m_material_index != NONE)
					{
						m_canvas->draw_cursor(&diffuse_uv);
					}
				}

				select_material(material_index);
				m_location = paint_collision;
				m_texcoord = diffuse_uv;
			}
			break;
		}
	}

	virtual void cleanup_handler()
	{
		if (m_painter->modified() && shell_ask_user("Would you like to save?", "Structure painter", _shell_query_yes_no) == _shell_user_yes)
		{
			m_painter->save_overlays();
		}

		select_material(NONE);
		m_painter.reset();
		m_canvas.reset();
		m_painting = false;
	}

	void select_material(long material_index)
	{
		m_material_index = material_index;

		if (material_index != NONE)
		{
			m_canvas = m_painter->get_canvas(material_index);
			m_canvas->set_pen(STRUCTURE_PAINT_PEN_COLOR, m_pen_width);
		}
		else
		{
			m_canvas.reset();
		}
	}

	boost::scoped_ptr<c_structure_painter> m_painter;
	boost::shared_ptr<c_structure_material_canvas> m_canvas;
	s_structure_paint_location m_location;
	bool m_painting;
	long m_material_index;
	real_point2d m_texcoord;
	byte m_unknown88[0x108];
	long m_pen_width;
};

/* ---------- globals */

static c_structure_paint_game_view_message_handler global_structure_paint_game_view_message_handler;

/* ---------- code */

/* Reconstructed: the first function of the object is the iterator for constructors of arrays, but the function with the array was dropped by the linker.
	What it did is a guess: the file gets the triangles of a cluster and draws on bitmaps. */
void structure_paint_draw_triangle(HDC dc, real_point2d const *texcoords, long width, long height)
{
	CPoint points[3];

	for (long vertex_index = 0; vertex_index < NUMBEROF(points); vertex_index++)
	{
		points[vertex_index].x = real_to_long_round(width * texcoords[vertex_index].x);
		points[vertex_index].y = real_to_long_round(height * texcoords[vertex_index].y);
	}

	::Polygon(dc, points, NUMBEROF(points));
}

void structure_cluster_get_triangle(long cluster_index, long part_index, long strip_index, real_point3d *points, real_point2d *texcoords)
{
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster));
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.parts, part_index, geometry_part);
	long first_index = part->indices_start_index + strip_index;
	word const *indices = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.indices, first_index, word);
	long vertex_index;

	if (cluster_data->section.raw_vertices.count > 0)
	{
		for (vertex_index = 0; vertex_index < 3; vertex_index++)
		{
			points[vertex_index] = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.raw_vertices, indices[vertex_index], geometry_vertex)->point.position;
			texcoords[vertex_index] = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.raw_vertices, indices[vertex_index], geometry_vertex)->texcoord;
		}
	}
	else
	{
		for (vertex_index = 0; vertex_index < 3; vertex_index++)
		{
			rasterizer_debug_get_cluster_vertex_position(cluster_data, indices[vertex_index], &points[vertex_index]);
			rasterizer_debug_get_cluster_texture_coordinate(cluster_data, indices[vertex_index], &texcoords[vertex_index]);
		}
	}
}

void shade_vector2d(real_vector2d const *vector0, real_vector2d const *vector1, real_vector2d const *vector2, real s, real t, real_vector2d *result)
{
	result->i = shade_real(vector0->i, vector1->i, vector2->i, s, t);
	result->j = shade_real(vector0->j, vector1->j, vector2->j, s, t);
}

/* The point is point0 + s * (point1 - point0) + t * (point2 - point0). */
bool point_get_triangle_coordinates(real_point3d const *point, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real *s, real *t)
{
	real_vector3d v;
	real_vector3d e0;
	real_vector3d e1;
	real_vector3d n;
	real distance;

	vector_from_points3d(point0, point, &v);
	vector_from_points3d(point0, point1, &e0);
	vector_from_points3d(point0, point2, &e1);
	cross_product3d(&e0, &e1, &n);
	distance = dot_product3d(&n, &v);

	if (distance * distance < magnitude_squared3d(&n) * _real_epsilon)
	{
		short projection = projection_from_vector3d(&n);
		bool sign = projection_sign_from_vector3d(&n, projection);
		real_vector2d u;
		real_vector2d p;
		real_vector2d local_v;
		real determinant;

		project_point3d((real_point3d const *)&e0, projection, sign, (real_point2d *)&u);
		project_point3d((real_point3d const *)&v, projection, sign, (real_point2d *)&p);
		project_point3d((real_point3d const *)&e1, projection, sign, (real_point2d *)&local_v);
		determinant = cross_product2d(&u, &local_v);

		if (determinant != 0.0f)
		{
			real inverse_determinant = 1.0f / determinant;

			*s = cross_product2d(&p, &local_v) * inverse_determinant;
			*t = cross_product2d(&u, &p) * inverse_determinant;

			return true;
		}
	}

	return false;
}

/* Returns whether the vector reaches the plane; the end is where it does. */
bool vector_clip_to_plane(real_plane3d const *plane, real_point3d const *point, real_vector3d const *vector, real_point3d *end)
{
	real t = 1.0f;
	real_vector3d direction = *vector;

	if (normalize3d(&direction) != 0.0f)
	{
		real distance = plane3d_distance_to_point(plane, point);
		real rate = dot_product3d(&plane->n, vector);

		if (SGN(distance) != SGN(rate) && fast_abs(rate) > 0.001f)
		{
			t = fast_abs(distance / rate);
		}

		point_from_line3d(point, vector, t, end);
	}

	return t < 1.0f;
}

void c_structure_material_canvas::swap_bitmaps(long bitmap_group_index)
{
	long composite_index = m_composite.m_tag_index;

	if (composite_index != NONE && bitmap_group_index != NONE)
	{
		tag_block *block = tag_get_root_block(bitmap_group_index);
		tag_block *composite_block = tag_get_root_block(composite_index);

		std::swap(block->address, composite_block->address);
		bitmap_rebuild(bitmap_group_try_and_get_bitmap(bitmap_group_index, 0));
		bitmap_rebuild(bitmap_group_try_and_get_bitmap(composite_index, 0));
		rasterizer_bitmap_changed(bitmap_group_try_and_get_bitmap(bitmap_group_index, 0));
		rasterizer_bitmap_changed(bitmap_group_try_and_get_bitmap(composite_index, 0));
	}
}

c_paint_surface::c_paint_surface(char const *name, bitmap_data *source_bitmap, bool copy_pixels)
{
	struct
	{
		BITMAPINFOHEADER header;
		DWORD masks[3];
	} bmi;
	bitmap_group *group;
	bitmap_data *bitmap;
	long new_index;

	m_tag_index = tag_new(BITMAP_GROUP_TAG, name);
	group = bitmap_group_get(m_tag_index);
	new_index = bitmap_group_add_bitmap(group, 1, 1, 1, 0, copy_pixels ? _bitmap_format_a8r8g8b8 : _bitmap_format_x8r8g8b8, 0);
	bitmap = bitmap_group_try_and_get_bitmap(m_tag_index, new_index);
	bitmap->width = source_bitmap->width;
	bitmap->height = source_bitmap->height;

	bmi.header.biSize = sizeof(bmi.header);
	bmi.header.biWidth = source_bitmap->width;
	bmi.header.biHeight = -(source_bitmap->height * source_bitmap->depth);
	bmi.header.biPlanes = 1;
	bmi.header.biBitCount = 32;
	bmi.header.biCompression = BI_BITFIELDS;
	bmi.header.biSizeImage = 0;
	bmi.header.biXPelsPerMeter = 0;
	bmi.header.biYPelsPerMeter = 0;
	bmi.header.biClrUsed = 0;
	bmi.header.biClrImportant = 0;
	bmi.masks[0] = 0xff0000;
	bmi.masks[1] = 0xff00;
	bmi.masks[2] = 0xff;

	m_dc.CreateCompatibleDC();
	m_dib_section.CreateDIBSection(m_dc, (BITMAPINFO const *)&bmi, DIB_RGB_COLORS, &bitmap->base_address, NULL, 0);
	m_dc.SelectBitmap(m_dib_section);
	m_bitmap = bitmap;

	if (copy_pixels)
	{
		extract_pixels_from_mipmap(source_bitmap, bitmap, 0);
		bitmap->format = _bitmap_format_x8r8g8b8;
		rasterizer_bitmap_new(bitmap);
	}
	else
	{
		m_dc.BitBlt(0, 0, source_bitmap->width, source_bitmap->height, NULL, 0, 0, WHITENESS);
	}
}

c_paint_surface::~c_paint_surface()
{
	tag_unload(m_tag_index);
	m_tag_index = NONE;
}

c_structure_material_canvas::c_structure_material_canvas(char const *name, bitmap_data *source_bitmap) :
	m_modified(false),
	m_original(CString(name) + "_blahughhell", source_bitmap, true),
	m_composite(CString(name) + "_blahfoohell", source_bitmap, true),
	m_overlay(CString(name) + "_overlay", source_bitmap, false)
{
}

c_structure_material_canvas *c_structure_material_canvas::create(long bitmap_group_index)
{
	c_structure_material_canvas *canvas = NULL;
	bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, 0);

	if (bitmap)
	{
		canvas = new c_structure_material_canvas(tag_get_name(bitmap_group_index), bitmap);
	}

	return canvas;
}

/* Gives the materials their own bitmaps back. */
c_structure_painter::~c_structure_painter()
{
	canvas_map::iterator end = m_canvases.end();

	for (canvas_map::iterator iter = m_canvases.begin(); iter != end; ++iter)
	{
		boost::shared_ptr<c_structure_material_canvas> material_canvas = iter->second;

		if (material_canvas.get())
		{
			material_canvas->swap_bitmaps(iter->first);
		}
	}
}

