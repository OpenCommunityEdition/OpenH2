/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/track_memory.h"
#include "math/real_math.h"
#include "tag_files/files.h"
#include "tool/animations/intermediate_animation.h"
#include "tool/skeletons/intermediate_skeleton.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include <ctype.h>
#include <stdio.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\animations\\intermediate_animation.cpp"

#define EXPORTED_UNITS_TO_WORLD_UNITS 0.01f

enum
{
	MAXIMUM_PARSED_STRING_LENGTH = 2048
};

/* ---------- structures */

/* The uncompressed data of an animation: rotations, translations and scales of the animated nodes, all frames of a node together. */
struct s_uncompressed_animation_header
{
	s_animation_codec_header header;
	unsigned long rotation_stride;
	unsigned long translation_stride;
	unsigned long scale_stride;
};

/* ---------- prototypes */

static void intermediate_animation_actor_delete(intermediate_animation const *animation, intermediate_animation_actor *actor);
static void intermediate_animation_frame_delete(intermediate_animation_actor const *actor, intermediate_animation_frame *frame);
static void parse_animation(wchar_t *data, intermediate_animation *animation);
static void parse_actor(wchar_t *data, intermediate_animation *animation, intermediate_animation_actor *actor);
static void parse_frame(wchar_t *data, intermediate_animation_actor const *actor, intermediate_animation_frame *frame);
static void parse_actor_node(wchar_t *data, intermediate_animation_actor_node *node);
static void parse_orientation(wchar_t *data, real_orientation *orientation);
static void parse_frame_node(wchar_t *data, intermediate_animation_frame_node *node);
static bool parse_version_number(wchar_t *data);
static void skip_string();
static void parse_integer(short *value);
static void parse_integer(long *value);
static void parse_real(real *value);
static void parse_string(wchar_t *string, unsigned long string_size);
static void fix__actor_nodes(intermediate_animation_actor *actor);
static bool fix__actor_orientations(intermediate_animation_actor *actor);
static bool intermediate_actor_get_movement_vector(intermediate_animation_actor *intermediate_actor, long frame_count, real_vector3d *movement_vector);
static void copy_translation(long animation_type, real_point3d const *translation, real_point3d const *base_translation, real_point3d *destination);
static void copy_rotation(long animation_type, real_quaternion const *rotation, real_quaternion const *base_rotation, real_quaternion *destination);
static void copy_scale(long animation_type, real scale, real base_scale, real *destination);

/* ---------- globals */

long global_version_number;
static bool global_parse_error;
static wchar_t *global_parse_context;

/* ---------- code */

intermediate_animation *intermediate_animation_new_from_jma(s_file_reference *file)
{
	intermediate_animation *animation = match_new(THIS_FILE, 138, intermediate_animation);
	bool success = false;

	if (animation)
	{
		unsigned long data_size;
		char *data = static_cast<char *>(file_read_into_memory(file, &data_size));

		if (data)
		{
			byte const *bytes;
			unsigned long i;

			animation->file_checksum = 0;
			bytes = (byte const *)data;
			for (i = 0; i<data_size; i++)
			{
				animation->file_checksum += bytes[i];
			}
			data[data_size-1] = '\0';

			file_reference_get_name(file, FLAG(_name_parent_directory_bit), animation->parent_directory_name);
			file_reference_get_name(file, FLAG(_name_filename_bit), animation->name);

			parse_animation((wchar_t *)data, animation);

			if (!global_parse_error)
			{
				success = true;
			}

			match_free(THIS_FILE, 172, data);
		}
	}

	if (!success && animation)
	{
		intermediate_animation_delete(animation);
		animation = NULL;
	}

	return animation;
}

void intermediate_animation_delete(intermediate_animation *animation)
{
	match_assert(THIS_FILE, 221, animation);

	if (animation->actors.count)
	{
		short actor_index;

		for (actor_index = 0; actor_index<animation->actors.count; actor_index++)
		{
			intermediate_animation_actor_delete(animation, &animation->actors.elements[actor_index]);
		}

		animation->actors.clear();
	}

	match_delete(THIS_FILE, 235, animation);
}

static void intermediate_animation_actor_delete(intermediate_animation const *animation, intermediate_animation_actor *actor)
{
	match_assert(THIS_FILE, 244, animation);
	match_assert(THIS_FILE, 245, actor);

	if (animation->frame_count)
	{
		short frame_index;

		for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
		{
			intermediate_animation_frame_delete(actor, &actor->frames.elements[frame_index]);
		}

		actor->frames.clear();
	}
}

static void intermediate_animation_frame_delete(intermediate_animation_actor const *actor, intermediate_animation_frame *frame)
{
	match_assert(THIS_FILE, 266, actor);
	match_assert(THIS_FILE, 267, frame);

	if (actor->node_count)
	{
		frame->nodes.clear();
	}
}

