/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_navigator.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "models/render_model_definitions.h"
#include "objects/damage.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\models\\model_animations.cpp"

/* ---------- prototypes */

static short animation_keyframe_search(short const *keyframe_frame_indices, short keyframe_count, short target_frame_index);

/* ---------- globals */

bool hs_model_animation_compression_enabled = true;
long hs_model_animation_data_compressed_size = 0;
long hs_model_animation_data_uncompressed_size = 0;
long hs_model_animation_data_compression_savings_in_bytes = 0;
long hs_model_animation_data_compression_savings_in_bytes_at_import = 0;
real hs_model_animation_data_compression_savings_in_percent = 0.0f;
long hs_model_animation_bullshit[4] = { 0 };

/* ---------- public code */

bool animation_is_compressed(animation const *animation)
{
	match_assert(THIS_FILE, 38, animation);

	return TEST_FLAG(animation->flags, _animation_compressed_bit) && (hs_model_animation_compression_enabled || !animation->compressed_data_offset);
}

short build_damage_animation_index(short damage_type, short damage_direction, short damage_part)
{
	match_assert(THIS_FILE, 55, damage_type>=0 && damage_type<NUMBER_OF_ANIMATION_DAMAGE_TYPES);
	match_assert(THIS_FILE, 56, damage_direction>=0 && damage_direction<NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS);
	match_assert(THIS_FILE, 57, damage_part>=0 && damage_part<NUMBER_OF_DAMAGE_PARTS);

	return (damage_type * NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS + damage_direction) * NUMBER_OF_DAMAGE_PARTS + damage_part;
}

void animation_get_x_offsets(animation const *animation, real *key_frame_offset_reference, real *last_frame_offset_reference)
{
	real offset = 0.0f;
	real key_frame_offset = 0.0f;
	void *frame_info = animation->frame_info.address;
	short frame_index;

	for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
	{
		switch (animation->frame_info_type)
		{
		case _animation_frame_info_xy_translation:
			offset += ((animation_frame_info_xy_translation *)frame_info)->offset.i;
			frame_info = offset_pointer(frame_info, sizeof(animation_frame_info_xy_translation *));
			break;
		case _animation_frame_info_xy_translation_yaw_rotation:
			offset += ((animation_frame_info_xy_translation_yaw_rotation *)frame_info)->offset.i;
			frame_info = offset_pointer(frame_info, sizeof(animation_frame_info_xy_translation_yaw_rotation *));
			break;
		case _animation_frame_info_xyz_translation_yaw_rotation:
			offset += ((animation_frame_info_xyz_translation_yaw_rotation *)frame_info)->offset.i;
			frame_info = offset_pointer(frame_info, sizeof(animation_frame_info_xyz_translation_yaw_rotation *));
			break;
		}

		if (frame_index == animation_key_frame_index(animation))
		{
			key_frame_offset = offset;
		}
	}

	if (last_frame_offset_reference)
	{
		*last_frame_offset_reference = offset;
	}

	if (key_frame_offset_reference)
	{
		*key_frame_offset_reference = key_frame_offset;
	}
}

void animation_frame_get_xy_translation(animation const *animation, short frame_index, real_vector2d *offset)
{
	if (animation->frame_info_type == _animation_frame_info_xy_translation)
	{
		animation_frame_info_xy_translation *frame_info = (animation_frame_info_xy_translation *)animation_get_frame_info(animation, frame_index, sizeof(animation_frame_info_xy_translation));

		*offset = frame_info->offset;
	}
	else
	{
		set_real_vector2d(offset, 0.0f, 0.0f);
	}
}

void animation_set_frame_size(animation *animation)
{
	short node_index;
	short frame_size = 0;

	match_assert(THIS_FILE, 126, animation);

	for (node_index = 0; node_index < animation->node_count; node_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_rotation_flags, node_index))
		{
			frame_size += sizeof(compressed_quaternion_8byte);
		}

		if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_translation_flags, node_index))
		{
			frame_size += sizeof(real_point3d);
		}

		if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_scale_flags, node_index))
		{
			frame_size += sizeof(real);
		}
	}

	animation->frame_size = frame_size;
}

