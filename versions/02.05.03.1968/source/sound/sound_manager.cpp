/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/sound_cache.h"
#include "camera/director.h"
#include "camera/first_person_camera.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/old_render_debug.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "sound/game_sound.h"
#include "sound/looping_sound_manager.h"
#include "sound/platform_sound.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_events.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_preferences.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include <float.h>
#include <math.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\sound\\sound_manager.cpp"

enum sound_promotion_result
{
	_sound_promotion_dont = 0,
	_sound_promotion_do,
	_sound_promotion_dont_play,
	NUMBER_OF_SOUND_PROMOTION_RESULTS
};

enum
{
	_global_sound_water_in = 0,
	_global_sound_water_out,
	NUMBER_OF_GLOBAL_SOUNDS
};

static real const sound_inaudible_fade_out_time = 2.0f;
static real const sound_inaudible_fade_back_in_time = 0.5f;
static real const sound_player_fade_out_time = 0.3f;
static real const oo_speed_of_sound = 1000.0f / (340.0f / 3.048f);
static long const speed_of_sound_threshold = 250;

/* ---------- prototypes */

static long sound_new_impulse_internal(long definition_index, unsigned long playback_flags, long listener_index, sound_source *source, long source_identifier, sound_track_proc track_proc, sound_notify_proc notify_proc, void const *track_data, short track_data_size);
static void sound_update_time(void);
static bool sound_definition_can_start_new_impulse_sound(long definition_index, sound_source *source, long *out_listener_index);
static sound_promotion_result sound_definition_promote(long definition_index);
static void sound_delete(long sound_index);
static long sound_travel_milliseconds(real distance);
static void refresh_listener(bool update_global_listener);
static real source_distance_squared(long listener_index, sound_source const *source);
static real source_distance(long listener_index, sound_source const *source);
static void refresh_sounds(void);
static bool refresh_sound(long sound_index);
static void prioritize_sounds(void);
static short sound_find_channel(long sound_index, sound_event_stop_reason *out_stop_reason);
static short sound_find_best_channel(long sound_index, sound_event_stop_reason *out_stop_reason);
static bool sound_preempts_sound(long challenger_sound_index, long champion_sound_index, real challenger_distance_squared);
static bool sound_is_looping(long sound_index);
static void refresh_channels(void);
static void update_channels(void);
static void update_channel_for_impulse_sound(short channel_index, real fade);
static bool channel_touch(short channel_index);
static void channel_update_spatialization(short channel_index, real *in_out_fade);
static void channel_refresh_state(short channel_index);
static void channel_stop(short channel_index);
static void channel_verify(sound_channel_datum const *channel);
static real sound_calculate_fade_value(short fade_mode, real time, real time_till_end);
static real sound_calculate_fade(long sound_index);
static void render_debug_sound(long sound_index);

/* ---------- globals */

real sound_gain_under_dialog = 0.7f;
real sound_global_room_gain = 1.0f;
real sound_fade_exponent = 2.0f;

bool loud_dialog_hack;
s_data_array *g_sound_data;
bool use_player_spatialization;
s_sound_manager_globals *g_sound_manager_globals;
sound_channel_datum *g_sound_channels;
bool debug_sound;
bool debug_looping_sound;
bool debug_sound_channels;
bool debug_sound_reverb;
bool debug_speaker_output_peak;
bool debug_speaker_output_rms;

/* ---------- inline code */

inline sound_channel_datum *channel_get(short index)
{
	match_assert(THIS_FILE, 128, index>=0 && index<g_sound_manager_globals->channel_count);
	channel_verify(&g_sound_channels[index]);

	return &g_sound_channels[index];
}

inline sound_listener *listener_get(long user_index)
{
	match_assert(THIS_FILE, 137, user_index>=0 && user_index<k_number_of_users);

	return &g_sound_manager_globals->listeners[user_index];
}

inline bool sound_valid_for_channel(sound_definition const *definition, short channel_type)
{
	bool valid = true;

	if (definition->encoding != channel_type)
	{
		valid = false;
	}

	return valid;
}

/* ---------- public code */

void sound_initialize(void)
{
	sound_preferences *preferences;

	if (!g_sound_manager_globals)
	{
		g_sound_manager_globals = (s_sound_manager_globals *)runtime_state_malloc("sound manager globals", NULL, sizeof(s_sound_manager_globals));
		match_assert(THIS_FILE, 198, g_sound_manager_globals);

		csmemset(g_sound_manager_globals, 0, sizeof(s_sound_manager_globals));
		g_sound_manager_globals->active = true;
		g_sound_manager_globals->recursion_lock = false;

		read_sound_preferences(&preferences);
		sound_cache_new();

		g_sound_manager_globals->environment = *sound_environment_get(NONE);
		g_sound_manager_globals->nondialog_gain = 1.0f;

		if (shell_application_type())
		{
			match_assert(THIS_FILE, 211, g_sound_data==NULL);

			g_sound_data = runtime_state_data_new("sounds", MAXIMUM_SOUNDS_PER_MAP, sizeof(sound_datum));
			g_sound_channels = (sound_channel_datum *)runtime_state_malloc("sound manager globals", NULL, MAXIMUM_SOUND_SOURCES * sizeof(sound_channel_datum));

			if (g_sound_data && g_sound_channels)
			{
				data_make_valid(g_sound_data);
				csmemset(g_sound_channels, 0, MAXIMUM_SOUND_SOURCES * sizeof(sound_channel_datum));

				if (looping_sound_initialize() && platform_sound_initialize(preferences))
				{
					short channel_index = 0;
					short type_index;

					system_debug_memory("after sound platform initialize");

					csmemset(g_sound_manager_globals->used_sources, 0, sizeof(g_sound_manager_globals->used_sources));
					csmemset(g_sound_manager_globals->used_voices, 0, sizeof(g_sound_manager_globals->used_voices));

					for (type_index = 0; type_index < k_number_of_sound_channel_source_types; type_index++)
					{
						short type_channel_count;

						g_sound_manager_globals->channel_count += preferences->virtual_source_counts[type_index];
						match_assert(THIS_FILE, 237, g_sound_manager_globals->channel_count<=MAXIMUM_SOUND_SOURCES);

						for (type_channel_count = 0; type_channel_count < preferences->virtual_source_counts[type_index]; type_channel_count++)
						{
							sound_channel_datum *channel = channel_get(channel_index++);

							channel->sound_index = NONE;
							channel->type_index = type_index;
							channel->output_flags = 0;
							channel->hardware_source_index = NONE;
							channel->hardware_voice_index = NONE;
							channel->playing_permutation = NULL;
							channel->queued_permutation = NULL;
						}
					}

					g_sound_manager_globals->voice_count = preferences->virtual_3d_voice_count;
					g_sound_manager_globals->fully_initialized = true;
				}
			}
		}
	}
}

void sound_dispose(void)
{
	sound_cache_delete();
	looping_sound_dispose();
	platform_sound_dispose();

	if (g_sound_manager_globals)
	{
		g_sound_manager_globals = NULL;
	}

	if (g_sound_data)
	{
		data_make_invalid(g_sound_data);
		g_sound_data = NULL;
	}

	if (g_sound_channels)
	{
		g_sound_channels = NULL;
	}
}

void sound_initialize_for_new_map(void)
{
	g_sound_manager_globals->game_active = true;
}

