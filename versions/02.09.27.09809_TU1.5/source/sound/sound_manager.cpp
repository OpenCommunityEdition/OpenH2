/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#ifdef OPENH2_NATIVE
/* port: an incomplete channel summary cannot be used for voice selection. */
#include <stdexcept>
#endif
#include "cache/sound_cache.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/terminal.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "render/render_debug.h"
#include "saved_games/game_state_procs.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "sound/game_sound.h"
#include "sound/game_sound_definitions.h"
#include "sound/game_sound_transmission.h"
#include "sound/looping_sound_manager.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_effect_manager.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_events.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_math.h"
#include "sound/sound_playback_controller.h"
#include "sound/sound_preferences.h"
#include "sound/sound_voice_manager.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/text_group.h"
#include "toolbox/misc_helpers.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\sound_manager.cpp"

enum
{
	k_valid_impulse_definition_flags = FLAG(_sound_impulse_playback_flags_valid_bit) | FLAG(_sound_impulse_source_valid_bit)
};

enum e_sound_promotion_result
{
	_sound_promotion_do = 0,
	_sound_promotion_dont_play,
	NUMBER_OF_SOUND_PROMOTION_RESULTS
};

static real const sound_inaudible_fade_out_time = 2.0f;
static real const sound_inaudible_fade_back_in_time = 0.5f;

enum
{
	k_render_sound_class_instance_counts = false
};

/* ---------- types */

typedef c_static_array<s_sound_environment_parameters const *, MAXIMUM_SOUND_VOICES> c_sound_environment_voice_map;

typedef c_static_array<s_sound_environment_parameters const *, MAXIMUM_SOUND_SOURCES> c_sound_environment_source_map;

/* ---------- prototypes */

static void reset_platform_sound_mix(void);
static long sound_impulse_new_internal(long definition_index, long listener_index, s_sound_impulse_definition const *impulse_definition, long promotion_rule_index);
static void sound_permutation_add_reference(s_sound_permutation_chunk *chunk);
static void sound_permutation_release(s_sound_permutation_chunk *chunk);
static void sound_update_time(void);
static bool sound_definition_can_start_new_impulse_sound(long definition_index, s_sound_impulse_definition const *impulse_definition, long *out_listener_index, e_sound_impulse_new_failure_reason *out_failure_reason);
static e_sound_promotion_result sound_definition_promote(long definition_index, long *out_promotion_rule_index);
static void sound_delete(long sound_index);
static long sound_travel_milliseconds(real distance);
static void refresh_listener(bool update_global_listener);
static real source_distance_squared(long listener_index, s_sound_source const *source);
static real source_distance(long listener_index, s_sound_source const *source);
static void refresh_sounds(void);
static bool refresh_sound(long sound_index);
static void prioritize_sounds(void);
static short sound_find_channel(long sound_index, e_sound_event_stop_reason *out_stop_reason);
static short sound_find_best_channel(long sound_index, e_sound_event_stop_reason *out_stop_reason);
static bool sound_preempts_sound(long challenger_sound_index, long champion_sound_index, real challenger_distance_squared);
static bool sound_is_looping(long sound_index);
static void refresh_channels(void);
static void touch_channels(s_game_sound_obstruction_parameters *out_obstruction_parameters, c_sound_environment_voice_map *out_voice_map, c_sound_environment_source_map *out_source_map);
static void update_channel_hardware(c_sound_environment_voice_map const &voice_map, c_sound_environment_source_map const &source_map);
static void update_channels(void);
static void sound_update_fade(long sound_index);
static void update_channel_for_impulse_sound(short channel_index, real_decibel fade_db, s_sound_output_parameters const *channel_output_parameters);
#ifdef DEBUG
static void sound_debug_state(void);
#else
#define sound_debug_state() ((void)0)
#endif
#ifdef DEBUG
static void sounds_debug_sound_cache(c_sound_cache_debugger *debugger);
#else
#define sounds_debug_sound_cache(debugger) ((void)0)
#endif
#ifdef DEBUG
static void channels_debug_sound_cache(c_sound_cache_debugger *debugger);
#else
#define channels_debug_sound_cache(debugger) ((void)0)
#endif
static bool channel_touch(short channel_index);
static void channel_refresh_location(short channel_index, s_sound_environment_parameters const *environment_parameters);
static void channel_update_spatialization(short channel_index, real_decibel *in_out_fade_db, s_sound_output_parameters *out_output_parameters);
static void channel_pause(short channel_index);
static bool channel_can_pause(short channel_index);
static void channel_restore_from_pause(short channel_index);
static void channel_refresh_state(short channel_index);
static void channel_stop(short channel_index);
static real_decibel sound_calculate_fade_db_value(short fade_mode, real time, real time_till_end);
static void render_debug_sound(long sound_index);
static void source_get_position(long listener_index, s_sound_source const *source, real_point3d *position);
static real sound_source_calculate_distance_rolloff_factor_direct(s_sound_source const *source, long definition_index, real distance);
static real sound_source_calculate_distance_rolloff_factor(s_sound_source const *source, long definition_index, real_point3d const *local_position);
static real sound_source_calculate_location_rolloff_factor(s_sound_source const *source, long definition_index, real_point3d const *local_position, real_vector3d const *local_forward);
static void sound_class_add_instance(long class_index);
static void sound_class_reset_instances(void);
inline bool sound_valid_for_channel(s_cache_file_sound_definition const *definition, short channel_type);

/* ---------- globals */

real sound_global_room_gain = 1.0f;

bool debug_sound_manager_channels = false;
bool debug_speaker_output_rms = false;
bool debug_speaker_output_peak = false;
bool debug_sound_reverb = false;
bool debug_sound_channels = false;
bool debug_looping_sound = false;
bool debug_sound = false;
bool debug_sound_sources = false;
bool loud_dialog_hack = false;

static long g_sound_class_instance_counts[NUMBER_OF_SOUND_CLASSES] = { 0 };
static long g_sound_manager_reference_count = 0;
sound_channel_datum *g_sound_channels = NULL;
s_data_array *g_sound_data = NULL;
s_sound_manager_globals *g_sound_manager_globals = NULL;

bool debug_sound_channel_overflow = false;
bool debug_sound_listeners = false;
bool debug_sound_impulse_spam = false;

/* ---------- inline code */

inline bool sound_valid_for_channel(s_cache_file_sound_definition const *definition, short channel_type)
{
	bool valid = true;

	if (definition->encoding != channel_type)
	{
		valid = false;
	}

	return valid;
}

/* ---------- code */

sound_channel_datum *channel_get(short index)
{
	match_assert(THIS_FILE, 203, index>=0 && index<g_sound_manager_globals->channel_count);

	return &g_sound_channels[index];
}

s_sound_listener *listener_get_internal(long user_index)
{
	match_assert(THIS_FILE, 210, user_index>=0 && user_index<k_number_of_users);

	return &g_sound_manager_globals->listeners[user_index];
}

s_sound_listener const *sound_manager_try_and_get_default_listener(void)
{
	s_sound_listener const *listener = NULL;

	if (players_first_active_user() != NONE)
	{
		listener = sound_manager_get_listener(players_first_active_user());
	}

	if (listener && !listener->valid)
	{
		listener = NULL;
	}

	return listener;
}

s_sound_listener const *sound_manager_get_listener(long user_index)
{
	return listener_get_internal(user_index);
}

void sound_initialize(void)
{
	match_assert(THIS_FILE, 280, g_sound_manager_reference_count>=0);

	if (g_sound_manager_reference_count == 0)
	{
		s_sound_preferences const *preferences;

		match_assert(THIS_FILE, 284, !g_sound_manager_globals);

		g_sound_manager_globals = (s_sound_manager_globals *)runtime_state_malloc("sound\tmanager\tglobals", NULL, sizeof(s_sound_manager_globals));
		match_assert(THIS_FILE, 289, g_sound_manager_globals);

		csmemset(g_sound_manager_globals, 0, sizeof(s_sound_manager_globals));
		g_sound_manager_globals->active = true;
		g_sound_manager_globals->recursion_lock = false;

		read_sound_preferences(&preferences);
		sound_cache_new();

		g_sound_manager_globals->active_reverbs[0].sound_environment_index = NONE;
		g_sound_manager_globals->active_reverbs[0].azimuth_image.start_angle = 0.0f;
		g_sound_manager_globals->active_reverbs[0].azimuth_image.end_angle = 2.0f * _pi;
		g_sound_manager_globals->active_reverbs[1].sound_environment_index = NONE;
		g_sound_manager_globals->active_reverbs[1].azimuth_image.start_angle = 0.0f;
		g_sound_manager_globals->active_reverbs[1].azimuth_image.end_angle = 0.0f;

		if (shell_application_type() != _shell_application_tool)
		{
			match_assert(THIS_FILE, 306, g_sound_data==NULL);

			g_sound_data = runtime_state_data_new("sound sources", MAXIMUM_SOUNDS_PER_MAP, sizeof(sound_datum));
			g_sound_channels = (sound_channel_datum *)runtime_state_malloc("sound manager globals", NULL, MAXIMUM_SOUND_SOURCES * sizeof(sound_channel_datum));

			if (g_sound_data && g_sound_channels)
			{
				data_make_valid(g_sound_data);
				csmemset(g_sound_channels, 0, MAXIMUM_SOUND_SOURCES * sizeof(sound_channel_datum));

				if (sound_playback_controllers_initialize()
					&& looping_sound_initialize()
					&& sound_effect_manager_initialize()
					&& sound_voice_manager_initialize(preferences)
					&& platform_sound_initialize(preferences))
				{
					short channel_index = 0;
					short type_index;

					system_debug_memory_internal("after sound platform initialize", THIS_FILE, 325);

					g_sound_manager_globals->used_sources.fill(MAXIMUM_SOUND_SOURCES, 0);
					g_sound_manager_globals->used_voices.fill(MAXIMUM_SOUND_VOICES, 0);

					for (type_index = 0; type_index < k_number_of_sound_channel_source_types; type_index++)
					{
						short type_channel_count;

						g_sound_manager_globals->channel_count += preferences->virtual_source_counts[type_index];
						match_assert(THIS_FILE, 335, g_sound_manager_globals->channel_count<=MAXIMUM_SOUND_SOURCES);

						for (type_channel_count = 0; type_channel_count < preferences->virtual_source_counts[type_index]; type_channel_count++)
						{
							sound_channel_datum *channel = channel_get(channel_index++);

							channel->sound_index = NONE;
							channel->type_index = (e_sound_channel_type)type_index;
							channel->output_flags.clear();
							channel->last_update_output_flags.clear();
							channel->hardware_source_index = NONE;
							channel->hardware_voice_index = NONE;
							channel->managed_voice_index = NONE;
							channel->playing_permutation = NULL;
							channel->queued_permutation = NULL;
							channel->paused = false;
						}
					}

					g_sound_manager_globals->voice_count = preferences->physical_3d_voice_count;
					g_sound_manager_globals->fully_initialized = true;
				}
			}
		}
	}

	g_sound_manager_reference_count++;
}

void sound_dispose(void)
{
	match_assert(THIS_FILE, 369, g_sound_manager_reference_count>0);

	if (--g_sound_manager_reference_count == 0)
	{
		sound_cache_delete();
		platform_sound_dispose();
		sound_effect_manager_dispose();
		sound_voice_manager_dispose();
		looping_sound_dispose();
		sound_playback_controllers_dispose();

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
}

void sound_initialize_for_new_map(void)
{
	cache_file_sound_definitions_initialize_for_new_map();

	g_sound_manager_globals->game_fade_scale = 1.0f;
	g_sound_manager_globals->game_active = true;
	g_sound_manager_globals->system_render_time = system_milliseconds();
	g_sound_manager_globals->render_time = 0;
	g_sound_manager_globals->active_ducker_type = _sound_class_ducker_none;
	g_sound_manager_globals->last_ducker_type = _sound_class_ducker_none;
	g_sound_manager_globals->active_reverbs[0].reverb_gain = 0.0f;
	g_sound_manager_globals->active_reverbs[0].sound_environment_index = NONE;
	g_sound_manager_globals->active_reverbs[0].azimuth_image.start_angle = 0.0f;
	g_sound_manager_globals->active_reverbs[0].azimuth_image.end_angle = 2.0f * _pi;
	g_sound_manager_globals->active_reverbs[1].reverb_gain = 0.0f;
	g_sound_manager_globals->active_reverbs[1].sound_environment_index = NONE;
	g_sound_manager_globals->active_reverbs[1].azimuth_image.start_angle = 0.0f;
	g_sound_manager_globals->active_reverbs[1].azimuth_image.end_angle = 0.0f;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		s_sound_listener *listener = listener_get_internal(user_index);

		listener->valid = false;
	}

	reset_platform_sound_mix();
	platform_sound_reset();
	platform_sound_codec_set_memory_size(game_is_ui_shell());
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

	sound_stop_all(0);
	g_sound_manager_globals->game_active = false;
	sound_voice_manager_dispose_from_old_map();
	sound_effect_manager_dispose_from_old_map();
	looping_sound_dispose_from_old_map();
	sound_playback_controllers_dispose_from_old_map();

	if (g_sound_manager_globals->fully_initialized)
	{
		sound_debug_state();
	}

	cache_file_sound_definitions_dispose_from_old_map();
	platform_sound_reset();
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
				location location;

				scenario_location_from_point(&location, &sound->source.location.position);
				sound->source.location.game_location = location;
			}
		}

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			s_sound_listener *listener = listener_get_internal(user_index);

			if (listener->valid)
			{
				listener->leaf_index = scenario_leaf_index_from_point(&listener->matrix.position);
				listener->cluster_index = scenario_cluster_index_from_leaf_index(listener->leaf_index);
			}
		}

		sound_voice_manager_initialize_for_new_structure_bsp();
		looping_sound_initialize_for_new_structure_bsp();
	}
}

void sound_dispose_from_old_structure_bsp(void)
{
}

bool sound_is_active(void)
{
	return g_sound_manager_globals->fully_initialized && g_sound_manager_globals->active && g_sound_manager_globals->game_active;
}

