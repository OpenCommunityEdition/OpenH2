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

/* ---------- forward declarations */

struct object_placement_data;

/* ---------- types */

struct _sound_scenery_definition
{
	real runtime_minimum_distance;
	real runtime_maximum_distance;
	real runtime_inner_cone_angle;
	real runtime_outer_cone_angle;
};

struct sound_scenery_definition
{
	_object_definition object;
	_sound_scenery_definition sound_scenery;
};

struct s_scenario_sound_scenery_datum
{
	e_sound_volume_type volume_type;
	real height;
	real override_minimum_distance;
	real override_maximum_distance;
	real override_inner_cone_angle;
	real override_outer_cone_angle;
	real_decibel override_outer_cone_gain_db;
};

struct s_scenario_sound_scenery
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_sound_scenery_datum sound_scenery;
};

struct _sound_scenery_datum
{
	e_sound_volume_type volume_type;
	real height;
	real override_minimum_distance;
	real override_maximum_distance;
	real override_inner_cone_angle;
	real override_outer_cone_angle;
	real_decibel override_outer_cone_gain_db;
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

bool sound_scenery_new(long object_index, object_placement_data *data, bool *out_of_memory);
void sound_scenery_place(long object_index, s_scenario_sound_scenery *scenario_sound_scenery);
void sound_scenery_render_debug(long sound_scenery_index);

#endif // __SOUND_SCENERY_H__