static void parse_animation(wchar_t *data, intermediate_animation *animation)
{
	match_assert(THIS_FILE, 283, data);
	match_assert(THIS_FILE, 284, animation);

	if (parse_version_number(data))
	{
		short actor_count;

		if (global_version_number>=INTERMEDIATE_ANIMATION_VERSION)
		{
			parse_integer(&animation->export_time);
		}

		parse_integer(&animation->frame_count);
		parse_real(&animation->frame_rate);
		parse_integer(&actor_count);

		if (animation->frame_count>0 && animation->frame_count<MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION)
		{
			if (actor_count>0 && actor_count<MAXIMUM_ACTORS_PER_INTERMEDIATE_ANIMATION)
			{
				short actor_index;

				animation->actors.resize(actor_count);

				for (actor_index = 0; !global_parse_error && actor_index<actor_count; actor_index++)
				{
					intermediate_animation_actor *actor = &animation->actors.elements[actor_index];

					parse_actor(data, animation, actor);
				}
			}
			else
			{
				error(_error_category_animation, _error_silent, c_string_resource(3262).c_str());
				global_parse_error = true;
				animation->actors.count = 0;
			}
		}
		else
		{
			error(_error_category_animation, _error_silent, c_string_resource(3263).c_str());
			global_parse_error = true;
			animation->actors.count = 0;
		}
	}
	else
	{
		error(_error_category_animation, _error_silent, c_string_resource(3264).c_str());
		global_parse_error = true;
	}
}

static void parse_actor(wchar_t *data, intermediate_animation *animation, intermediate_animation_actor *actor)
{
	match_assert(THIS_FILE, 340, data);
	match_assert(THIS_FILE, 341, animation);
	match_assert(THIS_FILE, 342, actor);

	parse_string(actor->name, NUMBEROF(actor->name));
	parse_integer(&actor->node_count);

	if (global_version_number<INTERMEDIATE_ANIMATION_VERSION)
	{
		parse_integer(&actor->node_list_checksum);
	}
	else
	{
		actor->node_list_checksum = 0;
	}

	if (actor->node_count>0 && actor->node_count<MAXIMUM_NODES_PER_INTERMEDIATE_ANIMATION)
	{
		if (global_version_number>INTERMEDIATE_ANIMATION_NODE_NAMES_VERSION)
		{
			actor->nodes.resize(actor->node_count);

			for (short node_index = 0; !global_parse_error && node_index<actor->node_count; node_index++)
			{
				parse_actor_node(data, &actor->nodes.elements[node_index]);
			}
		}
		else if (global_version_number>FIRST_INTERMEDIATE_ANIMATION_VERSION)
		{
			for (short node_index = 0; node_index<actor->node_count; node_index++)
			{
				skip_string();
			}
		}

		actor->frames.resize(animation->frame_count);

		for (short frame_index = 0; !global_parse_error && frame_index<animation->frame_count; frame_index++)
		{
			parse_frame(data, actor, &actor->frames.elements[frame_index]);
		}

		actor->biped_control_orientations.clear();
		if (!global_parse_error && global_version_number>=INTERMEDIATE_ANIMATION_BIPED_CONTROL_VERSION)
		{
			long biped_control_node_found = 0;

			parse_integer(&biped_control_node_found);
			if (biped_control_node_found)
			{
				actor->biped_control_orientations.resize(animation->frame_count);
				for (long orientation_index = 0; !global_parse_error && orientation_index<animation->frame_count; orientation_index++)
				{
					parse_orientation(data, actor->biped_control_orientations.get_element(orientation_index));
				}
			}
		}

		if (!global_parse_error)
		{
			fix__actor_nodes(actor);
		}
	}
	else
	{
		error(_error_category_animation, _error_silent, c_string_resource(3265).c_str());
		global_parse_error = true;
		actor->node_count = 0;
		animation->frame_count = 0;
	}
}

static void parse_frame(wchar_t *data, intermediate_animation_actor const *actor, intermediate_animation_frame *frame)
{
	short node_index;

	match_assert(THIS_FILE, 437, data);
	match_assert(THIS_FILE, 438, actor);
	match_assert(THIS_FILE, 439, frame);

	frame->nodes.resize(actor->node_count);

	for (node_index = 0; !global_parse_error && node_index<actor->node_count; node_index++)
	{
		intermediate_animation_frame_node *node = &frame->nodes.elements[node_index];

		parse_frame_node(data, node);
	}
}

static void parse_actor_node(wchar_t *data, intermediate_animation_actor_node *node)
{
	match_assert(THIS_FILE, 458, data);
	match_assert(THIS_FILE, 459, node);

	parse_string(node->name, NUMBEROF(node->name));

	if (global_version_number<INTERMEDIATE_ANIMATION_VERSION)
	{
		parse_integer(&node->first_child_node_index);
		parse_integer(&node->next_sibling_node_index);
		node->parent_node_index = NONE;
	}
	else
	{
		parse_integer(&node->parent_node_index);
		node->first_child_node_index = NONE;
		node->next_sibling_node_index = NONE;
	}
}

