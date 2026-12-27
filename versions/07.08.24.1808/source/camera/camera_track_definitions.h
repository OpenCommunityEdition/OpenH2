#ifndef __CAMERA_TRACK_DEFINITIONS_H__
#define __CAMERA_TRACK_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	CAMERA_TRACK_VERSION = 2,
	k_maximum_number_of_camera_track_control_points = 16
};

/* ---------- forward declarations */

struct tag_group;
struct tag_reference_definition;

/* ---------- types */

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

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_group camera_track_group;
extern tag_reference_definition global_camera_track_reference;
#endif

#endif // __CAMERA_TRACK_DEFINITIONS_H__
