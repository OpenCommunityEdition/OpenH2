#ifndef __MILES_SOUND_SYSTEM_H__
#define __MILES_SOUND_SYSTEM_H__
#pragma once

/* ---------- headers */

#include "cseries/system_headers.h"
#include "math/real_math.h"

/* What the game uses of the Miles Sound System (mss32.dll), whose header is not part of this project: the names of the functions are those of the
import table, the types are written after the code that uses them. */

/* ---------- constants */

enum
{
	/* AIL_init_sample */
	_miles_sample_mono_16 = 1,
	_miles_sample_stereo_16 = 3,

	/* AIL_sample_status */
	_miles_sample_status_playing = 4,

	/* AIL_set_sample_processor */
	_miles_sample_stage_parametric_eq = 1,
	_miles_sample_stage_band_pass,
	_miles_sample_stage_gain_block,
	_miles_sample_stage_low_pass
};

/* ---------- types */

typedef struct s_miles_digital_driver *HDIGDRIVER;
typedef struct s_miles_sample *HSAMPLE;
typedef unsigned long HPROVIDER;

struct AILSOUNDINFO
{
	long format;
	void const *data_ptr;
	unsigned long data_len;
	unsigned long rate;
	long bits;
	long channels;
	unsigned long samples;
	unsigned long block_size;
	void const *initial_ptr;
};

typedef void (WINAPI *AILTRACECB)(char *text, long nest_depth);

/* ---------- prototypes */

#define MILES_IMPORT(type) extern "C" __declspec(dllimport) type WINAPI

MILES_IMPORT(char *) AIL_set_redist_directory(char const *directory);
MILES_IMPORT(long) AIL_startup(void);
MILES_IMPORT(void) AIL_shutdown(void);
MILES_IMPORT(void) AIL_register_trace_callback(AILTRACECB callback, long level);
MILES_IMPORT(long) AIL_get_timer_highest_delay(void);
MILES_IMPORT(HDIGDRIVER) AIL_open_digital_driver(unsigned long frequency, long bits, long channels, unsigned long flags);
MILES_IMPORT(void) AIL_speaker_configuration(HDIGDRIVER driver, long *physical_channels, long *logical_channels, real *falloff_power, long *channel_specification);
MILES_IMPORT(void) AIL_set_speaker_configuration(HDIGDRIVER driver, real_vector3d const *speaker_positions, long speaker_count, real falloff_power);
MILES_IMPORT(void) AIL_set_speaker_reverb_levels(HDIGDRIVER driver, real *wet_array, real *dry_array, long level_count);
MILES_IMPORT(void) AIL_set_room_type(HDIGDRIVER driver, long room_type);
MILES_IMPORT(void) AIL_set_digital_master_reverb(HDIGDRIVER driver, real reverb_time, real reverb_predelay, real reverb_damping);
MILES_IMPORT(void) AIL_set_digital_master_reverb_levels(HDIGDRIVER driver, real dry_level, real wet_level);
MILES_IMPORT(void) AIL_set_listener_3D_position(HDIGDRIVER driver, real x, real y, real z);
MILES_IMPORT(void) AIL_set_listener_3D_orientation(HDIGDRIVER driver, real forward_x, real forward_y, real forward_z, real up_x, real up_y, real up_z);
MILES_IMPORT(void) AIL_set_3D_rolloff_factor(HDIGDRIVER driver, real factor);
MILES_IMPORT(void) AIL_calculate_3D_channel_levels(HDIGDRIVER driver, real *channel_levels, real_vector3d const *source_position, real_vector3d const *source_face, real_vector3d const *source_up,
	real source_inner_angle, real source_outer_angle, real source_outer_volume, real source_maximum_distance, real source_minimum_distance,
	real_vector3d const *listener_position, real_vector3d const *listener_face, real_vector3d const *listener_up, real rolloff_factor);
MILES_IMPORT(long) AIL_find_filter(char const *name, HPROVIDER *filter);
MILES_IMPORT(HSAMPLE) AIL_allocate_sample_handle(HDIGDRIVER driver);
MILES_IMPORT(void) AIL_release_sample_handle(HSAMPLE sample);
MILES_IMPORT(void) AIL_init_sample(HSAMPLE sample, long format, unsigned long flags);
MILES_IMPORT(long) AIL_set_sample_info(HSAMPLE sample, AILSOUNDINFO const *info);
MILES_IMPORT(void) AIL_start_sample(HSAMPLE sample);
MILES_IMPORT(void) AIL_end_sample(HSAMPLE sample);
MILES_IMPORT(unsigned long) AIL_sample_status(HSAMPLE sample);
MILES_IMPORT(long) AIL_minimum_sample_buffer_size(HDIGDRIVER driver, long playback_rate, long format);
MILES_IMPORT(long) AIL_sample_buffer_ready(HSAMPLE sample);
MILES_IMPORT(void) AIL_load_sample_buffer(HSAMPLE sample, long buffer_index, void const *address, unsigned long size);
MILES_IMPORT(void) AIL_set_sample_playback_rate(HSAMPLE sample, long playback_rate);
MILES_IMPORT(void) AIL_set_sample_volume_levels(HSAMPLE sample, real left_level, real right_level);
MILES_IMPORT(void) AIL_set_sample_reverb_levels(HSAMPLE sample, real dry_level, real wet_level);
MILES_IMPORT(real *) AIL_sample_channel_levels(HSAMPLE sample, long *level_count);
MILES_IMPORT(void) AIL_set_sample_channel_levels(HSAMPLE sample, real const *levels, long level_count);
MILES_IMPORT(void) AIL_set_sample_3D_position(HSAMPLE sample, real x, real y, real z);
MILES_IMPORT(void) AIL_set_sample_obstruction(HSAMPLE sample, real obstruction);
MILES_IMPORT(void) AIL_set_sample_occlusion(HSAMPLE sample, real occlusion);
MILES_IMPORT(HPROVIDER) AIL_set_sample_processor(HSAMPLE sample, long pipeline_stage, HPROVIDER provider);
MILES_IMPORT(long) AIL_sample_stage_property(HSAMPLE sample, long pipeline_stage, char const *name, void *before_value, void const *new_value, void *after_value);

#ifndef TAG_BUILD
/* only main/licensing.cpp of the game uses these */
MILES_IMPORT(long) AIL_get_preference(unsigned long number);
MILES_IMPORT(long) AIL_set_preference(unsigned long number, long value);
MILES_IMPORT(void) AIL_serve(void);
#endif

#endif // __MILES_SOUND_SYSTEM_H__