short animation_update(c_animation2_graph_navigator *graph_navigator, c_animation2_impulse_navigator *impulse_navigator, long *triggered_sound_index)
{
	animation const *animation;
	short result = _animation_running;

	match_assert(THIS_FILE, 149, impulse_navigator);

	if (!TEST_FLAG(graph_navigator->m_flags, 0))
	{
		impulse_navigator->incriment_frame_time();
	}

	animation = impulse_navigator->get_animation(graph_navigator);
	match_vassert(THIS_FILE, 158, animation, "###ERROR animation retrieval failed: unknown result");

	if (triggered_sound_index)
	{
		if (animation->sound_index != NONE && animation_sound_frame_index(animation) == impulse_navigator->get_frame_index())
		{
			c_animation2_rig_definition *rig;

			graph_navigator->get_graph_classes(NULL, &rig);
			*triggered_sound_index = rig->get_sound_reference(animation->sound_index)->sound.index;
		}
		else
		{
			*triggered_sound_index = NONE;
		}
	}

	if (impulse_navigator->get_frame_time() >= animation->frame_count)
	{
		if (animation_loop_frame_index(animation) > 0)
		{
			impulse_navigator->set_frame_time(PIN(animation_loop_frame_index(animation), 0, animation->frame_count - 1));
			result = _animation_looped;
		}
		else
		{
			impulse_navigator->set_frame_time(0.0f);
			result = _animation_restarted;
		}
	}
	else if (impulse_navigator->get_frame_time() + 1.0f == animation->frame_count && animation_loop_frame_index(animation) == 0)
	{
		result = _animation_will_restart_on_next_frame;
	}
	else if (impulse_navigator->get_frame_time() == animation_key_frame_index(animation) || impulse_navigator->get_frame_time() == animation_second_key_frame_index(animation))
	{
		result = _animation_key_frame;
	}

	match_assert(THIS_FILE, 209, impulse_navigator->get_frame_time() <= animation->frame_count);

	return result;
}

void quaternion_decompress_8byte(compressed_quaternion_8byte const *compressed, real_quaternion *decompressed)
{
	real scale = 1.0f / SHORT_MAX;

	decompressed->v.i = compressed->i * scale;
	decompressed->v.j = compressed->j * scale;
	decompressed->v.k = compressed->k * scale;
	decompressed->w = compressed->w * scale;
}

void quaternion_decompress_6byte(compressed_quaternion_6byte const *compressed, real_quaternion *decompressed)
{
	quaternion_decompress_8byte((compressed_quaternion_8byte const *)compressed, decompressed);
}

void quaternion_decompress_6byte_renormalized(compressed_quaternion_6byte const *compressed, real_quaternion *decompressed)
{
	quaternion_decompress_6byte(compressed, decompressed);
	quaternion_normalize(decompressed);
}

void approximate_quaternion_decompress_6byte_renormalized(compressed_quaternion_6byte const *compressed, real_quaternion *decompressed)
{
	quaternion_decompress_6byte(compressed, decompressed);
	approximate_quaternion_normalize(decompressed);
}

void quaternion_compress_8byte(real_quaternion const *decompressed, compressed_quaternion_8byte *compressed)
{
	compressed->i = (short)(SHORT_MAX * decompressed->v.i);
	compressed->j = (short)(SHORT_MAX * decompressed->v.j);
	compressed->k = (short)(SHORT_MAX * decompressed->v.k);
	compressed->w = (short)(SHORT_MAX * decompressed->w);
}

void quaternion_compress_6byte(real_quaternion const *decompressed, compressed_quaternion_6byte *compressed)
{
	quaternion_compress_8byte(decompressed, (compressed_quaternion_8byte *)compressed);
}

