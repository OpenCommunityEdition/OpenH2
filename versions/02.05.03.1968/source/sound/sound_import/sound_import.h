#ifndef __SOUND_IMPORT_H__
#define __SOUND_IMPORT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct file_reference;

/* ---------- types */

struct sound_file_info
{
	long samples_per_second;
	short channel_count;
	unsigned short unused;
	short significant_bits_per_sample;
};

/* ---------- prototypes */

/* sound_import.cpp */
unsigned char sound_file_info_get(sound_file_info *info, file_reference *file);
unsigned char sound_raw_sample_data_get(file_reference *file, sound_file_info const *info, long *size, void *buffer);

/* sound_aiff.cpp */
unsigned char sound_file_is_aiff(file_reference *file);
unsigned char sound_file_aiff_info_get(file_reference *file, sound_file_info *info);
unsigned char sound_file_aiff_raw_data_get(file_reference *file, long *size, void *buffer);
void sound_file_aiff_format(sound_file_info const *info, long *size, void *buffer);

/* sound_wave.cpp */
unsigned char sound_file_is_wave(file_reference *file);
unsigned char sound_file_wave_info_get(file_reference *file, sound_file_info *info);
unsigned char sound_file_wave_raw_data_get(file_reference *file, long *size, void *buffer);
void sound_file_wave_format(sound_file_info const *info, long *size, void *buffer);

#endif // __SOUND_IMPORT_H__
