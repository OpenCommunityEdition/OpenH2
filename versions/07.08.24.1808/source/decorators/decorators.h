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

/* decorator_brushes.cpp includes this file by its full path */
#ifndef DECORATORS_H
#define DECORATORS_H "e:\\h2v\\main\\source\\decorators\\decorators.h"
#endif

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

#ifdef TAG_BUILD
/* In the steps of the compressed positions. */
struct s_decorator_group_bounds
{
	long x0;
	long y0;
	long z0;
	long x1;
	long y1;
	long z1;
};

/* In blocks. */
struct s_decorator_block_bounds
{
	long x0;
	long y0;
	long z0;
	long x1;
	long y1;
	long z1;
};

/* Where a placement is stored. */
struct s_decorator_placement_reference
{
	long cache_block_index;
	long group_index;
	long placement_index;
};
#endif

#ifdef TAG_BUILD
class c_decorator_cache_block;
struct s_decorator_group_bounds;
#endif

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

#ifdef TAG_BUILD
	void get_bounds(c_decorator_cache_block const &cache_block, s_decorator_group_bounds *bounds) const;
#endif
};

/* Loaded by the geometry cache. */
struct s_decorator_cache_block_data
{
	tag_block placements;
	tag_block decal_vertices;
	tag_block decal_indices;
	rasterizer_vertex_buffer decal_vertex_buffer;
#ifdef TAG_BUILD
	triangle_buffer decal_triangle_buffer;
#else
	byte pad38[16];
#endif
	tag_block sprite_vertices;
	tag_block sprite_indices;
	rasterizer_vertex_buffer sprite_vertex_buffer;
#ifdef TAG_BUILD
	triangle_buffer sprite_triangle_buffer;
#else
	byte pad78[16];
#endif
};

struct s_visible_cell
{
	long cell_index;
	real_point3d center;
};

#ifdef TAG_BUILD
class c_decorator_placement_definition;
#endif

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

#ifdef TAG_BUILD
	triangle_buffer const *get_decal_triangle_buffer() const
	{
		return &get_data()->decal_triangle_buffer;
	}

	long get_decal_vertex_count() const
	{
		return get_data()->decal_vertices.count;
	}

	triangle_buffer const *get_sprite_triangle_buffer() const
	{
		return &get_data()->sprite_triangle_buffer;
	}

	long get_sprite_vertex_count() const
	{
		return get_data()->sprite_vertices.count;
	}
#endif

	/* 2007: numbers of hardware index buffers, made when they are first drawn; the names are ours */
	long get_decal_index_buffer() const
	{
		return m_decal_index_buffer;
	}

	long get_sprite_index_buffer() const
	{
		return m_sprite_index_buffer;
	}

	void create_sprite_index_buffer() const;
	void create_decal_index_buffer() const;
	void delete_sprite_index_buffer();
	void delete_decal_index_buffer();

#ifdef TAG_BUILD
	void initialize();
	long add_placement(s_decorator_placement const &placement);
	void insert_placement(s_decorator_placement const &placement, long placement_index);
	void set_placement(long placement_index, s_decorator_placement const &placement);
	void delete_placement(long placement_index);
	void delete_buffers();
	void build_buffers(long owner_tag_index);

	static bool postprocess(long tag_index, void *element, bool for_editing);
	static void delete_element(tag_block *block, long element_index);
#endif

#ifdef TAG_BUILD
	/* for the cache file builder */
	tag_block &get_cache_data_block()
	{
		return m_cache_block_data;
	}

	geometry_block_info &get_geometry_block_info()
	{
		return m_geometry_block_info;
	}
#endif

protected:
#ifdef TAG_BUILD
	friend class c_decorator_cell_collection;
	friend class c_decorator_placement_definition;
#endif

	s_decorator_cache_block_data const *get_data() const;
	s_decorator_cache_block_data *get_data();

	geometry_block_info m_geometry_block_info;
	tag_block m_cache_block_data;
	mutable long m_decal_index_buffer;
	mutable long m_sprite_index_buffer;
};