void sound_pause(e_sound_pause_state new_state)
{
	bool paused = new_state == _sound_pause_state_pausing;

	if (paused != g_sound_manager_globals->paused)
	{
		g_sound_manager_globals->recursion_lock = true;
		g_sound_manager_globals->paused = paused;

		switch (new_state)
		{
			case _sound_pause_state_pausing:
			{
				for (long channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
				{
					channel_pause((short)channel_index);
				}

				platform_sound_pause();
				break;
			}
			case _sound_pause_state_resuming:
			{
				for (long channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
				{
					channel_restore_from_pause((short)channel_index);
				}

				sound_playback_controllers_synch_playback(true);
				platform_sound_unpause();
				g_sound_manager_globals->system_render_time = system_milliseconds();
				break;
			}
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

void sound_update_frame(void)
{
	g_sound_manager_globals->sound_completed_frame = true;
}

void sound_render(void)
{
	static profile_section profile_section_sound_render = { "sound_render", NONE, true };
	static profile_section profile_section_sound_debug_state_begin = { "sound_debug_state_begin", NONE, true };
	static profile_section profile_section_sound_begin_scene = { "sound_begin_scene", NONE, true };
	static profile_section profile_section_sound_get_platform_status = { "sound_get_platform_status", NONE, true };
	static profile_section profile_section_sound_render_update = { "sound_render_update", NONE, true };
	static profile_section profile_section_sound_update_time = { "sound_update_time", NONE, true };
	static profile_section profile_section_sound_classes_update = { "sound_classes_update", NONE, true };
	static profile_section profile_section_sound_refresh_listener = { "sound_refresh_listener", NONE, true };
	static profile_section profile_section_sound_update_controllers = { "sound_update_controllers", NONE, true };
	static profile_section profile_section_sound_process_loops = { "sound_process_loops", NONE, true };
	static profile_section profile_section_sound_refresh_channels = { "sound_refresh_channels", NONE, true };
	static profile_section profile_section_sound_refresh_sounds = { "sound_refresh_sounds", NONE, true };
	static profile_section profile_section_sound_prioritize_sounds = { "sound_prioritize_sounds", NONE, true };
	static profile_section profile_section_sound_touch_channels = { "sound_touch_channels", NONE, true };
	static profile_section profile_section_sound_calc_transmission = { "sound_calc_transmission", NONE, true };
	static profile_section profile_section_sound_update_channel_hardware = { "sound_update_channel_hardware", NONE, true };
	static profile_section profile_section_sound_update_channels = { "sound_update_channels", NONE, true };
	static profile_section profile_section_sound_end_scene = { "sound_end_scene", NONE, true };
	static profile_section profile_section_sound_synch_controllers = { "sound_update_controllers", NONE, true };
	static profile_section profile_section_sound_debug_state_end = { "sound_debug_state_end", NONE, true };
	static profile_section profile_section_sound_cache_idle = { "sound_cache_idle", NONE, true };

	c_profile_attribute_scoped profile_overview_sound_scope(_profile_system_frame, _profile_frame_subsystem_sound);

	profile_enter(profile_section_sound_render);
	collision_log_begin_period(_collision_period_sound_frame);

	if (sound_is_active())
	{
		g_sound_manager_globals->recursion_lock = true;

		profile_enter(profile_section_sound_debug_state_begin);
		sound_debug_state();
		profile_exit(profile_section_sound_debug_state_begin);

		profile_enter(profile_section_sound_begin_scene);
		platform_sound_begin_scene();
		profile_exit(profile_section_sound_begin_scene);

		if (g_sound_manager_globals->game_active)
		{
			if (g_sound_manager_globals->paused && !game_time_get_paused())
			{
				sound_pause(_sound_pause_state_resuming);
			}

			profile_enter(profile_section_sound_get_platform_status);
			platform_sound_get_status(&g_sound_manager_globals->platform_sound_status);
			profile_exit(profile_section_sound_get_platform_status);

			{
				c_profile_section_scoped profile_scope_sound_render_update(&profile_section_sound_render_update);

				if (!g_sound_manager_globals->paused)
				{
					profile_enter(profile_section_sound_update_time);
					sound_update_time();
					profile_exit(profile_section_sound_update_time);
				}

				profile_enter(profile_section_sound_classes_update);
				sound_classes_update(g_sound_manager_globals->seconds_elapsed);
				profile_exit(profile_section_sound_classes_update);

				profile_enter(profile_section_sound_refresh_listener);
				refresh_listener(true);
				profile_exit(profile_section_sound_refresh_listener);

				profile_enter(profile_section_sound_update_controllers);
				sound_playback_controllers_update();
				profile_exit(profile_section_sound_update_controllers);

				profile_enter(profile_section_sound_process_loops);
				process_looping_sounds(g_sound_manager_globals->sound_completed_frame);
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
			}

			{
				s_game_sound_obstruction_parameters obstruction_parameters;
				c_sound_environment_voice_map sound_environment_voice_map;
				c_sound_environment_source_map sound_environment_source_map;

				sound_environment_voice_map.set_all(NULL);
				sound_environment_source_map.set_all(NULL);

				profile_enter(profile_section_sound_touch_channels);
				touch_channels(&obstruction_parameters, &sound_environment_voice_map, &sound_environment_source_map);
				profile_exit(profile_section_sound_touch_channels);

				for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
				{
					profile_enter(profile_section_sound_calc_transmission);
					game_sound_calculate_obstruction(user_index, &obstruction_parameters);
					profile_exit(profile_section_sound_calc_transmission);
				}

				profile_enter(profile_section_sound_update_channel_hardware);
				update_channel_hardware(sound_environment_voice_map, sound_environment_source_map);
				profile_exit(profile_section_sound_update_channel_hardware);
			}

			profile_enter(profile_section_sound_update_channels);
			update_channels();
			profile_exit(profile_section_sound_update_channels);

			if (g_sound_manager_globals->sound_completed_frame)
			{
				g_sound_manager_globals->flip_flop += 1;
			}
		}

		profile_enter(profile_section_sound_end_scene);
		platform_sound_end_scene();
		profile_exit(profile_section_sound_end_scene);

		profile_enter(profile_section_sound_synch_controllers);
		sound_playback_controllers_synch_playback(false);
		profile_exit(profile_section_sound_synch_controllers);

		profile_enter(profile_section_sound_debug_state_end);
		sound_debug_state();
		profile_exit(profile_section_sound_debug_state_end);

		g_sound_manager_globals->sound_completed_frame = false;
		g_sound_manager_globals->recursion_lock = false;
	}

	profile_enter(profile_section_sound_cache_idle);
	sound_cache_idle();
	profile_exit(profile_section_sound_cache_idle);

	collision_log_end_period();
	profile_exit(profile_section_sound_render);
}

void sound_idle(void)
{
	long milliseconds_elapsed = system_milliseconds() - sound_render_time();

	if (game_in_progress() && milliseconds_elapsed > game_tick_length() * 1000.0f)
	{
		g_sound_manager_globals->idling = true;

		if (!g_sound_manager_globals->recursion_lock)
		{
			g_sound_manager_globals->recursion_lock = true;

			if (sound_is_active())
			{
				sound_debug_state();
				platform_sound_begin_scene();
				sound_update_time();
				refresh_channels();
				update_channels();
				platform_sound_end_scene();
				sound_debug_state();
			}

			sound_cache_idle();
			g_sound_manager_globals->recursion_lock = false;
		}

		g_sound_manager_globals->idling = false;
	}
}

unsigned long sound_render_time(void)
{
	return g_sound_manager_globals->system_render_time;
}

static void reset_platform_sound_mix(void)
{
	s_sound_globals_definition const *sound_globals = scenario_get_game_globals()->sound_globals.count ? TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->sound_globals, 0, s_sound_globals_definition) : NULL;

	if (sound_globals->sound_mix_reference.index != NONE)
	{
		s_sound_mix_configuration_definition const *sound_mix = (s_sound_mix_configuration_definition const *)tag_get(SOUND_MIX_DEFINITION_TAG, sound_globals->sound_mix_reference.index);

		platform_sound_set_global_mixes(&sound_mix->surround_sound_mix.first_person_mix, &sound_mix->surround_sound_mix.ambient_mix, &sound_mix->global_mix);

		g_sound_manager_globals->game_fade_delay = sound_mix->global_mix.game_fade_delay;
		g_sound_manager_globals->game_fade_out_time = sound_mix->global_mix.game_fade_out_time;
		g_sound_manager_globals->game_fade_in_time = sound_mix->global_mix.game_fade_in_time;
	}
}

bool sound_permutation_available_to_start(s_sound_permutation_chunk *chunk)
{
	return sound_cache_sound_loaded(chunk);
}

bool sound_make_permutation_ready(sound_datum *sound)
{
	s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(sound_pitch_range_get_permutation(sound_definition_get_pitch_range(sound_definition_get(sound->definition_index), sound->pitch_range_index), sound->permutation_index), sound->chunk_index);
	unsigned long cache_entry_flags = sound_cache_sound_request(sound->definition_index, chunk);

	if (TEST_BIT(cache_entry_flags, _sound_cache_entry_available_bit) || TEST_BIT(cache_entry_flags, _sound_cache_entry_loading_bit))
	{
		sound_datum_lock(sound);
	}

	return TEST_BIT(cache_entry_flags, _sound_cache_entry_available_bit);
}

void scripted_sound_predict(long definition_index)
{
	if (definition_index != NONE)
	{
		s_cache_file_sound_definition *sound = sound_definition_get(definition_index);

		if (sound_definition_get_pitch_range_count(sound))
		{
			s_cache_file_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, 0);

			if (sound_pitch_range_get_permutation_count(pitch_range))
			{
				s_cache_file_sound_permutation *first_permutation = sound_pitch_range_get_permutation(pitch_range, 0);
				s_sound_permutation_chunk *first_chunk = sound_permutation_get_chunk(first_permutation, 0);

				sound_cache_sound_request(definition_index, first_chunk);
			}
		}
	}
}

static void sound_permutation_add_reference(s_sound_permutation_chunk *chunk)
{
	bool added_reference = sound_cache_sound_add_reference(chunk);

	match_assert(THIS_FILE, 837, added_reference);
}

long sound_impulse_new(long definition_index, s_sound_impulse_definition const *impulse_definition, e_sound_impulse_new_failure_reason *out_failure_reason)
{
	long listener_index;
	real_vector3d forward;

	match_assert(THIS_FILE, 887, g_sound_manager_globals->game_active);
	match_assert(THIS_FILE, 893, impulse_definition->source.spatialization_mode==_sound_spatialization_mode_none || valid_real_normal3d(game_sound_dequantize_normal3d(impulse_definition->source.location.quantized_forward, &forward)));

	long sound_index = NONE;

	if (sound_is_active())
	{
		if (sound_definition_can_start_new_impulse_sound(definition_index, impulse_definition, &listener_index, out_failure_reason))
		{
			long promotion_rule_index;

			e_sound_promotion_result promotion = sound_definition_promote(definition_index, &promotion_rule_index);

			switch (promotion)
			{
				case _sound_promotion_do:
				{
					sound_index = sound_impulse_new_internal(definition_index, listener_index, impulse_definition, promotion_rule_index);

					if (out_failure_reason && sound_index == NONE)
					{
						*out_failure_reason = _sound_impulse_datum_new_failed;
					}

					break;
				}
				default:
				{
					sound_index = NONE;

					if (out_failure_reason)
					{
						*out_failure_reason = _sound_impulse_promotion_suppressed;
					}

					break;
				}
			}
		}
	}

	return sound_index;
}

static long sound_impulse_new_internal(long definition_index, long listener_index, s_sound_impulse_definition const *impulse_definition, long promotion_rule_index)
{
	match_assert(THIS_FILE, 941, (impulse_definition->valid_flags&k_valid_impulse_definition_flags)==k_valid_impulse_definition_flags);

	s_cache_file_sound_definition *definition = sound_definition_get(definition_index);
	real_decibel sound_gain_db = sound_definition_random_gain_db(definition) + (TEST_BIT(impulse_definition->valid_flags, _sound_impulse_additional_gain_valid_bit) ? impulse_definition->additional_gain_db : k_maximum_sound_gain_db);
	real_decibel true_gain_db = sound_gain_db + sound_definition_map_gain_db(definition, impulse_definition->source.gain_db, impulse_definition->source.scale);
	long sound_index = NONE;

	if (true_gain_db > k_minimum_sound_gain_db)
	{
		platform_sound_postprocess_sound_impulse_definition(definition_index, (s_sound_impulse_definition *)impulse_definition);

		sound_index = datum_new(g_sound_data);
	match_assert(THIS_FILE, 959, listener_index>=0 && listener_index<k_number_of_users);

		if (sound_index != NONE)
		{
			sound_datum *sound = sound_get(sound_index);
			long travel_milliseconds = sound_travel_milliseconds(source_distance(listener_index, &impulse_definition->source));

			sound->type = _sound_impulse;
			sound->playing_channel_index = NONE;
			sound->playback_flags = (unsigned short)impulse_definition->sound_playback_flags;
			sound->listener_index = (char)listener_index;
			sound->pitch = sound_definition_random_pitch(definition);
			sound->gain_db = sound_gain_db;
			sound->random_seed = get_local_random_seed();
			sound->flags.set_unsafe((unsigned short)(TEST_BIT(impulse_definition->valid_flags, _sound_impulse_internal_flags_valid_bit) ? impulse_definition->sound_internal_flags : 0));
			sound->source_identifier = TEST_BIT(impulse_definition->valid_flags, _sound_impulse_identifier_valid_bit) ? impulse_definition->source_identifier : NONE;
			sound->source = impulse_definition->source;

			if (TEST_BIT(definition->flags, _sound_definition_never_obstruct_bit))
			{
				sound->source.flags.set(_sound_source_dont_obstruct_bit, true);
			}

			if (sound_class_get(definition->class_index)->ignore_object_obstruction())
			{
				sound->source.flags.set(_sound_source_dont_obstruct_with_objects_bit, true);
			}

			sound->override_voice_index = (char)(TEST_BIT(impulse_definition->valid_flags, _sound_impulse_override_voice_index_valid_bit) ? impulse_definition->override_voice_index : NONE);
			sound->override_speaker_index = TEST_BIT(impulse_definition->valid_flags, _sound_impulse_override_speaker_index_valid_bit) ? impulse_definition->override_speaker_index : NONE;
			sound->playback_designator = TEST_BIT(impulse_definition->valid_flags, _sound_impulse_playback_designator_valid_bit) ? impulse_definition->playback_designator : NONE;

			if (TEST_BIT(impulse_definition->valid_flags, _sound_impulse_controller_valid_bit))
			{
				sound->playback_controller_index = sound_playback_controller_find_add_reference(impulse_definition->controller_identifier);

				if (sound->playback_controller_index != NONE)
				{
					c_sound_playback_controller *controller = sound_playback_controller_get(sound->playback_controller_index);

					controller->add_synch_count(1);
				}
			}
			else
			{
				sound->playback_controller_index = NONE;
			}

			sound->controller_synch_id = NONE;

			if (TEST_BIT(impulse_definition->valid_flags, _sound_impulse_tracking_valid_bit))
			{
				match_assert(THIS_FILE, 1026, impulse_definition->sound_tracker);
				match_assert(THIS_FILE, 1027, sound->track_data);
				match_assert(THIS_FILE, 1028, impulse_definition->track_data_size <= sizeof(sound->track_data));

				sound->tracker = impulse_definition->sound_tracker;

				long track_data_size = MIN(impulse_definition->track_data_size, sizeof(sound->track_data));
				csmemcpy(sound->track_data, impulse_definition->track_data, track_data_size);
			}
			else
			{
				sound->tracker = NULL;
			}

			if (TEST_BIT(impulse_definition->valid_flags, _sound_impulse_pitch_range_and_permutation_valid_bit))
			{
				sound_set_playing_permutation(sound_index, definition_index, impulse_definition->override_pitch_range_index, impulse_definition->override_permutation_index, 0);
			}
			else
			{
				short new_pitch_range_index = promotion_rule_index != NONE
					? sound_definition_get_pitch_range_from_promotion_index(definition, promotion_rule_index)
					: sound_definition_find_pitch_range_by_pitch(definition, sound_definition_map_pitch(definition, sound->pitch, impulse_definition->source.scale), NONE);
				short new_permutation_index = sound_definition_next_permutation(definition, new_pitch_range_index);

				sound_set_playing_permutation(sound_index, definition_index, new_pitch_range_index, new_permutation_index, 0);
			}

			sound->promotion_rule_index = (char)promotion_rule_index;
			sound->fade_lower_time = sound->fade_upper_time = 0;

			if (travel_milliseconds > 100
				&& !sound->source.flags.test(_sound_source_radioize_hack_bit)
				&& !sound->source.flags.test(_sound_source_always_use_speakers_bit))
			{
				sound->start_time = g_sound_manager_globals->render_time + travel_milliseconds;
				sound->flags.set(_sound_delayed_bit, true);
			}
			else
			{
				sound->start_time = g_sound_manager_globals->render_time;
			}

			sound_make_permutation_ready(sound);

			if (sound_class_debug_get(definition->class_index)->dump_to_console)
			{
				char const *sound_tag_path = tag_get_name(definition_index);
				char const *sound_temp_name = tag_name_strip_path(sound_tag_path);
				char const *sound_output_name = path_add_parent_directory(sound_tag_path, sound_temp_name);
				char const *sound_permutation_name = string_id_get_string_const(sound_permutation_get_name(sound_pitch_range_get_permutation(sound_definition_get_pitch_range(sound_definition_get(sound->definition_index), sound->pitch_range_index), sound->permutation_index)));

				error(_error_category_sound, _error_delayed, "%d: playing %s: %s:%s", game_time_get(), sound_class_names[definition->class_index], sound_tag_path, sound_permutation_name);
				terminal_printf(global_real_argb_salmon, "playing %s: %s:%s", sound_class_names[definition->class_index], sound_output_name, sound_permutation_name);
			}
		}
		else
		{
			error(_error_category_sound, _error_silent, "ran out of sounds... what the fuck???");
		}
	}

	return sound_index;
}

void sound_stop_impulse(long sound_index)
{
	if (datum_try_and_get(g_sound_data, sound_index))
	{
		sound_datum *sound = sound_get(sound_index);

		if (sound->type == _sound_impulse)
		{
			if (sound->tracker && sound->tracker->on_scripted_stop_proc)
			{
				sound->tracker->on_scripted_stop_proc(sound->source_identifier, sound_index);
			}

			sound_start_fade(_sound_fade_mode_linear, _sound_fade_out_stopped, 0.3f, NONE, sound_index);
		}
	}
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

void sound_manager_prepare_for_tag_reload(void)
{
	sound_stop_all(0);
}

void sound_manager_handle_tag_reload(void)
{
	reset_platform_sound_mix();
}

void sound_stop_all_impulse(void)
{
	if (g_sound_manager_globals->fully_initialized)
	{
		sound_effect_manager_stop_all();

		for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
		{
			sound_datum *sound = sound_get(sound_index);

			if (sound->type == _sound_impulse)
			{
				sound_stop(sound_index, _sound_stopped_all);
			}
		}
	}
}

void sound_stop_all(long game_state_proc_flags)
{
	bool restored_from_scripting = TEST_BIT(game_state_proc_flags, _restored_by_scripting_bit);
	bool keep_playing_cinematic_outros = TEST_BIT(game_state_proc_flags, _keep_playing_cinematic_outros_bit);

	if (!restored_from_scripting)
	{
		sound_pause(_sound_pause_state_stopping);
	}

	if (g_sound_manager_globals->fully_initialized)
	{
		sound_effect_manager_stop_all();

		for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
		{
			sound_datum *sound = sound_get(sound_index);
			bool stop_sound = true;

			if (restored_from_scripting)
			{
				long class_index = sound_definition_get(sound->definition_index)->class_index;

				if (sound_class_is_music((short)class_index))
				{
					if (class_index == _sound_class_cinematic_music)
					{
						stop_sound = !keep_playing_cinematic_outros;
					}
					else
					{
						stop_sound = false;
					}
				}
				else if (sound_is_looping(sound_index) && sound_class_get((short)class_index)->stereo_playback_type == _sound_class_stereo_ambient)
				{
					stop_sound = false;
				}
			}

			if (stop_sound)
			{
				sound_stop(sound_index, _sound_stopped_all);
			}
			else
			{
				sound->start_time = NONE;
			}
		}

		if (!restored_from_scripting)
		{
			platform_sound_flush();
			match_assert(THIS_FILE, 1248, g_sound_data->actual_count==0);
		}
		else
		{
			sound_idle();
		}
	}

	g_sound_manager_globals->system_render_time = system_milliseconds();
	g_sound_manager_globals->render_time = 0;
	g_sound_manager_globals->active_ducker_type = _sound_class_ducker_none;
	g_sound_manager_globals->last_ducker_type = _sound_class_ducker_none;
	game_sound_reset_scripted_dialog_timer();

	if (!restored_from_scripting)
	{
		looping_sound_manager_reset();
	}
}

void sound_manager_set_sound_environment(s_sound_manager_environment const *new_environment)
{
	match_assert(THIS_FILE, 1277, new_environment);

	c_static_flags<k_number_of_simultaneous_sound_environments> used_reverbs;

	used_reverbs.clear();

	for (long new_index = 0; new_index < k_number_of_simultaneous_sound_environments; new_index++)
	{
		s_sound_manager_reverb const *new_reverb = &new_environment->reverbs[new_index];

		if (new_reverb->sound_environment_index != NONE)
		{
			long best_index = NONE;

			for (long active_index = 0; active_index < k_number_of_simultaneous_sound_environments; active_index++)
			{
				s_sound_manager_reverb *active_reverb = &g_sound_manager_globals->active_reverbs[active_index];

				if (!used_reverbs.test(active_index))
				{
					if (active_reverb->sound_environment_index == new_reverb->sound_environment_index)
					{
						best_index = active_index;
						break;
					}
					else if (active_reverb->reverb_gain <= 0.001f)
					{
						best_index = active_index;
					}
				}
			}

			if (best_index != NONE)
			{
				real speed = g_sound_manager_globals->seconds_elapsed / MAX(new_reverb->interpolation_time, 0.001f);
				s_sound_manager_reverb *reverb = &g_sound_manager_globals->active_reverbs[best_index];

				if (reverb->reverb_gain <= 0.001f)
				{
					reverb->azimuth_image.start_angle = new_reverb->azimuth_image.start_angle;
					reverb->azimuth_image.end_angle = new_reverb->azimuth_image.end_angle;
				}
				else
				{
					real angular_speed = speed * _pi;

					interpolate_scalar(&reverb->azimuth_image.start_angle, new_reverb->azimuth_image.start_angle, angular_speed);
					interpolate_scalar(&reverb->azimuth_image.end_angle, new_reverb->azimuth_image.end_angle, angular_speed);
				}

				interpolate_scalar(&reverb->azimuth_image.gain_fraction, new_reverb->azimuth_image.gain_fraction, speed);
				interpolate_scalar(&reverb->azimuth_image.pitch_factor, new_reverb->azimuth_image.pitch_factor, speed);
				interpolate_scalar(&reverb->reverb_gain, 1.0f, speed);
				reverb->interpolation_time = new_reverb->interpolation_time;
				reverb->sound_environment_index = new_reverb->sound_environment_index;
				used_reverbs.set(best_index, true);
			}
		}
	}

	for (long reverb_index = 0; reverb_index < k_number_of_simultaneous_sound_environments; reverb_index++)
	{
		if (!used_reverbs.test(reverb_index))
		{
			s_sound_manager_reverb *reverb = &g_sound_manager_globals->active_reverbs[reverb_index];

			real speed = g_sound_manager_globals->seconds_elapsed / MAX(reverb->interpolation_time, 0.001f);

			interpolate_scalar(&reverb->reverb_gain, 0.0f, speed);
		}
	}
}

void sound_manager_set_global_environment(s_sound_global_environment_parameters const *global_environment)
{
	match_assert(THIS_FILE, 1356, global_environment);

	platform_sound_set_global_environment_parameters(global_environment);
}

void sound_datum_lock(sound_datum *sound)
{
	if (!sound->flags.test(_sound_cached_bit))
	{
		sound->flags.set(_sound_cached_bit, true);
		sound_permutation_add_reference(sound_permutation_get_chunk(sound_pitch_range_get_permutation(sound_definition_get_pitch_range(sound_definition_get(sound->definition_index), sound->pitch_range_index), sound->permutation_index), sound->chunk_index));
	}
}

void sound_datum_unlock(sound_datum *sound)
{
	if (sound->flags.test(_sound_cached_bit))
	{
		sound_permutation_release(sound_permutation_get_chunk(sound_pitch_range_get_permutation(sound_definition_get_pitch_range(sound_definition_get(sound->definition_index), sound->pitch_range_index), sound->permutation_index), sound->chunk_index));
		sound->flags.set(_sound_cached_bit, false);
	}
}

static void sound_permutation_release(s_sound_permutation_chunk *chunk)
{
	sound_cache_sound_finished(chunk);
}

static void sound_update_time(void)
{
	unsigned long time = system_milliseconds();
	long time_delta = time - g_sound_manager_globals->system_render_time;

	g_sound_manager_globals->seconds_elapsed = time_delta / 1000.0f;
	g_sound_manager_globals->system_render_time = time;
	g_sound_manager_globals->render_time += time_delta;
	g_sound_manager_globals->active_ducker_time += ((real)time_delta) / 1000.0f;
	g_sound_manager_globals->last_ducker_inactive_time += ((real)time_delta) / 1000.0f;

	if (game_in_progress() && game_is_campaign())
	{
		if (game_is_lost())
		{
			if (g_sound_manager_globals->game_fade_timer == NONE)
			{
				g_sound_manager_globals->game_fade_timer = (long)(1000.0f * g_sound_manager_globals->game_fade_delay);
			}

			if (g_sound_manager_globals->game_fade_timer > 0)
			{
				g_sound_manager_globals->game_fade_timer = MAX(g_sound_manager_globals->game_fade_timer - time_delta, 0);
			}

			if (g_sound_manager_globals->game_fade_timer == 0)
			{
				real fade_out_speed = g_sound_manager_globals->seconds_elapsed / FLOOR(g_sound_manager_globals->game_fade_out_time, k_valid_real_epsilon);

				interpolate_scalar(&g_sound_manager_globals->game_fade_scale, 0.0f, fade_out_speed);
			}
		}
		else if (!main_events_pending())
		{
			real fade_in_speed = g_sound_manager_globals->seconds_elapsed / FLOOR(g_sound_manager_globals->game_fade_in_time, k_valid_real_epsilon);

			interpolate_scalar(&g_sound_manager_globals->game_fade_scale, 1.0f, fade_in_speed);
			g_sound_manager_globals->game_fade_timer = NONE;
		}
	}
	else
	{
		g_sound_manager_globals->game_fade_scale = 1.0f;
	}
}

bool sound_definition_is_playable(long definition_index, s_sound_source const *source)
{
	s_cache_file_sound_definition *definition = sound_definition_get(definition_index);

	return sound_definition_is_valid(definition_index)
		&& sound_definition_get_pitch_range_count(definition) != 0
		&& sound_pitch_range_get_permutation_count(sound_definition_get_pitch_range(definition, 0)) != 0
		&& (!sound_class_debug_get(definition->class_index)->disabled
			|| source->flags.test(_sound_source_override_sound_class_disabled_bit));
}

bool sound_definition_is_valid(long definition_index)
{
	s_cache_file_sound_definition const *definition = sound_definition_get(definition_index);

	return (definition->compression == _sound_compression_xbox_adpcm && definition->encoding != _sound_encoding_codec)
		|| (definition->encoding == _sound_encoding_codec && platform_sound_codec_available());
}

static bool sound_definition_can_start_new_impulse_sound(long definition_index, s_sound_impulse_definition const *impulse_definition, long *out_listener_index, e_sound_impulse_new_failure_reason *out_failure_reason)
{
	bool can_play = false;

	match_assert(THIS_FILE, 1473, out_listener_index);

	s_sound_source const *source = &impulse_definition->source;
	e_sound_impulse_new_failure_reason reason = _sound_impulse_unknown;

	if (sound_is_active() && sound_definition_is_valid(definition_index))
	{
		s_cache_file_sound_definition const *definition = sound_definition_get(definition_index);

		reason = _sound_impulse_skipped;
		if (_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 1487) > sound_definition_skip_fraction(definition, source->scale))
		{
			reason = _sound_impulse_silent;
			if (sound_definition_is_playable(definition_index, source))
			{
				real maximum_distance = sound_source_get_maximum_distance(source, definition_index);
				real closest_distance;

				*out_listener_index = source_audible(source, maximum_distance, &closest_distance);
				if (*out_listener_index != NONE)
				{
					real distance_attenuation = sound_source_calculate_distance_rolloff_factor_direct(source, definition_index, closest_distance);
					real_decibel relative_gain_db = real_gain_to_decibels(distance_attenuation)
						+ sound_definition_map_gain_db(definition, source->gain_db, source->scale)
						+ sound_definition_get_playback_parameters(definition)->gain_base_db;

					if (source->flags.test(_sound_source_always_use_speakers_bit)
						|| source->flags.test(_sound_source_radioize_hack_bit)
						|| relative_gain_db > k_minimum_sound_gain_db)
					{
						reason = _sound_impulse_no_failure;
						can_play = true;
					}
				}
			}
		}
	}

	if (out_failure_reason)
	{
		*out_failure_reason = reason;
	}

	return can_play;
}

void sound_start_fade(short mode, sound_event_fade_reason reason, real seconds, long fade_in_sound_index, long fade_out_sound_index)
{
	match_assert(THIS_FILE, 1538, mode==_sound_fade_mode_linear || mode==_sound_fade_mode_crossfade);
	match_assert(THIS_FILE, 1539, seconds>=0.f);
	match_assert(THIS_FILE, 1540, fade_in_sound_index!=NONE || fade_out_sound_index!=NONE);

	if (fade_in_sound_index != NONE)
	{
		sound_datum *sound = sound_get(fade_in_sound_index);

		if (sound->flags.test(_sound_fading_bit))
		{
			sound->fade_db_reference = sound_calculate_fade_db(fade_in_sound_index);
		}
		else
		{
			sound->fade_db_reference = k_minimum_sound_gain_db;
		}
		sound->fade_mode = mode;
		sound->fade_lower_time = NONE;
		sound->fade_upper_time = (long)(1000.0f * seconds);
		sound->flags.set(_sound_fading_bit, true);
	}

	if (fade_out_sound_index != NONE)
	{
		sound_datum *sound = sound_get(fade_out_sound_index);

		sound->fade_db_reference = sound_calculate_fade_db(fade_out_sound_index);
		sound->fade_mode = mode;
		sound->fade_lower_time = (long)(1000.0f * seconds);
		sound->fade_upper_time = NONE;
		sound->flags.set(_sound_fading_bit, true);
	}
}

static e_sound_promotion_result sound_definition_promote(long definition_index, long *out_promotion_rule_index)
{
	e_sound_promotion_result result = _sound_promotion_do;
	s_cache_file_sound_definition *definition = sound_definition_get(definition_index);

	match_assert(THIS_FILE, 1599, out_promotion_rule_index);

	s_sound_promotion_parameters *promotion = sound_definition_try_and_get_promotion_parameters(definition);

	if (promotion)
	{
		match_assert(THIS_FILE, 1607, promotion->runtime_active_promotion_index==NONE || IN_RANGE(promotion->runtime_active_promotion_index, 0, promotion->rules.count-1));

		if (promotion->runtime_suppression_timeout <= g_sound_manager_globals->render_time)
		{
			promotion->runtime_active_promotion_index = NONE;
			promotion->runtime_suppression_timeout = 0;
		}

		long current_promotion_rule_index;
		long time_since_last_promotion_check = g_sound_manager_globals->render_time - promotion->runtime_last_promotion_time;

		for (long promotion_timer_index = 0; promotion_timer_index < promotion->runtime_timers.count; promotion_timer_index++)
		{
			long *promotion_timer = TAG_BLOCK_GET_ELEMENT(&promotion->runtime_timers, promotion_timer_index, long);

			*promotion_timer -= time_since_last_promotion_check;
			*promotion_timer = FLOOR(*promotion_timer, 0);
		}

		for (current_promotion_rule_index = 0; current_promotion_rule_index < promotion->rules.count; )
		{
			long *promotion_timer = TAG_BLOCK_GET_ELEMENT(&promotion->runtime_timers, current_promotion_rule_index, long);
			s_sound_promotion_rule const *promotion_rule = TAG_BLOCK_GET_ELEMENT(&promotion->rules, current_promotion_rule_index, s_sound_promotion_rule);

			*promotion_timer += promotion_rule->impulse_promotion_time;
			if (promotion_rule->maximum_playing_count > 0
				&& *promotion_timer >= promotion_rule->promotion_rollover_time
				&& current_promotion_rule_index < promotion->rules.count - 1)
			{
				*promotion_timer = 0;
				current_promotion_rule_index++;
			}
			else
			{
				break;
			}
		}

		*out_promotion_rule_index = current_promotion_rule_index;

		result = current_promotion_rule_index <= promotion->runtime_active_promotion_index
			&& g_sound_manager_globals->render_time < promotion->runtime_suppression_timeout
			? _sound_promotion_dont_play
			: _sound_promotion_do;

		{
			s_sound_promotion_rule const *promotion_rule = TAG_BLOCK_GET_ELEMENT(&promotion->rules, current_promotion_rule_index, s_sound_promotion_rule);

			if (current_promotion_rule_index >= promotion->runtime_active_promotion_index && result == _sound_promotion_do)
			{
				promotion->runtime_active_promotion_index = current_promotion_rule_index;
				promotion->runtime_suppression_timeout = (long)(g_sound_manager_globals->render_time + promotion_rule->playback_suppression_time * 1000.0f);
			}
		}

		promotion->runtime_last_promotion_time = g_sound_manager_globals->render_time;
	}
	else
	{
		*out_promotion_rule_index = NONE;
	}

	return result;
}

real_decibel sound_manager_master_gain_db(short class_index)
{
	real_decibel gain_db = sound_class_get_gain_db(class_index);

	if (sound_class_get_ducker_enabled(class_index))
	{
		sound_class_definition const *sound_class = sound_class_get(class_index);

		if (g_sound_manager_globals->last_ducker_type != _sound_class_ducker_none
			&& g_sound_manager_globals->active_ducker_type == g_sound_manager_globals->last_ducker_type)
		{
			s_sound_class_ducker const *active_ducker = &sound_class->duckers[g_sound_manager_globals->active_ducker_type];
			real original_dt = g_sound_manager_globals->active_ducker_time - g_sound_manager_globals->last_ducker_inactive_time;

			if (original_dt > active_ducker->sustain_time)
			{
				if (active_ducker->fade_in_time >= 0.001f)
				{
					if (active_ducker->fade_out_time >= 0.001f && active_ducker->sustain_time + active_ducker->fade_out_time > original_dt)
					{
						real relative_dt = original_dt - active_ducker->sustain_time;
						real adjusted_dt = active_ducker->fade_out_time * relative_dt / active_ducker->fade_in_time;
						real_decibel ducker_db = real_decibel_interpolate(_sound_gain_scale_linear, k_maximum_sound_gain_db, active_ducker->gain_db, MIN(1.0f, (g_sound_manager_globals->active_ducker_time - original_dt + adjusted_dt) / active_ducker->fade_in_time));

						gain_db += ducker_db;
					}
					else
					{
						real_decibel ducker_db = real_decibel_interpolate(_sound_gain_scale_linear, k_maximum_sound_gain_db, active_ducker->gain_db, MIN(1.0f, (g_sound_manager_globals->active_ducker_time - original_dt) / active_ducker->fade_in_time));

						gain_db += ducker_db;
					}
				}
			}
			else
			{
				real_decibel ducker_db = active_ducker->gain_db;

				gain_db += ducker_db;
			}
		}
		else
		{
			if (g_sound_manager_globals->last_ducker_type != _sound_class_ducker_none)
			{
				s_sound_class_ducker const *last_ducker = &sound_class->duckers[g_sound_manager_globals->last_ducker_type];

				if (last_ducker->fade_out_time >= 0.001f)
				{
					/* an original bug: the parentheses around the subtraction are missing, so the fade always takes one second and not fade_out_time */
					real_decibel ducker_db = real_decibel_interpolate(_sound_gain_scale_linear, last_ducker->gain_db, k_maximum_sound_gain_db, PIN(g_sound_manager_globals->last_ducker_inactive_time - last_ducker->sustain_time / last_ducker->fade_out_time, 0.0f, 1.0f));

					gain_db += ducker_db;
				}
			}

			if (g_sound_manager_globals->active_ducker_type != _sound_class_ducker_none)
			{
				s_sound_class_ducker const *active_ducker = &sound_class->duckers[g_sound_manager_globals->active_ducker_type];

				if (active_ducker->fade_in_time >= 0.001f)
				{
					real_decibel ducker_db = real_decibel_interpolate(_sound_gain_scale_linear, k_maximum_sound_gain_db, active_ducker->gain_db, MIN(1.0f, g_sound_manager_globals->active_ducker_time / active_ducker->fade_in_time));

					gain_db += ducker_db;
				}
			}
		}
	}

	return gain_db;
}

void sound_manager_set_ducker(e_sound_class_ducker new_ducker_type)
{
	if (new_ducker_type != g_sound_manager_globals->active_ducker_type)
	{
		if (new_ducker_type != _sound_class_ducker_none && new_ducker_type == g_sound_manager_globals->last_ducker_type)
		{
			g_sound_manager_globals->active_ducker_type = g_sound_manager_globals->last_ducker_type;
			g_sound_manager_globals->active_ducker_time = g_sound_manager_globals->last_ducker_inactive_time;
			g_sound_manager_globals->last_ducker_inactive_time = 0.0f;
		}
		else
		{
			g_sound_manager_globals->last_ducker_type = g_sound_manager_globals->active_ducker_type;
			g_sound_manager_globals->active_ducker_type = new_ducker_type;
			g_sound_manager_globals->last_ducker_inactive_time = 0.0f;
			g_sound_manager_globals->active_ducker_time = 0.0f;
		}
	}
}

void sound_stop(long sound_index, e_sound_event_stop_reason reason)
{
	sound_datum *sound = sound_get(sound_index);

	sound_manager_event_fire(
		sound->definition_index,
		sound_pitch_range_get_permutation(sound_definition_get_pitch_range(sound_definition_get(sound->definition_index), sound->pitch_range_index), sound->permutation_index),
		sound->chunk_index,
		_sound_event_stopped,
		reason);

	if (sound->playing_channel_index != NONE)
	{
		channel_stop(sound->playing_channel_index);
		sound->playing_channel_index = NONE;
	}

	sound_datum_unlock(sound);

	if (sound->tracker && sound->tracker->on_stop_proc)
	{
		sound->tracker->on_stop_proc(sound->source_identifier, sound_index, reason);
	}

	sound_delete(sound_index);
}

static void sound_delete(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);

	match_assert(THIS_FILE, 1836, sound->playing_channel_index==NONE);

	if (sound->playback_controller_index != NONE)
	{
		c_sound_playback_controller *controller = sound_playback_controller_get(sound->playback_controller_index);

		if (sound->controller_synch_id == NONE)
		{
			controller->synchronized_sound_ready(NONE);
		}
		sound_playback_controller_release_reference(sound->playback_controller_index);
	}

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
			s_sound_listener *listener = listener_get_internal(user_index);
			bool was_valid = listener->valid;

			if (players_user_is_active(user_index))
			{
				long unit_index = USER_GET_UNIT_INDEX(user_index);
				short player_perspective = director_get_perspective(user_index);
				real_vector3d listener_forward;
				real_vector3d listener_up;
				real_point3d listener_position;
				real_vector3d listener_velocity;
				location listener_location;

				if (unit_index != NONE && first_person_spatialization(user_index))
				{
					unit_datum const *unit = unit_get(unit_index);
					s_observer_result const *camera = observer_get_camera(user_index);

					if (unit->object.parent_object_index != NONE
						&& unit->unit.parent_seat_index != NONE
						&& player_perspective != _director_perspective_first_person)
					{
						unit_datum const *parent_unit = unit_get(unit->object.parent_object_index);
						unit_definition const *parent_definition = unit_definition_get(parent_unit->definition_index);
						unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&parent_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);
						real_point3d head_position;
						real_quaternion rotation;

						unit_get_head_position(unit_index, &head_position);
						listener_position.x = interpolate_linear(camera->position.x, head_position.x, seat->listener_interpolation_fraction);
						listener_position.y = interpolate_linear(camera->position.y, head_position.y, seat->listener_interpolation_fraction);
						listener_position.z = interpolate_linear(camera->position.z, head_position.z, seat->listener_interpolation_fraction);

						quaternion_from_unit_vectors(&rotation, &camera->forward, &unit->unit.desired_looking_vector);
						quaternions_interpolate_and_normalize(global_identity_quaternion, &rotation, seat->listener_interpolation_fraction, &rotation);
						quaternion_transform_point(&rotation, (real_point3d const *)&camera->forward, (real_point3d *)&listener_forward);
						quaternion_transform_point(&rotation, (real_point3d const *)&camera->up, (real_point3d *)&listener_up);
						object_get_velocities(unit_index, &listener_velocity, NULL);

						scenario_location_from_point(&listener_location, &listener_position);
						if (listener_location.cluster_index == NONE)
						{
							listener_location = camera->location;
						}
					}
					else
					{
						listener_forward = camera->forward;
						listener_up = camera->up;
						listener_position = camera->position;
						listener_velocity = camera->velocity;
						listener_location = camera->location;
					}
				}
				else
				{
					s_observer_result const *camera = observer_get_camera(user_index);

					match_assert(THIS_FILE, 1936, camera);

					listener_forward = camera->forward;
					listener_up = camera->up;
					listener_position = camera->position;
					listener_velocity = camera->velocity;
					listener_location = camera->location;
				}

				listener->valid = true;
				listener->underwater = scenario_location_underwater(&listener_location, &listener_position, NULL);
				matrix4x3_from_point_and_vectors(&listener->matrix, &listener_position, &listener_forward, &listener_up);
				matrix4x3_inverse_transform_vector(&listener->matrix, &listener_velocity, &listener->velocity);
				listener->leaf_index = listener_location.leaf_index;
				listener->cluster_index = listener_location.cluster_index;
			}
			else
			{
				listener->valid = was_valid;
				listener->leaf_index = NONE;
				listener->cluster_index = NONE;
			}
		}

		if (update_global_listener)
		{
			c_static_array<s_platform_sound_listener_reverb, k_number_of_simultaneous_sound_environments> listener_reverbs;
			platform_sound_listener_properties default_listener;

			for (long reverb_index = 0; reverb_index < k_number_of_simultaneous_sound_environments; reverb_index++)
			{
				listener_reverbs[reverb_index].reverb_settings = g_sound_manager_globals->active_reverbs[reverb_index].sound_environment_index == NONE
					? &default_sound_environment
					: sound_environment_get(g_sound_manager_globals->active_reverbs[reverb_index].sound_environment_index);
				listener_reverbs[reverb_index].azimuth_image = g_sound_manager_globals->active_reverbs[reverb_index].azimuth_image;
				listener_reverbs[reverb_index].gain = g_sound_manager_globals->active_reverbs[reverb_index].reverb_gain;
			}

			default_listener.forward = *global_forward3d;
			default_listener.up = *global_up3d;
			default_listener.position = *global_origin3d;
			default_listener.translational_velocity = *global_zero_vector3d;
			default_listener.reverb_count = listener_reverbs.get_count();
			default_listener.reverbs = listener_reverbs.get_elements();
			platform_sound_listener_set_properties(&default_listener);
		}
	}
}