/* Bends the arm in its own plane so that the hand gets to the desired place, or as near to it as the arm is long. */
void inverse_kinematics_adjust_matrices(real_matrix4x3 *desired_hand_matrix, real_matrix4x3 *shoulder_matrix, real_matrix4x3 *elbow_matrix, real_matrix4x3 *hand_matrix)
{
	real_vector3d shoulder_to_elbow_hint;
	real_vector3d plane_i;
	real_vector3d plane_j;
	real_vector3d plane_k;
	real shoulder_to_elbow_triangle_base;
	real elbow_to_hand_triangle_base;
	real triangle_height;
	real shoulder_to_elbow_distance = distance3d(&shoulder_matrix->position, &elbow_matrix->position);
	real elbow_to_hand_distance = distance3d(&elbow_matrix->position, &hand_matrix->position);
	real shoulder_to_hand_distance = distance3d(&desired_hand_matrix->position, &shoulder_matrix->position);

	shoulder_to_elbow_hint.i = elbow_matrix->position.x - shoulder_matrix->position.x;
	shoulder_to_elbow_hint.j = elbow_matrix->position.y - shoulder_matrix->position.y;
	shoulder_to_elbow_hint.k = elbow_matrix->position.z - shoulder_matrix->position.z;

	{
		real one_over_shoulder_to_hand_distance = 1.0f / shoulder_to_hand_distance;

		plane_i.i = (desired_hand_matrix->position.x - shoulder_matrix->position.x) * one_over_shoulder_to_hand_distance;
		plane_i.j = (desired_hand_matrix->position.y - shoulder_matrix->position.y) * one_over_shoulder_to_hand_distance;
		plane_i.k = (desired_hand_matrix->position.z - shoulder_matrix->position.z) * one_over_shoulder_to_hand_distance;
	}

	cross_product3d(&plane_i, &shoulder_to_elbow_hint, &plane_k);
	normalize3d(&plane_k);
	cross_product3d(&plane_k, &plane_i, &plane_j);

	{
		real longest_reach_factor = 0.98f;
		real longest_reach = (shoulder_to_elbow_distance + elbow_to_hand_distance) * longest_reach_factor;

		if (longest_reach < shoulder_to_hand_distance)
		{
			desired_hand_matrix->position.x = plane_i.i * longest_reach + shoulder_matrix->position.x;
			desired_hand_matrix->position.y = plane_i.j * longest_reach + shoulder_matrix->position.y;
			desired_hand_matrix->position.z = plane_i.k * longest_reach + shoulder_matrix->position.z;
			shoulder_to_hand_distance = longest_reach;
		}
	}

	shoulder_to_elbow_triangle_base = (shoulder_to_elbow_distance * shoulder_to_elbow_distance + shoulder_to_hand_distance * shoulder_to_hand_distance - elbow_to_hand_distance * elbow_to_hand_distance) / (2.0f * shoulder_to_hand_distance);
	elbow_to_hand_triangle_base = shoulder_to_hand_distance - shoulder_to_elbow_triangle_base;
	triangle_height = square_root(shoulder_to_elbow_distance * shoulder_to_elbow_distance - shoulder_to_elbow_triangle_base * shoulder_to_elbow_triangle_base);

	real_point3d elbow_position;

	{
		real_vector3d *x_axis = &shoulder_matrix->forward;
		real_vector3d *y_axis = &shoulder_matrix->left;
		real_vector3d *z_axis = &shoulder_matrix->up;

		x_axis->i = shoulder_to_elbow_triangle_base * plane_i.i + triangle_height * plane_j.i;
		x_axis->j = shoulder_to_elbow_triangle_base * plane_i.j + triangle_height * plane_j.j;
		x_axis->k = shoulder_to_elbow_triangle_base * plane_i.k + triangle_height * plane_j.k;
		normalize3d(x_axis);
		cross_product3d(x_axis, y_axis, z_axis);
		normalize3d(z_axis);
		cross_product3d(z_axis, x_axis, y_axis);

		elbow_position.x = shoulder_to_elbow_distance * x_axis->i + shoulder_matrix->position.x;
		elbow_position.y = shoulder_to_elbow_distance * x_axis->j + shoulder_matrix->position.y;
		elbow_position.z = shoulder_to_elbow_distance * x_axis->k + shoulder_matrix->position.z;
	}

	{
		real_vector3d *x_axis = &elbow_matrix->forward;
		real_vector3d *y_axis = &elbow_matrix->left;
		real_vector3d *z_axis = &elbow_matrix->up;
		real_point3d *translation = &elbow_matrix->position;

		x_axis->i = elbow_to_hand_triangle_base * plane_i.i - triangle_height * plane_j.i;
		x_axis->j = elbow_to_hand_triangle_base * plane_i.j - triangle_height * plane_j.j;
		x_axis->k = elbow_to_hand_triangle_base * plane_i.k - triangle_height * plane_j.k;
		normalize3d(x_axis);
		cross_product3d(x_axis, y_axis, z_axis);
		normalize3d(z_axis);
		cross_product3d(z_axis, x_axis, y_axis);
		*translation = elbow_position;
	}

	*hand_matrix = *desired_hand_matrix;
}