static void parse_orientation(wchar_t *data, real_orientation *orientation)
{
	bool new_version = true;
	bool file_version = global_version_number>=INTERMEDIATE_ANIMATION_VERSION;

	match_assert(THIS_FILE, 485, data);
	match_assert(THIS_FILE, 486, orientation);

	parse_real(&orientation->translation.x);
	parse_real(&orientation->translation.y);
	parse_real(&orientation->translation.z);

	orientation->translation.x *= EXPORTED_UNITS_TO_WORLD_UNITS;
	orientation->translation.y *= EXPORTED_UNITS_TO_WORLD_UNITS;
	orientation->translation.z *= EXPORTED_UNITS_TO_WORLD_UNITS;

	parse_real(&orientation->rotation.v.i);
	parse_real(&orientation->rotation.v.j);
	parse_real(&orientation->rotation.v.k);
	parse_real(&orientation->rotation.w);

	if (new_version!=file_version)
	{
		orientation->rotation.w *= -1.0f;
	}

	quaternion_normalize(&orientation->rotation);

	parse_real(&orientation->scale);
}

static void parse_frame_node(wchar_t *data, intermediate_animation_frame_node *node)
{
	bool new_version = true;
	bool file_version = global_version_number>=INTERMEDIATE_ANIMATION_VERSION;

	match_assert(THIS_FILE, 521, data);
	match_assert(THIS_FILE, 522, node);

	parse_orientation(data, &node->orientation);
}

static bool parse_version_number(wchar_t *data)
{
	wchar_t *token;
	bool success;

	global_parse_context = NULL;
	token = wcstok_s(data, L"\n\r\t", &global_parse_context);
	success = false;

	if (token)
	{
		long version_number = _wtoi(token);

		switch (version_number)
		{
			case FIRST_INTERMEDIATE_ANIMATION_VERSION:
			case INTERMEDIATE_ANIMATION_NODE_NAMES_VERSION:
			case INTERMEDIATE_ANIMATION_NODE_HIERARCHY_VERSION:
			case 16393:
			case INTERMEDIATE_ANIMATION_VERSION:
			case INTERMEDIATE_ANIMATION_BIPED_CONTROL_VERSION:
				global_version_number = version_number;
				global_parse_error = false;
				success = true;
				break;
		}
	}

	return success;
}

static void skip_string()
{
	wchar_t parsed_string[MAXIMUM_PARSED_STRING_LENGTH];

	parse_string(parsed_string, NUMBEROF(parsed_string));
}

static void parse_integer(short *value)
{
	wchar_t parsed_string[MAXIMUM_PARSED_STRING_LENGTH];

	parse_string(parsed_string, NUMBEROF(parsed_string));
	*value = _wtoi(parsed_string);
}

static void parse_integer(long *value)
{
	wchar_t parsed_string[MAXIMUM_PARSED_STRING_LENGTH];

	parse_string(parsed_string, NUMBEROF(parsed_string));
	*value = _wtoi(parsed_string);
}

static void parse_real(real *value)
{
	wchar_t parsed_string[MAXIMUM_PARSED_STRING_LENGTH];

	parse_string(parsed_string, NUMBEROF(parsed_string));
	*value = _wtof(parsed_string);
}

static void parse_string(wchar_t *string, unsigned long string_size)
{
	wchar_t *token = wcstok_s(NULL, L"\n\r\t", &global_parse_context);

	if (token)
	{
		bool found_character;
		short index;

		csstrnzcpy(string, token, string_size);
		_wcslwr_s(string, string_size);
		found_character = false;

		for (index = wcslen(string)-1; index>=0; index--)
		{
			if (!isprint(string[index]))
			{
				string[index] = L'_';
			}

			if (isspace(string[index]))
			{
				if (!found_character)
				{
					string[index] = L'\0';
				}
			}
			else
			{
				found_character = true;
			}
		}

		if (string[0]==L'\0')
		{
			csstrnzcpy(string, L"<empty string>", string_size);
		}
	}
	else
	{
		if (!global_parse_error)
		{
			error(_error_category_animation, _error_silent, c_string_resource(3266).c_str());
		}

		global_parse_error = true;
		csstrnzcpy(string, L"<eof>", string_size);
	}
}

static void fix__actor_nodes(intermediate_animation_actor *actor)
{
	{
		intermediate_skeleton skeleton;
		long frame_index;

		skeleton.create(actor->nodes.elements, actor->nodes.count);
		skeleton.process_sorted_order();
		skeleton.apply_node_remap(actor->nodes.elements, actor->nodes.count);
		actor->node_list_checksum = skeleton.get_checksum();

		for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
		{
			intermediate_animation_frame *frame = &actor->frames.elements[frame_index];

			skeleton.apply_array_reorder(frame->nodes.elements, frame->nodes.count);
		}
	}

	if (global_version_number>=INTERMEDIATE_ANIMATION_VERSION)
	{
		fix__actor_orientations(actor);
	}
}