/* A node of the octree over the grid. */
class c_decorator_cell_collection
{
public:
	c_decorator_cell_collection();

#ifdef TAG_BUILD
	void reset();
	long get_group(c_decorator_placement_definition &placement_definition, long decorator_set_index, long class_index, long permutation_index, bool always_add);
	long add_placement_to_group(c_decorator_placement_definition &placement_definition, s_decorator_group *decorator_group, s_decorator_placement const &placement);
	void delete_placement_from_group(c_decorator_placement_definition &placement_definition, s_decorator_group &decorator_group, long placement_index);
	void split_group(c_decorator_placement_definition &placement_definition, long group_index, s_decorator_group_bounds const &bounds);
	s_decorator_placement_reference add_placement(s_decorator_placement const &placement, c_decorator_placement_definition &placement_definition, byte decorator_set_index);
#endif

	short m_child_indices[k_children_per_decorator_cell];
	short m_decorator_cache_block_index;
	short m_decorator_group_count;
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
	static void dispose_from_old_structure_bsp();

#ifdef TAG_BUILD
	typedef void (*t_cell_function)(c_decorator_placement_definition &placement_definition, c_decorator_cell_collection &collection, long cell_x, long cell_y, long cell_z, long dimension);
#endif

#ifdef TAG_BUILD
	enum
	{
		k_maximum_cache_block_count = 4096,
		k_maximum_group_count = 131072,
		k_maximum_cell_collection_count = 65535,
		k_maximum_projected_decal_count = 32768
	};
#endif

	static c_decorator_placement_definition const &get();
#ifdef TAG_BUILD
	static c_decorator_placement_definition &get_for_editing();
#endif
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

	long get_group_count() const;
	void prepare_for_cache(long owner_tag_index);
#ifdef TAG_BUILD
	long add_group();
	s_decorator_group &insert_group(long group_index);
	void delete_group(long group_index);
	void placement_was_inserted(s_decorator_placement_reference const &reference);
	void placement_was_deleted(s_decorator_placement_reference const &reference);
	long add_cell_collection();
	c_decorator_cell_collection &insert_cell_collection(long collection_index);
	long add_cache_block();
	void delete_buffers();
	void build_buffers(long owner_tag_index);

	void for_each_cell(t_cell_function function);
	void merge_groups();
	void split_groups_by_cluster();
	void split_large_groups();
	void print_status(char const *title);

	long get_cell(long cell_x, long cell_y, long cell_z);
	long get_cell(real_point3d const &point);
	s_decorator_placement_reference add_placement(s_decorator_placement const &placement, long cell_x, long cell_y, long cell_z, byte decorator_set_index);
	void add_placements_in_bounds(c_decorator_placement_definition const &source, s_decorator_block_bounds const &bounds);
	long add_projected_decal(s_decorator_projected_decal const &decal);
	void set_projected_decal(s_decorator_projected_decal const &decal, long decal_index);
	void update_projected_decal(s_decorator_projected_decal const &decal, long decal_index);
	void delete_projected_decal(long decal_index);
	void choose_projected_decal_permutation(s_decorator_projected_decal &decal);
	void rebuild(bool update_lighting, bool snap_to_structure, bool delete_unsupported);

	static void build_for_structure_bsp();
#endif
	bool update_placement_lighting(s_decorator_placement &placement, long cell_x, long cell_y, long cell_z) const;

	void process_visibility(render_camera const *camera) const;
	void query_intersect_cells(real_rectangle3d const &bounds) const;

	static long get_visible_cell_count()
	{
		return m_number_of_visible_cells;
	}

	static s_visible_cell const &get_visible_cell(long index)
	{
		match_assert(DECORATORS_H, 254, index>=0 && index<m_number_of_visible_cells);
#ifdef TAG_BUILD
		match_assert(DECORATORS_H, 256, index < k_max_number_of_visible_cells);
#endif

		return m_visible_cells[index];
	}

