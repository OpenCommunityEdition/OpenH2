/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/animations/intermediate_animation.h"

#include <string.h>

/* ---------- constants */

enum
{
	MINIMUM_CAMERA_TRACK_FRAMES = 4
};

/* ---------- structures */

struct s_camera_track_control_point
{
	real_vector3d position;
	real_quaternion orientation;
};

struct s_camera_track_definition
{
	unsigned long flags;
	tag_block control_points;                     /* s_camera_track_control_point */
};

/* ---------- prototypes */

static void build_camera_track(char const *source_name, intermediate_animation *animation);

/* ---------- code */

void import_camera_track(char **arguments)
{
	s_file_reference reference;
	char name[256];
	file_reference_create(&reference, 0);
	file_reference_add_directory(&reference, "data");
	file_reference_set_name(&reference, arguments[0]);

	if (true)
	{
		char *extension;
		char *file_name = strrchr(arguments[0], '\\');

		if (file_name++)
		{
			csstrnzcpy(name, file_name, sizeof(name));
			extension = strrchr(name, '.');

			if (extension && strcmp(extension, ".jma") == 0)
			{
				intermediate_animation *animation;

				*extension = '\0';
				animation = intermediate_animation_new_from_jma(&reference);

				if (animation)
				{
					build_camera_track(arguments[0], animation);
					intermediate_animation_delete(animation);
				}
			}
			else
			{
				error(_error_silent, c_string_resource(3039).c_str());
			}
		}
		else
		{
			error(_error_silent, c_string_resource(3040).c_str());
		}
	}
	else
	{
		error(_error_silent, c_string_resource(3041).c_str());
	}
}

static void build_camera_track(char const *source_name, intermediate_animation *animation)
{
	char camera_path[256];
	char *separator;
	char *parent_separator;
	long tag_index;

	csstrnzcpy(camera_path, source_name, sizeof(camera_path));
	separator = strrchr(camera_path, '\\');

	if (separator && separator > camera_path)
	{
		*separator = '\0';
		parent_separator = strrchr(camera_path, '\\');

		if (parent_separator && csstrnicmp(parent_separator + 1, "animations", sizeof("animations")) == 0)
		{
			*parent_separator = '\0';
		}
	}
	else
	{
		camera_path[0] = '\0';
	}

	csstrnzcat(camera_path, "\\", sizeof(camera_path));
	csstrnzcat(camera_path, animation->name, sizeof(camera_path));

	tag_index = tag_load(CAMERA_TRACK_TAG, camera_path, FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

	if (tag_index != NONE)
	{
		s_camera_track_definition *camera_track = (s_camera_track_definition *)tag_get(CAMERA_TRACK_TAG, tag_index);

		error(_error_silent, c_string_resource(3042).c_str(), c_string_converter(animation->name).get_wide());
		tag_block_resize(&camera_track->control_points, 0);
	}
	else
	{
		tag_index = tag_new(CAMERA_TRACK_TAG, camera_path);

		if (tag_index != NONE)
		{
			s_camera_track_definition *camera_track = (s_camera_track_definition *)tag_get(CAMERA_TRACK_TAG, tag_index);

			error(_error_silent, c_string_resource(3043).c_str(), c_string_converter(camera_path).get_wide());
		}
	}

	if (tag_index != NONE)
	{
		s_camera_track_definition *camera_track = (s_camera_track_definition *)tag_get(CAMERA_TRACK_TAG, tag_index);
		bool success = true;

		if (animation->frame_count < MINIMUM_CAMERA_TRACK_FRAMES)
		{
			error(_error_silent, c_string_resource(3044).c_str());
			success = false;
		}
		else if (!tag_block_resize(&camera_track->control_points, animation->frame_count))
		{
			error(_error_silent, c_string_resource(3045).c_str());
			success = false;
		}
		else if (animation->actors.count != 1)
		{
			error(_error_silent, c_string_resource(3046).c_str());
			success = false;
		}
		else
		{
			intermediate_animation_actor *actor = animation->actors.elements;
			short frame_index;

			for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
			{
				intermediate_animation_frame *frame = &actor->frames.elements[frame_index];
				intermediate_animation_frame_node *node = frame->nodes.elements;
				s_camera_track_control_point *control_point = TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, frame_index, s_camera_track_control_point);

				control_point->orientation = node->orientation.rotation;
				control_point->position = *(real_vector3d *)&node->orientation.translation;
			}

			tag_save(tag_index);
		}
	}

	tag_unload(tag_index);
}
