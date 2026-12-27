#ifndef __SOUND_MANAGER_H__
#define __SOUND_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/game_sound.h"
#include "sound/sound_manager_events.h"

/* ---------- constants */

enum
{
	MAXIMUM_SOUND_CALLBACK_DATA = 48
};

enum e_sound_playback_bit
{
	_sound_playback_first_person_bit = 0,
	_sound_playback_3d_bit,
	k_number_of_sound_playback_flags
};

enum e_sound_source_bit
{
	_sound_source_dont_obstruct_bit = 0,
	k_number_of_sound_source_flags
};

enum e_looping_sound_refresh_state
{
	_looping_sound_refresh_start = 0,
	_looping_sound_refresh_loop,
	_looping_sound_refresh_stop,
	NUMBER_OF_LOOPING_SOUND_REFRESH_STATES
};

enum sound_event_fade_reason
{
	_sound_fade_in_audible_again = 0,
	_sound_fade_in_loop_start,
	_sound_fade_in_loop_component,
	_sound_fade_in_alternate_loop,
	_sound_fade_out_stopped,
	_sound_fade_out_loop_forced_stop,
	_sound_fade_out_loop_by_definition,
	_sound_fade_out_inaudible,
	_sound_fade_out_dialogue_game_over_to_player,
	_sound_fade_out_cleanup_all,
	_sound_fade_crossfade_to_more_appropriate_pitch,
	k_number_of_fade_reasons
};

/* ---------- forward declarations */

struct s_sound_channel_properties;
struct sound_channel_summary;
struct sound_datum;
struct sound_environment;
struct sound_permutation;

/* ---------- types */

struct sound_source
{
	char spatialization_mode;
	char default_spatialization_mode;
	unsigned short flags;
	real scale;
	real gain;
	sound_location location;
	real obstruction;
	real occlusion;
};

typedef bool (*sound_track_proc)(long source_identifier, void const *track_data, sound_source *source);
typedef void (*sound_notify_proc)(long source_identifier, void const *track_data, long definition_index, long pitch_range_index, sound_permutation const *permutation, real playing_time);

/* ---------- prototypes */

void sound_initialize(void);
void sound_dispose(void);
void sound_initialize_for_new_map(void);
void sound_dispose_from_old_map(void);
void sound_initialize_for_new_structure_bsp(void);
void sound_dispose_from_old_structure_bsp(void);
bool sound_is_active(void);
void sound_pause(bool paused);
void sound_update(void);
void sound_render(void);
void sound_idle(void);
long sound_render_time(void);
bool sound_permutation_available_to_start(sound_permutation *permutation);
bool sound_permutation_make_ready(sound_permutation *permutation);
void sound_permutation_add_reference(sound_permutation *permutation);
void sound_permutation_release(sound_permutation *permutation);
long sound_new_impulse(long definition_index, unsigned long playback_flags, sound_source *source, long source_identifier, sound_track_proc track_proc, sound_notify_proc notify_proc, void const *track_data, short track_data_size);
void sound_stop_impulse(long sound_index);
bool sound_try_and_get(long sound_index);
void sound_stop_impulse_by_source_and_definition(long source_identifier, long definition_index);
void sound_stop_all(void);
void sound_enable(bool enabled);
void sound_manager_set_sound_environment(sound_environment const *environment);
void sound_datum_lock(sound_datum *sound);
void sound_datum_unlock(sound_datum *sound);
bool sound_definition_is_playable(long definition_index);
bool sound_definition_is_valid(long definition_index);
void sound_start_fade(short mode, sound_event_fade_reason reason, real seconds, long fade_in_sound_index, long fade_out_sound_index);
real sound_manager_master_gain(short class_index);
void sound_stop(long sound_index, sound_event_stop_reason reason);
long source_audible(sound_source *source, real maximum_distance);
void sound_channel_summary_build(sound_channel_summary *summary, long sound_index);
void sound_set_playing_permutation(long sound_index, long definition_index, short pitch_range_index, short permutation_index);
short sound_find_like_channel(long sound_index, short *channel_indices, short channel_count);
void channel_queue_sound(short channel_index, sound_permutation *permutation);
void channel_properties_initialize_from_sound_definition(short channel_index, long definition_index, s_sound_channel_properties *channel_properties);
void channel_initialize(short channel_index, s_sound_channel_properties const *channel_properties);
void channel_update_properties(short channel_index, s_sound_channel_properties const *channel_properties, bool gain_only);
short channel_get_state(short channel_index);
real limit_pitch(real desired_pitch, real old_pitch, real maximum_bend);
void sound_debug_render(void);

/* ---------- globals */

extern real sound_gain_under_dialog;
extern real sound_global_room_gain;
extern real sound_fade_exponent;
extern bool loud_dialog_hack;
extern bool use_player_spatialization;
extern bool debug_sound;
extern bool debug_looping_sound;
extern bool debug_sound_channels;
extern bool debug_sound_reverb;
extern bool debug_speaker_output_peak;
extern bool debug_speaker_output_rms;

#endif // __SOUND_MANAGER_H__
