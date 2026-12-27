#ifndef __IMPORT_SOUNDS_H__
#define __IMPORT_SOUNDS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum sound_import_type
{
	_sound_import_single_file = 0,
	_sound_import_single_layer,
	_sound_import_single_mixed,
	_sound_import_multi_layer,
	_sound_import_looping,
	_sound_import_looping_scenery,
	_sound_import_music,
	NUMBER_OF_SOUND_IMPORT_COMMANDS
};

/* ---------- types */

struct s_file_reference;

struct s_sound_import_parameters
{
	short class_index;
	sound_import_type import_type;
};

/* ---------- prototypes */

void initialize_import_sound_globals(s_sound_import_parameters const *parameters);
void dispose_import_sound_globals(void);
void import_sounds(s_file_reference const *reference, s_sound_import_parameters const *parameters);
void reimport_sound_tag(unsigned long group_tag, char const *name);
long compress_audio_data(void *data, long sample_count, short encoding, short sample_rate, void *compressed_data, bool lead_in, bool lead_out);
bool file_is_sound(s_file_reference const *reference);

#endif // __IMPORT_SOUNDS_H__