void interpolate_node_orientations(short node_count, real_orientation *original_node_orientations, real_orientation *target_node_orientations, short frame_index, short frame_count)
{
	short node_index;
	real interpolation_factor = (real)(frame_index + 1) / frame_count;
	real one_minus_interpolation_factor = 1.0f - interpolation_factor;

	match_assert(THIS_FILE, 2021, frame_count>0);
	match_assert(THIS_FILE, 2022, frame_index<frame_count);

	for (node_index = 0; node_index < node_count; node_index++)
	{
		real_orientation *target = &target_node_orientations[node_index];
		real_orientation *original = &original_node_orientations[node_index];

		target->scale = one_minus_interpolation_factor * original->scale + interpolation_factor * target->scale;
		approximate_quaternions_interpolate_and_normalize(&original->rotation, &target->rotation, interpolation_factor, &target->rotation);
		target->translation.x = one_minus_interpolation_factor * original->translation.x + interpolation_factor * target->translation.x;
		target->translation.y = one_minus_interpolation_factor * original->translation.y + interpolation_factor * target->translation.y;
		target->translation.z = one_minus_interpolation_factor * original->translation.z + interpolation_factor * target->translation.z;
	}
}

static short animation_keyframe_search(short const *keyframe_frame_indices, short keyframe_count, short target_frame_index)
{
	short keyframe_index;
	short lower_index = 0;
	short upper_index = keyframe_count - 1;
	short infinite_loop_killer = 0;

	match_assert(THIS_FILE, 2077, keyframe_count>1);
	match_assert(THIS_FILE, 2078, keyframe_frame_indices);
	match_assert(THIS_FILE, 2079, target_frame_index>0 && target_frame_index<keyframe_frame_indices[keyframe_count-1]);

	while (true)
	{
		keyframe_index = (lower_index + upper_index) >> 1;
		match_assert(THIS_FILE, 2085, keyframe_index>=0 && keyframe_index<keyframe_count);

		if (keyframe_index + 1 < keyframe_count && keyframe_frame_indices[keyframe_index + 1] <= target_frame_index)
		{
			lower_index = keyframe_index;
		}
		else if (keyframe_frame_indices[keyframe_index] > target_frame_index)
		{
			upper_index = keyframe_index;
		}
		else
		{
			break;
		}

		match_assert(THIS_FILE, 2098, ++infinite_loop_killer<200);
	}

	match_assert(THIS_FILE, 2102, keyframe_index>=0 && keyframe_index<keyframe_count-1);
	match_assert(THIS_FILE, 2103, target_frame_index>=keyframe_frame_indices[keyframe_index] && target_frame_index<keyframe_frame_indices[keyframe_index+1]);

	return keyframe_index;
}

