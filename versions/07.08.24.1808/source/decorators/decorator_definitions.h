#ifndef __DECORATOR_DEFINITIONS_H__
#define __DECORATOR_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* every file that includes this gets these */
static real const k_decorator_block_size = 8.0f;
static real k_decorator_block_half_size = k_decorator_block_size / 2.0f;
static real k_decorator_block_inverse_size = 1.0f / k_decorator_block_size;
static real k_decorator_block_radius = k_decorator_block_half_size * 1.4142135f;

/* The number of steps of each compressed value of a placement. */
#define DECORATOR_POSITION_XY_STEPS 1023.0f
#define DECORATOR_POSITION_Z_STEPS 4095.0f
#define DECORATOR_UP_VECTOR_STEPS 15.0f
#define DECORATOR_ROTATION_STEPS 15.0f
#define DECORATOR_SCALE_STEPS 15.0f
#define DECORATOR_LIGHT_VECTOR_IJ_STEPS 2047.0f
#define DECORATOR_LIGHT_VECTOR_K_STEPS 1023.0f

enum e_decorator_type
{
	_decorator_type_model = 0,
	_decorator_type_floating_decal,
	_decorator_type_projected_decal,
	_decorator_type_screen_facing_quad,
	_decorator_type_axis_rotating_quad,
	_decorator_type_cross_quad,
	k_number_of_decorator_types
};

enum e_decorator_fade_distance
{
	_decorator_fade_distance_close = 0,
	_decorator_fade_distance_medium,
	_decorator_fade_distance_far,
	k_number_of_decorator_fade_distances
};

enum
{
	_decorator_permutation_align_to_normal_bit = 0,
	_decorator_permutation_only_on_ground_bit,
	_decorator_permutation_upright_bit,
	k_number_of_decorator_permutation_flags
};

/* ---------- types */

#ifdef TAG_BUILD
struct s_decorator_shader_reference
{
	tag_reference shader;
};

struct s_decorator_model_vertex
{
	real_point3d position;
	real_vector3d normal;
	real_vector3d tangent;
	real_vector3d binormal;
	real_point2d texcoord;
};
#endif

struct s_decorator_placement
{
	unsigned long class_index : 3;
	unsigned long permutation_index : 6;
	unsigned long compressed_rotation : 4;
	unsigned long tint_interpolation : 3;
	unsigned long compressed_scale : 4;
	unsigned long compressed_up : 12;
	unsigned long x : 10;
	unsigned long y : 10;
	unsigned long z : 12;
	pixel32 tint_color;
	pixel32 lightmap_color;
	unsigned long compressed_light_direction;
	real light_intensity;
};

class c_decorator_permutation_definition
{
public:
#ifdef TAG_BUILD
	string_id get_name() const
	{
		return m_permutation_name;
	}
#endif

#ifdef TAG_BUILD
	enum
	{
		k_maximum_count = 64
	};
#endif

	byte get_fade_distance() const
	{
		return m_fade_distance;
	}

	real get_world_fade_end_distance() const
	{
		return g_fade_end_distances[m_fade_distance];
	}

	long get_shader_index() const
	{
		return m_shader_index;
	}

	long get_index() const
	{
		return m_index;
	}

#ifdef TAG_BUILD
	void set_index(long index)
	{
		m_index = (byte)index;
	}

	long get_distribution_weight() const
	{
		return m_distribution_weight;
	}
#endif

	real calculate_scale(real scale) const
	{
		return (1.0f - scale) * m_scale_min + m_scale_max * scale;
	}

	bool align_to_normal() const
	{
		return TEST_FLAG(m_flags, _decorator_permutation_align_to_normal_bit);
	}

#ifdef TAG_BUILD
	bool only_on_ground() const
	{
		return TEST_FLAG(m_flags, _decorator_permutation_only_on_ground_bit);
	}

