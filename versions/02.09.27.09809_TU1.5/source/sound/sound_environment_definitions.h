#ifndef __SOUND_ENVIRONMENT_DEFINITIONS_H__
#define __SOUND_ENVIRONMENT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/game_sound_definitions.h"

/* ---------- macros */

#define SOUND_ENVIRONMENT_DEFINITION_TAG 'snde'

#define sound_environment_get(index) ((sound_environment *)tag_get(SOUND_ENVIRONMENT_DEFINITION_TAG, index))

/* ---------- types */

struct sound_environment
{
	long pad1;
	short priority;
	unsigned short pad2;
	real_decibel room_intensity_db;
	real_decibel room_intensity_hf_db;
	real room_rolloff_factor;
	real decay_time;
	real decay_hf_ratio;
	real_decibel reflections_intensity_db;
	real reflections_delay;
	real_decibel reverb_intensity_db;
	real reverb_delay;
	real diffusion;
	real density;
	real hf_reference;
	long unused[4];
};

/* ---------- prototypes */

void fix_sound_environment(sound_environment *environment);

/* ---------- globals */

extern sound_environment const default_sound_environment;

#endif // __SOUND_ENVIRONMENT_DEFINITIONS_H__