void sound_dispose_from_old_map(void)
{
	if (!g_sound_manager_globals->paused && sound_is_active())
	{
		long time = system_milliseconds();
		long sound_index;
		real const fadeout_time = 0.3f;
		bool faded_sounds = false;

		for (sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
		{
			sound_start_fade(_sound_fade_mode_linear, _sound_fade_out_cleanup_all, fadeout_time, NONE, sound_index);
			faded_sounds = true;
		}

		while (faded_sounds && system_milliseconds() < time + fadeout_time * 1000.0f)
		{
			sound_idle();
		}
	}

	sound_pause(false);
	sound_stop_all();
	g_sound_manager_globals->game_active = false;
	looping_sound_dispose_from_old_map();
}

void sound_initialize_for_new_structure_bsp(void)
{
	if (sound_is_active())
	{
		for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
		{
			sound_datum *sound = sound_get(sound_index);

			if (sound->source.spatialization_mode == _sound_spatialization_mode_absolute)
			{
				scenario_location_from_point(&sound->source.location.game_location, &sound->source.location.position);
			}
		}
	}
}

void sound_dispose_from_old_structure_bsp(void)
{
}

bool sound_is_active(void)
{
	return g_sound_manager_globals->fully_initialized && g_sound_manager_globals->active;
}

void sound_pause(bool paused)
{
	if (paused != g_sound_manager_globals->paused)
	{
		g_sound_manager_globals->recursion_lock = true;
		g_sound_manager_globals->paused = paused;
		platform_sound_set_pause(paused);

		if (!paused)
		{
			g_sound_manager_globals->render_time = system_milliseconds();
		}

		g_sound_manager_globals->recursion_lock = false;
	}
}

void sound_update(void)
{
	if (sound_is_active())
	{
		refresh_listener(false);
	}
}

void sound_render(void)
{
	static profile_section profile_section_sound_render = { "sound_render", NONE, true };
	static profile_section profile_section_sound_begin_scene = { "sound_begin_scene", NONE, true };
	static profile_section profile_section_sound_update_time = { "sound_update_time", NONE, true };
	static profile_section profile_section_sound_classes_update = { "sound_classes_update", NONE, true };
	static profile_section profile_section_sound_refresh_listener = { "sound_refresh_listener", NONE, true };
	static profile_section profile_section_sound_process_loops = { "sound_process_loops", NONE, true };
	static profile_section profile_section_sound_refresh_channels = { "sound_refresh_channels", NONE, true };
	static profile_section profile_section_sound_refresh_sounds = { "sound_refresh_sounds", NONE, true };
	static profile_section profile_section_sound_prioritize_sounds = { "sound_prioritize_sounds", NONE, true };
	static profile_section profile_section_sound_update_channels = { "sound_update_channels", NONE, true };
	static profile_section profile_section_sound_end_scene = { "sound_end_scene", NONE, true };

	profile_enter(profile_section_sound_render);

	if (sound_is_active())
	{
		g_sound_manager_globals->recursion_lock = true;

		profile_enter(profile_section_sound_begin_scene);
		platform_sound_begin_scene();
		profile_exit(profile_section_sound_begin_scene);

		if (g_sound_manager_globals->game_active && !g_sound_manager_globals->paused)
		{
			profile_enter(profile_section_sound_update_time);
			sound_update_time();
			profile_exit(profile_section_sound_update_time);

			profile_enter(profile_section_sound_classes_update);
			sound_classes_update((long)g_sound_manager_globals->ticks_elapsed);
			profile_exit(profile_section_sound_classes_update);

			profile_enter(profile_section_sound_refresh_listener);
			refresh_listener(true);
			profile_exit(profile_section_sound_refresh_listener);

			profile_enter(profile_section_sound_process_loops);
			process_looping_sounds();
			profile_exit(profile_section_sound_process_loops);

			profile_enter(profile_section_sound_refresh_channels);
			refresh_channels();
			profile_exit(profile_section_sound_refresh_channels);

			profile_enter(profile_section_sound_refresh_sounds);
			refresh_sounds();
			profile_exit(profile_section_sound_refresh_sounds);

			profile_enter(profile_section_sound_prioritize_sounds);
			prioritize_sounds();
			profile_exit(profile_section_sound_prioritize_sounds);

			profile_enter(profile_section_sound_update_channels);
			update_channels();
			profile_exit(profile_section_sound_update_channels);
		}

		profile_enter(profile_section_sound_end_scene);
		platform_sound_end_scene();
		profile_exit(profile_section_sound_end_scene);

		g_sound_manager_globals->recursion_lock = false;
	}

	if (!g_sound_manager_globals->paused)
	{
		sound_cache_idle();
	}

	profile_exit(profile_section_sound_render);
}

void sound_idle(void)
{
	g_sound_manager_globals->idling = true;

	if (!g_sound_manager_globals->recursion_lock)
	{
		g_sound_manager_globals->recursion_lock = true;

		if (sound_is_active())
		{
			platform_sound_begin_scene();

			if (!g_sound_manager_globals->paused)
			{
				sound_update_time();
				update_channels();
			}

			platform_sound_end_scene();
		}

		sound_cache_idle();
		g_sound_manager_globals->recursion_lock = false;
	}

	g_sound_manager_globals->idling = false;
}

long sound_render_time(void)
{
	return g_sound_manager_globals->render_time;
}

bool sound_permutation_available_to_start(sound_permutation *permutation)
{
	return sound_cache_sound_loaded(permutation);
}

bool sound_permutation_make_ready(sound_permutation *permutation)
{
	unsigned long cache_entry_flags = _sound_cache_sound_request(permutation, FLAG(_sound_cache_request_load_bit));

	return TEST_FLAG(cache_entry_flags, _sound_cache_entry_available_bit);
}

void sound_permutation_add_reference(sound_permutation *permutation)
{
	bool added_reference = sound_cache_sound_add_reference(permutation);

	match_assert(THIS_FILE, 528, added_reference);
}

void sound_permutation_release(sound_permutation *permutation)
{
	sound_cache_sound_finished(permutation);
}

long sound_new_impulse(long definition_index, unsigned long playback_flags, sound_source *source, long source_identifier, sound_track_proc track_proc, sound_notify_proc notify_proc, void const *track_data, short track_data_size)
{
	long new_sound_index = NONE;
	long listener_index;

	match_assert(THIS_FILE, 558, track_data_size<=MAXIMUM_SOUND_CALLBACK_DATA);
	match_assert(THIS_FILE, 560, source->spatialization_mode==_sound_spatialization_mode_none || valid_real_normal3d(&source->location.forward));

	if (sound_definition_can_start_new_impulse_sound(definition_index, source, &listener_index))
	{
		sound_promotion_result promotion = sound_definition_promote(definition_index);

		switch (promotion)
		{
			case _sound_promotion_dont:
			{
				new_sound_index = sound_new_impulse_internal(definition_index, playback_flags, listener_index, source, source_identifier, track_proc, notify_proc, track_data, track_data_size);
				break;
			}
			case _sound_promotion_do:
			{
				sound_definition *definition = sound_definition_get(definition_index);

				new_sound_index = sound_new_impulse(definition->promotion_sound.index, playback_flags, source, source_identifier, track_proc, notify_proc, track_data, track_data_size);
				break;
			}
			default:
			{
				new_sound_index = NONE;
				break;
			}
		}
	}

	return new_sound_index;
}

static long sound_new_impulse_internal(long definition_index, unsigned long playback_flags, long listener_index, sound_source *source, long source_identifier, sound_track_proc track_proc, sound_notify_proc notify_proc, void const *track_data, short track_data_size)
{
	long sound_index = datum_new(g_sound_data);

	match_assert(THIS_FILE, 611, listener_index>=0 && listener_index<k_number_of_users);

	if (sound_index != NONE)
	{
		sound_datum *sound = sound_get(sound_index);
		sound_definition *definition = sound_definition_get(definition_index);
		long travel_milliseconds = sound_travel_milliseconds(source_distance(listener_index, source));
		short best_pitch_range_index;
		short permutation_index;

		sound->type = _sound_impulse;
		sound->playing_channel_index = NONE;
		sound->playback_flags = (unsigned short)playback_flags;
		sound->listener_index = listener_index;
		sound->pitch = sound_scale_random_value(definition->pitch_lower_bound, definition->pitch_upper_bound, definition->scale_lower_bound.pitch, definition->scale_upper_bound.pitch, source->scale);
		sound->flags = 0;
		sound->source_identifier = source_identifier;
		sound->source = *source;
		sound->track_proc = track_proc;
		sound->notify_proc = notify_proc;

		if (sound->track_proc || sound->notify_proc)
		{
			match_assert(THIS_FILE, 636, sound->track_data);
			csmemcpy(sound->track_data, track_data, track_data_size);
		}

		best_pitch_range_index = sound_definition_find_pitch_range_by_pitch(definition, sound->pitch, NONE);
		permutation_index = sound_definition_next_permutation(definition, best_pitch_range_index, NONE);
		sound_set_playing_permutation(sound_index, definition_index, best_pitch_range_index, permutation_index);
		sound->fade_stop_time = 0;
		sound->fade_start_time = 0;
		sound->loop_track_index = NONE;
		sound_permutation_make_ready(sound_get_playing_permutation(sound));

		if (travel_milliseconds > speed_of_sound_threshold)
		{
			sound->start_time = g_sound_manager_globals->render_time + travel_milliseconds;
			SET_FLAG(sound->flags, _sound_delayed_bit, true);
		}
		else
		{
			sound->start_time = g_sound_manager_globals->render_time;
		}
	}

	return sound_index;
}

void sound_stop_impulse(long sound_index)
{
	if (sound_try_and_get_datum(sound_index))
	{
		match_assert(THIS_FILE, 673, sound_get(sound_index)->type==_sound_impulse);

		if (sound_get(sound_index)->type == _sound_impulse)
		{
			sound_start_fade(_sound_fade_mode_linear, _sound_fade_out_stopped, 0.3f, NONE, sound_index);
		}
	}
}

bool sound_try_and_get(long sound_index)
{
	return sound_try_and_get_datum(sound_index) != NULL;
}

void sound_stop_impulse_by_source_and_definition(long source_identifier, long definition_index)
{
	for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
	{
		sound_datum *sound = sound_get(sound_index);

		if (sound->type == _sound_impulse && sound->source_identifier == source_identifier && sound->definition_index == definition_index)
		{
			sound_stop_impulse(sound_index);
			break;
		}
	}
}

void sound_stop_all(void)
{
	if (g_sound_manager_globals->fully_initialized)
	{
		for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
		{
			sound_stop(sound_index, _sound_stopped_all);
		}

		platform_sound_flush();
	}

	game_sound_reset_scripted_dialog_timer();
}

void sound_enable(bool enabled)
{
	g_sound_manager_globals->active = enabled != false;
}

void sound_manager_set_sound_environment(sound_environment const *environment)
{
	g_sound_manager_globals->environment = *environment;
}

void sound_datum_lock(sound_datum *sound)
{
	if (!TEST_FLAG(sound->flags, _sound_cached_bit))
	{
		match_assert(THIS_FILE, 755, sound_permutation_available_to_start(sound_get_playing_permutation(sound)));
		SET_FLAG(sound->flags, _sound_cached_bit, true);
		sound_permutation_add_reference(sound_get_playing_permutation(sound));
	}

	SET_FLAG(sound->flags, _sound_waiting_for_cache_bit, false);
}

void sound_datum_unlock(sound_datum *sound)
{
	if (TEST_FLAG(sound->flags, _sound_cached_bit))
	{
		sound_permutation_release(sound_get_playing_permutation(sound));
		SET_FLAG(sound->flags, _sound_cached_bit, false);
	}
}

static void sound_update_time(void)
{
	long time = system_milliseconds();

	g_sound_manager_globals->ticks_elapsed = ((real)time - g_sound_manager_globals->render_time) * 30.0f / 1000.0f;
	g_sound_manager_globals->render_time = time;
}

bool sound_definition_is_playable(long definition_index)
{
	sound_definition *definition = sound_definition_get(definition_index);

	return definition->pitch_ranges.count
		&& TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, 0, sound_pitch_range)->permutations.count
		&& !sound_class_get(definition->class_index)->disabled;
}