	bool upright() const
	{
		return TEST_FLAG(m_flags, _decorator_permutation_upright_bit);
	}
#endif

	static real get_world_fade_multiplier(long fade_distance)
	{
		return g_fade_multipliers[fade_distance];
	}

	static real get_world_fade_offset(long fade_distance)
	{
		return g_fade_offsets[fade_distance];
	}

	void apply_tinting(s_decorator_placement const &placement, real_rgb_color &lightmap_color, real_rgb_color &tint_color) const;
	void apply_tinting(real_rgb_color &lightmap_color, real_rgb_color &tint_color, int tint_interpolation) const;

#ifdef TAG_BUILD
	static bool postprocess(long tag_index, void *element, bool for_editing);
	static wchar_t *format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
	static void construct(void *element);
#endif

private:
	string_id m_permutation_name;
	byte m_shader_index;
	byte m_pad5[3];
	byte m_flags;
	byte m_fade_distance;
	byte m_index;
	byte m_distribution_weight;
	real m_scale_min;
	real m_scale_max;
	pixel32 m_tint_1;
	pixel32 m_tint_2;
	real m_base_map_tint_percentage;
	real m_lightmap_tint_percentage;
	real m_wind_scale;

	static real g_fade_start_distances[k_number_of_decorator_fade_distances];
	static real g_fade_end_distances[k_number_of_decorator_fade_distances];
	static real g_fade_multipliers[k_number_of_decorator_fade_distances];
	static real g_fade_offsets[k_number_of_decorator_fade_distances];
};

class c_decorator_class_definition
{
public:
#ifdef TAG_BUILD
	string_id get_name() const
	{
		return m_name;
	}
#endif

#ifdef TAG_BUILD
	enum
	{
		k_maximum_count = 8
	};
#endif

	byte get_type() const
	{
		return m_type;
	}

	long get_permutation_count() const
	{
		return m_permutations.count;
	}

	c_decorator_permutation_definition const &get_permutation(long permutation_index) const
	{
		return *TAG_BLOCK_GET_ELEMENT(&m_permutations, permutation_index, c_decorator_permutation_definition);
	}

#ifdef TAG_BUILD
	c_decorator_permutation_definition &get_permutation(long permutation_index)
	{
		return *TAG_BLOCK_GET_ELEMENT(&m_permutations, permutation_index, c_decorator_permutation_definition);
	}
#endif

#ifdef TAG_BUILD
	static wchar_t *format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
	static void construct(void *element);
#endif

private:
	string_id m_name;
	byte m_type;
	byte m_pad5[3];
	real m_scale;
	tag_block m_permutations;
};

class c_decorator_model_definition
{
public:
#ifdef TAG_BUILD
	enum
	{
		k_maximum_count = 256
	};
#endif

	word get_index_start() const
	{
		return m_index_start;
	}

	word get_index_count() const
	{
		return m_index_count;
	}

#ifdef TAG_BUILD
	string_id get_name() const
	{
		return m_name;
	}

	void set_name(string_id name)
	{
		m_name = name;
	}

	void set_indices(word index_start, word index_count)
	{
		m_index_start = index_start;
		m_index_count = index_count;
	}

	static wchar_t *format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
#endif

private:
	string_id m_name;
	word m_index_start;
	word m_index_count;
};

class c_decorator_set_definition
{
public:
#ifdef TAG_BUILD
	enum
	{
		k_maximum_shader_count = 8,
		k_maximum_model_vertices = 32768,
		k_maximum_model_indices = 32768,
		k_maximum_decorator_sets_per_scenario = 32
	};
#endif

	struct s_cached_data
	{
		rasterizer_vertex_buffer vertex_buffer;
	};

	static c_decorator_set_definition const *get(long tag_index)
	{
		return (c_decorator_set_definition const *)tag_get(DECORATOR_SET_DEFINITION_TAG, tag_index);
	}

	long get_class_count() const
	{
		return m_classes.count;
	}

