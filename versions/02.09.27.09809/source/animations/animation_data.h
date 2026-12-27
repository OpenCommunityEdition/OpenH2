#ifndef __ANIMATION_DATA_H__
#define __ANIMATION_DATA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

#define ANIMATION_DATA_H "..\\..\\source\\animations\\animation_data.h"

/* ---------- types */

struct animation_frame_info_xy_translation
{
	real_vector2d offset;
};

struct animation_frame_info_xy_translation_yaw_rotation
{
	real_vector2d offset;
	real yaw;
};

struct animation_frame_info_xyz_translation_yaw_rotation
{
	real_vector3d offset;
	real yaw;
};

/* The data of an animation is one block of memory. Its parts follow each other in this order: default data, compressed data,
static node flags, animated node flags, movement data, pill offsets and uncompressed data. */
class c_animation_data_sizes
{
public:
	bool contains_compressed_data() const
	{
		return m_compressed_data != 0;
	}

	bool contains_default_data() const
	{
		return m_default_data != 0;
	}

	bool contains_movement_data() const
	{
		return m_movement_data != 0;
	}

	bool contains_pill_offset_data() const
	{
		return m_pill_offset_data != 0;
	}

	bool contains_animated_node_flags_data() const
	{
		return m_animated_node_flags != 0;
	}

	bool contains_static_node_flags_data() const
	{
		return m_static_node_flags != 0;
	}

	long get_static_node_flags_data_size() const
	{
		return m_static_node_flags;
	}

	long get_animated_node_flags_data_size() const
	{
		return m_animated_node_flags;
	}

	long get_movement_data_size() const
	{
		return m_movement_data;
	}

	long get_pill_offset_data_size() const
	{
		return m_pill_offset_data;
	}

	long get_default_data_size() const
	{
		return m_default_data;
	}

	long get_uncompressed_data_size() const
	{
		return m_uncompressed_data;
	}

	long get_compressed_data_size() const
	{
		return m_compressed_data;
	}

	long get_default_data_offset() const
	{
		return 0;
	}

	long get_compressed_data_offset() const
	{
		return m_default_data;
	}

	long get_static_node_flags_data_offset() const
	{
		return m_default_data + m_compressed_data;
	}

	long get_animated_node_flags_data_offset() const
	{
		return m_default_data + m_compressed_data + m_static_node_flags;
	}

	long get_movement_data_offset() const
	{
		return m_default_data + m_compressed_data + m_static_node_flags + m_animated_node_flags;
	}

	long get_pill_offset_data_offset() const
	{
		return m_default_data + m_compressed_data + m_static_node_flags + m_animated_node_flags + m_movement_data;
	}

#ifdef TAG_BUILD
	c_animation_data_sizes()
	{
		clear();
	}

	~c_animation_data_sizes()
	{
	}

	void clear()
	{
		m_static_node_flags = 0;
		m_animated_node_flags = 0;
		m_movement_data = 0;
		m_pill_offset_data = 0;
		m_default_data = 0;
		m_uncompressed_data = 0;
		m_compressed_data = 0;
	}

	bool contains_uncompressed_data() const
	{
		return m_uncompressed_data != 0;
	}

	void set_static_node_flags_data_size(long value)
	{
		match_assert(ANIMATION_DATA_H, 83, value>=0 && value<=CHAR_MAX);
		m_static_node_flags = (char)value;
	}

	void set_animated_node_flags_data_size(long value)
	{
		match_assert(ANIMATION_DATA_H, 84, value>=0 && value<=CHAR_MAX);
		m_animated_node_flags = (char)value;
	}

	void set_movement_data_size(long value)
	{
		match_assert(ANIMATION_DATA_H, 85, value>=0 && value<=SHORT_MAX);
		m_movement_data = (short)value;
	}

	void set_pill_offset_data_size(long value)
	{
		match_assert(ANIMATION_DATA_H, 86, value>=0 && value<=SHORT_MAX);
		m_pill_offset_data = (short)value;
	}

	void set_default_data_size(long value)
	{
		match_assert(ANIMATION_DATA_H, 87, value>=0 && value<=SHORT_MAX);
		m_default_data = (short)value;
	}

	void set_uncompressed_data_size(long value)
	{
		match_assert(ANIMATION_DATA_H, 88, value>=0);
		m_uncompressed_data = value;
	}

	void set_compressed_data_size(long value)
	{
		match_assert(ANIMATION_DATA_H, 89, value>=0);
		m_compressed_data = value;
	}

	long get_uncompressed_data_offset() const
	{
		return m_default_data + m_compressed_data + m_static_node_flags + m_animated_node_flags + m_movement_data + m_pill_offset_data;
	}

	/* Until codec pack 5 the parts followed each other in this order: static node flags, animated node flags, movement data,
	pill offsets, default data, uncompressed data and compressed data. */
	long get_old_static_node_flags_data_offset() const
	{
		return 0;
	}