bool sound_definition_is_valid(long definition_index)
{
	sound_definition *definition = sound_definition_get(definition_index);

	return definition->compression == _sound_compression_xbox_adpcm && definition->sample_rate == _sound_sample_rate_44k;
}

static bool sound_definition_can_start_new_impulse_sound(long definition_index, sound_source *source, long *out_listener_index)
{
	bool can_play = false;

	match_assert(THIS_FILE, 820, out_listener_index);

	if (sound_is_active() && sound_definition_is_valid(definition_index))
	{
		sound_definition *definition = sound_definition_get(definition_index);

		if (source->scale != 0.0f || definition->scale_lower_bound.gain != 0.0f)
		{
			if (_real_random(get_global_local_random_seed_address(), THIS_FILE, 834) > sound_scale_value(definition->skip_fraction, definition->scale_lower_bound.skip_fraction, definition->scale_upper_bound.skip_fraction, source->scale))
			{
				real maximum_distance = sound_definition_get_maximum_distance(definition_index);

				if (sound_definition_is_playable(definition_index))
				{
					*out_listener_index = source_audible(source, maximum_distance);

					if (*out_listener_index != NONE)
					{
						can_play = true;
					}
				}
			}
		}
	}

	return can_play;
}

void sound_start_fade(short mode, sound_event_fade_reason reason, real seconds, long fade_in_sound_index, long fade_out_sound_index)
{
	long start_time;
	long stop_time;

	match_assert(THIS_FILE, 867, mode==_sound_fade_mode_linear || mode==_sound_fade_mode_crossfade);
	match_assert(THIS_FILE, 868, seconds>=0.f);
	match_assert(THIS_FILE, 869, fade_in_sound_index!=NONE || fade_out_sound_index!=NONE);

	start_time = g_sound_manager_globals->render_time - 1;
	stop_time = (long)(start_time + 1000.0f * seconds);
	stop_time = MAX(stop_time, g_sound_manager_globals->render_time);

	if (fade_in_sound_index != NONE)
	{
		sound_datum *sound = sound_get(fade_in_sound_index);

		if (sound->fade_start_time != sound->fade_stop_time)
		{
			sound->fade_interpolation_start = sound_calculate_fade(fade_in_sound_index);
		}
		else
		{
			sound->fade_interpolation_start = 0.0f;
		}

		sound->fade_interpolation_end = 1.0f;
		sound->fade_mode = mode;
		sound->fade_start_time = NONE;
		sound->fade_stop_time = (long)(1000.0f * seconds);
	}

	if (fade_out_sound_index != NONE)
	{
		sound_datum *sound = sound_get(fade_out_sound_index);

		sound->fade_interpolation_start = sound_calculate_fade(fade_out_sound_index);
		sound->fade_interpolation_end = 0.0f;
		sound->fade_mode = mode;
		sound->fade_start_time = NONE;
		sound->fade_stop_time = (long)(1000.0f * seconds);
	}
}

static sound_promotion_result sound_definition_promote(long definition_index)
{
	sound_promotion_result result = _sound_promotion_dont;
	sound_definition *definition = sound_definition_get(definition_index);

	if (definition->promotion_count)
	{
		definition->runtime_promotion_counter -= g_sound_manager_globals->render_time - definition->runtime_promotion_time;
		definition->runtime_promotion_counter = FLOOR(definition->runtime_promotion_counter, 0);
		definition->runtime_promotion_time = g_sound_manager_globals->render_time;
		definition->runtime_promotion_counter += definition->runtime_maximum_play_time;

		if (definition->runtime_promotion_counter > definition->runtime_maximum_play_time * definition->promotion_count)
		{
			if (definition->promotion_sound.index != NONE)
			{
				definition->runtime_promotion_counter = 0;
				result = _sound_promotion_do;
			}
			else
			{
				definition->runtime_promotion_counter -= definition->runtime_maximum_play_time;
				result = _sound_promotion_dont_play;
			}
		}
	}

	return result;
}

real sound_manager_master_gain(short class_index)
{
	real gain = sound_class_get_gain(class_index);

	if (class_index == _sound_class_scripted_dialog_to_player
		|| class_index == _sound_class_scripted_dialog_to_other
		|| class_index == _sound_class_scripted_dialog_force_unspatialized)
	{
	}
	else
	{
		gain *= g_sound_manager_globals->nondialog_gain;
	}

	return gain;
}

void sound_stop(long sound_index, sound_event_stop_reason reason)
{
	sound_datum *sound = sound_get(sound_index);
	sound_definition *definition = sound_definition_get(sound->definition_index);

	sound_manager_event_fire(sound->definition_index, sound_get_playing_permutation(sound), _sound_event_stopped, reason);

	if (sound->playing_channel_index != NONE)
	{
		channel_stop(sound->playing_channel_index);
		sound->playing_channel_index = NONE;
	}

	sound_datum_unlock(sound);

	if (sound_is_looping(sound_index))
	{
		looping_sound_stop(sound->source_identifier, sound->loop_track_index, sound_index);
	}

	if (definition->runtime_scripting_sound_index == sound_index)
	{
		definition->runtime_scripting_sound_index = NONE;
	}

	sound_delete(sound_index);
}

static void sound_delete(long sound_index)
{
	match_assert(THIS_FILE, 1004, sound_get(sound_index)->playing_channel_index==NONE);

	datum_delete(g_sound_data, sound_index);
}

static long sound_travel_milliseconds(real distance)
{
	real travel_milliseconds = distance * oo_speed_of_sound;

	return (long)travel_milliseconds;
}