long source_audible(s_sound_source const *source, real maximum_distance, real *out_closest_distance)
{
	long best_listener_index = NONE;
	real minimum_distance = k_real_max;

	if (source->spatialization_mode != _sound_spatialization_mode_absolute)
	{
		best_listener_index = players_first_active_user();
		minimum_distance = 0.0f;
	}
	else
	{
		real minimum_distance_squared = k_real_max;

		for (long listener_index = 0; listener_index < k_number_of_users; listener_index++)
		{
			s_sound_listener const *listener = sound_manager_get_listener(listener_index);

			if (listener->valid)
			{
				real distance_squared = source_distance_squared(listener_index, source);

				if (distance_squared < minimum_distance_squared)
				{
					best_listener_index = listener_index;
					minimum_distance_squared = distance_squared;
				}
			}
		}

		minimum_distance = square_root(minimum_distance_squared);

		{
			real occlusion_multiplier = minimum_distance / maximum_distance;

			if (sound_occluded_simply(best_listener_index, source, occlusion_multiplier))
			{
				best_listener_index = NONE;
			}
		}

		if (!source->flags.test(_sound_source_radioize_hack_bit) && !source->flags.test(_sound_source_always_use_speakers_bit))
		{
			if (minimum_distance_squared > maximum_distance * maximum_distance)
			{
				best_listener_index = NONE;
				minimum_distance = k_real_max;
			}
		}
		else if (best_listener_index == NONE)
		{
			best_listener_index = players_first_active_user();
		}
	}

	match_assert(THIS_FILE, 2058, best_listener_index==NONE || (best_listener_index>=0 && best_listener_index<k_number_of_users));

	if (out_closest_distance)
	{
		*out_closest_distance = minimum_distance;
	}

	return best_listener_index;
}

