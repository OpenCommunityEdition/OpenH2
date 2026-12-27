#ifndef __RENDER_VISIBLE_GEOMETRY_H__
#define __RENDER_VISIBLE_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

#define RENDER_VISIBLE_GEOMETRY_H "e:\\h2v\\main\\source\\render\\render_visible_geometry.h"

enum
{
	k_packed_section_bit_count = 9,
	k_packed_lightmap_instance_bit_count = 11,
	k_packed_model_region_bit_count = 4,
	k_packed_model_group_bit_count = 5,
	k_packed_zsort_enum_bit_count = 4
};

enum
{
	_render_visible_section_visible_bit = 0,
	_render_visible_section_lit_bit,
	_render_visible_section_shadow_casting_bit,
	_render_visible_section_has_region_cluster_memory_bit,
	_render_visible_section_second_pass_bit,
	_render_visible_section_first_pass_bit,
	_render_visible_section_has_subpart_visibilty_bit,
	_render_visible_section_planar_fog_bit,
	_render_visible_section_no_planar_fog_bit,
	_render_visible_section_is_strip_bit,
	_render_visible_section_first_person_bit,
	_render_visible_section_first_person_scale_hack_bit,
	_render_visible_section_instanced_geometry_bit,
	_render_visible_section_prt_bit,
	_render_visible_section_sky_bit,
	_render_visible_section_sort_as_transparent_bit
};

enum
{
	k_maximum_render_visible_sections = 850,
	k_maximum_section_extern_shaders = 192,
	k_maximum_model_groups = 32
};

/* What the sections of a model group are drawn as, NONE for nothing special. */
enum e_model_group_type
{
	_model_group_type_active_camouflage = 1,
	_model_group_type_hologram = 3
};

/* s_render_visible_section.lighting_model */
enum e_lighting_model
{
	_lighting_model_lightmap = 0,
	_lighting_model_vertex,
	_lighting_model_light_probe,
	_lighting_model_dynamic,
	_lighting_model_prt
};

/* ---------- forward declarations */

enum e_collection_type;
struct real_matrix4x3;
class c_visibility_collection;
union real_point3d;
struct shader_extern_info;
union real_rectangle2d;
struct structure_cluster;

/* ---------- types */

class c_bit_vector_iterator
{
public:
	void begin(unsigned long *bit_vector, long size_in_bits)
	{
		match_assert(RENDER_VISIBLE_GEOMETRY_H, 127, bit_vector);
		match_assert(RENDER_VISIBLE_GEOMETRY_H, 127, size_in_bits>0);

		m_bit_vector = bit_vector;
		m_size_in_longs = BIT_VECTOR_SIZE_IN_LONGS(size_in_bits);
		m_current_long_index = 0;
		m_current_long = m_bit_vector[0];
	}

	bool next_index(long *index)
	{
		while (!m_current_long && ++m_current_long_index < m_size_in_longs)
		{
			m_current_long = m_bit_vector[m_current_long_index];
		}

		if (m_current_long_index < m_size_in_longs)
		{
			long bit_index = least_significant_bit(m_current_long);

			*index = m_current_long_index * LONG_BITS + bit_index;
			SET_BIT(m_current_long, bit_index, false);

			return true;
		}

		return false;
	}

private:
	__forceinline long least_significant_bit(long value)
	{
		long bit_index;

		__asm
		{
			mov ecx, NONE
			bsf ecx, value
			mov bit_index, ecx
		}

		return bit_index;
	}

	short m_size_in_longs;
	short m_current_long_index;
	unsigned long m_current_long;
	unsigned long *m_bit_vector;
};

struct s_render_visible_section
{
	unsigned long flags : 21;
	unsigned long skinning_matrix_count : 8;
	unsigned long lighting_model : 3;
	long geometry_index; /* of the render model, or of the structure bsp */
	long skinning_memory_index;
	unsigned long region_index : k_packed_model_region_bit_count;
	unsigned long model_group_index : k_packed_model_group_bit_count;
	unsigned long section_index : k_packed_section_bit_count;
	unsigned long lightmap_instance_index : k_packed_lightmap_instance_bit_count;
	unsigned long geometry_classification : 3;
	shader_extern_info *extern_info;
	unsigned long *subpart_visible_bitvector;
	short visibility_region_cluster_memory;
	byte alpha;
	byte model_zsort_offset_enum : k_packed_zsort_enum_bit_count;
	real_matrix4x3 const *world_transform; /* of an instance, NULL for an object */
};