static void refresh_listener(bool update_global_listener)
{
	if (game_in_progress())
	{
		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			sound_listener *listener = listener_get(user_index);

			if (players_user_is_active(user_index))
			{
				long unit_index = USER_GET_UNIT_INDEX(user_index);
				short player_perspective = director_get_perspective(user_index);
				bool underwater;
				real_vector3d listener_forward;
				real_vector3d listener_up;
				real_point3d listener_position;
				real_vector3d listener_velocity;
				location listener_location;

				if (use_player_spatialization
					&& unit_index != NONE
					&& TEST_MASK(FLAG(player_perspective), FLAG(_director_perspective_first_person) | FLAG(_director_perspective_third_person)))
				{
					observer_command command;

					first_person_camera_fake(unit_index, &command);

					if (unit_index != object_get_ultimate_parent(unit_index) || player_perspective != _director_perspective_first_person)
					{
						observer_result const *camera = observer_get_camera(user_index);
						real_vector3d camera_left;
						real_vector3d first_person_left;
						real_quaternion rotation;

						cross_product3d(&camera->up, &camera->forward, &camera_left);
						cross_product3d(&command.up, &command.forward, &first_person_left);
						quaternion_from_unit_vectors(&rotation, &first_person_left, &camera_left);
						quaternion_transform_point(&rotation, (real_point3d const *)&command.forward, (real_point3d *)&listener_forward);
						quaternion_transform_point(&rotation, (real_point3d const *)&command.up, (real_point3d *)&listener_up);
						unit_get_head_position(unit_index, &listener_position);
					}
					else
					{
						listener_forward = command.forward;
						listener_up = command.up;
						listener_position = command.focus_position;
					}

					scale_vector3d(&command.focus_velocity, 30.0f, &listener_velocity);
					scenario_location_from_point(&listener_location, &listener_position);
				}
				else
				{
					observer_result const *camera = observer_get_camera(user_index);

					listener_forward = camera->forward;
					listener_up = camera->up;
					listener_position = camera->position;
					listener_velocity = camera->velocity;
					listener_location = camera->location;

					match_assert(THIS_FILE, 1088, camera);
				}

				listener->valid = true;
				underwater = scenario_location_underwater(&listener_location, &listener_position, NULL);

				if (listener->underwater != underwater)
				{
					s_game_globals *game_globals = scenario_get_game_globals();
					sound_source source;

					source.spatialization_mode = _sound_spatialization_mode_none;
					source.scale = 1.0f;
					source.gain = 1.0f;

					if (underwater)
					{
						if (game_globals->sounds.count > _global_sound_water_in)
						{
							s_game_globals_tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&game_globals->sounds, _global_sound_water_in, s_game_globals_tag_reference);

							if (reference->reference.index != NONE)
							{
								sound_new_impulse(reference->reference.index, FLAG(_sound_playback_first_person_bit), &source, NONE, NULL, NULL, NULL, 0);
							}
						}
					}
					else
					{
						if (game_globals->sounds.count > _global_sound_water_out)
						{
							s_game_globals_tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&game_globals->sounds, _global_sound_water_out, s_game_globals_tag_reference);

							if (reference->reference.index != NONE)
							{
								sound_new_impulse(reference->reference.index, FLAG(_sound_playback_first_person_bit), &source, NONE, NULL, NULL, NULL, 0);
							}
						}
					}
				}

				listener->underwater = underwater;
				matrix4x3_from_point_and_vectors(&listener->matrix, &listener_position, &listener_forward, &listener_up);
				matrix4x3_inverse_transform_vector(&listener->matrix, &listener_velocity, &listener->velocity);
			}
			else
			{
				listener->valid = false;
			}
		}

		if (update_global_listener)
		{
			platform_sound_listener_properties default_listener;

			default_listener.forward = *global_forward3d;
			default_listener.up = *global_up3d;
			default_listener.position = *global_origin3d;
			default_listener.translational_velocity = *global_zero_vector3d;
			default_listener.environment = &g_sound_manager_globals->environment;
			platform_sound_listener_set_properties(&default_listener);
		}
	}
}

long source_audible(sound_source *source, real maximum_distance)
{
	static profile_section profile_section_sound_refresh_obstruction = { "sound_refresh_obstruction", NONE, true };

	long best_listener_index = NONE;

	if (source->spatialization_mode == _sound_spatialization_mode_none)
	{
		best_listener_index = players_first_active_user();
	}
	else if (source->spatialization_mode == _sound_spatialization_mode_relative)
	{
		if (source_distance_squared(NONE, source) < maximum_distance)
		{
			best_listener_index = players_first_active_user();
		}
	}
	else
	{
		real best_distance_squared = FLT_MAX;

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			sound_listener *listener = listener_get(user_index);

			if (listener->valid)
			{
				real distance_squared = source_distance_squared(user_index, source);

				if (distance_squared < best_distance_squared)
				{
					best_listener_index = user_index;
					best_distance_squared = distance_squared;
				}
			}
		}

		if (best_listener_index != NONE)
		{
			profile_enter(profile_section_sound_refresh_obstruction);
			compute_sound_obstruction(best_listener_index, source, square_root(best_distance_squared));
			profile_exit(profile_section_sound_refresh_obstruction);
		}

		if (maximum_distance * maximum_distance < best_distance_squared || source->occlusion == 1.0f)
		{
			best_listener_index = NONE;
		}
	}

	match_assert(THIS_FILE, 1214, best_listener_index==NONE || (best_listener_index>=0 && best_listener_index<k_number_of_users));

	return best_listener_index;
}

static real source_distance_squared(long listener_index, sound_source const *source)
{
	real distance_squared;

	switch (source->spatialization_mode)
	{
		case _sound_spatialization_mode_none:
		{
			distance_squared = 0.0f;
			break;
		}
		case _sound_spatialization_mode_absolute:
		{
			distance_squared = distance_squared3d(&source->location.position, &listener_get(listener_index)->matrix.position);
			match_assert(THIS_FILE, 1232, listener_get(listener_index)->valid);
			break;
		}
		case _sound_spatialization_mode_relative:
		{
			distance_squared = magnitude_squared3d((real_vector3d const *)&source->location.position);
			break;
		}
		default:
		{
			match_vwarn(THIS_FILE, 1238, false, NULL);
			break;
		}
	}

	return distance_squared;
}

static real source_distance(long listener_index, sound_source const *source)
{
	real distance;

	switch (source->spatialization_mode)
	{
		case _sound_spatialization_mode_none:
		{
			distance = 0.0f;
			break;
		}
		case _sound_spatialization_mode_absolute:
		{
			distance = distance3d(&source->location.position, &listener_get(listener_index)->matrix.position);
			match_assert(THIS_FILE, 1257, listener_get(listener_index)->valid);
			break;
		}
		case _sound_spatialization_mode_relative:
		{
			distance = magnitude3d((real_vector3d const *)&source->location.position);
			break;
		}
		default:
		{
			match_vwarn(THIS_FILE, 1263, false, NULL);
			break;
		}
	}

	return distance;
}

static void refresh_sounds(void)
{
	static profile_section profile_section_refresh_sound_find_listener = { "refresh_sound_find_listener", NONE, true };

	bool players_dead = game_is_lost();
	bool dialog_playing = false;
	long sound_index;

	for (sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
	{
		sound_datum *sound = sound_get(sound_index);
		sound_definition *definition = sound_definition_get(sound->definition_index);

		if (sound->playing_channel_index != NONE
			&& channel_get_state(sound->playing_channel_index) == _sound_source_idle
			&& sound->type != _sound_loop_track
			&& sound->type != _sound_stopping_track)
		{
			sound_stop(sound_index, _sound_stopped_ended);
		}
		else if (!refresh_sound(sound_index))
		{
			sound_stop(sound_index, _sound_stopped_inaudible);
		}
		else
		{
			long listener_index;

			profile_enter(profile_section_refresh_sound_find_listener);
			listener_index = source_audible(&sound->source, sound_definition_get_maximum_distance(sound->definition_index));
			profile_exit(profile_section_refresh_sound_find_listener);

			render_debug_sound(sound_index);

			if (definition->class_index == _sound_class_scripted_dialog_to_player
				|| definition->class_index == _sound_class_scripted_dialog_to_other
				|| definition->class_index == _sound_class_scripted_dialog_force_unspatialized)
			{
				dialog_playing = true;
			}

			if (listener_index == NONE)
			{
				if (!TEST_FLAG(sound->flags, _sound_inaudible_bit))
				{
					sound_start_fade(_sound_fade_mode_linear, _sound_fade_out_inaudible, sound_inaudible_fade_out_time, NONE, sound_index);
					SET_FLAG(sound->flags, _sound_inaudible_bit, true);
				}
			}
			else
			{
				match_assert(THIS_FILE, 1360, listener_index>=0 && listener_index<k_number_of_users);

				sound->listener_index = listener_index;

				if (TEST_FLAG(sound->flags, _sound_inaudible_bit))
				{
					sound_start_fade(_sound_fade_mode_linear, _sound_fade_in_audible_again, sound_inaudible_fade_back_in_time, sound_index, NONE);
					SET_FLAG(sound->flags, _sound_inaudible_bit, false);
				}
			}

			if (players_dead)
			{
				if (definition->class_index == _sound_class_scripted_dialog_to_player)
				{
					if (sound->playing_channel_index != NONE)
					{
						sound_start_fade(_sound_fade_mode_linear, _sound_fade_out_dialogue_game_over_to_player, sound_player_fade_out_time, NONE, sound_index);
					}
					else
					{
						sound_stop(sound_index, _sound_stopped_dialogue_game_over_to_player);
					}
				}
				else if (definition->class_index == _sound_class_scripted_dialog_to_other && sound->playing_channel_index == NONE)
				{
					sound_stop(sound_index, _sound_stopped_dialogue_game_over);
				}
			}
		}
	}

	if (dialog_playing)
	{
		interpolate_scalar(&g_sound_manager_globals->nondialog_gain, sound_gain_under_dialog, g_sound_manager_globals->ticks_elapsed * 0.03f);
	}
	else
	{
		interpolate_scalar(&g_sound_manager_globals->nondialog_gain, 1.0f, g_sound_manager_globals->ticks_elapsed * 0.007f);
	}
}

static bool refresh_sound(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);

	match_assert(THIS_FILE, 1275, sound->playing_channel_index==NONE || channel_get(sound->playing_channel_index)->sound_index==sound_index);

	if (!TEST_FLAG(sound->flags, _sound_delayed_bit) && sound->track_proc && sound->start_time < g_sound_manager_globals->render_time)
	{
		if (sound->track_proc(sound->source_identifier, sound->track_data, &sound->source))
		{
		}
		else if (sound_is_looping(sound_index) || sound_class_get(sound_definition_get(sound->definition_index)->class_index)->speech)
		{
			return false;
		}
		else
		{
			sound->track_proc = NULL;
		}
	}

	return true;
}

