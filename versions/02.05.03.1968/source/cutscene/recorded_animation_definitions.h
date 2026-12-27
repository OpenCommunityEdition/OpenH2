#ifndef __RECORDED_ANIMATION_DEFINITIONS_H__
#define __RECORDED_ANIMATION_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_recorded_animation_version_1 = 1,
	_recorded_animation_version_2,
	_recorded_animation_version_3,
	_recorded_animation_version_4,
	RECORDED_ANIMATION_VERSION = _recorded_animation_version_4
};

enum
{
	MAXIMUM_RECORDED_ANIMATIONS_PER_MAP = 1024,
	MAXIMUM_RECORDED_ANIMATION_DATA_SIZE = 2 * 1024 * 1024,
	RECORDED_ANIMATION_UNIT_CONTROL_DATA_VERSION = 4
};

/* ---------- structures */

struct recorded_animation_definition
{
	char name[32];
	byte version;
	byte flags;
	byte unit_control_data_version;
	byte pad0;
	word ticks;
	word pad1;
	long pad2[1];
	tag_data animation_data;
};

struct direction_playback_controller
{
	short yaw;
	short pitch;
};

struct animation_playback_controller
{
	direction_playback_controller facing_control;
	direction_playback_controller aiming_control;
	direction_playback_controller looking_control;
};

/* ---------- forward declarations */

struct scenario;

/* ---------- globals */

extern tag_block_definition recorded_animation_block;

/* ---------- prototypes */

short scenario_get_animation_by_name(scenario *scenario, char const *animation_name);

#endif // __RECORDED_ANIMATION_DEFINITIONS_H__
