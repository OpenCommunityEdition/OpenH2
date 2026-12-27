/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\animations\\animation_data.cpp"

/* ---------- public code */

void c_animation_data::setup(byte const *data_address, long node_count, long movement_data_type, long frame_count, c_animation_data_sizes const *data_sizes)
{
	match_assert(THIS_FILE, 16, data_address);
	match_assert(THIS_FILE, 17, data_sizes);
	match_assert(THIS_FILE, 18, node_count>0 && node_count<UNSIGNED_CHAR_MAX);
	match_assert(THIS_FILE, 19, movement_data_type>=0 && movement_data_type<UNSIGNED_CHAR_MAX);
	match_assert(THIS_FILE, 20, frame_count>0 && frame_count<SHORT_MAX);

	m_data = data_address;
	m_node_count = (byte)node_count;
	m_movement_data_type = (byte)movement_data_type;
	m_frame_count = (short)frame_count;
	m_data_sizes = data_sizes;
}

void *c_animation_data::get_frame_info(short frame_index, short type_size) const
{
	match_assert(THIS_FILE, 35, frame_index>=0 && frame_index<m_frame_count);
	match_assert(THIS_FILE, 36, (frame_index*type_size)+type_size <= m_data_sizes->get_movement_data_size());

	byte const *movement_data = get_movement_data();

	return (void *)&movement_data[frame_index * type_size];
}

animation_frame_info_xy_translation const *c_animation_data::get_frame_xy_translation(short frame_index) const
{
	return (animation_frame_info_xy_translation const *)get_frame_info(frame_index, sizeof(animation_frame_info_xy_translation));
}

animation_frame_info_xy_translation_yaw_rotation const *c_animation_data::get_frame_xy_translation_yaw_rotation(short frame_index) const
{
	return (animation_frame_info_xy_translation_yaw_rotation const *)get_frame_info(frame_index, sizeof(animation_frame_info_xy_translation_yaw_rotation));
}

animation_frame_info_xyz_translation_yaw_rotation const *c_animation_data::get_frame_xyz_translation_yaw_rotation(short frame_index) const
{
	return (animation_frame_info_xyz_translation_yaw_rotation const *)get_frame_info(frame_index, sizeof(animation_frame_info_xyz_translation_yaw_rotation));
}

long c_animation_data::get_animation_compression_codec() const
{
	match_assert(THIS_FILE, 63, valid());

	long result = 0;

	if (contains_compressed_data())
	{
		s_animation_codec_header const *compressed_data = (s_animation_codec_header const *)get_compressed_data();

		result = compressed_data->compression_type;
	}

	return result;
}

real c_animation_data::get_animation_compression_rate() const
{
	match_assert(THIS_FILE, 76, valid());

	real result = 0.0f;

	if (contains_compressed_data())
	{
		s_animation_codec_header const *compressed_data = (s_animation_codec_header const *)get_compressed_data();

		result = compressed_data->compression_rate;
	}

	return result;
}

real c_animation_data::get_animation_compression_error() const
{
	match_assert(THIS_FILE, 88, valid());

	real result = 0.0f;

	if (contains_compressed_data())
	{
		s_animation_codec_header const *compressed_data = (s_animation_codec_header const *)get_compressed_data();

		result = compressed_data->error_value;
	}

	return result;
}

void c_animation_data::get_motion_data_for_frame(long frame_index, real_vector3d *translation, real *yaw) const
{
	match_assert(THIS_FILE, 103, translation);
	match_assert(THIS_FILE, 104, yaw);
	match_assert(THIS_FILE, 105, frame_index>=0 && frame_index<m_frame_count);
	match_assert(THIS_FILE, 106, valid());

	*translation = *global_zero_vector3d;
	*yaw = 0.0f;

	switch (m_movement_data_type)
	{
		case _animation_frame_info_xy_translation:
		{
			animation_frame_info_xy_translation const *info = get_frame_xy_translation((short)frame_index);

			translation->i = info->offset.i;
			translation->j = info->offset.j;
			break;
		}

		case _animation_frame_info_xy_translation_yaw_rotation:
		{
			animation_frame_info_xy_translation_yaw_rotation const *info = get_frame_xy_translation_yaw_rotation((short)frame_index);

			translation->i = info->offset.i;
			translation->j = info->offset.j;
			*yaw = info->yaw;
			break;
		}

		case _animation_frame_info_xyz_translation_yaw_rotation:
		{
			animation_frame_info_xyz_translation_yaw_rotation const *info = get_frame_xyz_translation_yaw_rotation((short)frame_index);

			translation->i = info->offset.i;
			translation->j = info->offset.j;
			translation->k = info->offset.k;
			*yaw = info->yaw;
			break;
		}
	}
}

