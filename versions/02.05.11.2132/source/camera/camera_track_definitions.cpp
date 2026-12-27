/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/camera_track_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

TAG_FLAGS(camera_track_flags, 0)
{
	"NONE"
};

TAG_BLOCK(camera_track_control_point_block, MAXIMUM_NUMBER_OF_CAMERA_TRACK_CONTROL_POINTS, sizeof(s_camera_track_control_point), NULL, NULL, NULL)
{
	{ _field_real_vector3d, "position" },
	{ _field_real_quaternion, "orientation" },
	FIELD_PAD(8 * sizeof(long)),
	FIELD_TERMINATOR
};

TAG_GROUP(camera_track, CAMERA_TRACK_TAG, CAMERA_TRACK_VERSION, sizeof(s_camera_track_definition), 0, NONE, NULL)
{
	{ _field_long_flags, "flags", &camera_track_flags },
	{ _field_block, "control points", &camera_track_control_point_block },
	FIELD_PAD(8 * sizeof(long)),
	FIELD_TERMINATOR
};

TAG_REFERENCE_DEFINITION(global_camera_track_reference, CAMERA_TRACK_TAG);