/* the exported orientations are relative to the root of the actor, those of the animation relative to the parent */
static bool fix__actor_orientations(intermediate_animation_actor *actor)
{
	short frame_index;

	for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
	{
		intermediate_animation_frame *frame = &actor->frames.elements[frame_index];

		for (short node_index = 0; node_index<actor->node_count; node_index++)
		{
			intermediate_animation_frame_node *node = &frame->nodes.elements[node_index];

			node->exported_orientation = node->orientation;
		}
	}

	if (global_version_number>=INTERMEDIATE_ANIMATION_VERSION)
	{
		for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
		{
			intermediate_animation_frame *frame = &actor->frames.elements[frame_index];
			for (short node_index = actor->node_count-1; node_index>=0; node_index--)
			{
				intermediate_animation_frame_node *child_frame_node = &frame->nodes.elements[node_index];
				intermediate_animation_actor_node *child_actor_node = &actor->nodes.elements[node_index];

				if (node_index!=child_actor_node->parent_node_index && child_actor_node->parent_node_index!=NONE)
				{
					intermediate_animation_frame_node *parent_frame_node;
					real_orientation orient_parent_to_world;

					match_assert(THIS_FILE, 690, node_index > child_actor_node->parent_node_index);

					parent_frame_node = &frame->nodes.elements[child_actor_node->parent_node_index];
					orientation_inverse(&parent_frame_node->orientation, &orient_parent_to_world);
					orientations_multiply(&orient_parent_to_world, &child_frame_node->orientation, &child_frame_node->orientation);
				}
			}
		}

		return true;
	}

	return false;
}

real_orientation *intermediate_animation_actor::get_biped_control_orientation(long frame_index)
{
	match_assert(THIS_FILE, 945, frame_index>=0 && frame_index<biped_control_orientations.size());

	return biped_control_orientations.get_element(frame_index);
}

void intermediate_actor_get_movement_orientations(intermediate_animation_actor *intermediate_actor, short frame_index, real_orientation **frame_orientation, real_orientation **next_orientation, real_orientation **first_orientation, real_orientation **orientation_to_adjust)
{
	match_assert(THIS_FILE, 957, next_orientation);
	match_assert(THIS_FILE, 958, frame_orientation);
	match_assert(THIS_FILE, 959, first_orientation);
	match_assert(THIS_FILE, 960, orientation_to_adjust);

	*next_orientation = NULL;
	*frame_orientation = NULL;
	*first_orientation = NULL;
	*orientation_to_adjust = NULL;

	if (intermediate_actor->has_biped_control_orientations())
	{
		*frame_orientation = intermediate_actor->get_biped_control_orientation(frame_index);
		*next_orientation = intermediate_actor->get_biped_control_orientation(frame_index + 1);
		*first_orientation = intermediate_actor->get_biped_control_orientation(0);

		intermediate_animation_frame *next_frame = &intermediate_actor->frames.elements[frame_index + 1];
		intermediate_animation_frame_node *next_node = next_frame->nodes.elements;

		*orientation_to_adjust = &next_node->orientation;
	}
	else
	{
		intermediate_animation_frame *first_frame = intermediate_actor->frames.elements;
		intermediate_animation_frame_node *first_node = first_frame->nodes.elements;
		intermediate_animation_frame *frame = &intermediate_actor->frames.elements[frame_index];
		intermediate_animation_frame *next_frame = &intermediate_actor->frames.elements[frame_index + 1];
		intermediate_animation_frame_node *frame_node = frame->nodes.elements;
		intermediate_animation_frame_node *next_node = next_frame->nodes.elements;

		*frame_orientation = &frame_node->orientation;
		*next_orientation = &next_node->orientation;
		*first_orientation = &first_node->orientation;
		*orientation_to_adjust = NULL;
	}

	match_assert(THIS_FILE, 997, *next_orientation);
	match_assert(THIS_FILE, 998, *frame_orientation);
	match_assert(THIS_FILE, 999, *first_orientation);
}