	long get_old_animated_node_flags_data_offset() const
	{
		return m_static_node_flags;
	}

	long get_old_movement_data_offset() const
	{
		return m_static_node_flags + m_animated_node_flags;
	}

	long get_old_pill_offset_data_offset() const
	{
		return m_static_node_flags + m_animated_node_flags + m_movement_data;
	}

	long get_old_default_data_offset() const
	{
		return m_static_node_flags + m_animated_node_flags + m_movement_data + m_pill_offset_data;
	}

	long get_old_uncompressed_data_offset() const
	{
		return m_static_node_flags + m_animated_node_flags + m_movement_data + m_pill_offset_data + m_default_data;
	}

	long get_old_compressed_data_offset() const
	{
		return m_static_node_flags + m_animated_node_flags + m_movement_data + m_pill_offset_data + m_default_data + m_uncompressed_data;
	}

	long get_old_total_size() const
	{
		return m_static_node_flags + m_animated_node_flags + m_movement_data + m_pill_offset_data + m_default_data + m_uncompressed_data + m_compressed_data;
	}
#endif

	long total_size() const
	{
		return m_default_data + m_compressed_data + m_static_node_flags + m_animated_node_flags + m_movement_data + m_pill_offset_data + m_uncompressed_data;
	}

private:
	char m_static_node_flags;
	char m_animated_node_flags;
	short m_movement_data;
	short m_pill_offset_data;
	short m_default_data;
	long m_uncompressed_data;
	long m_compressed_data;
};

class c_animation_data
{
public:
	c_animation_data() :
		m_data(NULL),
		m_data_sizes(NULL),
		m_node_count(0),
		m_movement_data_type(0)
	{
	}

	~c_animation_data()
	{
	}

	void setup(byte const *data_address, long node_count, long movement_data_type, long frame_count, c_animation_data_sizes const *data_sizes);

	bool valid() const
	{
		return m_data != NULL && m_data_sizes != NULL && m_frame_count > 0 && m_data_sizes->total_size() > 0;
	}

	byte const *base_address() const
	{
		return m_data;
	}

	long total_size() const
	{
		return m_data_sizes->total_size();
	}

	bool contains_compressed_data() const
	{
		return m_data_sizes->contains_compressed_data();
	}

#ifdef TAG_BUILD
	bool contains_uncompressed_data() const
	{
		return m_data_sizes->contains_uncompressed_data();
	}
#endif

	bool contains_default_data() const
	{
		return m_data_sizes->contains_default_data();
	}

	bool contains_movement_data() const
	{
		return m_data_sizes->contains_movement_data();
	}

	bool contains_pill_offset_data() const
	{
		return m_data_sizes->contains_pill_offset_data();
	}

	bool contains_animated_node_flags_data() const
	{
		return m_data_sizes->contains_animated_node_flags_data();
	}

	bool contains_static_node_flags_data() const
	{
		return m_data_sizes->contains_static_node_flags_data();
	}

	long get_static_node_flags_data_size() const
	{
		return m_data_sizes->get_static_node_flags_data_size();
	}

	long get_animated_node_flags_data_size() const
	{
		return m_data_sizes->get_animated_node_flags_data_size();
	}

#ifdef TAG_BUILD
	long get_movement_data_size() const
	{
		return m_data_sizes->get_movement_data_size();
	}

	long get_pill_offset_data_size() const
	{
		return m_data_sizes->get_pill_offset_data_size();
	}

	long get_default_data_size() const
	{
		return m_data_sizes->get_default_data_size();
	}

	long get_uncompressed_data_size() const
	{
		return m_data_sizes->get_uncompressed_data_size();
	}

	long get_compressed_data_size() const
	{
		return m_data_sizes->get_compressed_data_size();
	}
#endif

	byte const *get_data(long offset, long size) const
	{
		match_assert(ANIMATION_DATA_H, 289, valid());
		match_assert(ANIMATION_DATA_H, 290, size>0);
		match_assert(ANIMATION_DATA_H, 291, offset+size <= total_size());

		return m_data + offset;
	}

	/* The flags of a part are three bit vectors of nodes: rotation, translation and scale. */
	byte const *get_flag_data(long offset, long size, long flag_offset) const
	{
		long flag_bytes = BIT_VECTOR_SIZE_IN_LONGS(m_node_count) << 2; /* four bytes in a long */
		long component_size;

		offset = flag_bytes * flag_offset + offset;
		component_size = size / k_total_orientation_components;
		match_assert(ANIMATION_DATA_H, 301, component_size*3== size);

		return get_data(offset, component_size);
	}

	byte const *get_compressed_data() const
	{
		return get_data(m_data_sizes->get_compressed_data_offset(), m_data_sizes->get_compressed_data_size());
	}