	c_decorator_class_definition const &get_class(long class_index) const
	{
		return *TAG_BLOCK_GET_ELEMENT(&m_classes, class_index, c_decorator_class_definition);
	}

	long get_shader_count() const
	{
		return m_shaders.count;
	}

	long get_shader_tag_index(long shader_index) const
	{
		tag_reference const *shader_reference = TAG_BLOCK_GET_ELEMENT(&m_shaders, shader_index, tag_reference);

		match_assert("e:\\h2v\\main\\source\\decorators\\decorator_definitions.h", 335, shader_reference);

		return shader_reference->index;
	}

	long get_model_count() const
	{
		return m_models.count;
	}

	c_decorator_model_definition const &get_model(long model_index) const
	{
		return *TAG_BLOCK_GET_ELEMENT(&m_models, model_index, c_decorator_model_definition);
	}

	word const *get_indices() const
	{
		return (word const *)m_indices.address;
	}

	rasterizer_vertex_buffer const *get_vertex_buffer() const
	{
		return &get_cached_data()->vertex_buffer;
	}

	real get_accuracy_min() const
	{
		return m_accuracy_min;
	}

	real get_accuracy_multiplier() const
	{
		return m_accuracy_multiplier;
	}

	bool loaded_in_cache() const;

#ifdef TAG_BUILD
	c_decorator_class_definition &get_class(long class_index)
	{
		return *TAG_BLOCK_GET_ELEMENT(&m_classes, class_index, c_decorator_class_definition);
	}

	c_decorator_model_definition &get_model(long model_index)
	{
		return *TAG_BLOCK_GET_ELEMENT(&m_models, model_index, c_decorator_model_definition);
	}

#endif

	long get_vertex_count() const
	{
		return m_raw_vertices.count;
	}

#ifdef TAG_BUILD
	triangle_buffer const *get_triangle_buffer() const
	{
		return &m_triangle_buffer;
	}

#endif
	long get_index_count() const
	{
		return m_indices.count;
	}
#ifdef TAG_BUILD

	static c_decorator_set_definition *get_writable(long definition_index)
	{
		return (c_decorator_set_definition *)tag_get(DECORATOR_SET_DEFINITION_TAG, definition_index);
	}

#endif

	/* 2007: the number of the hardware index buffer, made when it is first drawn; the names are ours */
	long get_index_buffer() const
	{
		return m_index_buffer;
	}

	void create_index_buffer();
	void delete_index_buffer();

#ifdef TAG_BUILD
	void append_model_indices(word const *indices, long count);
	void append_model_vertices(s_decorator_model_vertex const *vertices, long count);
	void delete_model_geometry();
	long add_model(string_id name);
	void delete_model(long model_index);

	static bool postprocess(long tag_index, bool for_editing);
	static void delete_element(tag_block *block, long element_index);
	static bool convert_from_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements,
		tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
#endif

#ifdef TAG_BUILD
	/* for the cache file builder */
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
	s_cached_data *get_cached_data() const;

	tag_block m_shaders;
	real m_accuracy_min;
	real m_accuracy_multiplier;
	tag_block m_classes;
	tag_block m_models;
	tag_block m_raw_vertices;
	tag_block m_indices;
	tag_block m_cached_data;
	geometry_block_info m_geometry_block_info;
#ifdef TAG_BUILD
	triangle_buffer m_triangle_buffer;
#else
	byte m_triangle_buffer[0x10];
#endif
	long m_index_buffer;
};

/* ---------- public code */

#ifndef TAG_BUILD
inline void c_decorator_set_definition::create_index_buffer()
{
	if (m_indices.count > 0)
	{
		void const *indices = tag_block_get_address(&m_indices);

		if (indices)
		{
			rasterizer_index_buffer_new(get_index_count(), indices, &m_index_buffer);
		}
	}
}