/* the movement from a frame to the next one, which is taken out of the orientation of the root */
void intermediate_actor_extract_frame_movement(intermediate_animation_actor *intermediate_actor, short frame_index, bool use_z, bool use_yaw, real_vector3d const *movement_vector, real_vector3d *translation_result, real *yaw_result)
{
	match_assert(THIS_FILE, 1012, intermediate_actor);
	match_assert(THIS_FILE, 1013, translation_result);
	match_assert(THIS_FILE, 1014, yaw_result);

	real_orientation *frame_orientation = NULL;
	real_orientation *next_orientation = NULL;
	real_orientation *first_orientation = NULL;
	real_orientation *orientation_to_adjust = NULL;
	real_vector3d relative_move;
	real_vector3d total_move;

	intermediate_actor_get_movement_orientations(intermediate_actor, frame_index, &frame_orientation, &next_orientation, &first_orientation, &orientation_to_adjust);

	vector_from_points3d(&frame_orientation->translation, &next_orientation->translation, &relative_move);
	if (!use_z)
	{
		relative_move.k = 0.0f;
	}
	vector_from_points3d(&first_orientation->translation, &next_orientation->translation, &total_move);
	if (!use_z)
	{
		total_move.k = 0.0f;
	}

	real frame_yaw = 0.0f;
	real total_yaw = 0.0f;

	if (use_yaw)
	{
		real_point3d first_euler;
		real_point3d current_euler;
		real_point3d next_euler;
		real_matrix4x3 yaw_only_rotation;

		quaternion_to_euler_angles(&first_orientation->rotation, &first_euler);
		quaternion_to_euler_angles(&frame_orientation->rotation, &current_euler);
		quaternion_to_euler_angles(&next_orientation->rotation, &next_euler);
		frame_yaw = next_euler.y - current_euler.y;
		total_yaw = next_euler.y - first_euler.y;
		matrix4x3_rotation_from_angles(&yaw_only_rotation, -total_yaw, 0.0f, 0.0f);
		matrix4x3_transform_vector(&yaw_only_rotation, &relative_move, &relative_move);
	}
	else if (movement_vector)
	{
		real distance = dot_product3d(&relative_move, movement_vector);

		scale_vector3d(movement_vector, distance, &relative_move);
		distance = dot_product3d(&total_move, movement_vector);
		scale_vector3d(movement_vector, distance, &total_move);
	}

	*translation_result = relative_move;
	*yaw_result = frame_yaw;

	next_orientation->translation.x -= total_move.i;
	next_orientation->translation.y -= total_move.j;
	next_orientation->translation.z -= total_move.k;
	if (orientation_to_adjust)
	{
		orientation_to_adjust->translation.x -= total_move.i;
		orientation_to_adjust->translation.y -= total_move.j;
		orientation_to_adjust->translation.z -= total_move.k;
	}

	if (use_yaw)
	{
		real_point3d adjustment_euler;
		real_quaternion adjustment_quaternion;

		adjustment_euler.x = 0.0f;
		adjustment_euler.y = -total_yaw;
		adjustment_euler.z = 0.0f;
		quaternion_from_euler_angles(&adjustment_quaternion, &adjustment_euler);
		quaternions_multiply(&adjustment_quaternion, &next_orientation->rotation, &next_orientation->rotation);
		if (orientation_to_adjust)
		{
			quaternions_multiply(&adjustment_quaternion, &orientation_to_adjust->rotation, &orientation_to_adjust->rotation);
		}
	}
}