void animation_get_keyframe_rotation(animation const *animation, real real_frame_index, short adjusted_node_index, short node_index, real_quaternion *result)
{
	animation_compression_table_of_contents *compressed_data_header = (animation_compression_table_of_contents *)tag_data_get_pointer(&animation->data, animation->compressed_data_offset, 0);
	compressed_quaternion_6byte *default_rotations = (compressed_quaternion_6byte *)((byte *)compressed_data_header + compressed_data_header->rotation_first_frame_data_offset);
	unsigned long node_count_and_index = ((unsigned long *)(compressed_data_header + 1))[adjusted_node_index];
	short first_keyframe_index = (short)(node_count_and_index >> 12);
	short keyframe_count = (short)(node_count_and_index & 0xfff);
	long long_frame_index;

	match_assert(THIS_FILE, 2170, (real_frame_index >= 0.0f) && (real_frame_index <= animation->frame_count));
	match_assert(THIS_FILE, 2171, keyframe_count>=0);

	long_frame_index = real_to_long_chop(real_frame_index);

	if (keyframe_count == 0)
	{
		approximate_quaternion_decompress_6byte_renormalized(&default_rotations[node_index - adjusted_node_index], result);
	}
	else
	{
		compressed_quaternion_6byte *this_keyframe_rotation;
		compressed_quaternion_6byte *next_keyframe_rotation;
		byte *keyframe_rotations = (byte *)((compressed_quaternion_6byte *)((byte *)compressed_data_header + compressed_data_header->rotation_keyframe_data_offset) + first_keyframe_index) + (adjusted_node_index * animation->frame_count - first_keyframe_index);
		word *keyframe_frame_indices = (word *)((byte *)compressed_data_header + compressed_data_header->rotation_keyframe_indices_offset) + first_keyframe_index;
		short this_keyframe_frame_index;
		short next_keyframe_frame_index;
		real t;

		match_assert(THIS_FILE, 2201, long_frame_index>=0 && long_frame_index<=keyframe_frame_indices[keyframe_count-1]);
		match_assert(THIS_FILE, 2202, keyframe_frame_indices[keyframe_count-1]==animation->frame_count-1);

		if (long_frame_index == keyframe_frame_indices[0] || keyframe_count == 2)
		{
			this_keyframe_frame_index = keyframe_frame_indices[0];
			next_keyframe_frame_index = keyframe_frame_indices[1];
			this_keyframe_rotation = (compressed_quaternion_6byte *)keyframe_rotations;
			next_keyframe_rotation = (compressed_quaternion_6byte *)(keyframe_rotations + sizeof(compressed_quaternion_6byte) + (next_keyframe_frame_index - 1));
		}
		else if (long_frame_index == keyframe_frame_indices[keyframe_count - 1])
		{
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1];
			next_keyframe_frame_index = keyframe_frame_indices[0];
			this_keyframe_rotation = (compressed_quaternion_6byte *)(keyframe_rotations + (keyframe_count - 1) * sizeof(compressed_quaternion_6byte) + (this_keyframe_frame_index - (keyframe_count - 1)));
			next_keyframe_rotation = (compressed_quaternion_6byte *)keyframe_rotations;
		}
		else
		{
			short keyframe_index = animation_keyframe_search((short const *)keyframe_frame_indices, keyframe_count, (short)long_frame_index);

			match_assert(THIS_FILE, 2238, keyframe_index>=0 && keyframe_index<keyframe_count-1);
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_index];
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_index + 1];
			this_keyframe_rotation = (compressed_quaternion_6byte *)(keyframe_rotations + keyframe_index * sizeof(compressed_quaternion_6byte) + (this_keyframe_frame_index - keyframe_index));
			next_keyframe_rotation = (compressed_quaternion_6byte *)(keyframe_rotations + (keyframe_index + 1) * sizeof(compressed_quaternion_6byte) + (next_keyframe_frame_index - (keyframe_index + 1)));
		}

		if (real_frame_index == (real)this_keyframe_frame_index)
		{
			approximate_quaternion_decompress_6byte_renormalized(this_keyframe_rotation, result);
		}
		else if (real_frame_index == (real)next_keyframe_frame_index)
		{
			approximate_quaternion_decompress_6byte_renormalized(next_keyframe_rotation, result);
		}
		else
		{
			real_quaternion this_rotation;
			real_quaternion next_rotation;

			match_assert(THIS_FILE, 2277, real_frame_index>=(real)this_keyframe_frame_index);
			match_assert(THIS_FILE, 2278, real_frame_index< (real)next_keyframe_frame_index);

			real real_denominator = (real)(next_keyframe_frame_index - this_keyframe_frame_index);
			real numerator = real_frame_index - (real)this_keyframe_frame_index;
			real inverse_denominator = approximate_reciprocal(real_denominator);

			t = PIN(numerator * inverse_denominator, 0.0f, 1.0f);
			quaternion_decompress_6byte(this_keyframe_rotation, &this_rotation);
			quaternion_decompress_6byte(next_keyframe_rotation, &next_rotation);
			approximate_quaternions_interpolate_and_normalize(&this_rotation, &next_rotation, t, result);
		}
	}
}

