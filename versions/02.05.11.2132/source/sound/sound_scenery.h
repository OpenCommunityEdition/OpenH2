#ifndef __SOUND_SCENERY_H__
#define __SOUND_SCENERY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_definitions.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "sound/game_sound_definitions.h"

/* ---------- constants */

#define SOUND_SCENERY_DEFINITION_TAG 'ssce'

enum
{
	SOUND_SCENERY_DEFINITION_VERSION = 1
};

/* ---------- types */

struct _sound_scenery_definition
{
	real runtime_minimum_distance;
	real runtime_maximum_distance;
	real runtime_inner_cone_angle;
	real runtime_outer_cone_angle;
	long unused[28];
};

struct sound_scenery_definition
{
	_object_definition object;
	_sound_scenery_definition sound_scenery;
};

struct s_scenario_sound_scenery
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
};

struct _sound_scenery_datum
{
	long unused;
};

struct sound_scenery_datum
{
	long definition_index;
	_object_datum object;
	_sound_scenery_datum sound_scenery;
};

/* ---------- macros */

#define sound_scenery_get(index) ((sound_scenery_datum *)object_get_and_verify_type(index, FLAG(_object_type_sound_scenery)))
#define sound_scenery_definition_get(index) ((struct sound_scenery_definition *)tag_get(SOUND_SCENERY_DEFINITION_TAG, index))

/* ---------- prototypes */

bool sound_scenery_new(long object_index);
void sound_scenery_delete(long sound_scenery_index);

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_group sound_scenery_group;
#endif

#endif // __SOUND_SCENERY_H__