struct s_render_visible_model_group_info
{
	real zsort_key; /* 0x0 */
	real_point3d center; /* 0x4 */
	real_rectangle2d screen_extents; /* 0x10 */
	long type; /* 0x20 */
};

struct s_render_visible_globals
{
	c_static_array<s_render_visible_section, k_maximum_render_visible_sections> render_visible_sections; /* 0x0 */
	long render_visible_section_count; /* 0x6A40 */
	long camera_section_count; /* 0x6A44 */
	c_visibility_collection *visibility_collection; /* 0x6A48 */
	c_static_array<byte, k_maximum_render_visible_sections> section_screen_pixels_div_4; /* 0x6A4C */
	c_static_array<byte, k_maximum_render_visible_sections> section_extern_shader_index_indices; /* 0x6D9E */
	c_static_array<long, k_maximum_section_extern_shaders> section_extern_shader_indices; /* 0x70F0 */
	long section_extern_shader_count; /* 0x73F0 */
	c_static_structure_array<s_render_visible_model_group_info, k_maximum_model_groups> model_group_info; /* 0x73F4 */
	long model_group_count; /* 0x7874 */
};

/* ---------- prototypes */

void render_visible_geometry_create_sections_from_visibility(bool render_attached_objects);
void render_section_visibility_get_model_group_info(long model_group_index, real *zsort_key, real_point3d *center, real_rectangle2d *screen_extents);
structure_cluster *render_visible_section_is_structure(short array_index);
unsigned short render_visible_geometry_get_section_count_private(e_collection_type collection_type);
c_visibility_collection *render_visible_geometry_get_visibility_collection_private(void);
unsigned long *render_visible_geometry_region_cluster_bitvector_get_private(short array_index);
unsigned short render_visible_geometry_get_light_section_start_private(void);
long render_visible_geometry_get_section_effect_private(short array_index);
byte render_visible_geometry_get_section_screen_pixels_div_4_private(long array_index);
void render_section_visibility_append_lit_sections(s_render_visible_section const *sections, long section_count);
long render_section_visibility_get_camera_sections_last_count(void);
short render_visible_geometry_add_section(long flags, long render_model_index, unsigned long section_index, long skinning_memory_index, unsigned long skinning_matrix_count, short lightmap_instance_index, unsigned long region_index, shader_extern_info *extern_info, short region_cluster_memory, byte alpha, real_matrix4x3 const *world_transform, long effect_shader_index, real screen_pixels, long model_group_index, long model_group_type, bool merge_nothing, bool merge_everything, bool effect_is_active_camouflage, real active_camouflage_amount, real effect_amount, real zsort_key, word model_zsort_offset_enum, real_point3d const *center, real radius);
void render_visible_geometry_sections_reset(void);
void render_visible_geometry_visibility_frame_begin(c_visibility_collection *collection);

/* ---------- globals */

extern s_render_visible_globals g_render_visible_globals;
extern unsigned long const k_render_visible_section_model_group_none;
extern unsigned long const k_render_visible_section_lightmap_instance_none;
extern unsigned long const k_render_visible_section_section_index_none;
extern bool debug_visible_section_info;
extern bool g_debug_model_groups_merge_everything;
extern bool g_debug_model_groups_merge_nothing;

/* ---------- inline code */

inline s_render_visible_section *render_visible_geometry_get_section(short array_index)
{
	match_assert(RENDER_VISIBLE_GEOMETRY_H, 240, array_index>=0 && array_index<g_render_visible_globals.render_visible_section_count);

	return &g_render_visible_globals.render_visible_sections[array_index];
}

inline c_visibility_collection *render_section_visibility_get_collection(void)
{
	return g_render_visible_globals.visibility_collection;
}

inline long render_section_visibility_get_model_group_count(void)
{
	return g_render_visible_globals.model_group_count;
}

inline void render_section_visibility_set_model_group_count(long model_group_count)
{
	g_render_visible_globals.model_group_count = model_group_count;
}

inline long render_section_visibility_get_model_group_type(long model_group_index)
{
	match_assert(RENDER_VISIBLE_GEOMETRY_H, 266, model_group_index>=0 && model_group_index<g_render_visible_globals.model_group_count);

	s_render_visible_model_group_info const *info = &g_render_visible_globals.model_group_info[model_group_index];

	return info->type;
}

#endif // __RENDER_VISIBLE_GEOMETRY_H__
