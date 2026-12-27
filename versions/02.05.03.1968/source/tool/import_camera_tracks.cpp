/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/import_camera_tracks.h"
#include "camera/camera_track_definitions.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "tag_files/files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/animations/intermediate_animation.h"

/* ---------- constants */

#define ANIMATION_DIRECTORY_NAME "animations"
#define ANIMATION_FILE_EXTENSION ".jma"

enum
{
	k_minimum_camera_track_control_points = 4
};

/* ---------- code */

static void import_camera_track_from_intermediate_animation(char const *source_name, intermediate_animation *animation)
{
	char tag_name[k_maximum_filename_length];
	char *separator;
	long tag_index;

	// the camera track goes to the parent of the directory of the animations
	csstrnzcpy(tag_name, source_name, sizeof(tag_name));
	separator = strrchr(tag_name, '\\');
	if (separator && separator > tag_name)
	{
		*separator = '\0';
		separator = strrchr(tag_name, '\\');
		if (separator && !csstrnicmp(separator + 1, ANIMATION_DIRECTORY_NAME, sizeof(ANIMATION_DIRECTORY_NAME)))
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
			s_camera_track_definition *camera_track = (s_camera_track_definition *)tag_get(CAMERA_TRACK_TAG, tag_index);

			error(_error_silent, "### creating camera track '%s'\n", tag_name);
		}
	}

	if (tag_index != NONE)
	{
		s_camera_track_definition *camera_track = (s_camera_track_definition *)tag_get(CAMERA_TRACK_TAG, tag_index);

		if (animation->frame_count < k_minimum_camera_track_control_points)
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
				intermediate_animation_frame_node *node = &actor->frames[frame_index].nodes[0];
				s_camera_track_control_point *control_point = TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, frame_index, s_camera_track_control_point);

				control_point->orientation = node->orientation.rotation;
				control_point->position = *(real_vector3d *)&node->orientation.translation;
			}

			tag_save(tag_index);
		}
	}

	tag_unload(tag_index);
}

void import_camera_track(char **arguments)
{
	file_reference file;
	char *name;

	file_reference_create(&file, _file_reference_application_relative);
	file_reference_add_directory(&file, "data");
	file_reference_set_name(&file, arguments[0]);

	name = strrchr(arguments[0], '\\');
	if (name)
	{
		char file_name[k_maximum_filename_length];
		char *extension;

		strncpy(file_name, name + 1, sizeof(file_name) - 1);
		file_name[sizeof(file_name) - 1] = '\0';

		extension = strrchr(file_name, '.');
		if (extension && !strcmp(extension, ANIMATION_FILE_EXTENSION))
		{
			intermediate_animation *animation;

			*extension = '\0';
			animation = intermediate_animation_new_from_jma(&file);
			if (animation)
			{
				import_camera_track_from_intermediate_animation(arguments[0], animation);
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