static void prioritize_sounds(void)
{
	for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
	{
		sound_datum *sound = sound_get(sound_index);

		if (sound->start_time <= g_sound_manager_globals->render_time)
		{
			if (sound_permutation_make_ready(sound_get_playing_permutation(sound)))
			{
				short channel_index;
				sound_event_stop_reason reason;

				sound_datum_lock(sound);
				channel_index = sound_find_channel(sound_index, &reason);

				if (channel_index != NONE)
				{
					sound_channel_datum *channel = channel_get(channel_index);

					if (channel->sound_index != sound_index)
					{
						sound_definition *definition = sound_definition_get(sound->definition_index);

						match_assert(THIS_FILE, 1447, sound_valid_for_channel(definition, channel->type_index));

						if (channel->sound_index != NONE)
						{
							sound_stop(channel->sound_index, reason);
						}

						channel->sound_index = sound_index;
						sound->start_time = g_sound_manager_globals->render_time;
					}
					else
					{
						match_assert(THIS_FILE, 1465, sound->playing_channel_index==channel_index);
					}
				}
				else
				{
					sound_stop(sound_index, _sound_stopped_no_free_channel);
				}
			}
			else if (sound->playing_channel_index == NONE)
			{
				if (sound->track_proc == (sound_track_proc)track_loop_impulse_sound)
				{
				}
				else
				{
					sound_definition *definition = sound_definition_get(sound->definition_index);

					switch (sound_class_get(definition->class_index)->cache_miss_mode)
					{
						case _sound_cache_miss_mode_discard:
						{
							sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, sound->pitch_range_index, sound_pitch_range);

							if (range->runtime_discarded_permutation_index == NONE)
							{
								range->runtime_discarded_permutation_index = sound->permutation_index;
							}

							sound_stop(sound_index, _sound_stopped_not_cached);
							break;
						}
						case _sound_cache_miss_mode_postpone:
						{
							break;
						}
						default:
						{
							match_warn(THIS_FILE, 1506, 0);
							break;
						}
					}
				}
			}
		}
		else
		{
			match_assert(THIS_FILE, 1517, TEST_FLAG(sound->flags, _sound_delayed_bit) || sound_class_get(sound_definition_get(sound->definition_index)->class_index)->cache_miss_mode==_sound_cache_miss_mode_postpone);
		}
	}
}

void sound_channel_summary_build(sound_channel_summary *summary, long sound_index)
{
	sound_datum *sound = sound_get(sound_index);
	short channel_index;
	sound_definition *definition = sound_definition_get(sound->definition_index);

	summary->like_definition_count = 0;
	summary->like_source_count = 0;
	summary->maximum_instance_count = sound_class_get(definition->class_index)->maximum_number_per_definition;
	summary->maximum_source_instance_count = sound_class_get(definition->class_index)->maximum_number_per_object;

	match_assert(THIS_FILE, 1537, summary->maximum_source_instance_count<=MAXIMUM_SOUND_INSTANCES_PER_DEFINITION);
	match_assert(THIS_FILE, 1538, summary->maximum_instance_count<=MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION);

	for (channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		sound_channel_datum *channel = channel_get(channel_index);

		if (channel->sound_index != NONE && channel->sound_index != sound_index)
		{
			sound_datum *other_sound = sound_get(channel->sound_index);

			if (sound_valid_for_channel(definition, channel->type_index) && sound->definition_index == other_sound->definition_index)
			{
				match_assert(THIS_FILE, 1554, summary->like_definition_count<summary->maximum_instance_count);
				summary->like_definition_channels[summary->like_definition_count] = channel_index;
				summary->like_definition_count++;

				if (sound->source_identifier != NONE && sound->source_identifier == other_sound->source_identifier)
				{
					match_assert(THIS_FILE, 1560, summary->like_source_count<summary->maximum_source_instance_count);
					summary->like_source_channels[summary->like_source_count] = channel_index;
					summary->like_source_count++;
				}
			}
		}
	}
}

void sound_set_playing_permutation(long sound_index, long definition_index, short pitch_range_index, short permutation_index)
{
	sound_datum *sound = sound_get(sound_index);

	sound_datum_unlock(sound);
	sound->definition_index = definition_index;
	sound->pitch_range_index = pitch_range_index;
	sound->permutation_index = permutation_index;
}

static short sound_find_channel(long sound_index, sound_event_stop_reason *out_stop_reason)
{
	sound_datum *sound = sound_get(sound_index);

	match_assert(THIS_FILE, 1594, out_stop_reason);
	*out_stop_reason = _sound_stopped_unknown;

	if (sound->playing_channel_index != NONE)
	{
		match_assert(THIS_FILE, 1601, channel_get(sound->playing_channel_index)->sound_index==sound_index);

		return sound->playing_channel_index;
	}

	if (sound_class_get(sound_definition_get(sound->definition_index)->class_index)->speech && sound->source_identifier != NONE)
	{
		long stop_sound_index = NONE;
		short stop_channel_index = NONE;
		short found_channel_index = NONE;

		for (short channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
		{
			sound_channel_datum *channel = channel_get(channel_index);

			if (channel->sound_index != NONE)
			{
				sound_datum *other_sound = sound_get(channel->sound_index);

				if (other_sound->source_identifier == sound->source_identifier
					&& sound_class_get(sound_definition_get(other_sound->definition_index)->class_index)->speech)
				{
					if (sound_valid_for_channel(sound_definition_get(sound->definition_index), channel->type_index))
					{
						sound->source.spatialization_mode = other_sound->source.spatialization_mode;
						*out_stop_reason = _sound_stopped_preempted_speech;
						found_channel_index = channel_index;
						break;
					}

					stop_channel_index = channel_index;
					stop_sound_index = channel->sound_index;
				}
			}
		}

		if (found_channel_index == NONE)
		{
			found_channel_index = sound_find_best_channel(sound_index, out_stop_reason);
		}

		if (found_channel_index != NONE && stop_sound_index != NONE)
		{
			sound_stop(stop_sound_index, _sound_stopped_preempted_speech);
			channel_stop(stop_channel_index);
		}

		return found_channel_index;
	}
	else
	{
		sound_channel_summary summary;

		sound_channel_summary_build(&summary, sound_index);

		if (summary.like_source_count >= summary.maximum_source_instance_count)
		{
			*out_stop_reason = _sound_stopped_too_many_same_attached_to_object;

			return sound_find_like_channel(sound_index, summary.like_source_channels, summary.like_source_count);
		}

		if (summary.like_definition_count >= summary.maximum_instance_count)
		{
			*out_stop_reason = _sound_stopped_too_many_same_playing;

			return sound_find_like_channel(sound_index, summary.like_definition_channels, summary.like_definition_count);
		}

		return sound_find_best_channel(sound_index, out_stop_reason);
	}
}

static short sound_find_best_channel(long sound_index, sound_event_stop_reason *out_stop_reason)
{
	short best_channel_index = NONE;
	sound_datum *sound = sound_get(sound_index);
	short channel_index;
	sound_definition *definition = sound_definition_get(sound->definition_index);
	real best_distance_squared;
	long best_sound_index = NONE;
	real sound_distance_squared = source_distance_squared(sound->listener_index, &sound->source);

	match_assert(THIS_FILE, 1708, out_stop_reason);
	*out_stop_reason = _sound_stopped_unknown;

	for (channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		sound_channel_datum *channel = channel_get(channel_index);

		if (sound_valid_for_channel(definition, channel->type_index))
		{
			if (channel->sound_index == NONE)
			{
				best_channel_index = channel_index;
				break;
			}

			if (sound_preempts_sound(sound_index, channel->sound_index, sound_distance_squared)
				&& (best_channel_index == NONE || sound_preempts_sound(best_sound_index, channel->sound_index, best_distance_squared)))
			{
				sound_datum *best_sound = sound_get(channel->sound_index);

				*out_stop_reason = _sound_stopped_preempted_less_important;
				best_channel_index = channel_index;
				best_sound_index = channel->sound_index;
				best_distance_squared = source_distance_squared(best_sound->listener_index, &best_sound->source);
			}
		}
	}

	return best_channel_index;
}

short sound_find_like_channel(long sound_index, short *channel_indices, short channel_count)
{
	sound_datum *sound = sound_get(sound_index);
	sound_definition *definition = sound_definition_get(sound->definition_index);
	real distance_squared = source_distance_squared(sound->listener_index, &sound->source);
	long longest_sound_time = 0;
	short best_channel_index = NONE;

	for (short index = 0; index < channel_count; index++)
	{
		short channel_index = channel_indices[index];
		sound_datum *sound_in_channel = sound_get(channel_get(channel_index)->sound_index);
		long play_time = g_sound_manager_globals->render_time - sound_in_channel->start_time;

		if (play_time >= sound_class_get(definition->class_index)->preemption_time
			&& play_time > longest_sound_time
			&& distance_squared - source_distance_squared(sound_in_channel->listener_index, &sound_in_channel->source) < 1.0f)
		{
			best_channel_index = channel_index;
			longest_sound_time = play_time;
		}
	}

	return best_channel_index;
}

static bool sound_preempts_sound(long challenger_sound_index, long champion_sound_index, real challenger_distance_squared)
{
	sound_datum *challenger = sound_get(challenger_sound_index);
	sound_definition *challenger_definition = sound_definition_get(challenger->definition_index);
	sound_datum *champion = sound_get(champion_sound_index);
	sound_definition *champion_definition = sound_definition_get(champion->definition_index);

	match_assert(THIS_FILE, 1791, challenger_sound_index!=champion_sound_index);

	return sound_class_get(challenger_definition->class_index)->priority > sound_class_get(champion_definition->class_index)->priority
		|| (sound_class_get(challenger_definition->class_index)->priority == sound_class_get(champion_definition->class_index)->priority
			&& source_distance_squared(champion->listener_index, &champion->source) > challenger_distance_squared);
}

static bool sound_is_looping(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);

	return TEST_MASK(FLAG(sound->type), k_sound_type_loop_flags);
}

