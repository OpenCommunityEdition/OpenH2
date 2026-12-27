#ifndef __CAMERA_TRACK_DEFINITIONS_H__
#define __CAMERA_TRACK_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	CAMERA_TRACK_VERSION = 2,
	MAXIMUM_NUMBER_OF_CAMERA_TRACK_CONTROL_POINTS = 16
};

/* ---------- forward declarations */

struct tag_group;
struct tag_reference_definition;

/* ---------- types */

struct s_camera_track_control_point
{
	real_vector3d position;
	real_quaternion orientation;
	long unused[8];
};

struct s_camera_track_definition
{
	unsigned long flags;
	tag_block control_points;                     /* s_camera_track_control_point */
	long unused[8];
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_group camera_track_group;
extern tag_reference_definition global_camera_track_reference;
#endif

#endif // __CAMERA_TRACK_DEFINITIONS_H__