inline void c_decorator_set_definition::delete_index_buffer()
{
	if (m_index_buffer != NONE && m_index_buffer != 0)
	{
		rasterizer_index_buffer_delete(m_index_buffer);
		m_index_buffer = NONE;
	}
}
#endif

inline real_point3d decompress_position(unsigned long x, unsigned long y, unsigned long z)
{
	real_point3d result;

	result.x = ((real)x * k_decorator_block_size) / DECORATOR_POSITION_XY_STEPS;
	result.y = ((real)y * k_decorator_block_size) / DECORATOR_POSITION_XY_STEPS;
	result.z = ((real)z * k_decorator_block_size) / DECORATOR_POSITION_Z_STEPS;

	return result;
}

#ifdef TAG_BUILD
inline unsigned long compress_up_vector(real i, real j, real k)
{
	return (unsigned long)real_to_long_floor((i + 1.0f) * 0.5f * DECORATOR_UP_VECTOR_STEPS) |
		((unsigned long)real_to_long_floor((j + 1.0f) * 0.5f * DECORATOR_UP_VECTOR_STEPS) << 4) |
		((unsigned long)real_to_long_floor((k + 1.0f) * 0.5f * DECORATOR_UP_VECTOR_STEPS) << 8);
}
#endif

inline real_vector3d decompress_up_vector(unsigned long compressed_up)
{
	real_vector3d result;

	result.i = (real)(compressed_up & 0xf) / DECORATOR_UP_VECTOR_STEPS;
	result.j = (real)((compressed_up >> 4) & 0xf) / DECORATOR_UP_VECTOR_STEPS;
	result.k = (real)((compressed_up >> 8) & 0xf) / DECORATOR_UP_VECTOR_STEPS;

	result.i = result.i * 2.0f - 1.0f;
	result.j = result.j * 2.0f - 1.0f;
	result.k = result.k * 2.0f - 1.0f;

	return result;
}

#ifdef TAG_BUILD
inline unsigned long compress_scale(real scale)
{
	return real_to_long_round(PIN(scale, 0.0f, 1.0f) * DECORATOR_SCALE_STEPS);
}

inline unsigned long compress_rotation(real rotation)
{
	return real_to_long_round(PIN(rotation, 0.0f, 1.0f) * DECORATOR_ROTATION_STEPS);
}
#endif

inline real decompress_scale(unsigned long compressed_scale)
{
	return (real)compressed_scale * 1.0f / DECORATOR_SCALE_STEPS;
}

inline real decompress_rotation(unsigned long compressed_rotation)
{
	return (real)compressed_rotation / DECORATOR_ROTATION_STEPS;
}

inline unsigned long compress_light_vector(real i, real j, real k)
{
	return (unsigned long)real_to_long_floor((i + 1.0f) * 0.5f * DECORATOR_LIGHT_VECTOR_IJ_STEPS) |
		((unsigned long)real_to_long_floor((j + 1.0f) * 0.5f * DECORATOR_LIGHT_VECTOR_IJ_STEPS) << 11) |
		((unsigned long)real_to_long_floor((k + 1.0f) * 0.5f * DECORATOR_LIGHT_VECTOR_K_STEPS) << 22);
}

inline real_vector3d decompress_light_vector(unsigned long compressed_result)
{
	real_vector3d result;

	result.i = (real)(compressed_result & 0x7ff) / DECORATOR_LIGHT_VECTOR_IJ_STEPS;
	result.j = (real)((compressed_result >> 11) & 0x7ff) / DECORATOR_LIGHT_VECTOR_IJ_STEPS;
	result.k = (real)((compressed_result >> 22) & 0x3ff) / DECORATOR_LIGHT_VECTOR_K_STEPS;

	result.i = result.i * 2.0f - 1.0f;
	result.j = result.j * 2.0f - 1.0f;
	result.k = result.k * 2.0f - 1.0f;

	return result;
}

#endif // __DECORATOR_DEFINITIONS_H__