static void refresh_channels(void)
{
	for (short channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		channel_refresh_state(channel_index);
	}
}

static void update_channels(void)
{
	static profile_section profile_section_sound_get_platform_status = { "sound_get_platform_status", NONE, true };
	static profile_section profile_section_sound_calculate_fade = { "sound_calculate_fade", NONE, true };
	static profile_section profile_section_sound_channel_update_spat = { "sound_channel_update_spat", NONE, true };
	static profile_section profile_section_sound_channel_update_loop = { "sound_channel_update_loop", NONE, true };
	static profile_section profile_section_sound_channel_update_impulse = { "sound_channel_update_impulse", NONE, true };

	profile_enter(profile_section_sound_get_platform_status);
	platform_sound_get_status(&g_sound_manager_globals->platform_sound_status);
	profile_exit(profile_section_sound_get_platform_status);

	for (short channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		sound_channel_datum *channel = channel_get(channel_index);

		if (channel->sound_index != NONE)
		{
			sound_datum *sound = sound_get(channel->sound_index);
			real fade;

			profile_enter(profile_section_sound_calculate_fade);
			fade = sound_calculate_fade(channel->sound_index);
			profile_exit(profile_section_sound_calculate_fade);

			match_assert(THIS_FILE, 1931, sound_definition_get(sound->definition_index));

			if (fade == 0.0f && sound->fade_interpolation_end == 0.0f)
			{
				sound_stop(channel->sound_index, _sound_stopped_fade_out);
				channel->sound_index = NONE;
			}
			else if (channel_touch(channel_index))
			{
				profile_enter(profile_section_sound_channel_update_spat);
				channel_update_spatialization(channel_index, &fade);
				profile_exit(profile_section_sound_channel_update_spat);

				if (sound_is_looping(channel->sound_index))
				{
					profile_enter(profile_section_sound_channel_update_loop);
					update_channel_for_looping_sound(channel_index, fade);
					profile_exit(profile_section_sound_channel_update_loop);
				}
				else
				{
					profile_enter(profile_section_sound_channel_update_impulse);
					update_channel_for_impulse_sound(channel_index, fade);
					profile_exit(profile_section_sound_channel_update_impulse);
				}

				if (sound->notify_proc)
				{
					sound->notify_proc(sound->source_identifier, sound->track_data, sound->definition_index, sound->pitch_range_index, channel->playing_permutation, channel->estimated_tick_time);
				}
			}
		}
	}
}

static void update_channel_for_impulse_sound(short channel_index, real fade)
{
	static profile_section profile_section_sound_channel_init_prop = { "sound_channel_init_prop", NONE, true };
	static profile_section profile_section_sound_channel_init = { "sound_channel_init", NONE, true };
	static profile_section profile_section_sound_channel_queue = { "sound_channel_queue", NONE, true };
	static profile_section profile_section_sound_channel_update_prop = { "sound_channel_update_prop", NONE, true };
	static profile_section profile_section_sound_update_impulse_get_next = { "sound_update_impulse_get_next", NONE, true };

	sound_channel_datum *channel = channel_get(channel_index);
	sound_datum *sound = sound_get(channel->sound_index);
	sound_definition *definition = sound_definition_get(sound->definition_index);
	s_sound_channel_properties channel_properties = { 0 };
	real scale = sound->source.scale;
	real gain = sound_scale_value(fade * sound->source.gain * sound_manager_master_gain(definition->class_index), definition->scale_lower_bound.gain, definition->scale_upper_bound.gain, scale);
	sound_pitch_range *range;
	sound_permutation *permutation;

	profile_enter(profile_section_sound_channel_init_prop);
	channel_properties_initialize_from_sound_definition(channel_index, sound->definition_index, &channel_properties);
	profile_exit(profile_section_sound_channel_init_prop);

	range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, sound->pitch_range_index, sound_pitch_range);
	permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, sound->permutation_index, sound_permutation);

	SET_FLAG(channel_properties.source.flags, _platform_sound_source_suppress_default_output_bit, definition->output_effect);
	channel_properties.source.output_effect = definition->output_effect;
	channel_properties.source.hardware_synch_id = NONE;

	if (sound->playing_channel_index == NONE)
	{
		channel_properties.source.gain = gain * permutation->gain * definition->gain;
		channel_properties.source.pitch = sound->pitch * range->runtime_oo_natural_pitch;
		match_assert(THIS_FILE, 1850, sound_permutation_available_to_start(permutation));

		profile_enter(profile_section_sound_channel_init);
		channel_initialize(channel_index, &channel_properties);
		profile_exit(profile_section_sound_channel_init);

		profile_enter(profile_section_sound_channel_queue);
		channel_queue_sound(channel_index, permutation);
		profile_exit(profile_section_sound_channel_queue);

		sound->playing_channel_index = channel_index;
	}
	else if (channel->playing_permutation)
	{
		channel_properties.source.gain = gain * channel->playing_permutation->gain * definition->gain;

		profile_enter(profile_section_sound_channel_update_prop);
		channel_update_properties(channel_index, &channel_properties, true);
		profile_exit(profile_section_sound_channel_update_prop);
	}

	profile_enter(profile_section_sound_update_impulse_get_next);

	if (TEST_FLAG(sound->flags, _sound_waiting_to_play_linked_permutations_bit)
		&& !channel->queued_permutation
		&& sound_permutation_available_to_start(permutation))
	{
		sound_datum_lock(sound);
		channel_queue_sound(channel_index, permutation);
		SET_FLAG(sound->flags, _sound_waiting_to_play_linked_permutations_bit, false);
	}

	if (!TEST_FLAG(sound->flags, _sound_waiting_to_play_linked_permutations_bit))
	{
		short next_permutation_index = permutation->next_permutation_index;

		if (next_permutation_index != NONE)
		{
			SET_FLAG(sound->flags, _sound_waiting_for_cache_bit, true);
			sound_set_playing_permutation(channel->sound_index, sound->definition_index, sound->pitch_range_index, next_permutation_index);
			sound_permutation_make_ready(sound_get_playing_permutation(sound));
			SET_FLAG(sound->flags, _sound_waiting_to_play_linked_permutations_bit, true);
		}
	}

	profile_exit(profile_section_sound_update_impulse_get_next);
}