/* the name is made up; nothing calls this */
void intermediate_actor_build_animation_nodes(tag_block *animation_node_block, intermediate_animation_actor const *intermediate_actor)
{
	match_assert(THIS_FILE, 1239, animation_node_block);
	match_assert(THIS_FILE, 1240, intermediate_actor);

	if (tag_block_resize(animation_node_block, intermediate_actor->nodes.count))
	{
		for (short node_index = 0; node_index<intermediate_actor->nodes.count; node_index++)
		{
			animation_graph_node *animation_node = TAG_BLOCK_GET_ELEMENT(animation_node_block, node_index, animation_graph_node);
			intermediate_animation_actor_node const *actor_node = &intermediate_actor->nodes.elements[node_index];
			char name_char[MAX_PATH];

			if (!WideCharToMultiByte(CP_UTF8, 0, actor_node->name, -1, name_char, sizeof(name_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 1254, false);
			}

			animation_node->name = string_id_new(name_char);
			animation_node->first_child_node_index = actor_node->first_child_node_index;
			animation_node->next_sibling_node_index = actor_node->next_sibling_node_index;
			animation_node->parent_node_index = actor_node->parent_node_index;
		}
	}
}

bool intermediate_actor_build_frame_info(long frame_info_type, long animation_type, long frame_count, dynamic_array *frame_info_data, intermediate_animation_actor *intermediate_actor, string_id root_node_name)
{
	bool result = true;
	short frame_index;
	intermediate_animation_frame *first_frame = intermediate_actor->frames.elements;
	char name_char[MAX_PATH];

	dynamic_array_resize(frame_info_data, 0);

	if (!WideCharToMultiByte(CP_UTF8, 0, intermediate_actor->nodes.get_element(0)->name, -1, name_char, sizeof(name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 1338, false);
	}

	string_id actor_root_node_name = string_id_new(name_char);
	real_vector3d direction_vector;
	bool straight = intermediate_actor_get_movement_vector(intermediate_actor, frame_count, &direction_vector);
	real_vector3d *movement_vector = straight ? &direction_vector : NULL;

	if (root_node_name==_string_id_invalid || actor_root_node_name==root_node_name)
	{
		switch (frame_info_type)
		{
			case _animation_frame_info_none:
				dynamic_array_resize(frame_info_data, 0);
				break;

			case _animation_frame_info_xy_translation:
				match_assert(THIS_FILE, 1359, animation_type==_animation_base);

				direction_vector.k = 0.0f;
				if (dynamic_array_resize(frame_info_data, frame_count * sizeof(animation_frame_info_xy_translation)))
				{
					animation_frame_info_xy_translation *frame_info = (animation_frame_info_xy_translation *)dynamic_array_get_element(frame_info_data, 0, sizeof(byte));

					for (frame_index = (short)(frame_count - 1); frame_index>=0; frame_index--)
					{
						real_vector3d offset3d;
						real unused_yaw;

						intermediate_actor_extract_frame_movement(intermediate_actor, frame_index, false, false, movement_vector, &offset3d, &unused_yaw);
						frame_info[frame_index].offset.i = offset3d.i;
						frame_info[frame_index].offset.j = offset3d.j;
					}
				}
				else
				{
					wprintf(c_string_resource(3268).c_str());
					result = false;
				}
				break;

			case _animation_frame_info_xy_translation_yaw_rotation:
				match_assert(THIS_FILE, 1398, animation_type==_animation_base);

				direction_vector.k = 0.0f;
				if (dynamic_array_resize(frame_info_data, frame_count * sizeof(animation_frame_info_xy_translation_yaw_rotation)))
				{
					animation_frame_info_xy_translation_yaw_rotation *frame_info = (animation_frame_info_xy_translation_yaw_rotation *)dynamic_array_get_element(frame_info_data, 0, sizeof(byte));

					for (frame_index = (short)(frame_count - 1); frame_index>=0; frame_index--)
					{
						real_vector3d offset3d;

						intermediate_actor_extract_frame_movement(intermediate_actor, frame_index, false, true, movement_vector, &offset3d, &frame_info[frame_index].yaw);
						frame_info[frame_index].offset.i = offset3d.i;
						frame_info[frame_index].offset.j = offset3d.j;
					}
				}
				else
				{
					wprintf(c_string_resource(3269).c_str());
					result = false;
				}
				break;

			case _animation_frame_info_xyz_translation_yaw_rotation:
				match_assert(THIS_FILE, 1437, animation_type==_animation_base);

				if (dynamic_array_resize(frame_info_data, frame_count * sizeof(animation_frame_info_xyz_translation_yaw_rotation)))
				{
					animation_frame_info_xyz_translation_yaw_rotation *frame_info = (animation_frame_info_xyz_translation_yaw_rotation *)dynamic_array_get_element(frame_info_data, 0, sizeof(byte));

					for (frame_index = (short)(frame_count - 1); frame_index>=0; frame_index--)
					{
						intermediate_actor_extract_frame_movement(intermediate_actor, frame_index, true, true, movement_vector, &frame_info[frame_index].offset, &frame_info[frame_index].yaw);
					}
				}
				else
				{
					wprintf(c_string_resource(3270).c_str());
					result = false;
				}
				break;
		}
	}

	return result;
}

/* true if the actor moves along a straight line */
static bool intermediate_actor_get_movement_vector(intermediate_animation_actor *intermediate_actor, long frame_count, real_vector3d *movement_vector)
{
	bool straight = true;

	match_assert(THIS_FILE, 1273, intermediate_actor);
	match_assert(THIS_FILE, 1274, movement_vector);

	set_real_vector3d(movement_vector, 0.0f, 0.0f, 0.0f);

	real_orientation *frame_orientation = NULL;
	real_orientation *next_orientation = NULL;
	real_orientation *first_orientation = NULL;
	real_orientation *orientation_to_adjust = NULL;

	intermediate_actor_get_movement_orientations(intermediate_actor, (short)(frame_count - 1), &frame_orientation, &next_orientation, &first_orientation, &orientation_to_adjust);
	vector_from_points3d(&first_orientation->translation, &next_orientation->translation, movement_vector);

	for (long frame_index = 0; straight && frame_index<frame_count - 1; frame_index++)
	{
		intermediate_actor_get_movement_orientations(intermediate_actor, (short)frame_index, &frame_orientation, &next_orientation, &first_orientation, &orientation_to_adjust);

		real distance = point_to_line_distance3d(&next_orientation->translation, &first_orientation->translation, movement_vector);

		if (distance > 0.1f)
		{
			straight = false;
		}
	}

	normalize3d(movement_vector);

	return straight;
}

void intermediate_actor_get_animated_node_flags(long animation_type, unsigned long *translation_flags, unsigned long *rotation_flags, unsigned long *scale_flags, long bit_count, intermediate_animation_actor const *actor)
{
	long frame_count;
	long node_count;
	intermediate_animation_frame const *first_frame;

	match_assert(THIS_FILE, 1480, actor);

	frame_count = actor->frames.count - 1;
	node_count = actor->node_count;
	first_frame = actor->frames.elements;

	csmemset(translation_flags, 0, BIT_VECTOR_SIZE_IN_BYTES(bit_count));
	csmemset(rotation_flags, 0, BIT_VECTOR_SIZE_IN_BYTES(bit_count));
	csmemset(scale_flags, 0, BIT_VECTOR_SIZE_IN_BYTES(bit_count));

	for (short node_index = 0; node_index<node_count; node_index++)
	{
		intermediate_animation_frame_node const *first_node = &first_frame->nodes.elements[node_index];
		bool translation_constant = true;
		bool rotation_constant = true;
		bool scale_constant = true;

		for (short frame_index = 0; frame_index<frame_count; frame_index++)
		{
			/* the first frame of an overlay or replacement is its base */
			intermediate_animation_frame const *frame = &actor->frames.elements[animation_type!=_animation_base ? frame_index + 1 : frame_index];
			intermediate_animation_frame_node const *node = &frame->nodes.elements[node_index];

			rotation_constant &= realcmp(first_node->orientation.rotation.w, node->orientation.rotation.w)
				&& realcmp(first_node->orientation.rotation.v.i, node->orientation.rotation.v.i)
				&& realcmp(first_node->orientation.rotation.v.j, node->orientation.rotation.v.j)
				&& realcmp(first_node->orientation.rotation.v.k, node->orientation.rotation.v.k);
			translation_constant &= realcmp(first_node->orientation.translation.x, node->orientation.translation.x)
				&& realcmp(first_node->orientation.translation.y, node->orientation.translation.y)
				&& realcmp(first_node->orientation.translation.z, node->orientation.translation.z);
			scale_constant &= realcmp(first_node->orientation.scale, node->orientation.scale);
		}

		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1525, rotation_flags), node_index, !rotation_constant);
		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1526, translation_flags), node_index, !translation_constant);
		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1527, scale_flags), node_index, !scale_constant);
	}
}