	byte const *get_default_data() const
	{
		return get_data(m_data_sizes->get_default_data_offset(), m_data_sizes->get_default_data_size());
	}

	byte const *get_movement_data() const
	{
		return get_data(m_data_sizes->get_movement_data_offset(), m_data_sizes->get_movement_data_size());
	}

#ifdef TAG_BUILD
	byte const *get_uncompressed_data() const
	{
		return get_data(m_data_sizes->get_uncompressed_data_offset(), m_data_sizes->get_uncompressed_data_size());
	}
#endif

	byte const *get_pill_offset_data() const
	{
		return get_data(m_data_sizes->get_pill_offset_data_offset(), m_data_sizes->get_pill_offset_data_size());
	}

	byte const *get_animated_node_flags_data() const
	{
		return get_data(m_data_sizes->get_animated_node_flags_data_offset(), m_data_sizes->get_animated_node_flags_data_size());
	}

	byte const *get_static_node_flags_data() const
	{
		return get_data(m_data_sizes->get_static_node_flags_data_offset(), m_data_sizes->get_static_node_flags_data_size());
	}

	unsigned long const *get_animated_rotation_flags() const
	{
		return (unsigned long const *)get_flag_data(m_data_sizes->get_animated_node_flags_data_offset(), m_data_sizes->get_animated_node_flags_data_size(), _orientation_component_rotation);
	}

	unsigned long const *get_animated_translation_flags() const
	{
		return (unsigned long const *)get_flag_data(m_data_sizes->get_animated_node_flags_data_offset(), m_data_sizes->get_animated_node_flags_data_size(), _orientation_component_translation);
	}

	unsigned long const *get_animated_scale_flags() const
	{
		return (unsigned long const *)get_flag_data(m_data_sizes->get_animated_node_flags_data_offset(), m_data_sizes->get_animated_node_flags_data_size(), _orientation_component_scale);
	}

	unsigned long const *get_static_rotation_flags() const
	{
		return (unsigned long const *)get_flag_data(m_data_sizes->get_static_node_flags_data_offset(), m_data_sizes->get_static_node_flags_data_size(), _orientation_component_rotation);
	}

	unsigned long const *get_static_translation_flags() const
	{
		return (unsigned long const *)get_flag_data(m_data_sizes->get_static_node_flags_data_offset(), m_data_sizes->get_static_node_flags_data_size(), _orientation_component_translation);
	}

	unsigned long const *get_static_scale_flags() const
	{
		return (unsigned long const *)get_flag_data(m_data_sizes->get_static_node_flags_data_offset(), m_data_sizes->get_static_node_flags_data_size(), _orientation_component_scale);
	}

#ifdef TAG_BUILD
	bool node_contains_animated_rotation_data(short node_index) const
	{
		return BIT_VECTOR_TEST_FLAG(get_animated_rotation_flags(), node_index);
	}

	bool node_contains_animated_scale_data(short node_index) const
	{
		return BIT_VECTOR_TEST_FLAG(get_animated_scale_flags(), node_index);
	}

	bool node_contains_static_rotation_data(short node_index) const
	{
		return BIT_VECTOR_TEST_FLAG(get_static_rotation_flags(), node_index);
	}

	bool node_contains_static_translation_data(short node_index) const
	{
		return BIT_VECTOR_TEST_FLAG(get_static_translation_flags(), node_index);
	}

	bool node_contains_static_scale_data(short node_index) const
	{
		return BIT_VECTOR_TEST_FLAG(get_static_scale_flags(), node_index);
	}
#endif

	bool node_contains_animated_translation_data(short node_index) const
	{
		return BIT_VECTOR_TEST_FLAG(get_animated_translation_flags(), node_index);
	}

	void *get_frame_info(short frame_index, short type_size) const;
	animation_frame_info_xy_translation const *get_frame_xy_translation(short frame_index) const;
	animation_frame_info_xy_translation_yaw_rotation const *get_frame_xy_translation_yaw_rotation(short frame_index) const;
	animation_frame_info_xyz_translation_yaw_rotation const *get_frame_xyz_translation_yaw_rotation(short frame_index) const;
	long get_animation_compression_codec() const;
	real get_animation_compression_rate() const;
	real get_animation_compression_error() const;
	void get_motion_data_for_frame(long frame_index, real_vector3d *translation, real *yaw) const;
	void get_average_motion_data(real_vector3d *translation, real *yaw) const;
	void get_pill_offset_for_frame(long frame_index, real_point3d *position, real_vector3d *position_delta) const;
	void flag_nodes_used_by_animation(c_static_flags<k_max_nodes_per_animation> *nodes_touched) const;

private:
	byte const *m_data;
	c_animation_data_sizes const *m_data_sizes;
	byte m_node_count;
	byte m_movement_data_type;
	short m_frame_count;
};

#endif // __ANIMATION_DATA_H__