static bool channel_touch(short channel_index)
{
	bool success = true;
	sound_channel_datum *channel = channel_get(channel_index);
	sound_datum *attached_sound = sound_get(channel->sound_index);

	if (channel->hardware_source_index == NONE
		|| (TEST_FLAG(attached_sound->playback_flags, _sound_playback_3d_bit) && channel->hardware_voice_index == NONE))
	{
		match_assert(THIS_FILE, 1986, channel->hardware_source_index==NONE);
		match_assert(THIS_FILE, 1988, (!TEST_FLAG(attached_sound->playback_flags, _sound_playback_3d_bit) || channel->hardware_voice_index==NONE));

		short new_source_index = NONE;
		short new_voice_index;

		{
			short platform_source_index_first = g_sound_manager_globals->platform_sound_status.source_first_indices[channel->type_index];
			short platform_source_index_last = g_sound_manager_globals->platform_sound_status.source_last_indices[channel->type_index];
			unsigned long const *idle_sources = g_sound_manager_globals->platform_sound_status.sources_by_state[_sound_source_idle];
			short platform_source_index;

			for (platform_source_index = platform_source_index_first; platform_source_index <= platform_source_index_last; platform_source_index++)
			{
				if (BIT_VECTOR_TEST_FLAG(idle_sources, platform_source_index) && !BIT_VECTOR_TEST_FLAG(g_sound_manager_globals->used_sources, platform_source_index))
				{
					new_source_index = platform_source_index;
					break;
				}
			}
		}

		if (new_source_index == NONE)
		{
			success = false;
			error(_error_silent, "can't find free channel of type %d for channel %d", channel->type_index, channel_index);
		}
		else
		{
			new_voice_index = NONE;

			if (TEST_FLAG(attached_sound->playback_flags, _sound_playback_3d_bit))
			{
				unsigned long const *idle_voices = g_sound_manager_globals->platform_sound_status.available_voices;

				for (short voice_index = 0; voice_index < g_sound_manager_globals->voice_count; voice_index++)
				{
					if (BIT_VECTOR_TEST_FLAG(idle_voices, voice_index) && !BIT_VECTOR_TEST_FLAG(g_sound_manager_globals->used_voices, voice_index))
					{
						new_voice_index = voice_index;
						break;
					}
				}
			}

			if (new_voice_index == NONE && TEST_FLAG(attached_sound->playback_flags, _sound_playback_3d_bit))
			{
				success = false;
				error(_error_silent, "can't find free 3d voice for channel %d", channel_index);
			}
			else
			{
				match_assert(THIS_FILE, 2044, new_source_index!=NONE);
				match_assert(THIS_FILE, 2045, new_voice_index!=NONE || !TEST_FLAG(attached_sound->playback_flags, _sound_playback_3d_bit));

				channel->hardware_source_index = new_source_index;
				channel->hardware_voice_index = new_voice_index;
				BIT_VECTOR_SET_FLAG(g_sound_manager_globals->used_sources, channel->hardware_source_index, true);

				if (new_voice_index != NONE)
				{
					BIT_VECTOR_SET_FLAG(g_sound_manager_globals->used_voices, channel->hardware_voice_index, true);
				}

				success = true;
			}
		}
	}

	channel_verify(channel);

	if (!success)
	{
		channel_stop(channel_index);
	}

	return success;
}

static void channel_update_spatialization(short channel_index, real *in_out_fade)
{
	sound_channel_datum *channel = channel_get(channel_index);
	sound_datum *sound = sound_get(channel->sound_index);

	channel->last_update_output_flags = channel->output_flags;
	channel->output_flags = 0;

	switch (sound->source.spatialization_mode)
	{
		case _sound_spatialization_mode_none:
		{
			SET_FLAG(channel->output_flags, _sound_channel_output_first_person_bit, true);
			break;
		}
		case _sound_spatialization_mode_absolute:
		{
			if (TEST_FLAG(sound->playback_flags, _sound_playback_3d_bit))
			{
				sound_location transformed_location;
				sound_listener *listener = listener_get(sound->listener_index);

				match_assert(THIS_FILE, 2097, listener->valid);

				matrix4x3_inverse_transform_point(&listener->matrix, &sound->source.location.position, &transformed_location.position);
				matrix4x3_inverse_transform_normal(&listener->matrix, &sound->source.location.forward, &transformed_location.forward);
				matrix4x3_inverse_transform_vector(&listener->matrix, &sound->source.location.translational_velocity, &transformed_location.translational_velocity);
				scale_vector3d(&transformed_location.translational_velocity, 30.0f, &transformed_location.translational_velocity);
				subtract_vectors3d(&transformed_location.translational_velocity, &listener->velocity, &transformed_location.translational_velocity);
				platform_sound_voice_set_location(channel->hardware_voice_index, true, &transformed_location, sound->source.obstruction, sound->source.occlusion, listener->underwater);
				SET_FLAG(channel->output_flags, _sound_channel_output_3d_bit, true);
			}
			else
			{
				real_point3d position = sound->source.location.position;
				sound_listener *listener = listener_get(sound->listener_index);

				match_assert(THIS_FILE, 2116, listener->valid);

				matrix4x3_inverse_transform_point(&listener->matrix, &sound->source.location.position, &position);

				real minimum_distance = sound_definition_get_minimum_distance(sound->definition_index);
				real maximum_distance = sound_definition_get_maximum_distance(sound->definition_index);
				real distance_fade = 1.0f - (magnitude3d((real_vector3d *)&position) - minimum_distance) / (maximum_distance - minimum_distance);

				distance_fade = PIN(distance_fade, 0.0f, 1.0f);
				*in_out_fade *= distance_fade;
				SET_FLAG(channel->output_flags, _sound_channel_output_first_person_bit, true);
			}

			break;
		}
		case _sound_spatialization_mode_relative:
		{
			if (TEST_FLAG(sound->playback_flags, _sound_playback_3d_bit))
			{
				platform_sound_voice_set_location(channel->hardware_voice_index, false, &sound->source.location, 0.0f, 0.0f, false);
			}
			else
			{
				real_point3d position = sound->source.location.position;
				real minimum_distance = sound_definition_get_minimum_distance(sound->definition_index);
				real maximum_distance = sound_definition_get_maximum_distance(sound->definition_index);
				real distance_fade = 1.0f - (magnitude3d((real_vector3d *)&position) - minimum_distance) / (maximum_distance - minimum_distance);

				distance_fade = PIN(distance_fade, 0.0f, 1.0f);
				*in_out_fade *= distance_fade;
				SET_FLAG(channel->output_flags, _sound_channel_output_first_person_bit, true);
			}

			break;
		}
		default:
		{
			match_warn(THIS_FILE, 2150, false);
		}
	}
}

void channel_queue_sound(short channel_index, sound_permutation *permutation)
{
	static profile_section profile_section_sound_cqs_release = { "sound_cqs_release", NONE, true };
	static profile_section profile_section_sound_cqs_queue_sound = { "sound_cqs_queue_sound", NONE, true };
	static profile_section profile_section_sound_cqs_add_ref = { "sound_cqs_add_ref", NONE, true };

	sound_channel_datum *channel = channel_get(channel_index);

	if (channel->queued_permutation)
	{
		profile_enter(profile_section_sound_cqs_release);
		sound_permutation_release(channel->queued_permutation);
		profile_exit(profile_section_sound_cqs_release);
	}

	profile_enter(profile_section_sound_cqs_queue_sound);
	platform_sound_source_queue_sound(channel->hardware_source_index, permutation);
	profile_exit(profile_section_sound_cqs_queue_sound);

	profile_enter(profile_section_sound_cqs_add_ref);
	sound_permutation_add_reference(permutation);
	profile_exit(profile_section_sound_cqs_add_ref);

	if (channel->playing_permutation)
	{
		channel->queued_permutation = permutation;
	}
	else
	{
		channel->playing_permutation = permutation;
		channel->estimated_tick_time = 0.0f;
	}
}

void channel_properties_initialize_from_sound_definition(short channel_index, long definition_index, s_sound_channel_properties *channel_properties)
{
	sound_channel_datum *channel = channel_get(channel_index);
	sound_definition *definition = sound_definition_get(definition_index);

	channel_properties->source.output_3d_gain = 1.0f;
	channel_properties->source.output_3d_channel_index = channel->hardware_voice_index;
	channel_properties->source.reverb_damping_factor = sound_class_get(definition->class_index)->reverb_damping_factor;
	channel_properties->voice.minimum_distance = sound_definition_get_minimum_distance(definition_index);
	channel_properties->voice.maximum_distance = FLT_MAX;
	channel_properties->voice.inner_cone_angle = definition->inner_cone_angle;
	channel_properties->voice.outer_cone_angle = definition->outer_cone_angle;
	channel_properties->voice.outer_cone_gain = definition->outer_cone_gain;
	channel_properties->voice.reverb_damping_factor = sound_class_get(definition->class_index)->reverb_damping_factor;

	if (sound_class_get(definition->class_index)->speech)
	{
		channel_properties->voice.doppler_factor = 0.0f;
	}
	else
	{
		channel_properties->voice.doppler_factor = 1.0f;
	}
}