static void source_get_position(long listener_index, s_sound_source const *source, real_point3d *position)
{
	match_assert(THIS_FILE, 2072, source);
	match_assert(THIS_FILE, 2073, position);

	s_sound_listener const *listener = sound_manager_get_listener(listener_index);
		match_assert(THIS_FILE, 2076, listener->valid);

	switch (source->spatialization_mode)
	{
	case _sound_spatialization_mode_none:
		*position = listener->matrix.origin;
		break;

	case _sound_spatialization_mode_relative:
		matrix4x3_transform_point(&listener->matrix, &source->location.position, position);
		break;

	case _sound_spatialization_mode_absolute:
		switch (source->volume_type)
		{
		case _sound_volume_sphere:
			*position = source->location.position;
			break;

		case _sound_volume_cylinder:
			*position = source->location.position;
			position->z = listener->matrix.origin.z;
			break;

		default:
		match_unreachable(THIS_FILE, 2101);
			break;
		}
		break;

	default:
		match_unreachable(THIS_FILE, 2106);
		break;
	}
}

static real source_distance_squared(long listener_index, s_sound_source const *source)
{
	real distance_squared = 0.0f;

	switch (source->spatialization_mode)
	{
	case _sound_spatialization_mode_none:
		distance_squared = 0.0f;
		break;
	case _sound_spatialization_mode_relative:
		distance_squared = magnitude3d((real_vector3d const *)&source->location.position);
		break;
	case _sound_spatialization_mode_absolute:
	{
		s_sound_listener const *listener = sound_manager_get_listener(listener_index);

		match_assert(THIS_FILE, 2131, listener->valid);

		switch (source->volume_type)
		{
		case _sound_volume_sphere:
			distance_squared = distance_squared3d(&source->location.position, &listener->matrix.position);
			break;
		case _sound_volume_cylinder:
			if (IN_RANGE(listener->matrix.position.z - source->location.position.z, 0.0f, source->cylinder_height))
			{
				distance_squared = distance_squared2d((real_point2d const *)&listener->matrix.position, (real_point2d const *)&source->location.position);
			}
			else
			{
				distance_squared = k_real_max;
			}
			break;
		default:
		match_unreachable(THIS_FILE, 2151);
		}
		break;
	}
	default:
		match_unreachable(THIS_FILE, 2156);
	}

	return distance_squared;
}

static real source_distance(long listener_index, s_sound_source const *source)
{
	return square_root(source_distance_squared(listener_index, source));
}

bool sound_is_fading_out(long sound_index)
{
	sound_datum const *sound = sound_get(sound_index);

	return sound->flags.test(_sound_fading_bit) && sound->fade_lower_time > sound->fade_upper_time;
}

bool sound_track_and_update(long sound_index, s_sound_tracker const *tracker, c_sound_datum_flags *out_sound_flags)
{
	match_assert(THIS_FILE, 2184, tracker);

	sound_datum *sound = sound_get(sound_index);
	bool continue_playing = true;
	s_cache_file_sound_definition const *definition = sound_definition_get(sound->definition_index);

	if (tracker)
	{
		if (tracker->track_proc(sound->source_identifier, sound->definition_index, sound->track_data, &sound->source))
		{
			continue_playing = true;
		}
		else
		{
			continue_playing = !sound_is_looping(sound_index) && !sound_class_get(definition->class_index)->stops_when_attached_to_object();
			out_sound_flags->set(_sound_stop_tracking_bit, true);
		}
	}

	return continue_playing;
}

static bool refresh_sound(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);
	bool continue_playing = true;

	match_assert(THIS_FILE, 2219, sound->playing_channel_index==NONE || channel_get(sound->playing_channel_index)->sound_index==sound_index);

	if (!sound->flags.test(_sound_delayed_bit)
		&& !sound->flags.test(_sound_stop_tracking_bit)
		&& sound->tracker
		&& sound->tracker->track_proc
		&& (sound->start_time < g_sound_manager_globals->render_time || g_sound_manager_globals->paused))
	{
		continue_playing = sound_track_and_update(sound_index, sound->tracker, &sound->flags);
	}

	return continue_playing;
}

static void refresh_sounds(void)
{
	for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
	{
		sound_datum *sound = sound_get(sound_index);
		s_cache_file_sound_definition *definition = sound_definition_get(sound->definition_index);
		s_sound_promotion_parameters const *promotion = sound_definition_try_and_get_promotion_parameters(definition);

		if (sound->playing_channel_index != NONE && channel_get(sound->playing_channel_index)->paused)
		{
		}
		else if (sound->flags.test(_sound_playing_bit)
			&& sound->flags.test(_sound_finished_streaming_bit)
			&& channel_get_state(sound->playing_channel_index) == _sound_source_idle)
		{
			sound_stop(sound_index, _sound_stopped_ended);
		}
		else if (promotion
			&& sound->promotion_rule_index != NONE
			&& sound->promotion_rule_index < promotion->runtime_active_promotion_index
			&& sound->start_time == promotion->runtime_last_promotion_time
			&& sound->start_time < promotion->runtime_suppression_timeout)
		{
			sound_stop(sound_index, _sound_stopped_promotion_suppressed);
		}
		else if (!refresh_sound(sound_index))
		{
			sound_stop(sound_index, _sound_stopped_inaudible);
		}
		else
		{
			if (TEST_BIT(definition->flags, _sound_definition_never_obstruct_bit))
			{
				sound->source.flags.set(_sound_source_dont_obstruct_bit, true);
			}

			long listener_index = source_audible(&sound->source, sound_source_get_maximum_distance(&sound->source, sound->definition_index), NULL);

			if (listener_index == NONE)
			{
				if (!sound->flags.test(_sound_inaudible_bit))
				{
					sound_start_fade(_sound_fade_mode_linear, _sound_fade_out_inaudible, sound_inaudible_fade_out_time, NONE, sound_index);
					sound->flags.set(_sound_inaudible_bit, true);
				}
			}
			else
			{
	match_assert(THIS_FILE, 2306, listener_index>=0 && listener_index<k_number_of_users);

				sound->listener_index = (char)listener_index;
				if (sound->flags.test(_sound_inaudible_bit))
				{
					sound_start_fade(_sound_fade_mode_linear, _sound_fade_in_audible_again, sound_inaudible_fade_back_in_time, sound_index, NONE);
					sound->flags.set(_sound_inaudible_bit, false);
				}
			}
		}
	}
}