/* The keyframes hold offsets from the default translation of the node, except in overlays. */
void animation_get_keyframe_translation(render_model_definition const *model, short model_node_index, animation const *animation, real real_frame_index, short adjusted_node_index, short node_index, real_point3d *result)
{
	animation_compression_table_of_contents *compressed_data_header = (animation_compression_table_of_contents *)tag_data_get_pointer(&animation->data, animation->compressed_data_offset, 0);
	unsigned long node_count_and_index = ((unsigned long *)((byte *)compressed_data_header + compressed_data_header->translation_keyframe_node_info_offset))[adjusted_node_index];
	short first_keyframe_index = (short)(node_count_and_index >> 12);
	short keyframe_count = (short)(node_count_and_index & 0xfff);
	render_model_node const *model_node = NULL;

	if (model)
	{
		model_node = TAG_BLOCK_GET_ELEMENT(&model->nodes, model_node_index, render_model_node);
	}

	match_assert(THIS_FILE, 2343, real_frame_index>=0.0f);
	match_assert(THIS_FILE, 2345, real_frame_index<(real)animation->frame_count);
	match_assert(THIS_FILE, 2347, keyframe_count>=0);

	if (keyframe_count == 0)
	{
		if (model)
		{
			*result = model_node->default_translation;
		}
		else
		{
			result->x = 0.0f;
			result->y = 0.0f;
			result->z = 0.0f;
		}
	}
	else
	{
		real_point3d *this_keyframe_translation;
		real_point3d *next_keyframe_translation;
		real_point3d *keyframe_translations = (real_point3d *)((byte *)compressed_data_header + compressed_data_header->translation_keyframe_data_offset) + first_keyframe_index;
		word *keyframe_frame_indices = (word *)((byte *)compressed_data_header + compressed_data_header->translation_keyframe_indices_offset) + first_keyframe_index;
		short this_keyframe_frame_index;
		short next_keyframe_frame_index;
		short frame_index = (short)real_to_long_floor(real_frame_index);

		match_assert(THIS_FILE, 2377, frame_index>=0 && frame_index<=keyframe_frame_indices[keyframe_count-1]);
		match_assert(THIS_FILE, 2378, keyframe_frame_indices[keyframe_count-1]==animation->frame_count-1);

		if (frame_index == keyframe_frame_indices[0])
		{
			this_keyframe_frame_index = keyframe_frame_indices[0];
			this_keyframe_translation = keyframe_translations;
			next_keyframe_frame_index = keyframe_frame_indices[1];
			next_keyframe_translation = keyframe_translations + 1;
		}
		else if (frame_index == keyframe_frame_indices[keyframe_count - 1])
		{
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1];
			this_keyframe_translation = keyframe_translations + (keyframe_count - 1);
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1] + 1;
			next_keyframe_translation = keyframe_translations;
		}
		else
		{
			short keyframe_index = animation_keyframe_search((short const *)keyframe_frame_indices, keyframe_count, frame_index);

			match_assert(THIS_FILE, 2398, keyframe_index>=0 && keyframe_index<keyframe_count-1);
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_index];
			this_keyframe_translation = keyframe_translations + keyframe_index;
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_index + 1];
			next_keyframe_translation = keyframe_translations + (keyframe_index + 1);
		}

		if (real_frame_index == (real)this_keyframe_frame_index)
		{
			*result = *this_keyframe_translation;

			if (model && animation->type != _animation_overlay)
			{
				result->x += model_node->default_translation.x;
				result->y += model_node->default_translation.y;
				result->z += model_node->default_translation.z;
			}
		}
		else
		{
			real t = (real_frame_index - this_keyframe_frame_index) / (next_keyframe_frame_index - this_keyframe_frame_index);

			match_assert(THIS_FILE, 2422, real_frame_index>=(real)this_keyframe_frame_index);
			match_assert(THIS_FILE, 2423, real_frame_index< (real)next_keyframe_frame_index);
			points_interpolate(this_keyframe_translation, next_keyframe_translation, t, result);

			if (model && animation->type != _animation_overlay)
			{
				result->x += model_node->default_translation.x;
				result->y += model_node->default_translation.y;
				result->z += model_node->default_translation.z;
			}
		}
	}
}