bool intermediate_actor_build_uncompressed_data(unsigned long const *translation_flags, unsigned long const *rotation_flags, unsigned long const *scale_flags, array_template<byte> *uncompressed_data, long node_count, long frame_count, long animation_type, intermediate_animation_actor const *intermediate_actor)
{
	bool result = true;
	intermediate_animation_frame const *first_frame = intermediate_actor->frames.elements;
	long node_index;
	long frame_index;
	long total_rotated_nodes = bit_vector_count_bits(rotation_flags, node_count);
	long total_translated_nodes = bit_vector_count_bits(translation_flags, node_count);
	long total_scaled_nodes = bit_vector_count_bits(scale_flags, node_count);
	long animated_rotation_size = total_rotated_nodes * sizeof(real_quaternion) * frame_count;
	long animated_translation_size = total_translated_nodes * sizeof(real_point3d) * frame_count;
	long animated_scale_size = total_scaled_nodes * sizeof(real) * frame_count;
	long total_animated_data_size = sizeof(s_uncompressed_animation_header) + animated_rotation_size + animated_translation_size + animated_scale_size;
	s_uncompressed_animation_header *animation_header;
	real_quaternion *animated_rotation_data_start;
	real_point3d *animated_translation_data_start;
	real *animated_scale_data_start;
	real_quaternion *animated_rotation_data;
	real_point3d *animated_translation_data;
	real *animated_scale_data;

	uncompressed_data->resize(total_animated_data_size);
	animation_header = (s_uncompressed_animation_header *)uncompressed_data->elements;
	csmemset(animation_header, 0, sizeof(*animation_header));
	animation_header->header.compression_type = 2;
	animation_header->header.total_rotated_nodes = (byte)total_rotated_nodes;
	animation_header->header.total_translated_nodes = (byte)total_translated_nodes;
	animation_header->header.total_scaled_nodes = (byte)total_scaled_nodes;
	animation_header->header.translation_offset = sizeof(*animation_header) + animated_rotation_size;
	animation_header->header.scale_offset = animation_header->header.translation_offset + animated_translation_size;
	animation_header->rotation_stride = frame_count * sizeof(real_quaternion);
	animation_header->translation_stride = frame_count * sizeof(real_point3d);
	animation_header->scale_stride = frame_count * sizeof(real);

	animated_rotation_data_start = (real_quaternion *)(uncompressed_data->elements + sizeof(*animation_header));
	animated_translation_data_start = (real_point3d *)(uncompressed_data->elements + animation_header->header.translation_offset);
	animated_scale_data_start = (real *)(uncompressed_data->elements + animation_header->header.scale_offset);
	animated_rotation_data = animated_rotation_data_start;
	animated_translation_data = animated_translation_data_start;
	animated_scale_data = animated_scale_data_start;

	for (node_index = 0; node_index<node_count; node_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1651, rotation_flags), node_index))
		{
			for (frame_index = 0; frame_index<frame_count; frame_index++)
			{
				intermediate_animation_frame const *frame = &intermediate_actor->frames.elements[animation_type!=_animation_base ? frame_index + 1 : frame_index];
				intermediate_animation_frame_node const *first_node = &first_frame->nodes.elements[node_index];
				intermediate_animation_frame_node const *node = &frame->nodes.elements[node_index];

				copy_rotation(animation_type, &node->orientation.rotation, &first_node->orientation.rotation, animated_rotation_data);

				/* the shorter way from the frame before */
				if (frame_index>0)
				{
					real_quaternion const *previous_rotation = animated_rotation_data - 1;
					real_quaternion *rotation = animated_rotation_data;
					real dot = quaternions_dot(previous_rotation, rotation);

					if (dot<0.0f)
					{
						rotation->v.i = -rotation->v.i;
						rotation->v.j = -rotation->v.j;
						rotation->v.k = -rotation->v.k;
						rotation->w = -rotation->w;
					}
				}

				match_vassert(THIS_FILE, 1677, valid_real_quaternion(animated_rotation_data), csnzprintf(temporary, sizeof(temporary), sizeof(temporary),
					"%s: assert_valid_real_quaternion(%f, %f, %f / %f)", "animated_rotation_data", animated_rotation_data->v.i, animated_rotation_data->v.j, animated_rotation_data->v.k, animated_rotation_data->w));
				animated_rotation_data++;
				match_assert(THIS_FILE, 1679, (long)animated_rotation_data-(long)animated_rotation_data_start <= animated_rotation_size);
			}
		}
	}
	match_assert(THIS_FILE, 1683, (byte*)animated_rotation_data == (byte*)animated_translation_data);

	for (node_index = 0; node_index<node_count; node_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1688, translation_flags), node_index))
		{
			for (frame_index = 0; frame_index<frame_count; frame_index++)
			{
				intermediate_animation_frame const *frame = &intermediate_actor->frames.elements[animation_type!=_animation_base ? frame_index + 1 : frame_index];
				intermediate_animation_frame_node const *first_node = &first_frame->nodes.elements[node_index];
				intermediate_animation_frame_node const *node = &frame->nodes.elements[node_index];

				copy_translation(animation_type, &node->orientation.translation, &first_node->orientation.translation, animated_translation_data);
				match_assert_valid_real_point3d(THIS_FILE, 1697, animated_translation_data);
				animated_translation_data++;
			}
		}
	}
	match_assert(THIS_FILE, 1702, (byte*)animated_translation_data == (byte*)animated_scale_data);

	for (node_index = 0; node_index<node_count; node_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1707, scale_flags), node_index))
		{
			for (frame_index = 0; frame_index<frame_count; frame_index++)
			{
				intermediate_animation_frame const *frame = &intermediate_actor->frames.elements[animation_type!=_animation_base ? frame_index + 1 : frame_index];
				intermediate_animation_frame_node const *first_node = &first_frame->nodes.elements[node_index];
				intermediate_animation_frame_node const *node = &frame->nodes.elements[node_index];

				copy_scale(animation_type, node->orientation.scale, first_node->orientation.scale, animated_scale_data);
				match_assert_valid_real(THIS_FILE, 1716, *animated_scale_data);
				animated_scale_data++;
			}
		}
	}
	match_assert(THIS_FILE, 1721, (byte*)animated_scale_data - (byte*)animation_header == total_animated_data_size);

	return result;
}