static void prioritize_sounds(void)
{
	for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
	{
		sound_datum *sound = sound_get(sound_index);

		if (sound->start_time <= g_sound_manager_globals->render_time)
		{
			if (sound_update_readiness(sound_index))
			{
				e_sound_event_stop_reason reason;
				short channel_index = sound_find_channel(sound_index, &reason);

				if (channel_index != NONE)
				{
					sound_channel_datum *channel = channel_get(channel_index);

					if (channel->sound_index != sound_index)
					{
						match_assert(THIS_FILE, 2357, sound_valid_for_channel(sound_definition_get(sound->definition_index), channel->type_index));

						if (channel->sound_index != NONE)
						{
							sound_stop(channel->sound_index, reason);
							channel_stop(channel_index);
						}

						channel->sound_index = sound_index;
						sound->start_time = g_sound_manager_globals->render_time;
						sound->playing_channel_index = channel_index;
					}
					else
					{
						match_assert(THIS_FILE, 2379, sound->playing_channel_index==channel_index);
					}

					if (!sound->flags.test(_sound_stop_tracking_bit) && sound->tracker && sound->tracker->notify_channel_proc)
					{
						sound->tracker->notify_channel_proc(sound->source_identifier, sound->definition_index, sound_index, sound->track_data);
					}
				}
				else
				{
					sound_stop(sound_index, _sound_stopped_no_free_channel);
				}
			}
			else if (sound->playing_channel_index == NONE)
			{
				s_cache_file_sound_definition *definition = sound_definition_get(sound->definition_index);
				short cache_miss_mode = sound->flags.test(_sound_force_postponement_bit)
					? _sound_cache_miss_mode_postpone
					: sound_class_get(definition->class_index)->cache_miss_mode;

				switch (cache_miss_mode)
				{
				case _sound_cache_miss_mode_discard:
				{
					s_cache_file_sound_pitch_range *range = sound_definition_get_pitch_range(definition, sound->pitch_range_index);

					if (!sound_class_get(definition->class_index)->is_deterministic()
						&& range->get_discarded_permutation_index(definition) == NONE)
					{
						range->set_discarded_permutation_index(definition, sound->permutation_index);
					}
					sound_stop(sound_index, _sound_stopped_not_cached);
					break;
				}
				case _sound_cache_miss_mode_postpone:
					break;
				default:
		match_warn(THIS_FILE, 2439, 0);
				}
			}
		}
		else
		{
			match_assert(THIS_FILE, 2449, sound->flags.test(_sound_delayed_bit) || sound_class_get(sound_definition_get(sound->definition_index)->class_index)->cache_miss_mode==_sound_cache_miss_mode_postpone);
		}
	}
}

void sound_channel_summary_build(sound_channel_summary *summary, long sound_index)
{
	sound_datum const *sound = sound_get(sound_index);
	s_cache_file_sound_definition const *definition = sound_definition_get(sound->definition_index);
	short channel_index;

	summary->like_source_any_other_sound_started_playing_this_tick = false;
	summary->like_definition_count = 0;
	summary->like_source_count = 0;
	summary->maximum_instance_count = sound_class_get(definition->class_index)->maximum_number_per_definition;
	summary->maximum_source_instance_count = sound_class_get(definition->class_index)->maximum_number_per_object;

#ifdef OPENH2_NATIVE
	/* port: bound both limits by their corresponding summary arrays. */
	if (summary->maximum_instance_count < 0 || summary->maximum_instance_count > NUMBEROF(summary->like_definition_channels) ||
		summary->maximum_source_instance_count < 0 || summary->maximum_source_instance_count > NUMBEROF(summary->like_source_channels))
		throw std::runtime_error("Invalid sound instance limit");
#endif
	match_assert(THIS_FILE, 2470, summary->maximum_source_instance_count<=MAXIMUM_SOUND_INSTANCES_PER_DEFINITION);
	match_assert(THIS_FILE, 2471, summary->maximum_instance_count<=MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION);

	for (channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		sound_channel_datum const *channel = channel_get(channel_index);

		if (channel->sound_index != NONE && channel->sound_index != sound_index)
		{
			sound_datum const *other_sound = sound_get(channel->sound_index);

			if (sound_valid_for_channel(definition, channel->type_index) && sound->definition_index == other_sound->definition_index)
			{
#ifdef OPENH2_NATIVE
				/* port: check the live channels before appending to the summary. */
				if (summary->like_definition_count >= NUMBEROF(summary->like_definition_channels))
					throw std::runtime_error("Too many sound instances");
#endif
				match_assert(THIS_FILE, 2487, summary->like_definition_count<summary->maximum_instance_count);
				summary->like_definition_channels[summary->like_definition_count++] = channel_index;

				if (sound->source_identifier != NONE
					&& other_sound->source_identifier != NONE
					&& sound->tracker == other_sound->tracker
					&& (sound->source_identifier == other_sound->source_identifier
						|| (sound->tracker->identifiers_are_equivalent
							&& sound->tracker->identifiers_are_equivalent(sound->source_identifier, sound->track_data, other_sound->source_identifier, other_sound->track_data))))
				{
#ifdef OPENH2_NATIVE
					/* port: source matches have their own channel list. */
					if (summary->like_source_count >= NUMBEROF(summary->like_source_channels))
						throw std::runtime_error("Too many sound instances for source");
#endif
					match_assert(THIS_FILE, 2497, summary->like_source_count<summary->maximum_source_instance_count);
					summary->like_source_channels[summary->like_source_count++] = channel_index;

					if (g_sound_manager_globals->render_time == other_sound->start_time)
					{
						summary->like_source_any_other_sound_started_playing_this_tick = true;
					}
				}
			}
		}
	}
}

void sound_set_playing_permutation(long sound_index, long new_definition_index, short new_range_index, short new_permutation_index, short new_chunk_index)
{
	sound_datum *sound = sound_get(sound_index);

	sound_datum_unlock(sound);

	sound->definition_index = new_definition_index;
	sound->pitch_range_index = (char)new_range_index;
	sound->permutation_index = (char)new_permutation_index;
	sound->chunk_index = new_chunk_index;
}

bool sound_update_readiness(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);
	bool ready = false;

	if (sound_make_permutation_ready(sound))
	{
		ready = true;
	}

	return ready;
}

static short sound_find_channel(long sound_index, e_sound_event_stop_reason *out_stop_reason)
{
	sound_datum *sound = sound_get(sound_index);

	match_assert(THIS_FILE, 2571, out_stop_reason);

	*out_stop_reason = _sound_stopped_unknown;

	if (sound->playing_channel_index != NONE)
	{
		match_assert(THIS_FILE, 2578, channel_get(sound->playing_channel_index)->sound_index==sound_index);

		return sound->playing_channel_index;
	}

	if (sound_class_get(sound_definition_get(sound->definition_index)->class_index)->is_speech() && sound->source_identifier != NONE)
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
					&& sound_class_get(sound_definition_get(other_sound->definition_index)->class_index)->is_speech())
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
	else if (sound_definition_get(sound->definition_index)->class_index == _sound_class_test)
	{
		return sound_find_best_channel(sound_index, out_stop_reason);
	}
	else
	{
		sound_channel_summary summary;

		sound_channel_summary_build(&summary, sound_index);

		if (summary.like_source_any_other_sound_started_playing_this_tick)
		{
			*out_stop_reason = _sound_stopped_too_many_same_attached_to_object;

			return NONE;
		}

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

static short sound_find_best_channel(long sound_index, e_sound_event_stop_reason *out_stop_reason)
{
	short best_channel_index = NONE;
	sound_datum *sound = sound_get(sound_index);
	s_cache_file_sound_definition *definition = sound_definition_get(sound->definition_index);
	real best_distance_squared;
	short channel_index;
	long best_sound_index = NONE;
	real sound_distance_squared = source_distance_squared(sound->listener_index, &sound->source);

	match_assert(THIS_FILE, 2697, out_stop_reason);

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
	s_cache_file_sound_definition *definition = sound_definition_get(sound->definition_index);
	long longest_sound_time = 0;
	short best_channel_index = NONE;

	for (short channel_index_index = 0; channel_index_index < channel_count; channel_index_index++)
	{
		short channel_index = channel_indices[channel_index_index];
		sound_datum *sound_in_channel = sound_get(channel_get(channel_index)->sound_index);
		long play_time = g_sound_manager_globals->render_time - sound_in_channel->start_time;

		if ((play_time >= sound_class_get(definition->class_index)->preemption_time && play_time > longest_sound_time)
			|| sound->promotion_rule_index > sound_in_channel->promotion_rule_index)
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
	s_cache_file_sound_definition *challenger_definition = sound_definition_get(challenger->definition_index);
	sound_datum *champion = sound_get(champion_sound_index);
	s_cache_file_sound_definition *champion_definition = sound_definition_get(champion->definition_index);

	match_assert(THIS_FILE, 2778, challenger_sound_index!=champion_sound_index);

	long challenge_priority = sound_class_get(challenger_definition->class_index)->priority;
	long champion_priority = sound_class_get(champion_definition->class_index)->priority;

	return challenge_priority > champion_priority
		|| (challenge_priority == champion_priority
			&& (challenger->definition_index != champion->definition_index
				? source_distance_squared(champion->listener_index, &champion->source) > challenger_distance_squared
				: challenger->promotion_rule_index > champion->promotion_rule_index
					|| (challenger->promotion_rule_index == champion->promotion_rule_index
						&& source_distance_squared(champion->listener_index, &champion->source) > challenger_distance_squared)));
}

static bool sound_is_looping(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);

	return TEST_BIT(k_sound_type_loop_flags, sound->type);
}

static void update_channel_for_impulse_sound(short channel_index, real_decibel fade_db, s_sound_output_parameters const *channel_output_parameters)
{
	static profile_section profile_section_sound_channel_init_prop = { "sound_channel_init_prop", NONE, true };
	static profile_section profile_section_sound_channel_init = { "sound_channel_init", NONE, true };
	static profile_section profile_section_sound_channel_queue = { "sound_channel_queue", NONE, true };
	static profile_section profile_section_sound_channel_update_prop = { "sound_channel_update_prop", NONE, true };
	static profile_section profile_section_sound_update_impulse_get_next = { "sound_update_impulse_get_next", NONE, true };

	match_assert(THIS_FILE, 2806, channel_output_parameters);

	sound_channel_datum *channel = channel_get(channel_index);
	sound_datum *sound = sound_get(channel->sound_index);
	s_cache_file_sound_definition *definition = sound_definition_get(sound->definition_index);
	s_sound_channel_properties channel_properties = { 0 };
	real scale = sound->source.scale;
	real pitch = sound_definition_map_pitch(definition, sound->pitch, scale);
	real_decibel gain_db = sound_definition_map_gain_db(definition, fade_db + sound->gain_db + sound->source.gain_db, scale);

	profile_enter(profile_section_sound_channel_init_prop);
	channel_properties_initialize_from_sound(channel_index, sound, channel_output_parameters, &channel_properties);
	profile_exit(profile_section_sound_channel_init_prop);

	s_cache_file_sound_pitch_range *range = sound_definition_get_pitch_range(definition, sound->pitch_range_index);
	s_cache_file_sound_permutation *permutation = sound_pitch_range_get_permutation(range, sound->permutation_index);
	s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(permutation, sound->chunk_index);

	channel_properties.source.effect_type = _sound_effect_none;
	channel_properties.source.hardware_synch_id = sound->playback_controller_index;
	channel_properties.source.pitch_in_cents = pitch - sound_pitch_range_get_natural_pitch(range);

	if (TEST_BIT(sound->playback_flags, _sound_playback_3d_bit))
	{
		sound_class_definition const *sound_class = sound_class_get(definition->class_index);
		real doppler_shift = sound->playback_controller_index != NONE
			? sound_playback_controller_get(sound->playback_controller_index)->get_doppler_shift(sound->listener_index)
			: calculate_doppler_shift_cents(sound->listener_index, &sound->source.location);

		channel_properties.source.pitch_in_cents += doppler_shift * sound_class->doppler_factor * channel_output_parameters->doppler_factor;
	}

	if (!sound->flags.test(_sound_playing_bit))
	{
	match_warn(THIS_FILE, 2847, gain_db<=k_maximum_sound_gain_db);

		channel_properties.source.gain_db = pin_gain_db(gain_db + sound_permutation_get_gain_db(permutation));

		match_assert(THIS_FILE, 2851, sound_permutation_available_to_start(chunk));

		profile_enter(profile_section_sound_channel_init);
		channel_initialize(channel_index, &channel_properties);
		profile_exit(profile_section_sound_channel_init);

		profile_enter(profile_section_sound_channel_queue);
		channel_queue_sound(channel_index, permutation, sound->chunk_index);
		profile_exit(profile_section_sound_channel_queue);

		if (sound->playback_controller_index != NONE)
		{
			c_sound_playback_controller *controller = sound_playback_controller_get(sound->playback_controller_index);

			sound->controller_synch_id = controller->synchronized_sound_ready(NONE);
		}

		sound->flags.set(_sound_playing_bit, true);
	}
	else if (channel->playing_permutation)
	{
	match_warn(THIS_FILE, 2866, gain_db<=k_maximum_sound_gain_db);

		channel_properties.source.gain_db = pin_gain_db(gain_db + sound_permutation_get_gain_db(channel->playing_permutation));

		profile_enter(profile_section_sound_channel_update_prop);
		channel_update_properties(channel_index, &channel_properties, true);
		profile_exit(profile_section_sound_channel_update_prop);
	}

	if (!sound->flags.test(_sound_finished_streaming_bit))
	{
		profile_enter(profile_section_sound_update_impulse_get_next);

		if (sound->flags.test(_sound_waiting_to_play_linked_permutations_bit)
			&& !channel->queued_permutation
			&& sound_make_permutation_ready(sound))
		{
			channel_queue_sound(channel_index, permutation, sound->chunk_index);
			sound->flags.set(_sound_waiting_to_play_linked_permutations_bit, false);
		}

		if (!sound->flags.test(_sound_waiting_to_play_linked_permutations_bit))
		{
			short new_chunk_index = sound_permutation_get_next_chunk_index(permutation, sound->chunk_index);

			if (debug_sound_impulse_spam && new_chunk_index == NONE)
			{
				new_chunk_index = 0;
			}

			if (new_chunk_index != NONE)
			{
				sound_set_playing_permutation(channel->sound_index, sound->definition_index, sound->pitch_range_index, sound->permutation_index, new_chunk_index);
				sound_make_permutation_ready(sound);
				sound->flags.set(_sound_waiting_to_play_linked_permutations_bit, true);
			}
			else
			{
				sound->flags.set(_sound_finished_streaming_bit, true);
				channel_signal_complete(channel_index);
			}
		}

		profile_exit(profile_section_sound_update_impulse_get_next);
	}
}

static void refresh_channels(void)
{
	for (short channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		channel_refresh_state(channel_index);
	}
}

static void touch_channels(s_game_sound_obstruction_parameters *out_obstruction_parameters, c_sound_environment_voice_map *out_voice_map, c_sound_environment_source_map *out_source_map)
{
	match_assert(THIS_FILE, 2940, out_obstruction_parameters);
	match_assert(THIS_FILE, 2941, out_voice_map);
	match_assert(THIS_FILE, 2942, out_source_map);

	c_static_flags<k_maximum_number_of_game_sound_transmission_sources> touched_voices(k_maximum_number_of_game_sound_transmission_sources, 0);

	for (long channel_index = 0; channel_index < g_sound_manager_globals->channel_count && !out_obstruction_parameters->sources.full(); channel_index++)
	{
		sound_channel_datum *channel = channel_get((short)channel_index);

		if (channel->sound_index != NONE && !channel->paused && channel_touch((short)channel_index))
		{
			sound_datum *sound = sound_get(channel->sound_index);
			bool calculate_3d_transmission = sound->source.spatialization_mode == _sound_spatialization_mode_absolute
				&& !sound->flags.test(_sound_inaudible_bit)
				&& !sound->source.flags.test(_sound_source_dont_obstruct_with_objects_bit)
				&& !sound->source.flags.test(_sound_source_dont_obstruct_bit);
			bool calculate_unspatialized_transmission = sound->source.spatialization_mode == _sound_spatialization_mode_none
				&& !sound->flags.test(_sound_inaudible_bit)
				&& sound->source.flags.test(_sound_source_unspatialized_cluster_valid_bit)
				&& sound->source.location.game_location.structure_bsp_index == global_structure_bsp_index_get();

			if (calculate_3d_transmission)
			{
				if (channel->hardware_voice_index != NONE && !touched_voices.test(channel->hardware_voice_index))
				{
					touched_voices.set(channel->hardware_voice_index, true);

					out_obstruction_parameters->sources.push();

					s_cache_file_sound_definition *definition = sound_definition_get(sound->definition_index);
					s_game_sound_transmission_source *transmission_source = out_obstruction_parameters->sources.get_top();

					transmission_source->listener_index = sound->listener_index;
					transmission_source->position = sound->source.location.position;
					transmission_source->cluster_index = sound->source.location.game_location.cluster_index;
					transmission_source->leaf_index = sound->source.location.game_location.leaf_index;
					transmission_source->ignore_position = false;
					transmission_source->ignore_object_obstruction = sound->source.flags.test(_sound_source_dont_obstruct_with_objects_bit);
					transmission_source->use_interior_end_points = false;
					transmission_source->use_large_sound_calculation = sound_class_get(definition->class_index)->use_huge_transmission()
						|| TEST_BIT(definition->flags, _sound_definition_use_huge_sound_transmission_bit);
					transmission_source->environment_parameters.obstruction = 0.0f;
					transmission_source->environment_parameters.occlusion = 0.0f;
					transmission_source->environment_parameters.exclusion = 0.0f;

					(*out_voice_map)[channel->hardware_voice_index] = &transmission_source->environment_parameters;
				}
			}
			else if (calculate_unspatialized_transmission)
			{
				if (channel->hardware_source_index != NONE)
				{
					out_obstruction_parameters->sources.push();

					s_game_sound_transmission_source *transmission_source = out_obstruction_parameters->sources.get_top();

					transmission_source->listener_index = sound->listener_index;
					transmission_source->position = *global_origin3d;
					transmission_source->cluster_index = sound->source.location.game_location.cluster_index;
					transmission_source->leaf_index = NONE;
					transmission_source->ignore_position = true;
					transmission_source->ignore_object_obstruction = true;
					transmission_source->use_interior_end_points = false;
					transmission_source->use_large_sound_calculation = true;
					transmission_source->environment_parameters.obstruction = 0.0f;
					transmission_source->environment_parameters.occlusion = 0.0f;
					transmission_source->environment_parameters.exclusion = 0.0f;

					match_assert(THIS_FILE, 3036, (*out_source_map)[channel->hardware_source_index]==NULL);

					(*out_source_map)[channel->hardware_source_index] = &transmission_source->environment_parameters;
				}
			}
		}
	}
}

static void update_channel_hardware(c_sound_environment_voice_map const &voice_map, c_sound_environment_source_map const &source_map)
{
	for (long channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		sound_channel_datum *channel = channel_get((short)channel_index);

		if (channel->sound_index != NONE && !channel->paused)
		{
			if (channel->hardware_voice_index != NONE)
			{
				channel_refresh_location((short)channel_index, voice_map[channel->hardware_voice_index]);
			}
			else if (channel->hardware_source_index != NONE)
			{
				channel_refresh_location((short)channel_index, source_map[channel->hardware_source_index]);
			}
		}
	}
}

static void update_channels(void)
{
	static profile_section profile_section_sound_get_platform_status = { "sound_get_platform_status", NONE, true };
	static profile_section profile_section_sound_calculate_fade = { "sound_calculate_fade", NONE, true };
	static profile_section profile_section_sound_channel_update_spat = { "sound_channel_update_spat", NONE, true };
	static profile_section profile_section_sound_channel_update_loop = { "sound_channel_update_loop", NONE, true };
	static profile_section profile_section_sound_channel_update_impulse = { "sound_channel_update_impulse", NONE, true };

	sound_class_reset_instances();

	real_decibel game_fade_db = real_gain_to_decibels(g_sound_manager_globals->game_fade_scale);

	profile_enter(profile_section_sound_get_platform_status);
	platform_sound_get_status(&g_sound_manager_globals->platform_sound_status);
	profile_exit(profile_section_sound_get_platform_status);

	for (long channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		sound_channel_datum *channel = channel_get((short)channel_index);

		if (channel->sound_index != NONE && !channel->paused)
		{
			sound_datum *sound = sound_get(channel->sound_index);

			profile_enter(profile_section_sound_calculate_fade);
			real_decibel fade_db = sound_calculate_fade_db(channel->sound_index);
			profile_exit(profile_section_sound_calculate_fade);

			match_assert(THIS_FILE, 3100, sound_definition_get(sound->definition_index));

			if (fade_db + sound->source.gain_db <= k_minimum_sound_gain_db && sound_is_fading_out(channel->sound_index))
			{
				sound_stop(channel->sound_index, _sound_stopped_fade_out);
				channel->sound_index = NONE;
			}
			else
			{
				sound_update_fade(channel->sound_index);

				if (channel->hardware_source_index != NONE)
				{
					s_sound_output_parameters output_parameters;

					sound_class_add_instance(sound_definition_get(sound->definition_index)->class_index);

					profile_enter(profile_section_sound_channel_update_spat);
					channel_update_spatialization((short)channel_index, &fade_db, &output_parameters);
					profile_exit(profile_section_sound_channel_update_spat);

					fade_db += game_fade_db;

					if (sound_is_looping(channel->sound_index))
					{
						profile_enter(profile_section_sound_channel_update_loop);
						update_channel_for_looping_sound((short)channel_index, fade_db, &output_parameters);
						profile_exit(profile_section_sound_channel_update_loop);
					}
					else
					{
						profile_enter(profile_section_sound_channel_update_impulse);
						update_channel_for_impulse_sound((short)channel_index, fade_db, &output_parameters);
						profile_exit(profile_section_sound_channel_update_impulse);
					}

					if (!sound->flags.test(_sound_stop_tracking_bit) && sound->tracker && sound->tracker->notify_proc)
					{
						sound->tracker->notify_proc(sound->source_identifier, sound->track_data, sound->definition_index, sound->pitch_range_index, channel->playing_permutation, channel->estimated_elapsed_seconds);
					}
				}
			}
		}
	}
}

static void sound_update_fade(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);

	if (sound->flags.test(_sound_fading_bit)
		&& sound->fade_upper_time > sound->fade_lower_time
		&& g_sound_manager_globals->render_time >= sound->fade_upper_time)
	{
		sound->flags.set(_sound_fading_bit, false);
	}
}

