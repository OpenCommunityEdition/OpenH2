#ifndef __DEVICE_DEFINITIONS_H__
#define __DEVICE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define DEVICE_DEFINITION_TAG 'devi'

/* _device_definition.flags */
enum
{
	_device_position_loops_bit = 0,
	_device_unused_bit,
	_device_allow_interpolation_bit,
	NUMBER_OF_DEVICE_DEFINITION_FLAGS
};

/* ---------- types */

struct _device_definition
{
	unsigned long flags;
	real power_transition_time;
	real power_acceleration_time;
	real powered_position_transition_time;
	real powered_position_acceleration_time;
	real depowered_position_transition_time;
	real depowered_position_acceleration_time;
	word lightmap_flags;
	word pad;
	tag_reference positive_start_effect;
	tag_reference negative_start_effect;
	tag_reference positive_stop_effect;
	tag_reference negative_stop_effect;
	tag_reference depowered_effect;
	tag_reference repowered_effect;
	real delay_time;
	tag_reference delay_effect;
	real automatic_activation_radius;
};

struct device_definition
{
	_object_definition object;
	_device_definition device;
};

/* ---------- macros */

#define device_definition_get(index) ((struct device_definition *)tag_get(DEVICE_DEFINITION_TAG, index))

#endif // __DEVICE_DEFINITIONS_H__