static void copy_translation(long animation_type, real_point3d const *translation, real_point3d const *base_translation, real_point3d *destination)
{
	if (animation_type==_animation_overlay)
	{
		destination->x = translation->x - base_translation->x;
		destination->y = translation->y - base_translation->y;
		destination->z = translation->z - base_translation->z;
	}
	else
	{
		*destination = *translation;
	}
}

/* the rotation of an overlay is relative to its first frame */
static void copy_rotation(long animation_type, real_quaternion const *rotation, real_quaternion const *base_rotation, real_quaternion *destination)
{
	match_assert(THIS_FILE, 1559, destination);

	real_quaternion result;

	if (animation_type==_animation_overlay)
	{
		real_quaternion inv_ref = *base_rotation;

		quaternion_inverse(&inv_ref);
		quaternions_multiply(&inv_ref, rotation, &result);
	}
	else
	{
		result = *rotation;
	}

	*destination = result;
}

static void copy_scale(long animation_type, real scale, real base_scale, real *destination)
{
	if (animation_type==_animation_overlay)
	{
		*destination = scale / base_scale;
	}
	else
	{
		*destination = scale;
	}
}

/* the name is made up; nothing calls this */
unsigned long intermediate_actor_compute_checksum(intermediate_animation_actor const *actor)
{
	unsigned long checksum = 0;

	match_assert(THIS_FILE, 1731, actor);

	long frame_count = actor->frames.count - 1;

	for (long frame_index = 0; frame_index<frame_count; frame_index++)
	{
		intermediate_animation_frame const *frame = actor->frames.get_element(frame_index);
		long node_count = frame->nodes.count;

		for (long node_index = 0; node_index<frame->nodes.count; node_index++)
		{
			unsigned long const *orientation = (unsigned long const *)frame->nodes.get_element(node_index);

			checksum += orientation[0];
			checksum += orientation[1];
			checksum += orientation[2];
			checksum += orientation[3];
			checksum += orientation[4];
			checksum += orientation[5];
			checksum += orientation[6];
			checksum += orientation[7];
		}
	}

	return checksum;
}
