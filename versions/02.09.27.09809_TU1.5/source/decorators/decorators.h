#ifndef __DECORATORS_H__
#define __DECORATORS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "decorators/decorator_definitions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define DECORATORS_H "..\\..\\source\\decorators\\decorators.h"

static real k_decorator_block_fade_distance = 10.0f * k_decorator_block_size / 2.0f;

enum
{
	k_maximum_decorator_cells_per_dimension = 256,
	k_default_decorator_cells_per_dimension = 8,
	k_children_per_decorator_cell = 8
};

/* ---------- forward declarations */

struct render_camera;
struct s_decorator_projected_decal;

/* ---------- types */

/* Placements of the same permutation in the same cell and cluster. */
struct s_decorator_group
{
	char decorator_set_index;
	byte class_index;
	byte permutation_index;
	byte compressed_radius;
	short cluster_index;
	short m_decorator_cache_block_index;
	short first_placement_index;
	short placement_count;
	word first_vertex_index;
	word vertex_count;
	word first_index_index;
	word index_count;
	unsigned long x : 10;
	unsigned long y : 10;
	unsigned long z : 12;
};

/* Loaded by the geometry cache. */
struct s_decorator_cache_block_data
{
	tag_block placements;
	tag_block decal_vertices;
	tag_block decal_indices;
	rasterizer_vertex_buffer decal_vertex_buffer;
	byte pad38[16];
	tag_block sprite_vertices;
	tag_block sprite_indices;
	rasterizer_vertex_buffer sprite_vertex_buffer;
	byte pad78[16];
};

struct s_visible_cell
{
	long cell_index;
	real_point3d center;
};

class c_decorator_cache_block
{
public:
	s_decorator_placement const &get_placement(long placement_index) const;
	long get_placement_count() const;
	bool loaded_in_cache() const;
	void prepare_for_cache(long owner_tag_index);

	rasterizer_vertex_buffer const *get_decal_vertex_buffer() const
	{
		return &get_data()->decal_vertex_buffer;
	}

	rasterizer_vertex_buffer const *get_sprite_vertex_buffer() const
	{
		return &get_data()->sprite_vertex_buffer;
	}

protected:
	s_decorator_cache_block_data const *get_data() const;
	s_decorator_cache_block_data *get_data();

	geometry_block_info m_geometry_block_info;
	tag_block m_cache_block_data;
};

/* A node of the octree over the grid. */
class c_decorator_cell_collection
{
public:
	c_decorator_cell_collection();

	short m_child_indices[k_children_per_decorator_cell];
	short m_cache_block_index;
	short m_group_count;
	long m_first_group_index;
};

class c_decorator_placement_definition
{
public:
	static void initialize() {}
	static void dispose() {}
	static void initialize_for_new_map() {}
	static void dispose_from_old_map() {}
	static void initialize_for_new_structure_bsp();
	static void dispose_from_old_structure_bsp() {}
	static void build_for_new_structure_bsp();

	static c_decorator_placement_definition const &get();
	static c_decorator_placement_definition const &get_tag(long tag_index);
	static void new_block_proc(void *block);

	c_decorator_placement_definition();

	c_decorator_cell_collection &get_decorator_collection(long collection_index);
	c_decorator_cell_collection const &get_decorator_collection(long collection_index) const;
	c_decorator_cache_block &get_decorator_cache_block(long cache_block_index);
	c_decorator_cache_block const &get_decorator_cache_block(long cache_block_index) const;
	s_decorator_group &get_decorator_group(long group_index);
	s_decorator_group const &get_decorator_group(long group_index) const;
	s_decorator_projected_decal const &get_projected_decal(long decal_index) const;
	static long get_decal_block_offset();

	void prepare_for_cache(long owner_tag_index);
	bool update_placement_lighting(s_decorator_placement &placement, long cell_x, long cell_y, long cell_z) const;

	void process_visibility(render_camera const *camera) const;
	void query_intersect_cells(real_rectangle3d const &bounds) const;

	static long get_visible_cell_count()
	{
		return m_number_of_visible_cells;
	}

	static s_visible_cell const &get_visible_cell(long index)
	{
		match_assert(DECORATORS_H, 252, index>=0 && index<m_number_of_visible_cells);

		return m_visible_cells[index];
	}

	void debug_draw_octree() const;
	void debug_draw_visible_cells() const;
	void debug_draw_visible_placements() const;

private:
	enum
	{
		k_max_number_of_visible_cells = 256
	};

	void clip_aabb_to_cell(real_rectangle3d *result, real_rectangle3d const *bounds, real_point3d const *center, real size) const
	{
		*result = *bounds;

		if (center->x - size > bounds->x0)
		{
			result->x0 = (center->x - size);
		}
		if (center->x + size < bounds->x1)
		{
			result->x1 = (center->x + size);
		}
		if (center->y - size > bounds->y0)
		{
			result->y0 = (center->y - size);
		}
		if (center->y + size < bounds->y1)
		{
			result->y1 = (center->y + size);
		}
		if (center->z - size > bounds->z0)
		{
			result->z0 = (center->z - size);
		}
		if (center->z + size < bounds->z1)
		{
			result->z1 = (center->z + size);
		}
	}

	void process_visibility_helper(short cell_index, real_plane3d const *planes, real_rectangle3d const *bounds, real_point3d const *center, real size) const;
	bool frustum_cull_cell(real_point3d const *center, real size, real_plane3d const *planes) const;
	void debug_draw_octree_helper(short cell_index, real_point3d const *center, real size) const;

	static c_decorator_placement_definition g_placement;
	static s_visible_cell m_visible_cells[k_max_number_of_visible_cells];
	static long m_number_of_visible_cells;

	real_point3d m_grid_origin;
	long m_cell_count_per_dimension;
	tag_block m_cache_blocks;
	tag_block m_groups;
	tag_block m_cells;
	tag_block m_decals;
};

#endif // __DECORATORS_H__
