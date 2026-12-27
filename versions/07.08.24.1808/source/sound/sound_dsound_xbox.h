#ifndef __SOUND_DSOUND_XBOX_H__
#define __SOUND_DSOUND_XBOX_H__
#pragma once

/* ---------- headers */

#ifdef _XBOX
#include <xtl.h>
#endif
#include "cseries/cseries.h"

/* ---------- constants */

/* the flags of dsound_xbox_allocate_effect_voice */
enum
{
	_effect_voice_3d_bit = 0,
	_effect_voice_accumulate_bit
};

/* ---------- macros */

#ifndef DEBUG
#define platform_sound_debug_sound_cache(debugger) ((void)0)
#endif

/* ---------- forward declarations */

enum _DSP_IMAGE_halofx_FX_INDICES;
enum e_dsound_mixbin;
enum e_map_memory_configuration;
enum e_sound_sample_rate;
struct IDirectSound;
class c_sound_cache_debugger;
struct platform_sound_listener_properties;
struct s_platform_sound_global_effect_submit_parameters;
struct s_platform_sound_low_frequency_output_definition;
struct s_platform_sound_playback_submit_parameters;
struct s_platform_sound_source_properties;
struct s_platform_sound_status;
struct s_platform_sound_voice_update_definition;
struct s_sound_global_environment_parameters;
struct s_sound_global_mix_configuration;
struct s_sound_permutation_chunk;
struct s_sound_preferences;
struct s_sound_surround_mix_definition;
struct sound_environment;

/* ---------- prototypes */

/* the names of these two are guesses */
void platform_sound_source_initialize_3d(long source_index);
void platform_sound_source_update_3d(long source_index, long sound_index, s_platform_sound_voice_update_definition const *update);
void platform_sound_set_debug_sound_environment_parameter(long parameter_index, real new_value);
void platform_sound_set_sound_environment_source_parameter(long parameter_index, real parameter_value);
void platform_sound_enable_direct_supermix(bool enable);
void platform_sound_enable_reverb_supermix(bool enable);
unsigned long dsound_frequency_to_filter_coefficient(real frequency);
unsigned long dsound_resonance_to_filter_coefficient(real resonance_db);
unsigned long dsound_gain_to_filter_coefficient(real gain_db);
void interrupt_time_error(long *result, char const *string);
bool platform_sound_initialize(s_sound_preferences const *preferences);
void platform_sound_reset(void);
void platform_sound_dispose(void);
void platform_sound_codec_initialize(e_map_memory_configuration configuration);
void platform_sound_codec_dispose(void);
bool platform_sound_codec_available(void);
void platform_sound_codec_set_memory_size(bool use_large_size);
void platform_sound_begin_scene(void);
void update_reverb(_DSP_IMAGE_halofx_FX_INDICES dsp_effect_index, sound_environment const *environment);
void reset_reverb(_DSP_IMAGE_halofx_FX_INDICES dsp_effect_index);
real azimuth_intersection(real start_a, real end_a, real start_b, real end_b);
void platform_sound_end_scene(void);
void platform_sound_flush(void);
void platform_sound_get_status(s_platform_sound_status *out_platform_status);
void platform_sound_synch_playback(long hardware_synch_id);
void platform_sound_set_global_doppler_factor(real doppler_factor);
void platform_sound_set_global_mixbin_headroom(long mixbin, long headroom_bits);
void platform_sound_pause(void);
void platform_sound_unpause(void);
void platform_sound_source_pause(long source_index);
void platform_sound_source_prepare_for_unpause(long source_index, long start_offset);
void platform_sound_source_queue_sound(long source_index, s_sound_permutation_chunk const *sound);
bool platform_sound_source_verify_sounds(long source_index, s_sound_permutation_chunk const *sound, s_sound_permutation_chunk const *queued_sound);
void platform_sound_source_signal_complete(long source_index);
void platform_sound_source_stop(long source_index);
short platform_sound_source_get_state(long source_index);
bool platform_sound_source_is_playing(long source_index);
real platform_sound_source_get_bend(long source_index, e_sound_sample_rate reference_sample_rate);
void platform_sound_set_global_mixes(s_sound_surround_mix_definition const *first_person_mix, s_sound_surround_mix_definition const *stereo_mix, s_sound_global_mix_configuration const *global_mix);
void platform_sound_set_global_playback_parameters(s_platform_sound_global_effect_submit_parameters const *playback);
void platform_sound_set_low_frequency_effect_input(s_platform_sound_low_frequency_output_definition const *low_frequency_output);
void platform_sound_source_initialize_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback);
void platform_sound_source_update_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, bool gain_only);
void platform_sound_listener_set_properties(platform_sound_listener_properties const *properties);
short dsound_xbox_allocate_effect_voice(e_dsound_mixbin mixbin, unsigned long flags);
bool platform_sound_voice_is_idle_async(long voice_index);
void platform_sound_voice_update_properties(long voice_index, s_platform_sound_voice_update_definition const *update_properties);
void platform_sound_voice_initialize_properties(long voice_index);
void platform_sound_set_global_environment_parameters(s_sound_global_environment_parameters const *global_environment);
void dsound_error_internal(long error_code, char *format);
void platform_sound_debug_render(void);
void sound_set_trace_callback_level(long level);
void sound_dump_miles_debug(void);

/* the names of these are guesses */
void platform_sound_set_volume(byte volume);
byte platform_sound_get_volume(void);
void platform_sound_set_speaker_configuration(byte speaker_configuration);
byte platform_sound_get_speaker_configuration(void);
bool platform_sound_speaker_configuration_changed(void);
bool platform_sound_initialize_sources(s_sound_preferences const *preferences);
void platform_sound_dispose_sources(void);
void platform_sound_dispose_drivers(void);
IDirectSound *dsound_get(void);
bool platform_sound_surround_sound_enabled(void);

#ifdef DEBUG
void platform_sound_debug_sound_cache(c_sound_cache_debugger *debugger);
#endif

/* ---------- globals */

extern bool g_platform_sound_debug_sound_environment;
#ifndef _XBOX
extern bool enable_pc_sound;
#endif

#endif // __SOUND_DSOUND_XBOX_H__
