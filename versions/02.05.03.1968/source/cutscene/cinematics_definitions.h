#ifndef __CINEMATICS_DEFINITIONS_H__
#define __CINEMATICS_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- constants */

/* scenario_cutscene_camera_point.flags */
enum
{
	_scenario_cutscene_camera_edit_as_relative_bit = 0,
	NUMBER_OF_SCENARIO_CUTSCENE_CAMERA_FLAGS
};

/* ---------- globals */

#ifdef TAG_BUILD
extern flags_definition scenario_cutscene_camera_flags;
extern enum_definition scenario_cutscene_camera_types;
#endif

#endif // __CINEMATICS_DEFINITIONS_H__
