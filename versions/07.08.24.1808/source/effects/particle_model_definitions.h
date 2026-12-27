#ifndef __PARTICLE_MODEL_DEFINITIONS_H__
#define __PARTICLE_MODEL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "effects/particle_property_definitions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

enum string_id;
class c_particle;
class c_particle_location;
class c_particle_state_list;
class c_particle_system;

/* ---------- classes */

/* One of the models of a definition: a range of its indices. */
class c_particle_model
{
public:
	unsigned short get_index_start(void) const
	{
		return m_index_start;
	}

	unsigned short get_index_count(void) const
	{
		return m_index_count;
	}

#ifdef TAG_BUILD
	enum
	{
		k_maximum_count = 256
	};

	void set_index_range(unsigned short index_start, unsigned short index_count)
	{
		m_index_start = index_start;
		m_index_count = index_count;
	}

	void set_name(string_id name)
	{
		m_name = name;
	}

	static wchar_t *format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
#endif

private:
	string_id m_name;
	unsigned short m_index_start;
	unsigned short m_index_count;
};

#ifdef TAG_BUILD
/* What a vertex of the source geometry has. */
struct s_particle_model_vertex
{
	real_point3d position;
	real_vector3d normal;
	real_vector3d tangent;
	real_vector3d binormal;
	real_point2d texcoord;
};
#endif

class c_particle_model_definition
{
	friend class c_particle_model_definition_interface;

public:
#ifdef TAG_BUILD
	enum
	{
		k_maximum_model_vertices = 32768,
		k_maximum_model_indices = 32768
	};

	struct s_cached_data
	{
		rasterizer_vertex_buffer vertex_buffer;
	};

	c_particle_model &get_model(long model_index)
	{
		return *TAG_BLOCK_GET_ELEMENT(&m_models, model_index, c_particle_model);
	}

#endif
	long get_vertex_count(void) const
	{
		return m_vertices.count;
	}

	long get_index_count(void) const
	{
		return m_indices.count;
	}
#ifdef TAG_BUILD

	triangle_buffer const *get_triangle_buffer(void) const
	{
		return &m_triangle_buffer;
	}

#endif
	long get_index_buffer(void) const;
	void create_index_buffer(void);
	void delete_index_buffer(void);
#ifdef TAG_BUILD

	void add_indices(word const *indices, long count);
	void add_vertices(s_particle_model_vertex const *vertices, long count);
	void clear(void);
	long new_model(string_id name);
	void delete_model(long model_index);

	static void construct(c_particle_model_definition *definition);
	static bool postprocess(long tag_index, bool for_editing);
	static void delete_element(tag_block *block, long element_index);
#endif

	enum
	{
		_orientation_screen_facing = 0,
		_orientation_parallel_to_direction,
		_orientation_perpendicular_to_direction,
		_orientation_vertical,
		_orientation_horizontal,
		k_orientation_count
	};

	static c_particle_model_definition const *get(long definition_index)
	{
		return (c_particle_model_definition const *)tag_get(PARTICLE_MODEL_DEFINITION_TAG, definition_index);
	}

	void render_particles(c_particle_system const *system, c_particle_location const *location, long shader_index, long layer_index, long pass_index) const;
	bool loaded_in_cache(void) const;

#ifdef TAG_BUILD
	long get_shader_index(void) const
	{
		return m_shader.index;
	}
#endif

	rasterizer_vertex_buffer const *get_vertex_buffer(void) const
	{
		return &get_cached_data()->vertex_buffer;
	}

	c_particle_model const &get_model(long model_index) const
	{
		return *TAG_BLOCK_GET_ELEMENT(&m_models, model_index, c_particle_model const);
	}

	unsigned short const *get_indices(void) const
	{
		return (unsigned short const *)tag_block_get_address(&m_indices);
	}

#ifdef TAG_BUILD
	/* for the cache file builder */
	static c_particle_model_definition *get_writable(long definition_index)
	{
		return (c_particle_model_definition *)tag_get(PARTICLE_MODEL_DEFINITION_TAG, definition_index);
	}

	tag_block &get_cache_data_block()
	{
		return m_cached_data;
	}

	geometry_block_info &get_geometry_block_info()
	{
		return m_geometry_block_info;
	}
#endif

private:
#ifndef TAG_BUILD
	struct s_cached_data
	{
		rasterizer_vertex_buffer vertex_buffer;
	};
#endif

	static void render_callback(c_particle const *particle, c_particle_state_list *particle_states, real_point3d const &position, real_vector3d const &direction, real scale, real_argb_color const &tint_color, void *user_data);
	s_cached_data *get_cached_data(void) const;

	unsigned long m_flags;
	long m_orientation;
	byte unknown8[0x10];
	tag_reference m_shader;
	c_particle_property m_scale_x;
	c_particle_property m_scale_y;
	c_particle_property m_scale_z;
	c_particle_property m_rotation;
	tag_reference m_collision_effect;
	tag_reference m_death_effect;
	tag_block m_locations;
	tag_block m_attached_particle_systems;
	tag_block m_models;
	tag_block m_vertices;
	tag_block m_indices;
	tag_block m_cached_data;
	geometry_block_info m_geometry_block_info;
#ifdef TAG_BUILD
	triangle_buffer m_triangle_buffer;
#else
	byte m_triangle_buffer[0x10];
#endif
	long m_unknown_flags;
	unsigned long m_used_particle_states;
	long m_index_buffer;
};

#ifndef TAG_BUILD
void rasterizer_index_buffer_new(long index_count, void const *indices, long *index_buffer);
void rasterizer_index_buffer_delete(long index_buffer);

/* main_game.cpp calls it where the map is loaded */
inline void c_particle_model_definition::create_index_buffer(void)
{
	if (get_index_count() && (m_index_buffer == NONE || m_index_buffer == 0))
	{
		unsigned short const *indices = (unsigned short const *)tag_block_get_address(&m_indices);

		if (indices)
		{
			rasterizer_index_buffer_new(get_index_count(), indices, &m_index_buffer);
		}
	}
}

inline void c_particle_model_definition::delete_index_buffer(void)
{
	if (m_index_buffer != NONE)
	{
		rasterizer_index_buffer_delete(m_index_buffer);
		m_index_buffer = NONE;
	}
}
#endif

#endif // __PARTICLE_MODEL_DEFINITIONS_H__