	void debug_draw_octree() const;
	void debug_draw_visible_cells() const;
	void debug_draw_visible_placements() const;

#ifdef TAG_BUILD
	/* for the cache file builder */
	tag_block_definition const *get_cache_block_definition() const
	{
		return m_cache_blocks.definition;
	}
#endif

	long get_cache_block_count() const
	{
		return m_cache_blocks.count;
	}

private:
#ifdef TAG_BUILD
	friend class c_decorator_brush;
	friend class c_decorator_cell_collection;
#endif

	enum
	{
		k_max_number_of_visible_cells = 256
	};

	void clip_aabb_to_cell(real_rectangle3d *result, real_rectangle3d const *bounds, real_point3d const *center, real size) const
	{
		*result = *bounds;

		if (center->x - size > bounds->x0)
		{
			result->x0 = center->x - size;
		}
		if (center->x + size < bounds->x1)
		{
			result->x1 = center->x + size;
		}
		if (center->y - size > bounds->y0)
		{
			result->y0 = center->y - size;
		}
		if (center->y + size < bounds->y1)
		{
			result->y1 = center->y + size;
		}
		if (center->z - size > bounds->z0)
		{
			result->z0 = center->z - size;
		}
		if (center->z + size < bounds->z1)
		{
			result->z1 = center->z + size;
		}
	}

#ifdef TAG_BUILD

	void for_each_cell_helper(t_cell_function function, long collection_index, long cell_x, long cell_y, long cell_z, long dimension);
	long get_cell_helper(long collection_index, long cell_x, long cell_y, long cell_z, long collection_origin_x, long collection_origin_y, long collection_origin_z, long collection_dimension);
	void delete_duplicates_helper(long collection_index, long cell_x, long cell_y, long cell_z, long dimension);
	void snap_to_structure_helper(long collection_index, long cell_x, long cell_y, long cell_z, long dimension, bool delete_unsupported);
	void rebuild_helper(long collection_index, long cell_x, long cell_y, long cell_z, long dimension, bool update_lighting);
	void add_placements_in_bounds_helper(c_decorator_placement_definition const &source, s_decorator_block_bounds const &bounds, long collection_index, long cell_x, long cell_y, long cell_z, long dimension);
	void build_cache_block(long cache_block_index, long cell_x, long cell_y, long cell_z);
#endif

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
	tag_block m_decorator_cell_collections;
	tag_block m_decals;
};

#ifndef TAG_BUILD

/* ---------- inline code */

/* The conditions of the two that delete are those of the original: the first one tests the other buffer, too. */
inline void c_decorator_cache_block::create_sprite_index_buffer() const
{
	if (get_data()->sprite_indices.count > 0)
	{
		void const *indices = TAG_BLOCK_GET_ELEMENT(&get_data()->sprite_indices, 0, word);

		if (indices)
		{
			rasterizer_index_buffer_new(get_data()->sprite_indices.count, indices, &m_sprite_index_buffer);
		}
	}
}

inline void c_decorator_cache_block::delete_sprite_index_buffer()
{
	if (m_sprite_index_buffer != NONE || m_decal_index_buffer == 0)
	{
		rasterizer_index_buffer_delete(m_sprite_index_buffer);
		m_sprite_index_buffer = NONE;
	}
}

inline void c_decorator_cache_block::create_decal_index_buffer() const
{
	if (get_data()->decal_indices.count > 0)
	{
		void const *indices = TAG_BLOCK_GET_ELEMENT(&get_data()->decal_indices, 0, word);

		if (indices)
		{
			rasterizer_index_buffer_new(get_data()->decal_indices.count, indices, &m_decal_index_buffer);
		}
	}
}

inline void c_decorator_cache_block::delete_decal_index_buffer()
{
	if (m_decal_index_buffer != NONE)
	{
		rasterizer_index_buffer_delete(m_decal_index_buffer);
		m_decal_index_buffer = NONE;
	}
}

#endif

#endif // __DECORATORS_H__