void c_animation_data::get_average_motion_data(real_vector3d *translation, real *yaw) const
{
	long frame_index;

	match_assert(THIS_FILE, 146, translation);
	match_assert(THIS_FILE, 147, yaw);
	match_assert(THIS_FILE, 148, valid());

	*translation = *global_zero_vector3d;
	*yaw = 0.0f;

	switch (m_movement_data_type)
	{
		case _animation_frame_info_xy_translation:
		{
			for (frame_index = 0; frame_index < m_frame_count; frame_index++)
			{
				animation_frame_info_xy_translation const *info = get_frame_xy_translation((short)frame_index);

				translation->i = translation->i + info->offset.i;
				translation->j = translation->j + info->offset.j;
			}
			break;
		}

		case _animation_frame_info_xy_translation_yaw_rotation:
		{
			for (frame_index = 0; frame_index < m_frame_count; frame_index++)
			{
				animation_frame_info_xy_translation_yaw_rotation const *info = get_frame_xy_translation_yaw_rotation((short)frame_index);

				translation->i = translation->i + info->offset.i;
				translation->j = translation->j + info->offset.j;
				*yaw = *yaw + info->yaw;
			}
			break;
		}

		case _animation_frame_info_xyz_translation_yaw_rotation:
		{
			for (frame_index = 0; frame_index < m_frame_count; frame_index++)
			{
				animation_frame_info_xyz_translation_yaw_rotation const *info = get_frame_xyz_translation_yaw_rotation((short)frame_index);

				translation->i = translation->i + info->offset.i;
				translation->j = translation->j + info->offset.j;
				translation->k = translation->k + info->offset.k;
				*yaw = *yaw + info->yaw;
			}
			break;
		}
	}

	if (m_frame_count - 1 > 0)
	{
		translation->i /= m_frame_count - 1.0f;
		translation->j /= m_frame_count - 1.0f;
		translation->k /= m_frame_count - 1.0f;
		*yaw /= m_frame_count;
	}
}

void c_animation_data::get_pill_offset_for_frame(long frame_index, real_point3d *position, real_vector3d *position_delta) const
{
	match_assert(THIS_FILE, 207, frame_index>=0 && frame_index<m_frame_count);
	match_assert(THIS_FILE, 208, position);
	match_assert(THIS_FILE, 209, position_delta);
	match_assert(THIS_FILE, 210, valid());

	*position = *global_origin3d;
	*position_delta = *global_zero_vector3d;

	if (contains_pill_offset_data())
	{
		real_point3d const *offset_data = (real_point3d const *)get_pill_offset_data();

		*position = offset_data[frame_index];

		if (frame_index + 1 < m_frame_count)
		{
			vector_from_points3d(&offset_data[frame_index], &offset_data[frame_index + 1], position_delta);
		}
	}
}

void c_animation_data::flag_nodes_used_by_animation(c_static_flags<k_max_nodes_per_animation> *nodes_touched) const
{
	match_assert(THIS_FILE, 233, nodes_touched);

	if (contains_animated_node_flags_data())
	{
		long total_size = get_animated_node_flags_data_size();
		byte const *flags = get_animated_node_flags_data();
		byte *source = (byte *)nodes_touched->get_writable_bits_direct();
		long component_size = total_size / k_total_orientation_components;

		for (long i = 0; i < component_size; i++)
		{
			source[i] |= flags[i];
			source[i] |= flags[i + component_size];
			source[i] |= flags[i + component_size + component_size];
		}
	}

	if (contains_static_node_flags_data() && contains_default_data())
	{
		long total_size = get_static_node_flags_data_size();
		byte const *flags = get_static_node_flags_data();
		byte *source = (byte *)nodes_touched->get_writable_bits_direct();
		long component_size = total_size / k_total_orientation_components;

		for (long i = 0; i < component_size; i++)
		{
			source[i] |= flags[i];
			source[i] |= flags[i + component_size];
			source[i] |= flags[i + component_size + component_size];
		}
	}
}
