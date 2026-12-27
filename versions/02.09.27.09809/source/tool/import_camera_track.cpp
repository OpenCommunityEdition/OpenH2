/* ---------- headers */

#include "cseries/cseries.h"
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
	char const *file_name;

	file_reference_create(&reference, 0);
	file_reference_add_directory(&reference, "data");
	file_reference_set_name(&reference, arguments[0]);

	file_name = strrchr(arguments[0], '\\');

	if (file_name)
	{
		char *extension;

		csstrnzcpy(name, file_name + 1, sizeof(name));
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
			error(_error_silent, "error: not a .jma file.");
		}
	}
	else
	{
		error(_error_silent, "error: specify the name of a .jma file.");
	}
}

static void build_camera_track(char const *source_name, intermediate_animation *animation)
{
	char tag_name[256];
	char *separator;
	long tag_index;

	csstrnzcpy(tag_name, source_name, sizeof(tag_name));
	separator = strrchr(tag_name, '\\');

	if (separator && separator > tag_name)
	{
		*separator = '\0';
		separator = strrchr(tag_name, '\\');

		if (separator && csstrnicmp(separator + 1, "animations", sizeof("animations")) == 0)
		{
			*separator = '\0';
		}
	}
	else
	{
		tag_name[0] = '\0';
	}

	csstrnzcat(tag_name, "\\", sizeof(tag_name));
	csstrnzcat(tag_name, animation->name, sizeof(tag_name));

	tag_index = tag_load(CAMERA_TRACK_TAG, tag_name, FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

	if (tag_index != NONE)
	{
		s_camera_track_definition *camera_track = (s_camera_track_definition *)tag_get(CAMERA_TRACK_TAG, tag_index);

		error(_error_silent, "### updating camera track '%s'\n", animation->name);
		tag_block_resize(&camera_track->control_points, 0);
	}
	else
	{
		tag_index = tag_new(CAMERA_TRACK_TAG, tag_name);

		if (tag_index != NONE)
		{
			tag_get(CAMERA_TRACK_TAG, tag_index);
			error(_error_silent, "### creating camera track '%s'\n", tag_name);
		}
	}

	if (tag_index != NONE)
	{
		s_camera_track_definition *camera_track = (s_camera_track_definition *)tag_get(CAMERA_TRACK_TAG, tag_index);

		if (animation->frame_count < MINIMUM_CAMERA_TRACK_FRAMES)
		{
			error(_error_silent, "### ERROR: camera animation must have at least 4 frames\n");
		}
		else if (!tag_block_resize(&camera_track->control_points, animation->frame_count))
		{
			error(_error_silent, "error: camera animation has too many frames\n");
		}
		else if (animation->actors.count != 1)
		{
			error(_error_silent, "error: camera animation should have exactly one actor\n");
		}
		else
		{
			intermediate_animation_actor *actor = &animation->actors[0];
			short frame_index;

			for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
			{
				real_orientation *orientation = &actor->frames[frame_index].nodes[0].orientation;
				s_camera_track_control_point *control_point = TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, frame_index, s_camera_track_control_point);

				control_point->orientation = orientation->rotation;
				control_point->position = *(real_vector3d *)&orientation->translation;
			}

			tag_save(tag_index);
		}
	}

	tag_unload(tag_index);
}