#ifdef DEBUG
static void sound_debug_state(void)
{
	c_sound_cache_debugger debugger;

	sounds_debug_sound_cache(&debugger);
	channels_debug_sound_cache(&debugger);
	platform_sound_debug_sound_cache(&debugger);
	debugger.verify();
}

static void sounds_debug_sound_cache(c_sound_cache_debugger *debugger)
{
	c_data_iterator<sound_datum> sound_iterator;

	sound_iterator.begin(g_sound_data);
	while (sound_iterator.next())
	{
		s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(
			sound_pitch_range_get_permutation(
				sound_definition_get_pitch_range(
					sound_definition_get(sound_iterator.get_datum()->definition_index),
					sound_iterator.get_datum()->pitch_range_index),
				sound_iterator.get_datum()->permutation_index),
			sound_iterator.get_datum()->chunk_index);

		if (chunk && sound_iterator.get_datum()->flags.test(_sound_cached_bit))
		{
			debugger->add_reference(chunk);
		}
	}
}
#endif

#ifdef DEBUG
static void channels_debug_sound_cache(c_sound_cache_debugger *debugger)
{
	for (long channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		sound_channel_datum *channel = channel_get((short)channel_index);

		if (channel->playing_permutation)
		{
			match_assert(THIS_FILE, 3196, channel->playing_chunk_index!=NONE);

			debugger->add_reference(sound_permutation_get_chunk(channel->playing_permutation, channel->playing_chunk_index));
		}

		if (channel->queued_permutation)
		{
			match_assert(THIS_FILE, 3202, channel->queued_chunk_index!=NONE);

			debugger->add_reference(sound_permutation_get_chunk(channel->queued_permutation, channel->queued_chunk_index));
		}
	}
}
#endif

unsigned char sound_manager_get_flip_flop(void)
{
	return g_sound_manager_globals->flip_flop;
}

static bool channel_touch(short channel_index)
{
	bool success = true;
	sound_channel_datum *channel = channel_get(channel_index);
	sound_datum *attached_sound = sound_get(channel->sound_index);

	if (channel->hardware_source_index == NONE
		|| (TEST_BIT(attached_sound->playback_flags, _sound_playback_3d_bit) && channel->hardware_voice_index == NONE))
	{
		match_assert(THIS_FILE, 3231, channel->hardware_source_index==NONE);
		match_assert(THIS_FILE, 3233, (!TEST_BIT(attached_sound->playback_flags, _sound_playback_3d_bit) || channel->hardware_voice_index==NONE));

		short new_source_index = NONE;
		short new_hardware_voice_index;
		long new_sound_voice_index;

		{
			long platform_source_index_first = g_sound_manager_globals->platform_sound_status.source_first_indices[channel->type_index];
			long platform_source_index_last = g_sound_manager_globals->platform_sound_status.source_last_indices[channel->type_index];
			c_static_flags<MAXIMUM_SOUND_SOURCES> const *idle_sources = &g_sound_manager_globals->platform_sound_status.sources_by_state[_sound_source_idle];

			for (long platform_source_index = platform_source_index_first; platform_source_index <= platform_source_index_last; platform_source_index++)
			{
				if (idle_sources->test(platform_source_index) && !g_sound_manager_globals->used_sources.test(platform_source_index))
				{
					match_assert(THIS_FILE, 3249, platform_sound_source_get_state(platform_source_index)==_sound_source_idle);

					new_source_index = (short)platform_source_index;
					break;
				}
			}
		}

		if (new_source_index == NONE)
		{
			success = false;

			if (debug_sound_channel_overflow)
			{
				error(_error_category_sound, _error_silent, "can't find free channel of type %d for channel %d", channel->type_index, channel_index);
			}
		}
		else
		{
			new_hardware_voice_index = NONE;
			new_sound_voice_index = NONE;

			if (attached_sound->override_voice_index != NONE)
			{
				if (platform_sound_voice_is_idle_async(attached_sound->override_voice_index))
				{
					new_hardware_voice_index = attached_sound->override_voice_index;
				}
			}
			else if (TEST_BIT(attached_sound->playback_flags, _sound_playback_3d_bit))
			{
				new_sound_voice_index = sound_voice_manager_find_or_create_voice(attached_sound);

				if (new_sound_voice_index != NONE)
				{
					new_hardware_voice_index = sound_voice_manager_get_hardware_voice(new_sound_voice_index);
				}
			}

			if (new_hardware_voice_index == NONE
				&& (TEST_BIT(attached_sound->playback_flags, _sound_playback_3d_bit) || attached_sound->override_voice_index != NONE))
			{
				success = false;

				if (debug_sound_channel_overflow)
				{
					error(_error_category_sound, _error_silent, "can't find free 3d voice for channel %d", channel_index);
				}
			}
			else
			{
				match_assert(THIS_FILE, 3293, new_source_index!=NONE);
				match_assert(THIS_FILE, 3294, new_hardware_voice_index!=NONE || !TEST_BIT(attached_sound->playback_flags, _sound_playback_3d_bit));
	match_warn(THIS_FILE, 3306, platform_sound_source_get_state(new_source_index)!=_sound_source_stopping);

				channel->hardware_source_index = new_source_index;
				channel->hardware_voice_index = new_hardware_voice_index;
				channel->managed_voice_index = new_sound_voice_index;
				g_sound_manager_globals->used_sources.set(channel->hardware_source_index, true);
				g_sound_manager_globals->platform_sound_status.sources_by_state[_sound_source_idle].set(channel->hardware_source_index, false);
				success = true;
			}
		}
	}

	if (!success)
	{
		sound_stop(channel->sound_index, _sound_stopped_no_free_channel);
		channel_stop(channel_index);
	}

	return success;
}

static void channel_refresh_location(short channel_index, s_sound_environment_parameters const *environment_parameters)
{
	sound_channel_datum *channel = channel_get(channel_index);
	sound_datum *sound = sound_get(channel->sound_index);

	channel->last_update_output_flags = channel->output_flags;
	channel->output_flags.clear();

	switch (sound->source.spatialization_mode)
	{
	case _sound_spatialization_mode_none:
		if (sound->source.flags.test(_sound_source_unspatialized_cluster_valid_bit))
		{
			if (environment_parameters)
			{
				s_cache_file_sound_definition *definition = sound_definition_get(sound->definition_index);
				real transmission_multiplier = sound_class_get(definition->class_index)->transmission_multiplier;
				real occlusion_multiplier = 1.0f - PIN(environment_parameters->occlusion * transmission_multiplier, 0.0f, 1.0f);

				sound->source.scale = sound->source.scale * occlusion_multiplier;
			}
			else if (sound->source.location.game_location.structure_bsp_index != global_structure_bsp_index_get())
			{
				sound->source.scale = 0.0f;
			}
		}
		break;

	case _sound_spatialization_mode_absolute:
	case _sound_spatialization_mode_relative:
		if (TEST_BIT(sound->playback_flags, _sound_playback_3d_bit))
		{
			bool initialize_voice = true;

			if (channel->hardware_voice_index != NONE
				&& (channel->managed_voice_index == NONE || sound_voice_manager_update_voice(channel->managed_voice_index, sound, &initialize_voice)))
			{
				real_point3d transformed_position;
				s_sound_listener const *listener = sound_manager_get_listener(sound->listener_index);

			match_assert(THIS_FILE, 3378, listener->valid);

				if (sound->source.spatialization_mode == _sound_spatialization_mode_absolute)
				{
					sound_source_get_world_position(&sound->source, sound->listener_index, &transformed_position);
					matrix4x3_inverse_transform_point(&listener->matrix, &transformed_position, &transformed_position);
				}
				else
				{
			match_assert(THIS_FILE, 3389, sound->source.spatialization_mode==_sound_spatialization_mode_relative);

					transformed_position = sound->source.location.position;
				}

				if (initialize_voice)
				{
					platform_sound_voice_initialize_properties(channel->hardware_voice_index);
				}

				{
					s_platform_sound_voice_update_definition source_3d_update;
					s_cache_file_sound_definition *definition = sound_definition_get(sound->definition_index);

					source_3d_update.flags = 0;
					source_3d_update.position = transformed_position;

					if (environment_parameters)
					{
						real transmission_multiplier = sound_class_get(definition->class_index)->transmission_multiplier;
						real exclusion_factor = 1.0f - environment_parameters->exclusion * transmission_multiplier;

						source_3d_update.obstruction = PIN(environment_parameters->obstruction * transmission_multiplier, 0.0f, 1.0f);
						source_3d_update.occlusion = PIN(environment_parameters->occlusion * transmission_multiplier, 0.0f, 1.0f);
						source_3d_update.reverb_gain_db = sound_class_get(definition->class_index)->reverb_gain_db + real_gain_to_decibels(exclusion_factor);
						source_3d_update.obstruction_interpolation_speed = sound_class_get(definition->class_index)->obstruction_maximum_bend * g_sound_manager_globals->seconds_elapsed;
						source_3d_update.occlusion_interpolation_speed = sound_class_get(definition->class_index)->occlusion_maximum_bend * g_sound_manager_globals->seconds_elapsed;
					}
					else
					{
						source_3d_update.obstruction = 0.0f;
						source_3d_update.occlusion = 0.0f;
						source_3d_update.reverb_gain_db = sound_class_get(definition->class_index)->reverb_gain_db;
						source_3d_update.obstruction_interpolation_speed = 0.0f;
						source_3d_update.occlusion_interpolation_speed = 0.0f;
					}

					SET_BIT(source_3d_update.flags, _platform_sound_voice_underwater_bit, listener->underwater);
					SET_BIT(source_3d_update.flags, _platform_sound_voice_override_rolloff_bit, true);

					platform_sound_voice_update_properties(channel->hardware_voice_index, &source_3d_update);
				}
			}
		}
		break;
	}
}