void channel_initialize(short channel_index, s_sound_channel_properties const *channel_properties)
{
	sound_channel_datum *channel = channel_get(channel_index);

	match_assert(THIS_FILE, 2225, channel_properties->source.pitch>0.f);

	channel->pitch = channel_properties->source.pitch;
	channel->last_update_output_flags = 0;
	channel->transition_start_time = 0;
	channel->first_person_gain = TEST_FLAG(channel->output_flags, _sound_channel_output_first_person_bit) ? 1.0f : 0.0f;
	channel->output_3d_gain = TEST_FLAG(channel->output_flags, _sound_channel_output_3d_bit) ? 1.0f : 0.0f;
	((s_sound_channel_properties *)channel_properties)->source.first_person_gain = channel->first_person_gain;
	((s_sound_channel_properties *)channel_properties)->source.output_3d_gain = channel->output_3d_gain;
	platform_sound_source_initialize_properties(channel->hardware_source_index, &channel_properties->source);

	if (channel->hardware_voice_index != NONE)
	{
		platform_sound_voice_initialize_properties(channel->hardware_voice_index, &channel_properties->voice);
	}
}

void channel_update_properties(short channel_index, s_sound_channel_properties const *channel_properties, bool gain_only)
{
	sound_channel_datum *channel = channel_get(channel_index);
	long time = system_milliseconds();
	real on_gain;
	real off_gain;

	if (!gain_only)
	{
		match_assert(THIS_FILE, 2266, channel_properties->source.pitch>0.f);
		channel->pitch = channel_properties->source.pitch;
	}

	if (channel->last_update_output_flags && channel->last_update_output_flags != channel->output_flags)
	{
		long time_left = PIN(k_sound_transition_time - time - channel->transition_start_time, 0, k_sound_transition_time);

		channel->transition_start_time = time - time_left;
	}

	on_gain = 1.0f;
	off_gain = 0.0f;

	if (channel->transition_start_time > 0)
	{
		if (time - channel->transition_start_time > k_sound_transition_time)
		{
			channel->transition_start_time = 0;
		}
		else
		{
			on_gain = sound_calculate_fade_value(_sound_fade_mode_crossfade, (real)(time - channel->transition_start_time), (real)k_sound_transition_time);
			off_gain = sound_calculate_fade_value(_sound_fade_mode_crossfade, (real)(time - channel->transition_start_time), -(real)k_sound_transition_time);
		}
	}

	channel->last_update_output_flags = channel->output_flags;
	channel->first_person_gain = TEST_FLAG(channel->output_flags, _sound_channel_output_first_person_bit) ? on_gain : off_gain;
	channel->output_3d_gain = TEST_FLAG(channel->output_flags, _sound_channel_output_3d_bit) ? on_gain : off_gain;
	((s_sound_channel_properties *)channel_properties)->source.first_person_gain = channel->first_person_gain;
	((s_sound_channel_properties *)channel_properties)->source.output_3d_gain = channel->output_3d_gain;
	platform_sound_source_update_properties(channel->hardware_source_index, &channel_properties->source, gain_only);
}

static void channel_refresh_state(short channel_index)
{
	sound_channel_datum *channel = channel_get(channel_index);

	if (channel->hardware_source_index != NONE && channel->playing_permutation)
	{
		short state = platform_sound_source_get_state(channel->hardware_source_index);

		if (state == _sound_source_stopping)
		{
			match_vwarn(THIS_FILE, 2327, false, NULL);
		}

		if (channel->queued_permutation && state < _sound_source_full)
		{
			sound_permutation_release(channel->playing_permutation);

			if (channel->playing_permutation->next_permutation_index == NONE)
			{
				channel->estimated_tick_time = 0.0f;
			}

			channel->playing_permutation = channel->queued_permutation;
			channel->queued_permutation = NULL;

			if (!sound_permutation_available_to_start(channel->playing_permutation))
			{
				match_vwarn(THIS_FILE, 2348, false, NULL);
				state = _sound_source_idle;
			}
		}

		if (channel->playing_permutation && state < _sound_source_playing)
		{
			match_vwarn(THIS_FILE, 2358, !channel->queued_permutation, csprintf(temporary, "sound channel %d is not playing but still has a queued permutation", channel_index));
			sound_permutation_release(channel->playing_permutation);
			channel->playing_permutation = NULL;
		}

		channel->estimated_tick_time += g_sound_manager_globals->ticks_elapsed * channel->pitch;
	}
}

short channel_get_state(short channel_index)
{
	sound_channel_datum *channel = channel_get(channel_index);
	short state = platform_sound_source_get_state(channel->hardware_source_index);

	if (channel->playing_permutation && !sound_permutation_available_to_start(channel->playing_permutation))
	{
		state = _sound_source_idle;
	}

	return state;
}

static void channel_stop(short channel_index)
{
	sound_channel_datum *channel = channel_get(channel_index);

	channel->sound_index = NONE;

	if (channel->queued_permutation)
	{
		sound_permutation_release(channel->queued_permutation);
		channel->queued_permutation = NULL;
	}

	if (channel->playing_permutation)
	{
		sound_permutation_release(channel->playing_permutation);
		channel->playing_permutation = NULL;
	}

	if (channel->hardware_source_index != NONE)
	{
		platform_sound_source_stop(channel->hardware_source_index);
		BIT_VECTOR_SET_FLAG(g_sound_manager_globals->used_sources, channel->hardware_source_index, false);
	}

	if (channel->hardware_voice_index != NONE)
	{
		BIT_VECTOR_SET_FLAG(g_sound_manager_globals->used_voices, channel->hardware_voice_index, false);
	}

	channel->output_flags = 0;
	channel->hardware_source_index = NONE;
	channel->hardware_voice_index = NONE;
}

static void channel_verify(sound_channel_datum const *channel)
{
	if (g_sound_manager_globals->fully_initialized && channel->hardware_source_index != NONE)
	{
		match_warn(THIS_FILE, 2438, platform_sound_source_get_state(channel->hardware_source_index)!=_sound_source_stopping);
	}
}

static real sound_calculate_fade_value(short fade_mode, real time, real time_till_end)
{
	real fade = fabs(time / time_till_end);

	fade = PIN(fade, 0.0f, 1.0f);

	if (time_till_end < 0.0f)
	{
		fade = 1.0f - fade;
	}

	switch (fade_mode)
	{
		case _sound_fade_mode_crossfade:
		{
			fade = pow(fade, 1.0f / sound_fade_exponent);
			break;
		}
	}

	return fade;
}

static real sound_calculate_fade(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);
	real fade = 1.0f;

	if (sound->fade_start_time != sound->fade_stop_time)
	{
		if (sound->fade_start_time == NONE)
		{
			sound->fade_stop_time = MAX(sound->fade_stop_time, 1);
			sound->fade_start_time = g_sound_manager_globals->render_time;
			sound->fade_stop_time += sound->fade_start_time;
		}

		fade = ((real)g_sound_manager_globals->render_time - sound->fade_start_time) / (sound->fade_stop_time - sound->fade_start_time);
		fade = PIN(fade, 0.0f, 1.0f);

		switch (sound->fade_mode)
		{
			case _sound_fade_mode_linear:
			{
				break;
			}
			case _sound_fade_mode_crossfade:
			{
				if (sound->fade_interpolation_end > sound->fade_interpolation_start)
				{
					fade = approximate_square_root(fade);
				}
				else
				{
					fade = 1.0f - approximate_square_root(1.0f - fade);
				}

				break;
			}
			default:
			{
				match_vassert(THIS_FILE, 2505, false, NULL);
			}
		}

		if (fade == 1.0f)
		{
			sound->fade_stop_time = 0;
			sound->fade_start_time = 0;
		}

		fade = (sound->fade_interpolation_end - sound->fade_interpolation_start) * fade + sound->fade_interpolation_start;
	}

	return fade;
}

real limit_pitch(real desired_pitch, real old_pitch, real maximum_bend)
{
	real pitch;

	if (maximum_bend != 0.0f && desired_pitch != old_pitch)
	{
		if (desired_pitch > old_pitch)
		{
			pitch = old_pitch * maximum_bend;
			pitch = MIN(desired_pitch, pitch);
		}
		else
		{
			pitch = old_pitch / maximum_bend;
			pitch = MAX(desired_pitch, pitch);
		}
	}
	else
	{
		pitch = desired_pitch;
	}

	return pitch;
}

void sound_debug_render(void)
{
	platform_sound_debug_render();
}

static void render_debug_sound(long sound_index)
{
	if (debug_sound)
	{
		sound_datum *sound = sound_get(sound_index);
		char printbuffer[512];

		OLD_render_debug_sphere(false, &sound->source.location.position, sound_definition_get_maximum_distance(sound->definition_index), global_real_argb_yellow);
		OLD_render_debug_sphere(false, &sound->source.location.position, sound_definition_get_minimum_distance(sound->definition_index), global_real_argb_red);
		sprintf(printbuffer, "%s|n%f %f", tag_get_name(sound->definition_index), sound->source.obstruction, sound->source.occlusion);
		OLD_render_debug_string_at_point(&sound->source.location.position, printbuffer, global_real_argb_white);
	}
}