void animation_get_keyframe_scale(animation const *animation, real real_frame_index, short adjusted_node_index, short node_index, real *result)
{
	animation_compression_table_of_contents *compressed_data_header = (animation_compression_table_of_contents *)tag_data_get_pointer(&animation->data, animation->compressed_data_offset, 0);
	real *default_scale = (real *)((byte *)compressed_data_header + compressed_data_header->scale_first_frame_data_offset);
	unsigned long node_count_and_index = ((unsigned long *)((byte *)compressed_data_header + compressed_data_header->scale_keyframe_node_info_offset))[adjusted_node_index];
	short first_keyframe_index = (short)(node_count_and_index >> 12);
	short keyframe_count = (short)(node_count_and_index & 0xfff);

	match_assert(THIS_FILE, 2457, real_frame_index>=0.0f);
	match_assert(THIS_FILE, 2459, real_frame_index<(real)animation->frame_count);
	match_assert(THIS_FILE, 2461, keyframe_count>=0);

	if (keyframe_count == 0)
	{
		*result = default_scale[adjusted_node_index];
	}
	else
	{
		real this_keyframe_scale;
		real next_keyframe_scale;
		real *keyframe_scales = (real *)((byte *)compressed_data_header + compressed_data_header->scale_keyframe_data_offset) + first_keyframe_index;
		word *keyframe_frame_indices = (word *)((byte *)compressed_data_header + compressed_data_header->scale_keyframe_indices_offset) + first_keyframe_index;
		short this_keyframe_frame_index;
		short next_keyframe_frame_index;
		short frame_index = (short)real_to_long_floor(real_frame_index);

		match_assert(THIS_FILE, 2481, frame_index>=0 && frame_index<=keyframe_frame_indices[keyframe_count-1]);
		match_assert(THIS_FILE, 2482, keyframe_frame_indices[keyframe_count-1]==animation->frame_count-1);

		if (frame_index == keyframe_frame_indices[0])
		{
			this_keyframe_frame_index = keyframe_frame_indices[0];
			this_keyframe_scale = keyframe_scales[0];
			next_keyframe_frame_index = keyframe_frame_indices[1];
			next_keyframe_scale = keyframe_scales[1];
		}
		else if (frame_index == keyframe_frame_indices[keyframe_count - 1])
		{
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1];
			this_keyframe_scale = keyframe_scales[keyframe_count - 1];
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1] + 1;
			next_keyframe_scale = keyframe_scales[0];
		}
		else
		{
			short keyframe_index = animation_keyframe_search((short const *)keyframe_frame_indices, keyframe_count, frame_index);

			match_assert(THIS_FILE, 2502, keyframe_index>=0 && keyframe_index<keyframe_count-1);
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_index];
			this_keyframe_scale = keyframe_scales[keyframe_index];
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_index + 1];
			next_keyframe_scale = keyframe_scales[keyframe_index + 1];
		}

		if (real_frame_index == (real)this_keyframe_frame_index)
		{
			*result = this_keyframe_scale;
		}
		else
		{
			real t = (real_frame_index - this_keyframe_frame_index) / (next_keyframe_frame_index - this_keyframe_frame_index);

			match_assert(THIS_FILE, 2519, real_frame_index>=(real)this_keyframe_frame_index);
			match_assert(THIS_FILE, 2520, real_frame_index< (real)next_keyframe_frame_index);
			scalars_interpolate(this_keyframe_scale, next_keyframe_scale, t, result);
		}
	}
}