static void channel_update_spatialization(short channel_index, real_decibel *in_out_fade_db, s_sound_output_parameters *out_output_parameters)
{
	match_assert(THIS_FILE, 3446, in_out_fade_db);
	match_assert(THIS_FILE, 3447, out_output_parameters);

	sound_channel_datum *channel = channel_get(channel_index);
	sound_datum const *sound = sound_get(channel->sound_index);

	channel->last_update_output_flags = channel->output_flags;
	channel->output_flags.clear();

	switch (sound->source.spatialization_mode)
	{
	case _sound_spatialization_mode_none:
		channel->output_flags.set(_sound_playback_first_person_bit, true);

		if (sound->source.flags.test(_sound_source_radioize_hack_bit))
		{
			out_output_parameters->rolloff_factor = 0.0f;
		}
		else
		{
			out_output_parameters->rolloff_factor = 1.0f;
		}

		out_output_parameters->local_position = *global_origin3d;
		break;

	case _sound_spatialization_mode_absolute:
	case _sound_spatialization_mode_relative:
		{
			s_sound_listener const *listener = sound_manager_get_listener(sound->listener_index);
			match_assert(THIS_FILE, 3477, listener->valid);

			s_sound_location transformed_location;
			real_vector3d forward = *global_zero_vector3d;

			if (sound->source.spatialization_mode == _sound_spatialization_mode_absolute)
			{
				sound_source_get_world_position(&sound->source, sound->listener_index, &transformed_location.position);
				matrix4x3_inverse_transform_point(&listener->matrix, &transformed_location.position, &transformed_location.position);

				if (sound_source_has_directional_attenuation(&sound->source, sound->definition_index))
				{
					matrix4x3_inverse_transform_normal(&listener->matrix, game_sound_dequantize_normal3d(sound->source.location.quantized_forward, &forward), &forward);
				}

				matrix4x3_inverse_transform_vector(&listener->matrix, &sound->source.location.translational_velocity, &transformed_location.translational_velocity);
			}
			else
			{
			match_assert(THIS_FILE, 3496, sound->source.spatialization_mode==_sound_spatialization_mode_relative);

				transformed_location.position = sound->source.location.position;

				if (sound_source_has_directional_attenuation(&sound->source, sound->definition_index))
				{
					game_sound_dequantize_normal3d(sound->source.location.quantized_forward, &forward);
				}

				transformed_location.translational_velocity = sound->source.location.translational_velocity;
			}

			if (TEST_BIT(sound->playback_flags, _sound_playback_3d_bit))
			{
				out_output_parameters->rolloff_factor = sound_source_calculate_location_rolloff_factor(&sound->source, sound->definition_index, &transformed_location.position, &forward);
				channel->output_flags.set(_sound_playback_3d_bit, true);
			}
			else
			{
				s_sound_listener const *listener = sound_manager_get_listener(sound->listener_index);
			match_assert(THIS_FILE, 3515, listener->valid);

				out_output_parameters->rolloff_factor = sound_source_calculate_location_rolloff_factor(&sound->source, sound->definition_index, &transformed_location.position, &forward);

				real_decibel attenuation_db = real_gain_to_decibels(out_output_parameters->rolloff_factor);
				*in_out_fade_db += attenuation_db;
				channel->output_flags.set(_sound_playback_first_person_bit, true);
			}

			if (sound->source.flags.test(_sound_source_always_use_speakers_bit))
			{
				channel->output_flags.set(_sound_playback_first_person_bit, true);
			}

			out_output_parameters->local_position = transformed_location.position;
		}
		break;

	default:
			match_warn(THIS_FILE, 3534, false);
		break;
	}

	out_output_parameters->doppler_factor = channel->output_flags.test(_sound_playback_first_person_bit) ? 0.0f : 1.0f;

	{
		long current_tick = g_sound_manager_globals->render_time;

		if (channel->last_update_output_flags.get_unsafe() == 0)
		{
			channel->transition_start_tick = 0;
			out_output_parameters->first_person_gain_db = channel->output_flags.test(_sound_playback_first_person_bit) ? k_maximum_sound_gain_db : k_minimum_sound_gain_db;
			out_output_parameters->positional_gain_db = channel->output_flags.test(_sound_playback_3d_bit) ? real_gain_to_decibels(out_output_parameters->rolloff_factor) : k_minimum_sound_gain_db;
		}
		else
		{
			if (!(channel->last_update_output_flags == channel->output_flags))
			{
				long tick_offset = PIN(k_sound_transition_time - current_tick - channel->transition_start_tick, 0, k_sound_transition_time);

				channel->transition_start_tick = current_tick - tick_offset;
			}

			real_decibel fade_in_db = k_maximum_sound_gain_db;
			real_decibel fade_out_db = k_minimum_sound_gain_db;

			if (channel->transition_start_tick > 0)
			{
				if (current_tick - channel->transition_start_tick > k_sound_transition_time)
				{
					channel->transition_start_tick = 0;
				}
				else
				{
					fade_in_db = sound_calculate_fade_db_value(_sound_fade_mode_crossfade, (real)(current_tick - channel->transition_start_tick), (real)k_sound_transition_time);
					fade_out_db = sound_calculate_fade_db_value(_sound_fade_mode_crossfade, (real)(current_tick - channel->transition_start_tick), (real)-k_sound_transition_time);
				}
			}

			out_output_parameters->doppler_factor = real_decibels_to_gain(channel->output_flags.test(_sound_playback_3d_bit) ? fade_in_db : fade_out_db);
			channel->last_update_output_flags = channel->output_flags;
			out_output_parameters->first_person_gain_db = channel->output_flags.test(_sound_playback_first_person_bit) ? fade_in_db : fade_out_db;
			out_output_parameters->positional_gain_db = real_gain_to_decibels(out_output_parameters->rolloff_factor) + (channel->output_flags.test(_sound_playback_3d_bit) ? fade_in_db : fade_out_db);
		}
	}

	out_output_parameters->output_flags = channel->output_flags.get_unsafe();
	out_output_parameters->stereo_mix.left_stereo_mix = k_maximum_sound_gain_db;
	out_output_parameters->stereo_mix.right_stereo_mix = k_maximum_sound_gain_db;

	if (sound->source.flags.test(_sound_source_always_use_speakers_bit))
	{
		s_cache_file_sound_definition const *definition = sound_definition_get(sound->definition_index);

		out_output_parameters->first_person_gain_db += sound_class_get(definition->class_index)->speaker_gain_db;
	}

	if (!sound->flags.test(_sound_stop_tracking_bit) && sound->tracker && sound->tracker->update_output_proc)
	{
		s_sound_output_parameters tracked_output_parameters = *out_output_parameters;
		bool updated_output_properties = sound->tracker->update_output_proc(sound->source_identifier, sound->definition_index, sound->track_data, &tracked_output_parameters);

		if (updated_output_properties)
		{
			*out_output_parameters = tracked_output_parameters;
		}
	}
}

void channel_queue_sound(short channel_index, s_cache_file_sound_permutation *permutation, short chunk_index)
{
	sound_channel_datum *channel = channel_get(channel_index);
	match_assert(THIS_FILE, 3636, channel->hardware_source_index!=NONE);

	short state = platform_sound_source_get_state(channel->hardware_source_index);
	match_assert(THIS_FILE, 3639, state!=_sound_source_full);

	s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(permutation, chunk_index);

	if (channel->queued_permutation)
	{
		static profile_section profile_section_sound_cqs_release = { "sound_cqs_release", NONE, true };

		profile_enter(profile_section_sound_cqs_release);
		sound_permutation_release(sound_permutation_get_chunk(channel->queued_permutation, channel->queued_chunk_index));
		profile_exit(profile_section_sound_cqs_release);

		channel->queued_chunk_index = NONE;
	}

	{
		static profile_section profile_section_sound_cqs_queue_sound = { "sound_cqs_queue_sound", NONE, true };

		profile_enter(profile_section_sound_cqs_queue_sound);
		platform_sound_source_queue_sound(channel->hardware_source_index, chunk);
		profile_exit(profile_section_sound_cqs_queue_sound);
	}

	{
		static profile_section profile_section_sound_cqs_add_ref = { "sound_cqs_add_ref", NONE, true };

		profile_enter(profile_section_sound_cqs_add_ref);
		sound_permutation_add_reference(chunk);
		profile_exit(profile_section_sound_cqs_add_ref);
	}

	if (channel->playing_permutation)
	{
		channel->queued_permutation = permutation;
		channel->queued_chunk_index = chunk_index;
	}
	else
	{
		channel->playing_permutation = permutation;
		channel->playing_chunk_index = chunk_index;
		channel->estimated_elapsed_seconds = 0.0f;
	}
}

static void channel_pause(short channel_index)
{
	sound_channel_datum *channel = channel_get(channel_index);

	if (channel->hardware_source_index != NONE && !channel->paused && channel_can_pause(channel_index))
	{
		platform_sound_source_pause(channel->hardware_source_index);
		channel->paused = true;
	}
}

static bool channel_can_pause(short channel_index)
{
	bool can_pause = true;
	sound_channel_datum const *channel = channel_get(channel_index);

	if (channel->sound_index != NONE)
	{
		sound_datum const *sound = sound_get(channel->sound_index);
		s_cache_file_sound_definition const *definition = sound_definition_get(sound->definition_index);

		if (IN_RANGE(definition->class_index, 0, NUMBER_OF_SOUND_CLASSES - 1))
		{
			can_pause = !sound_class_get(definition->class_index)->plays_during_pause();
		}
	}

	return can_pause;
}

static void channel_restore_from_pause(short channel_index)
{
	sound_channel_datum *channel = channel_get(channel_index);

	if (channel->hardware_source_index != NONE && channel->paused)
	{
		if (channel->playing_permutation)
		{
			{
				sound_datum const *sound = sound_get(channel->sound_index);
				s_cache_file_sound_definition const *sound_def = sound_definition_get(sound->definition_index);
				long sample_offset = sound_get_byte_offset_from_time_offset(sound_def->compression, sound_def->encoding, sound_def->sample_rate, channel->estimated_elapsed_seconds);

				sample_offset -= sound_get_byte_offset_from_chunk_index(channel->playing_permutation, channel->playing_chunk_index);
				platform_sound_source_prepare_for_unpause(channel->hardware_source_index, sample_offset);
			}

			s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(channel->playing_permutation, channel->playing_chunk_index);

			{
				static profile_section profile_section_sound_cqs_queue_sound = { "sound_cqs_queue_sound", NONE, true };

				profile_enter(profile_section_sound_cqs_queue_sound);
				platform_sound_source_queue_sound(channel->hardware_source_index, chunk);
				profile_exit(profile_section_sound_cqs_queue_sound);
			}

			if (channel->queued_permutation)
			{
				static profile_section profile_section_sound_cqs_queue_sound = { "sound_cqs_queue_sound", NONE, true };
				s_sound_permutation_chunk *queued_chunk = sound_permutation_get_chunk(channel->queued_permutation, channel->queued_chunk_index);

				profile_enter(profile_section_sound_cqs_queue_sound);
				platform_sound_source_queue_sound(channel->hardware_source_index, queued_chunk);
				profile_exit(profile_section_sound_cqs_queue_sound);
			}
		}

		channel->paused = false;
	}
}

void channel_properties_initialize_from_sound(short channel_index, sound_datum const *sound, s_sound_output_parameters const *channel_output_parameters, s_sound_channel_properties *channel_properties)
{
	long definition_index = sound->definition_index;
	sound_channel_datum const *channel = channel_get(channel_index);
	s_cache_file_sound_definition const *definition = sound_definition_get(definition_index);
	sound_class_definition const *sound_class = sound_class_get(definition->class_index);

	channel_properties->source.sample_rate = definition->sample_rate;
	channel_properties->source.sound_class_index = definition->class_index;
	channel_properties->source.override_speaker_index = sound->override_speaker_index;
	channel_properties->source.output_3d_channel_index = channel->hardware_voice_index;
	channel_properties->source.reverb_gain_db = sound_class_get(definition->class_index)->reverb_gain_db;
	channel_properties->source.first_person_gain_db = channel_output_parameters->first_person_gain_db;
	channel_properties->source.output_3d_gain_db = channel_output_parameters->positional_gain_db;
	channel_properties->source.left_stereo_mix_db = channel_output_parameters->stereo_mix.left_stereo_mix;
	channel_properties->source.right_stereo_mix_db = channel_output_parameters->stereo_mix.right_stereo_mix;

	bool bypass_global_effect = TEST_BIT(sound->playback_flags, _sound_playback_bypass_global_effects_bit);

	channel_properties->source.flags.set(_platform_sound_source_use_center_channel_bit, sound_class->use_center_speaker_unspatialized());
	channel_properties->source.flags.set(_platform_sound_source_bypass_global_effects_bit, sound_class->dry_mix());
	channel_properties->source.flags.set(_platform_sound_source_ambient_mix_bit, sound_class->stereo_playback_type == _sound_class_stereo_ambient);
	channel_properties->source.flags.set(_platform_sound_source_suppress_global_effects_bit, sound_class->dry_mix() || bypass_global_effect);
	channel_properties->source.flags.set(_platform_sound_source_ignore_stereo_headroom_bit, sound_class->ignore_stereo_headroom());

	if (TEST_BIT(channel_output_parameters->output_flags, _sound_playback_override_speaker_output_bit))
	{
		channel_properties->source.flags.set(_platform_sound_source_override_speaker_output_bit, true);
		channel_properties->source.override_speaker_gain_db = channel_output_parameters->speaker_output_db;
	}

	if (channel_properties->source.override_speaker_index != NONE)
	{
		channel_properties->source.flags.set(_platform_sound_source_suppress_default_output_bit, true);
	}

	s_platform_sound_effect_input_parameters input_parameters;
	input_parameters.inputs[_platform_sound_effect_input_zero] = 0.0f;
	input_parameters.inputs[_platform_sound_effect_input_time] = (real)((g_sound_manager_globals->render_time - sound->start_time) / 1000);
	input_parameters.inputs[_platform_sound_effect_input_scale] = sound->source.scale;
	input_parameters.inputs[_platform_sound_effect_input_rolloff] = channel_output_parameters->rolloff_factor;
	input_parameters.local_position = channel_output_parameters->local_position;

	platform_sound_build_playback_submit_parameters(definition_index, sound->playback_designator, &input_parameters, &channel_properties->playback);
	platform_sound_build_low_frequency_output(definition_index, sound->playback_designator, &channel_properties->low_frequency_output);

	channel_properties->playback.playback_random_seed = sound->random_seed;
	channel_properties->playback.playback_scale = sound_source_get_effect_scale(&sound->source, channel_output_parameters->rolloff_factor);
}

void channel_initialize(short channel_index, s_sound_channel_properties const *channel_properties)
{
	sound_channel_datum const *channel = channel_get(channel_index);

	platform_sound_source_initialize_properties(channel->hardware_source_index, &channel_properties->source, &channel_properties->playback);
	platform_sound_set_low_frequency_effect_input(&channel_properties->low_frequency_output);
}

void channel_update_properties(short channel_index, s_sound_channel_properties const *channel_properties, bool gain_only)
{
	sound_channel_datum const *channel = channel_get(channel_index);

	platform_sound_source_update_properties(channel->hardware_source_index, &channel_properties->source, &channel_properties->playback, gain_only);
}

void channel_signal_complete(short channel_index)
{
	sound_channel_datum const *channel = channel_get(channel_index);

	platform_sound_source_signal_complete(channel->hardware_source_index);
}

static void channel_refresh_state(short channel_index)
{
	sound_channel_datum *channel = channel_get(channel_index);

	if (channel->hardware_source_index != NONE && !channel->paused && channel->playing_permutation)
	{
		short state = platform_sound_source_get_state(channel->hardware_source_index);

		if (channel->queued_permutation && state < _sound_source_full)
		{
			sound_permutation_release(sound_permutation_get_chunk(channel->playing_permutation, channel->playing_chunk_index));

			if (sound_permutation_get_next_chunk_index(channel->playing_permutation, channel->playing_chunk_index) == NONE)
			{
				channel->estimated_elapsed_seconds = 0.0f;
			}

			channel->playing_permutation = channel->queued_permutation;
			channel->playing_chunk_index = channel->queued_chunk_index;
			channel->queued_permutation = NULL;
			channel->queued_chunk_index = NONE;

			if (!sound_permutation_available_to_start(sound_permutation_get_chunk(channel->playing_permutation, channel->playing_chunk_index)))
			{
			match_vwarn(THIS_FILE, 3866, false, NULL);
				state = _sound_source_idle;
			}
		}

		if (channel->playing_permutation && state < _sound_source_playing)
		{
			match_vwarn(THIS_FILE, 3875, channel->queued_permutation==NULL, csnzprintf(temporary, sizeof(temporary), "sound channel %d is not playing but still has a queued\tpermutation", channel_index));
			sound_permutation_release(sound_permutation_get_chunk(channel->playing_permutation, channel->playing_chunk_index));
			channel->playing_permutation = NULL;
			channel->playing_chunk_index = NONE;
		}

		if (platform_sound_source_is_playing(channel->hardware_source_index))
		{
			sound_datum const *sound = sound_get(channel->sound_index);
			s_cache_file_sound_definition const *definition = sound_definition_get(sound->definition_index);

			channel->estimated_elapsed_seconds += platform_sound_source_get_bend(channel->hardware_source_index, definition->sample_rate) * g_sound_manager_globals->seconds_elapsed;
		}
	}
}

short channel_get_state(short channel_index)
{
	sound_channel_datum const *channel = channel_get(channel_index);

	return platform_sound_source_get_state(channel->hardware_source_index);
}

static void channel_stop(short channel_index)
{
	sound_channel_datum *channel = channel_get(channel_index);

	channel->sound_index = NONE;

	if (channel->queued_permutation)
	{
		sound_permutation_release(sound_permutation_get_chunk(channel->queued_permutation, channel->queued_chunk_index));
		channel->queued_permutation = NULL;
	}

	if (channel->playing_permutation)
	{
		sound_permutation_release(sound_permutation_get_chunk(channel->playing_permutation, channel->playing_chunk_index));
		channel->playing_permutation = NULL;
	}

	if (channel->hardware_source_index != NONE)
	{
		platform_sound_source_stop(channel->hardware_source_index);
		g_sound_manager_globals->used_sources.set(channel->hardware_source_index, false);
	}

	if (channel->managed_voice_index != NONE)
	{
		sound_voice_manager_release_voice(channel->managed_voice_index);
	}

	channel->output_flags.clear();
	channel->last_update_output_flags.clear();
	channel->hardware_source_index = NONE;
	channel->hardware_voice_index = NONE;
	channel->managed_voice_index = NONE;
	channel->paused = false;
}

static real_decibel sound_calculate_fade_db_value(short fade_mode, real time, real time_till_end)
{
	real_decibel fade_db;
	real scale = fabs(time / time_till_end);

	scale = PIN(scale, 0.0f, 1.0f);

	if (time_till_end < 0.0f)
	{
		scale = 1.0f - scale;
	}

	switch (fade_mode)
	{
	case _sound_fade_mode_linear:
		fade_db = scale_real_decibel(_sound_gain_scale_intensity, k_maximum_sound_gain_db, scale);
		break;

	case _sound_fade_mode_crossfade:
		fade_db = scale_real_decibel(_sound_gain_scale_power, k_maximum_sound_gain_db, scale);
		break;
	}

	return fade_db;
}

real_decibel sound_calculate_fade_db(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);
	real_decibel fade_db = k_maximum_sound_gain_db;

	if (sound->flags.test(_sound_fading_bit))
	{
		if (sound->fade_lower_time == NONE || sound->fade_upper_time == NONE)
		{
			sound->fade_lower_time += g_sound_manager_globals->render_time + 1;
			sound->fade_upper_time += g_sound_manager_globals->render_time + 1;
		}

		long time_offset = MAX(sound->fade_lower_time, sound->fade_upper_time);
		real scale = normalize_and_clamp_linear(
			(real)(sound->fade_lower_time - time_offset),
			(real)(sound->fade_upper_time - time_offset),
			(real)(g_sound_manager_globals->render_time - time_offset),
			sound->fade_lower_time < sound->fade_upper_time);
		real_decibel fade_db_min = sound->fade_lower_time < sound->fade_upper_time ? sound->fade_db_reference : k_minimum_sound_gain_db;
		real_decibel fade_db_max = sound->fade_lower_time >= sound->fade_upper_time ? sound->fade_db_reference : k_maximum_sound_gain_db;

		switch (sound->fade_mode)
		{
		case _sound_fade_mode_linear:
			fade_db = real_decibel_interpolate(_sound_gain_scale_intensity, fade_db_min, fade_db_max, scale);
			break;

		case _sound_fade_mode_crossfade:
			fade_db = real_decibel_interpolate(_sound_gain_scale_power, fade_db_min, fade_db_max, scale);
			break;

		default:
		match_halt(THIS_FILE, 4026);
			break;
		}

		fade_db = pin_gain_db(fade_db);
	}

	return fade_db;
}

real calculate_doppler_shift_cents(long closest_listener_index, s_sound_location const *location)
{
	s_sound_listener const *listener = sound_manager_get_listener(closest_listener_index);

	real_vector3d normalized_position;
	vector_from_points3d(&listener->matrix.origin, &location->position, &normalized_position);
	normalize3d(&normalized_position);

	real_vector3d world_velocity;
	matrix4x3_transform_vector(&listener->matrix, &listener->velocity, &world_velocity);

	real listener_velocity = -dot_product3d(&world_velocity, &normalized_position);
	real source_velocity = dot_product3d(&location->translational_velocity, &normalized_position);
	real doppler_shift = (k_speed_of_sound - listener_velocity) / MAX(k_speed_of_sound + source_velocity, 0.001f);

	return logf(PIN(doppler_shift, 0.125, 4.0f)) * 1200.0f / 0.6931472f;
}

char const *sound_definition_get_debug_name(long sound_definition_index)
{
	char const *sound_tag_path = tag_get_name(sound_definition_index);
	char const *sound_tag_name = tag_name_strip_path(sound_tag_path);
	char const *sound_output_name = path_add_parent_directory(sound_tag_path, sound_tag_name);

	return sound_output_name;
}

void sound_debug_render(void)
{
	platform_sound_debug_render();

	if (debug_sound_listeners)
	{
		for (long user_index = 0; user_index < k_number_of_sound_manager_listeners; user_index++)
		{
			s_sound_listener const *listener = sound_manager_get_listener(user_index);

			if (listener->valid)
			{
				render_debug_matrix(true, &listener->matrix, 0.3f);
			}
		}
	}

	if (debug_sound)
	{
		char buffer[8192];
		short tab_stops;

		for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
		{
			render_debug_sound(sound_index);
		}

		tab_stops = 320;
		draw_string_set_tab_stops(&tab_stops, 1);

		csnzprintf(buffer, sizeof(buffer), "|tsound datums: %d|n|tlooping sound datums: %d|n|tplayback controllers: %d|n|tsound effects: %d|n|tvoices: %d",
			g_sound_data ? g_sound_data->actual_count : NONE,
			g_looping_sound_data ? g_looping_sound_data->actual_count : NONE,
			g_sound_playback_controller_data ? g_sound_playback_controller_data->actual_count : NONE,
			g_sound_effect_data ? g_sound_effect_data->actual_count : NONE,
			g_voice_data ? g_voice_data->actual_count : NONE);

		if (k_render_sound_class_instance_counts)
		{
			long next_index = 0;

			for (long class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
			{
				if (strlen(sound_class_names[class_index]) > 0)
				{
					csnzappendf(buffer, sizeof(buffer), "|%c%s: %d", (next_index & 1) ? 't' : 'n', sound_class_names[class_index], g_sound_class_instance_counts[class_index]);
					next_index++;
				}
			}
		}

		render_debug_string(buffer);
		draw_string_set_tab_stops(NULL, 0);
	}

	if (debug_sound_manager_channels)
	{
		char buffer[8192];

		csstrnzcpy(buffer, "|n|n|n", sizeof(buffer));

		for (long channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
		{
			sound_channel_datum const *channel = channel_get((short)channel_index);

			if (channel->sound_index != NONE)
			{
				sound_datum const *sound = sound_get(channel->sound_index);

				csnzappendf(buffer, sizeof(buffer), "c%d: %.2f %s|n", channel_index, channel->estimated_elapsed_seconds, tag_name_strip_path(tag_get_name(sound->definition_index)));
			}
		}

		render_debug_string(buffer);
	}

	looping_sound_render_debug();
}

void render_debug_sound_at_point(e_sound_volume_type volume_type, real_point3d const *position, real_vector3d const *forward, real cylinder_height, real minimum_distance, real maximum_distance, real inner_cone_angle, real outer_cone_angle, real_argb_color const *override_min_color, real_argb_color const *override_max_color)
{
	match_assert(THIS_FILE, 4187, position);
	match_assert(THIS_FILE, 4188, forward);

	real_argb_color const *min_color = override_min_color ? override_min_color : global_real_argb_green;
	real_argb_color const *max_color = override_max_color ? override_max_color : global_real_argb_darkgreen;

	switch (volume_type)
	{
	case _sound_volume_sphere:
		render_debug_sphere(false, position, minimum_distance, min_color);
		render_debug_sphere(false, position, maximum_distance, max_color);
		break;

	case _sound_volume_cylinder:
		{
			real_vector3d height;

			scale_vector3d(global_up3d, cylinder_height, &height);
			render_debug_cylinder(false, position, &height, minimum_distance, min_color);
			render_debug_cylinder(false, position, &height, maximum_distance, max_color);
		}
		break;
	}

	if ((inner_cone_angle > 0.0f && inner_cone_angle < _pi) || (outer_cone_angle > 0.0f && outer_cone_angle < _pi))
	{
		render_debug_cone_outline(false, position, forward, maximum_distance, inner_cone_angle, global_real_argb_orange);
		render_debug_cone_outline(false, position, forward, maximum_distance, outer_cone_angle, global_real_argb_red);
	}
}

static void render_debug_sound(long sound_index)
{
	if (debug_sound)
	{
		sound_datum const *sound = sound_get(sound_index);

		if (TEST_BIT(sound->playback_flags, _sound_playback_3d_bit))
		{
			char printbuffer[512];
			real_vector3d forward;

			render_debug_string_at_point(
				&sound->source.location.position,
				csnzprintf(printbuffer, sizeof(printbuffer), "%s|n%.2f|n%.2f",
					sound_definition_get_debug_name(sound->definition_index),
					sound_definition_map_pitch(sound_definition_get(sound->definition_index), sound->pitch, sound->source.scale),
					sound->source.scale),
				global_real_argb_white);

			render_debug_sound_at_point(
				sound->source.volume_type,
				&sound->source.location.position,
				game_sound_dequantize_normal3d(sound->source.location.quantized_forward, &forward),
				sound->source.cylinder_height,
				sound_source_get_minimum_distance(&sound->source, sound->definition_index),
				sound_source_get_maximum_distance(&sound->source, sound->definition_index),
				sound_source_get_inner_cone_angle(&sound->source, sound->definition_index),
				sound_source_get_outer_cone_angle(&sound->source, sound->definition_index),
				NULL,
				NULL);

			if (sound->listener_index != NONE
				&& !sound->source.flags.test(_sound_source_dont_obstruct_with_objects_bit)
				&& !sound->source.flags.test(_sound_source_dont_obstruct_bit))
			{
				long unit_index = USER_GET_UNIT_INDEX(sound->listener_index);

				if (unit_index != NONE)
				{
					real_point3d position;
					real_point3d head_position;

					source_get_position(sound->listener_index, &sound->source, &position);
					unit_get_head_position(unit_index, &head_position);
					render_debug_line(true, &position, &head_position, global_real_argb_red);
				}
			}
		}
	}
}

bool first_person_spatialization(long user_index)
{
	long const k_first_person_spatialization_modes = FLAG(_director_perspective_first_person) | FLAG(_director_perspective_third_person);
	bool result = TEST_MASK(FLAG(director_get_perspective(user_index)), k_first_person_spatialization_modes);

	return result;
}

void sound_source_get_world_position(s_sound_source const *source, long listener_index, real_point3d *out_source_position)
{
	switch (source->volume_type)
	{
	case _sound_volume_sphere:
		*out_source_position = source->location.position;
		break;

	case _sound_volume_cylinder:
		{
			s_sound_listener const *listener = sound_manager_get_listener(listener_index);
		match_assert(THIS_FILE, 4312, listener->valid);

			out_source_position->x = source->location.position.x;
			out_source_position->y = source->location.position.y;
			out_source_position->z = listener->matrix.origin.z;
		}
		break;

	default:
		match_vwarn(THIS_FILE, 4322, false, "invalid sound\tsource volume type");
		break;
	}
}

static real sound_source_calculate_distance_rolloff_factor_direct(s_sound_source const *source, long definition_index, real distance)
{
	real minimum_distance = MAX(sound_source_get_minimum_distance(source, definition_index), 0.001f);
	real maximum_distance = sound_source_get_maximum_distance(source, definition_index);

	return calculate_distance_attenuation(minimum_distance, maximum_distance, distance);
}

static real sound_source_calculate_distance_rolloff_factor(s_sound_source const *source, long definition_index, real_point3d const *local_position)
{
	return sound_source_calculate_distance_rolloff_factor_direct(source, definition_index, magnitude3d((real_vector3d const *)local_position));
}

static real sound_source_calculate_location_rolloff_factor(s_sound_source const *source, long definition_index, real_point3d const *local_position, real_vector3d const *local_forward)
{
	real distance_factor = sound_source_calculate_distance_rolloff_factor(source, definition_index, local_position);
	real orientation_factor = 1.0f;

	if (sound_source_has_directional_attenuation(source, definition_index)
		&& !realcmp(distance_factor, 0.0f)
		&& magnitude_squared3d((real_vector3d const *)local_position) >= 0.001f * 0.001f)
	{
		match_assert(THIS_FILE, 4359, valid_real_normal3d(local_forward));

		real_vector3d origin_direction = *(real_vector3d const *)local_position;
		negate_vector3d(&origin_direction, &origin_direction);

		if (normalize3d(&origin_direction) > 0.0f)
		{
			real cone_angle = angle_between_normals3d(local_forward, &origin_direction);
			real inner_cone_angle = sound_source_get_inner_cone_angle(source, definition_index);
			real outer_cone_angle = sound_source_get_outer_cone_angle(source, definition_index);
			real cone_t = normalize_and_clamp_linear(inner_cone_angle, outer_cone_angle, cone_angle, true);

			orientation_factor = interpolate_linear(1.0f, real_decibels_to_gain(sound_source_get_outer_cone_gain_db(source, definition_index)), cone_t);
		}
	}

	real rolloff_factor = distance_factor * orientation_factor;

	if (source->flags.test(_sound_source_invert_rolloff_bit))
	{
		rolloff_factor = 1.0f - rolloff_factor;
	}

	return rolloff_factor;
}

static void sound_class_add_instance(long class_index)
{
	if (IN_RANGE(class_index, 0, NUMBER_OF_SOUND_CLASSES - 1))
	{
		g_sound_class_instance_counts[class_index]++;
	}
}

static void sound_class_reset_instances(void)
{
	csmemset(g_sound_class_instance_counts, 0, sizeof(g_sound_class_instance_counts));
}

short sound_manager_allocate_hardware_voice(void)
{
	c_static_flags<MAXIMUM_SOUND_VOICES> const *idle_voices = &g_sound_manager_globals->platform_sound_status.available_voices;
	short new_voice_index = NONE;

	for (short voice_index = 0; voice_index < g_sound_manager_globals->voice_count; voice_index++)
	{
		if (idle_voices->test(voice_index) && !g_sound_manager_globals->used_voices.test(voice_index))
		{
			g_sound_manager_globals->used_voices.set(voice_index, true);
			new_voice_index = voice_index;
			break;
		}
	}

	return new_voice_index;
}

void sound_manager_free_hardware_voice(short hardware_voice_index)
{
	if (hardware_voice_index != NONE)
	{
		g_sound_manager_globals->used_voices.set(hardware_voice_index, false);
	}
}
