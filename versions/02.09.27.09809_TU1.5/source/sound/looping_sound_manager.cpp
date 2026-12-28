/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/sound_cache.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_state.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/looping_sound_manager.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_identifier_generator.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_events.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_math.h"
#include "sound/sound_playback_controller.h"
#include "tag_files/tag_files.h"
#ifdef OPENH2_NATIVE
/* port: verify the loaded loop before assigning its playback state. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif
#include "toolbox/misc_helpers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\looping_sound_manager.cpp"

enum
{
	k_maximum_looping_sounds = 128,
	k_maximum_tracks_per_looping_sound = 3,
	k_maximum_details_per_looping_sound = 12
};

enum e_looping_sound_datum_flag_bit
{
	_looping_sound_datum_play_alternate_bit = 0,
	_looping_sound_datum_play_to_completion_bit,
	_looping_sound_datum_dont_play_details_bit,
	_looping_sound_datum_ordered_permutations_finished_bit,
	k_number_of_looping_sound_datum_flags
};

enum e_looping_sound_playback_state
{
	_looping_sound_playback_start = 0,
	_looping_sound_playback_loop,
	_looping_sound_playback_stop,
	_looping_sound_playback_alt_in,
	_looping_sound_playback_alt_loop,
	_looping_sound_playback_alt_out,
	_looping_sound_playback_alt_stop,
	k_number_of_looping_sound_playback_states,

	k_alternate_playback_state_mask = FLAG(_looping_sound_playback_alt_in) | FLAG(_looping_sound_playback_alt_loop) | FLAG(_looping_sound_playback_alt_stop)
};

enum e_looping_sound_track_component_bit
{
	_track_component_cannot_transition_bit = 0,
	k_number_of_track_component_bits
};

enum
{
	k_looping_sound_refresh_create_flags = FLAG(_looping_sound_refresh_start) | FLAG(_looping_sound_refresh_loop)
};

/* ---------- macros */

#define looping_sound_get(index) (DATUM_GET(g_looping_sound_data, index, looping_sound_datum))
#define looping_sound_try_and_get(index) ((looping_sound_datum *)datum_try_and_get(g_looping_sound_data, index))

/* ---------- types */

struct loop_impulse_sound_tracking_data
{
	real_vector3d position_offset;
};

struct looping_sound_detail_datum
{
	long next_play_time;
};

struct looping_sound_track_datum
{
	long primary_sound_index;
	unsigned long deterministic_range_permutation_flags;
	unsigned long deterministic_random_seed;
	c_enum<e_looping_sound_playback_state, char, _looping_sound_playback_start, k_number_of_looping_sound_playback_states> current_playback_state;
	c_enum<e_looping_sound_playback_state, char, _looping_sound_playback_start, k_number_of_looping_sound_playback_states> queued_playback_state;
	char playing_sound_count;
	real pitch_scale;

	bool in_alternate_state() const;
	bool state_change_pending(looping_sound_track *track_definition) const;
	long get_queued_definition_index(looping_sound_track *track_definition) const;
	bool can_use_marker_transition() const;
};

/* The track_data of a sound that belongs to a track. The sounds of a track are a ring. */
struct s_looping_sound_component_track_data
{
	long playback_controller_index;
	c_enum<long, char, 0, k_maximum_tracks_per_looping_sound> track_index;
	c_flags<e_looping_sound_track_component_bit, byte, k_number_of_track_component_bits> flags;
	char controller_synch_id;
	char interpolate_on_playing_sound_count;
	unsigned long random_seed;
	unsigned long range_permutation_flags;
	long next_track_sound_index;
	long prev_track_sound_index;
};

struct looping_sound_datum
{
	short identifier;
	c_flags<e_sound_playback_bit, unsigned short, k_number_of_sound_playback_flags> playback_flags;
	long definition_index;
	long loop_identifier;
	s_sound_source source;
	c_flags<e_looping_sound_datum_flag_bit, byte, k_number_of_looping_sound_datum_flags> loop_flags;
	char component_sound_count;
	c_enum<e_looping_sound_refresh_state, char, _looping_sound_refresh_start, NUMBER_OF_LOOPING_SOUND_REFRESH_STATES> last_refresh_state;
	byte flip_flop;
	long playback_controller_index;
	c_static_array<looping_sound_detail_datum, k_maximum_details_per_looping_sound> details;
	c_static_array<looping_sound_track_datum, k_maximum_tracks_per_looping_sound> tracks;
	c_static_array<real, k_number_of_positional_speakers> override_speaker_gains;

	bool ordered_permutations_finished() const;
	bool alternate() const;
	bool wait_until_components_finish() const;
	bool can_play_details() const;
};

class c_track_sound
{
public:
	c_track_sound(long sound_index);

	s_looping_sound_component_track_data *get_track_data();
	long get_next_index() const;

private:
	long m_sound_index;
	s_looping_sound_component_track_data *m_track_data;
};

class c_track_sound_iterator
{
public:
	c_track_sound_iterator(long primary_sound_index);

	bool next();
	long get_index() const;

private:
	long m_start_sound_index;
	long m_iter_sound_index;
	long m_iteration_count;
};

/* ---------- prototypes */

static void looping_sound_in_channel(long looping_sound_index, long sound_definition_index, long sound_datum_index, void *update_data);
static bool looping_sound_update_output_properties(long source_identifier, long definition_index, void const *update_data, s_sound_output_parameters *output_parameters);
static void looping_sound_stop(long looping_sound_identifier, long sound_datum_index, e_sound_event_stop_reason unused_stop_reason);
static long looping_sound_new(long definition_index, unsigned long playback_flags, long identifier, long controller_identifier, s_sound_source const *source);
static void looping_sound_delete(long loop_index);
static long looping_sound_find_sound(long looping_sound_index, long definition_index, long override_pitch_range_index, short track_index);
static long looping_sound_find_or_create_sound(long looping_sound_index, long definition_index, long override_pitch_range_index, short track_index, short type, unsigned long *in_out_random_seed);
static long looping_sound_new_sound(long looping_sound_index, long definition_index, long override_pitch_range_index, short track_index, short type, unsigned long *in_out_random_seed);
static void looping_sound_link_track_sound(long looping_sound_index, short track_index, long sound_index);
static void loop_track_fade_out(sound_event_fade_reason reason, real seconds, long fade_out_sound_index);
static void loop_track_fade_in(short mode, sound_event_fade_reason reason, real seconds, long fade_in_sound_index);
static bool track_loop_track_sound(long looping_sound_index, long sound_definition_index, void const *context, s_sound_source *source);
static bool track_loop_detail_impulse_sound(long looping_sound_index, long definition_index, loop_impulse_sound_tracking_data const *track_data, s_sound_source *source);
static bool are_detail_sounds_equivalent(loop_impulse_sound_tracking_data const *lhs_track_data, loop_impulse_sound_tracking_data const *rhs_track_data);
static bool are_loop_tracks_equivalent(void const *lhs_unused, void const *rhs_unused);
static bool sound_commit_looping_definition(looping_sound_datum *looping_sound, looping_sound_track_datum *track, long sound_index, unsigned long *in_out_random_seed);
static unsigned long looping_sound_track_get_range_permutation_flags(s_cache_file_sound_definition *definition, looping_sound_definition *loop_definition, looping_sound_datum *looping_sound, long track_index, short range_index, bool reset_flags);
static void looping_sound_track_set_range_permutation_flags(s_cache_file_sound_definition *definition, looping_sound_definition *loop_definition, looping_sound_datum *looping_sound, long track_index, short range_index, short new_permutation_index, unsigned long new_range_permutation_flags);
static long looping_sound_track_get_last_playing_permutation_index(s_cache_file_sound_definition *definition, looping_sound_definition *loop_definition, long pitch_range_index);
static unsigned long *looping_sound_track_get_random_seed(looping_sound_definition *definition, looping_sound_track_datum *track, s_looping_sound_component_track_data *track_data, bool sound_is_primary_sound);
static bool detail_sound_build_impulse_definition(looping_sound_detail *detail_definition, long loop_index, s_sound_impulse_definition *out_impulse_definition);
static void detail_sound_random_offset(looping_sound_detail *detail_definition, real_vector3d *offset);
static long looping_sound_find(long definition_index, long identifier);
static void render_debug_looping_sound(long definition_index, s_sound_source const *source);

/* ---------- globals */

s_data_array *g_looping_sound_data;

static real const sound_inaudible_fade_back_in_time = 0.5f;
static real const sound_pitch_range_fade_time = 0.75f;

static s_sound_tracker const g_loop_track_tracker =
{
	track_loop_track_sound,
	looping_sound_in_channel,
	NULL,
	looping_sound_update_output_properties,
	looping_sound_stop,
	NULL,
	are_loop_tracks_equivalent,
	NULL
};

static s_sound_tracker const g_loop_detail_tracker =
{
	(bool (*)(long, long, void const *, s_sound_source *))track_loop_detail_impulse_sound,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	(bool (*)(void const *, void const *))are_detail_sounds_equivalent,
	NULL
};

static e_looping_sound_playback_state const g_next_playback_state[k_number_of_looping_sound_playback_states] =
{
	_looping_sound_playback_loop,
	_looping_sound_playback_loop,
	_looping_sound_playback_stop,
	_looping_sound_playback_alt_out,
	_looping_sound_playback_alt_out,
	_looping_sound_playback_loop,
	_looping_sound_playback_alt_stop
};

static e_looping_sound_playback_state const g_next_alternate_playback_state[k_number_of_looping_sound_playback_states] =
{
	_looping_sound_playback_alt_in,
	_looping_sound_playback_alt_in,
	_looping_sound_playback_stop,
	_looping_sound_playback_alt_loop,
	_looping_sound_playback_alt_loop,
	_looping_sound_playback_alt_in,
	_looping_sound_playback_alt_stop
};

tag_reference looping_sound_track::*const g_loop_component_offsets[k_number_of_looping_sound_playback_states] =
{
	&looping_sound_track::start_sound,
	&looping_sound_track::loop_sound,
	&looping_sound_track::stop_sound,
	&looping_sound_track::alternate_transition_in_sound,
	&looping_sound_track::alternate_loop_sound,
	&looping_sound_track::alternate_transition_out_sound,
	&looping_sound_track::alternate_stop_sound
};

/* ---------- inline code */

inline bool looping_sound_track_datum::in_alternate_state() const
{
	return TEST_BIT(k_alternate_playback_state_mask, current_playback_state);
}

inline bool looping_sound_track_datum::state_change_pending(looping_sound_track *track_definition) const
{
	return current_playback_state != queued_playback_state && get_queued_definition_index(track_definition) != NONE;
}

inline long looping_sound_track_datum::get_queued_definition_index(looping_sound_track *track_definition) const
{
	match_assert(THIS_FILE, 255, queued_playback_state.in_range());

	return (track_definition->*g_loop_component_offsets[queued_playback_state]).index;
}

inline bool looping_sound_track_datum::can_use_marker_transition() const
{
	unsigned long const k_transition_playback_states = FLAG(_looping_sound_playback_start) | FLAG(_looping_sound_playback_alt_in) | FLAG(_looping_sound_playback_alt_out);
	bool must_play_entire_state = TEST_BIT(k_transition_playback_states, current_playback_state)
		&& (queued_playback_state == g_next_alternate_playback_state[current_playback_state]
			|| queued_playback_state == g_next_playback_state[current_playback_state]);

	return !must_play_entire_state;
}

inline bool looping_sound_datum::ordered_permutations_finished() const
{
	return loop_flags.test(_looping_sound_datum_ordered_permutations_finished_bit);
}

inline bool looping_sound_datum::alternate() const
{
	return loop_flags.test(_looping_sound_datum_play_alternate_bit);
}

inline bool looping_sound_datum::wait_until_components_finish() const
{
	return loop_flags.test(_looping_sound_datum_play_to_completion_bit);
}

inline bool looping_sound_datum::can_play_details() const
{
	return !loop_flags.test(_looping_sound_datum_dont_play_details_bit);
}

inline c_track_sound::c_track_sound(long sound_index)
{
	m_sound_index = sound_index;

	sound_datum *sound = sound_get(m_sound_index);

	match_assert(THIS_FILE, 341, sound->tracker==&g_loop_track_tracker);

	m_track_data = (s_looping_sound_component_track_data *)sound->track_data;
}

inline s_looping_sound_component_track_data *c_track_sound::get_track_data()
{
	return m_track_data;
}

inline long c_track_sound::get_next_index() const
{
	return m_track_data->next_track_sound_index;
}

inline c_track_sound_iterator::c_track_sound_iterator(long primary_sound_index)
{
	m_start_sound_index = primary_sound_index;
	m_iter_sound_index = primary_sound_index;
	m_iteration_count = 0;
}

inline bool c_track_sound_iterator::next()
{
	if (m_iteration_count > 0 && m_iter_sound_index != NONE)
	{
		m_iter_sound_index = c_track_sound(m_iter_sound_index).get_next_index();

		if (m_iter_sound_index == m_start_sound_index)
		{
			m_iter_sound_index = NONE;
		}
	}

	m_iteration_count++;

	return m_iter_sound_index != NONE;
}

inline long c_track_sound_iterator::get_index() const
{
	return m_iter_sound_index;
}

/* ---------- code */

#ifdef OPENH2_NATIVE
/* port: each track and detail gets a fixed slot in the looping sound datum. */
static void looping_sound_check_definition(looping_sound_definition const *definition)
{
	if (definition->tracks.count > k_maximum_tracks_per_looping_sound ||
		definition->details.count > k_maximum_details_per_looping_sound ||
		!cache_file_tag_block_valid<looping_sound_track>(definition->tracks) ||
		!cache_file_tag_block_valid<looping_sound_detail>(definition->details))
		throw std::runtime_error("Invalid looping sound definition");
}

/* port: the mix uses one slot per overlapping pitch range. */
static void looping_sound_check_pitch_range(long count, long index)
{
	if (count < 0 || count > MAXIMUM_PITCH_RANGES_PER_SOUND || (index != NONE && (index < 0 || index >= count)))
		throw std::runtime_error("Invalid looping sound pitch range");
}
#endif

bool looping_sound_initialize(void)
{
	match_assert(THIS_FILE, 408, !g_looping_sound_data);

	g_looping_sound_data = runtime_state_data_new("looping sounds", k_maximum_looping_sounds, sizeof(looping_sound_datum));

	if (g_looping_sound_data)
	{
		data_make_valid(g_looping_sound_data);
	}

	return g_looping_sound_data != NULL;
}

void looping_sound_initialize_for_new_structure_bsp(void)
{
	for (long loop_index = data_next_index(g_looping_sound_data, NONE); loop_index != NONE; loop_index = data_next_index(g_looping_sound_data, loop_index))
	{
		looping_sound_datum *loop = looping_sound_get(loop_index);

		if (loop->source.spatialization_mode == _sound_spatialization_mode_absolute)
		{
			scenario_location_from_point(&loop->source.location.game_location, &loop->source.location.position);
		}
	}
}

void looping_sound_dispose_from_old_map(void)
{
	if (g_looping_sound_data)
	{
		data_delete_all(g_looping_sound_data);
	}
}

void looping_sound_dispose(void)
{
	if (g_looping_sound_data)
	{
		g_looping_sound_data = NULL;
	}
}

void looping_sound_manager_reset(void)
{
	if (g_looping_sound_data)
	{
		c_data_iterator<looping_sound_datum> loop_iterator;

		loop_iterator.begin(g_looping_sound_data);

		while (loop_iterator.next())
		{
			looping_sound_delete(loop_iterator.get_index());
		}
	}
}

bool sound_refresh_looping(long definition_index, unsigned long playback_flags, long identifier, long controller_identifier, s_sound_source const *in_source, e_looping_sound_refresh_state refresh_state, unsigned long loop_flags, real force_stop_time)
{
	bool stopped = refresh_state == _looping_sound_refresh_stop;

	if (definition_index != NONE)
	{
		bool loop_alternate = TEST_BIT(loop_flags, _looping_sound_use_alternate_bit);
		real_vector3d forward;

		match_assert(THIS_FILE, 494, in_source);
		match_assert(THIS_FILE, 498, in_source->flags.test(_sound_source_invalid_bit) || in_source->spatialization_mode==_sound_spatialization_mode_none || valid_real_normal3d(game_sound_dequantize_normal3d(in_source->location.quantized_forward, &forward)));

		if (sound_is_active())
		{
			looping_sound_definition *definition_a = looping_sound_definition_get(definition_index);
#ifdef OPENH2_NATIVE
			/* port: check tracks and details before allocating or refreshing a loop. */
			looping_sound_check_definition(definition_a);
#endif
			bool synchronize_on_definition = in_source->spatialization_mode != _sound_spatialization_mode_none && TEST_BIT(definition_a->flags, _looping_sound_combine_all_3d_instances_bit);
			long loop_identifier = synchronize_on_definition ? create_sound_identifier(definition_index, _sound_identifier_definition) : identifier;
			long loop_index = looping_sound_find(definition_index, loop_identifier);
			bool created = false;

			stopped = true;

			if (loop_index != NONE && TEST_BIT(loop_flags, _looping_sound_music_bit) && refresh_state == _looping_sound_refresh_start)
			{
				refresh_state = _looping_sound_refresh_loop;
			}

			if (loop_index == NONE && TEST_BIT(k_looping_sound_refresh_create_flags, refresh_state))
			{
				loop_index = looping_sound_new(definition_index, playback_flags, loop_identifier, controller_identifier, in_source);
				created = true;
			}

			if (loop_index != NONE)
			{
				looping_sound_datum *loop = looping_sound_get(loop_index);

				match_assert(THIS_FILE, 537, loop->definition_index==definition_index);

				loop->playback_flags.set_unsafe((unsigned short)playback_flags);

				if (!in_source->flags.test(_sound_source_invalid_bit))
				{
					loop->source = *in_source;
				}
				else
				{
					match_assert(THIS_FILE, 546, !TEST_BIT(k_looping_sound_refresh_create_flags, refresh_state));
				}

				render_debug_looping_sound(definition_index, &loop->source);

				if (synchronize_on_definition)
				{
					if (loop->flip_flop != sound_manager_get_flip_flop())
					{
						loop->override_speaker_gains.set_all(0.0f);
					}

					real distance;
					real maximum_distance = loop->source.flags.test(_sound_source_overrides_maximum_distance_bit) ? loop->source.override_maximum_distance : definition_a->runtime_maximum_distance;
					long listener_index = source_audible(&loop->source, maximum_distance, &distance);

					if (listener_index != NONE)
					{
						real_point3d listener_local_position;
						c_static_array<real, k_number_of_positional_speakers> speaker_gains;
						real minimum_distance = loop->source.flags.test(_sound_source_overrides_minimum_distance_bit) ? loop->source.override_minimum_distance : definition_a->runtime_minimum_distance;

						minimum_distance = MAX(minimum_distance, 0.001f);

						real attenuation = calculate_distance_attenuation(minimum_distance, maximum_distance, distance);

						sound_source_get_world_position(&loop->source, listener_index, &listener_local_position);

						if (loop->source.spatialization_mode == _sound_spatialization_mode_absolute)
						{
							s_sound_listener const *listener = sound_manager_get_listener(listener_index);

							matrix4x3_inverse_transform_point(&listener->matrix, &listener_local_position, &listener_local_position);
						}

						if (distance > minimum_distance)
						{
							normalize3d((real_vector3d *)&listener_local_position);
						}

						calculate_positional_speaker_gain((real_vector3d *)&listener_local_position, &speaker_gains, true);

						real power_attenuation = 1.0f;

						{
							real speaker_power = 0.0f;

							for (long speaker_index = 0; speaker_index < k_number_of_positional_speakers; speaker_index++)
							{
								speaker_power += (speaker_gains[speaker_index] * attenuation) * (speaker_gains[speaker_index] * attenuation);
							}

							if (speaker_power > 1.0f)
							{
								power_attenuation = 1.0f / speaker_power;
							}
						}

						for (long speaker_index = 0; speaker_index < k_number_of_positional_speakers; speaker_index++)
						{
							loop->override_speaker_gains[speaker_index] += power_attenuation * attenuation * speaker_gains[speaker_index];
						}
					}

					loop->playback_flags.set(_sound_playback_3d_bit, false);
				}

				loop->flip_flop = sound_manager_get_flip_flop();

				if ((refresh_state == _looping_sound_refresh_stop || loop->ordered_permutations_finished()) && loop->component_sound_count == 0)
				{
					looping_sound_delete(loop_index);
				}
				else
				{
					stopped = false;

					for (long track_index = 0; track_index < definition_a->tracks.count; track_index++)
					{
						looping_sound_track *track_definition = TAG_BLOCK_GET_ELEMENT(&definition_a->tracks, track_index, looping_sound_track);
						looping_sound_track_datum *track = &loop->tracks[track_index];
						unsigned long *frame_random_seed = looping_sound_track_get_random_seed(definition_a, track, NULL, false);
						bool track_alternate = loop_alternate;

						if (track_definition->alternate_transition_in_sound.index == NONE
							&& track_definition->alternate_loop_sound.index == NONE
							&& track_definition->alternate_stop_sound.index == NONE
							&& track_definition->alternate_transition_out_sound.index == NONE
							&& !TEST_BIT(track_definition->flags, _fade_in_alternate_bit)
							&& !TEST_BIT(track_definition->flags, _fade_out_at_alt_stop_bit))
						{
							track_alternate = false;
						}

						if (created)
						{
							track->pitch_scale = loop->source.scale;
							track->playing_sound_count = 0;
						}

						if (created || track->primary_sound_index == NONE)
						{
							track->primary_sound_index = NONE;
							track->current_playback_state = track_alternate ? _looping_sound_playback_alt_in : _looping_sound_playback_start;
							track->queued_playback_state = track->current_playback_state;
						}

						if (refresh_state == _looping_sound_refresh_start && track_definition->start_sound.index != NONE)
						{
							long old_stop_index = looping_sound_find_sound(loop_index, track_definition->stop_sound.index, NONE, (short)track_index);

							if (!TEST_BIT(track_definition->flags, _fade_in_at_start_bit))
							{
								track->primary_sound_index = looping_sound_new_sound(loop_index, track_definition->start_sound.index, NONE, (short)track_index, _sound_start_track, frame_random_seed);
							}
							else
							{
								looping_sound_new_sound(loop_index, track_definition->start_sound.index, NONE, (short)track_index, _sound_impulse, frame_random_seed);

								if (old_stop_index != NONE)
								{
									sound_start_fade(_sound_fade_mode_crossfade, _sound_fade_in_loop_start, track_definition->fade_in_duration, NONE, old_stop_index);
								}

								loop_track_fade_in(_sound_fade_mode_crossfade, _sound_fade_in_loop_start, track_definition->fade_in_duration, track->primary_sound_index);
							}

							track->current_playback_state = _looping_sound_playback_start;
							track->queued_playback_state = track->current_playback_state;
						}

						match_assert(THIS_FILE, 699, track->current_playback_state.in_range());
						match_assert(THIS_FILE, 700, track->queued_playback_state.in_range());

						if (refresh_state != _looping_sound_refresh_stop && !loop->ordered_permutations_finished())
						{
							long next_loop_definition_index = NONE;
							long transition_impulse_definition_index = NONE;
							c_flags<e_looping_sound_playback_state, unsigned long, k_number_of_looping_sound_playback_states> impulse_states;

							impulse_states.set(_looping_sound_playback_start, TEST_BIT(track_definition->flags, _fade_in_at_start_bit));
							impulse_states.set(_looping_sound_playback_stop, TEST_BIT(track_definition->flags, _fade_out_at_stop_bit));
							impulse_states.set(_looping_sound_playback_alt_stop, TEST_BIT(track_definition->flags, _fade_out_at_stop_bit));
							impulse_states.set(_looping_sound_playback_alt_in, TEST_BIT(track_definition->flags, _fade_in_alternate_bit));
							impulse_states.set(_looping_sound_playback_alt_out, TEST_BIT(track_definition->flags, _fade_in_alternate_bit));

							if (!track->state_change_pending(track_definition) || track_alternate != track->in_alternate_state())
							{
								bool use_alternate = stopped ? track->in_alternate_state() : track_alternate;
								e_looping_sound_playback_state current_state = track->current_playback_state;
								e_looping_sound_playback_state next_state = use_alternate ? g_next_alternate_playback_state[current_state] : g_next_playback_state[current_state];

								while (next_state != current_state)
								{
									tag_reference const *loop_sound_reference = g_loop_component_offsets[next_state] != NULL ? &(track_definition->*g_loop_component_offsets[next_state]) : NULL;

									if (loop_sound_reference != NULL && loop_sound_reference->index != NONE)
									{
										if (!impulse_states.test(next_state))
										{
											next_loop_definition_index = loop_sound_reference->index;
											break;
										}

										transition_impulse_definition_index = loop_sound_reference->index;
									}

									current_state = next_state;
									next_state = use_alternate ? g_next_alternate_playback_state[current_state] : g_next_playback_state[current_state];
								}

								track->queued_playback_state = next_state;
							}

							if (transition_impulse_definition_index != NONE)
							{
								looping_sound_new_sound(loop_index, transition_impulse_definition_index, NONE, (short)track_index, _sound_impulse, frame_random_seed);
							}

							if (next_loop_definition_index != NONE || track_alternate != track->in_alternate_state())
							{
								bool create_start_loop = refresh_state == _looping_sound_refresh_start && TEST_BIT(track_definition->flags, _fade_in_at_start_bit);

								if (track->primary_sound_index == NONE || create_start_loop)
								{
									if (next_loop_definition_index != NONE)
									{
										s_cache_file_sound_definition *loop_sound_definition = sound_definition_get(next_loop_definition_index);
										s_sound_definition_playback_parameters const *playback = sound_definition_get_playback_parameters(loop_sound_definition);
										short starting_pitch_range_index = sound_definition_find_pitch_range_by_pitch(loop_sound_definition, sound_definition_map_pitch(loop_sound_definition, playback->pitch_bounds.lower_bound, track->pitch_scale), NONE);
										long sound_index = looping_sound_find_or_create_sound(loop_index, next_loop_definition_index, starting_pitch_range_index, (short)track_index, _sound_loop_track, frame_random_seed);

										if (sound_index != NONE)
										{
											if (refresh_state == _looping_sound_refresh_start)
											{
												if (TEST_BIT(track_definition->flags, _fade_in_at_start_bit))
												{
													sound_start_fade(_sound_fade_mode_crossfade, _sound_fade_in_loop_start, track_definition->fade_in_duration, sound_index, NONE);
												}
											}
											else
											{
												sound_start_fade(_sound_fade_mode_crossfade, _sound_fade_in_loop_component, sound_inaudible_fade_back_in_time, sound_index, NONE);
											}

											track->primary_sound_index = sound_index;
											track->current_playback_state = track->queued_playback_state;
										}
									}
								}
								else
								{
									sound_datum const *primary_sound = sound_get(track->primary_sound_index);

									if (primary_sound->definition_index != next_loop_definition_index
										&& track_alternate != track->in_alternate_state()
										&& TEST_BIT(track_definition->flags, _fade_in_alternate_bit))
									{
										long sound_index = next_loop_definition_index != NONE ? looping_sound_find_or_create_sound(loop_index, next_loop_definition_index, NONE, (short)track_index, _sound_loop_track, frame_random_seed) : NONE;

										if (sound_index != NONE || next_loop_definition_index == NONE)
										{
											sound_start_fade(_sound_fade_mode_crossfade, _sound_fade_in_alternate_loop, track_definition->alternate_crossfade_duration, sound_index, track->primary_sound_index);
											track->primary_sound_index = sound_index;
											track->current_playback_state = track_alternate ? _looping_sound_playback_alt_loop : _looping_sound_playback_loop;
											track->queued_playback_state = track->current_playback_state;
										}
									}
								}
							}
						}
						else if (loop->last_refresh_state != _looping_sound_refresh_stop)
						{
							if (force_stop_time != 0.0f)
							{
								if (track->primary_sound_index != NONE)
								{
									loop_track_fade_out(_sound_fade_out_loop_forced_stop, force_stop_time, track->primary_sound_index);
								}
							}
							else
							{
								bool treat_track_as_alternate = track->in_alternate_state()
									&& (TEST_BIT(track_definition->flags, _fade_out_at_alt_stop_bit) || track_definition->alternate_stop_sound.index != NONE);
								bool fade_on_stop = treat_track_as_alternate ? TEST_BIT(track_definition->flags, _fade_out_at_alt_stop_bit) : TEST_BIT(track_definition->flags, _fade_out_at_stop_bit);
								long stop_definition_index = treat_track_as_alternate ? track_definition->alternate_stop_sound.index : track_definition->stop_sound.index;

								if (track->primary_sound_index != NONE
									&& (fade_on_stop || (stop_definition_index == NONE && !TEST_BIT(definition_a->flags, _looping_sound_fake_impulse_sound_bit))))
								{
									loop_track_fade_out(_sound_fade_out_loop_by_definition,
										track->in_alternate_state() && TEST_BIT(track_definition->flags, _fade_out_at_alt_stop_bit)
											? track_definition->alternate_fade_out_duration
											: track_definition->fade_out_duration,
										track->primary_sound_index);
								}

								if (stop_definition_index != NONE)
								{
									if (fade_on_stop)
									{
										looping_sound_new_sound(loop_index, stop_definition_index, NONE, (short)track_index, _sound_impulse, frame_random_seed);
									}
									else if (track->primary_sound_index != NONE)
									{
										sound_datum *primary_sound = sound_get(track->primary_sound_index);

										if (primary_sound->playing_channel_index != NONE)
										{
											track->queued_playback_state = treat_track_as_alternate ? _looping_sound_playback_alt_stop : _looping_sound_playback_stop;
											primary_sound->type = _sound_stopping_track;
										}
									}
								}
							}
						}
					}

					if (loop->component_sound_count == 0 && source_audible(&loop->source, looping_sound_source_get_maximum_distance(&loop->source, loop->definition_index), NULL) == NONE)
					{
						looping_sound_delete(loop_index);
					}
					else
					{
						loop->loop_flags.set(_looping_sound_datum_play_alternate_bit, loop_alternate);
						loop->loop_flags.set(_looping_sound_datum_play_to_completion_bit, TEST_BIT(loop_flags, _looping_sound_play_to_completion_bit));
						loop->loop_flags.set(_looping_sound_datum_dont_play_details_bit, TEST_BIT(loop_flags, _looping_sound_dont_play_details_bit));
						loop->last_refresh_state = refresh_state;
					}
				}
			}
			else if (created)
			{
				stopped = false;
			}
		}
	}
	else
	{
		stopped = true;
	}

	return stopped;
}

static void looping_sound_in_channel(long looping_sound_index, long sound_definition_index, long sound_datum_index, void *update_data)
{
	if (!sound_is_fading_out(sound_datum_index))
	{
		looping_sound_datum *loop = looping_sound_try_and_get(looping_sound_index);

		if (loop)
		{
			s_looping_sound_component_track_data const *track_data = (s_looping_sound_component_track_data const *)update_data;

			match_assert(THIS_FILE, 959, loop->tracks[track_data->track_index].playing_sound_count<CHAR_MAX);

			loop->tracks[track_data->track_index].playing_sound_count += 1;
		}
	}
}

static bool looping_sound_update_output_properties(long source_identifier, long definition_index, void const *update_data, s_sound_output_parameters *output_parameters)
{
	bool override = false;
	looping_sound_datum *loop = looping_sound_try_and_get(source_identifier);

	if (loop && loop->loop_identifier == create_sound_identifier(loop->definition_index, _sound_identifier_definition))
	{
		s_cache_file_sound_definition const *definition = sound_definition_get(definition_index);

		for (long speaker_index = 0; speaker_index < k_number_of_positional_speakers; speaker_index++)
		{
			real_decibel speaker_gain_db = real_gain_to_decibels(loop->override_speaker_gains[speaker_index]);

			output_parameters->speaker_output_db[speaker_index] = loop->source.gain_db + sound_definition_map_gain_db(definition, speaker_gain_db, loop->source.scale);
		}

		SET_BIT(output_parameters->output_flags, _sound_playback_override_speaker_output_bit, true);
		override = true;
	}

	return override;
}

static void looping_sound_stop(long looping_sound_identifier, long sound_datum_index, e_sound_event_stop_reason unused_stop_reason)
{
	looping_sound_datum *loop = looping_sound_try_and_get(looping_sound_identifier);
	sound_datum *sound = sound_get(sound_datum_index);
	s_looping_sound_component_track_data const *track_data = (s_looping_sound_component_track_data const *)sound->track_data;
	long loop_track_index = track_data->track_index;

	match_assert(THIS_FILE, 1005, IN_RANGE(loop_track_index, 0, (long)NUMBEROF(loop->tracks)-1));

	long next_primary_sound_index = NONE;

	if (track_data->next_track_sound_index != sound_datum_index)
	{
		sound_datum *prev_sound = sound_get(track_data->prev_track_sound_index);

		match_assert(THIS_FILE, 1013, prev_sound->tracker==&g_loop_track_tracker);

		s_looping_sound_component_track_data *prev_track_data = (s_looping_sound_component_track_data *)prev_sound->track_data;
		sound_datum *next_sound = sound_get(track_data->next_track_sound_index);

		match_assert(THIS_FILE, 1017, next_sound->tracker==&g_loop_track_tracker);

		s_looping_sound_component_track_data *next_track_data = (s_looping_sound_component_track_data *)next_sound->track_data;

		prev_track_data->next_track_sound_index = track_data->next_track_sound_index;
		next_track_data->prev_track_sound_index = track_data->prev_track_sound_index;
		next_primary_sound_index = track_data->next_track_sound_index;
	}
	else
	{
		match_assert(THIS_FILE, 1027, track_data->prev_track_sound_index==sound_datum_index);
	}

	if (loop)
	{
		loop->component_sound_count -= 1;

		match_assert(THIS_FILE, 1034, loop->component_sound_count>=0);

		if (loop->tracks[loop_track_index].primary_sound_index == sound_datum_index)
		{
			loop->tracks[loop_track_index].primary_sound_index = next_primary_sound_index;
		}
	}

	if (track_data->playback_controller_index != NONE)
	{
		c_sound_playback_controller *controller = sound_playback_controller_try_and_get(track_data->playback_controller_index);

		if (controller && track_data->controller_synch_id == NONE)
		{
			controller->synchronized_sound_ready(NONE);
		}
	}
}

static long looping_sound_new(long definition_index, unsigned long playback_flags, long identifier, long controller_identifier, s_sound_source const *source)
{
	long loop_index = NONE;

	if (sound_is_active())
	{
		loop_index = datum_new(g_looping_sound_data);

		if (loop_index != NONE)
		{
			looping_sound_datum *loop = looping_sound_get(loop_index);

			loop->definition_index = definition_index;
			loop->playback_flags.set_unsafe((unsigned short)playback_flags);
			loop->loop_identifier = identifier;
			loop->playback_controller_index = sound_playback_controller_find_or_create(controller_identifier);
			loop->component_sound_count = 0;
			loop->loop_flags.clear();

			looping_sound_definition *loop_definition = looping_sound_definition_get(definition_index);

			for (long detail_index = 0; detail_index < loop_definition->details.count; detail_index++)
			{
				looping_sound_detail_datum *detail = &loop->details[detail_index];
				looping_sound_detail *detail_definition = TAG_BLOCK_GET_ELEMENT(&loop_definition->details, detail_index, looping_sound_detail);
				real period = TEST_BIT(detail_definition->flags, _detail_start_immediately_bit) ? 0.0f : _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1093, detail_definition->period_lower_bound, detail_definition->period_upper_bound);

				detail->next_play_time = (long)(g_sound_manager_globals->render_time + 1000.0f * period);
			}

			if (TEST_BIT(loop_definition->flags, _looping_sound_synchronize_tracks_bit) || TEST_BIT(loop_definition->flags, _looping_sound_synchronize_bit))
			{
				c_sound_playback_controller *controller = sound_playback_controller_get(loop->playback_controller_index);

				for (long track_index = 0; track_index < loop_definition->tracks.count; track_index++)
				{
					looping_sound_track_datum *track = &loop->tracks[track_index];

					track->deterministic_random_seed = controller->get_random_seed();
				}
			}
		}
	}

	return loop_index;
}

static void looping_sound_delete(long loop_index)
{
	looping_sound_datum *loop = looping_sound_get(loop_index);

	sound_playback_controller_release_reference(loop->playback_controller_index);
	datum_delete(g_looping_sound_data, loop_index);
}

void process_looping_sounds(bool game_sound_updated_this_frame)
{
	for (long loop_index = data_next_index(g_looping_sound_data, NONE); loop_index != NONE; loop_index = data_next_index(g_looping_sound_data, loop_index))
	{
		looping_sound_datum *loop = looping_sound_get(loop_index);

		if (game_sound_updated_this_frame
			&& loop->flip_flop != sound_manager_get_flip_flop()
			&& (!loop->wait_until_components_finish() || loop->component_sound_count == 0))
		{
			looping_sound_delete(loop_index);
		}
		else
		{
			looping_sound_definition *definition = looping_sound_definition_get(loop->definition_index);
#ifdef OPENH2_NATIVE
			/* port: bound the complete loop before walking its slots. */
			looping_sound_check_definition(definition);
#endif

			for (long track_index = 0; track_index < definition->tracks.count; track_index++)
			{
				looping_sound_track *track_definition = TAG_BLOCK_GET_ELEMENT(&definition->tracks, track_index, looping_sound_track);
				looping_sound_track_datum *track = &loop->tracks[track_index];

				track->playing_sound_count = 0;

				if (loop->last_refresh_state != _looping_sound_refresh_stop)
				{
					if (track->primary_sound_index != NONE)
					{
						sound_datum const *primary_sound = sound_get(track->primary_sound_index);
						s_cache_file_sound_definition const *primary_sound_definition = sound_definition_get(primary_sound->definition_index);
						s_sound_definition_playback_parameters const *playback = sound_definition_get_playback_parameters(primary_sound_definition);

						if (!realcmp(playback->maximum_bend, 0.0f))
						{
							interpolate_scalar(&track->pitch_scale, loop->source.scale, playback->maximum_bend * g_sound_manager_globals->seconds_elapsed);
						}
						else
						{
							track->pitch_scale = loop->source.scale;
						}
					}

					if (game_sound_updated_this_frame && track->primary_sound_index != NONE)
					{
						sound_datum const *primary_sound = sound_get(track->primary_sound_index);
						long active_sound_definition_index = primary_sound->definition_index;
						s_cache_file_sound_definition *definition = sound_definition_get(active_sound_definition_index);
#ifdef OPENH2_NATIVE
						/* port: validate the range before selecting a new pitch. */
						if (TEST_BIT(definition->flags, _sound_definition_overlapping_pitch_ranges_bit))
							looping_sound_check_pitch_range(sound_definition_get_pitch_range_count(definition), primary_sound->pitch_range_index);
#endif
						real pitch = sound_definition_map_pitch(definition, primary_sound->pitch, track->pitch_scale);
						c_sound_playback_controller *controller = sound_playback_controller_get(loop->playback_controller_index);
						unsigned long frame_random_seed = controller->get_random_seed();
						short new_best_range_index = sound_definition_find_pitch_range_by_pitch(definition, pitch, primary_sound->pitch_range_index);

						if (TEST_BIT(definition->flags, _sound_definition_overlapping_pitch_ranges_bit))
						{
							unsigned long playing_pitch_range_flags = 0;
							unsigned long active_pitch_range_flags = 0;
							long active_pitch_range_count = 0;
							c_static_array<real_decibel, MAXIMUM_PITCH_RANGES_PER_SOUND> pitch_range_gains;
							c_static_array<long, MAXIMUM_PITCH_RANGES_PER_SOUND> pitch_range_sounds;

							pitch_range_gains.set_all(k_minimum_sound_gain_db);
							pitch_range_sounds.set_all(NONE);

							{
								c_track_sound_iterator track_sound_iterator(track->primary_sound_index);

								while (track_sound_iterator.next())
								{
									long sound_index = track_sound_iterator.get_index();
									sound_datum const *sound = sound_get(sound_index);

									if (sound->definition_index == active_sound_definition_index && sound->type == _sound_loop_track)
									{
#ifdef OPENH2_NATIVE
										/* port: validate each active track before indexing the mix. */
										if (sound->pitch_range_index == NONE)
											throw std::runtime_error("Missing looping sound pitch range");
										looping_sound_check_pitch_range(sound_definition_get_pitch_range_count(definition), sound->pitch_range_index);
#endif
										match_assert(THIS_FILE, 1223, pitch_range_sounds[sound->pitch_range_index]==NONE);

										pitch_range_sounds[sound->pitch_range_index] = sound_index;

										if (sound->flags.test(_sound_playing_bit))
										{
											SET_BIT(playing_pitch_range_flags, sound->pitch_range_index, true);
										}
									}
								}
							}

							for (long pitch_range_index = 0, pitch_range_count = sound_definition_get_pitch_range_count(definition); pitch_range_index < pitch_range_count; pitch_range_index++)
							{
								s_cache_file_sound_pitch_range *range = sound_definition_get_pitch_range(definition, pitch_range_index);
								s_sound_parameter_range_shorts const *pitch_range_bend = sound_pitch_range_get_bend_bounds(range);

								pitch_range_gains[pitch_range_index] = sound_pitch_range_map_gain_db(definition, range, pitch);

								if (IN_RANGE(pitch, pitch_range_bend->lower_bound, pitch_range_bend->upper_bound))
								{
									active_pitch_range_count++;
									SET_BIT(active_pitch_range_flags, pitch_range_index, true);
								}
							}

							for (long pitch_range_index = 0, pitch_range_count = sound_definition_get_pitch_range_count(definition); pitch_range_index < pitch_range_count; pitch_range_index++)
							{
								if (!TEST_BIT(active_pitch_range_flags, pitch_range_index) && pitch_range_sounds[pitch_range_index] != NONE)
								{
									sound_stop(pitch_range_sounds[pitch_range_index], _sound_stopped_killed_by_loop);
									pitch_range_sounds[pitch_range_index] = NONE;
								}

								if (TEST_BIT(active_pitch_range_flags, pitch_range_index) && pitch_range_sounds[pitch_range_index] == NONE)
								{
									long sound_index = looping_sound_new_sound(loop_index, active_sound_definition_index, pitch_range_index, (short)track_index, _sound_loop_track, &frame_random_seed);

									if (sound_index != NONE)
									{
										if (new_best_range_index == pitch_range_index)
										{
											track->primary_sound_index = sound_index;
										}

										sound_datum *sound = sound_get(sound_index);

										sound->gain_db = k_minimum_sound_gain_db;
										pitch_range_sounds[pitch_range_index] = sound_index;
									}
								}

								if (pitch_range_sounds[pitch_range_index] != NONE)
								{
									sound_datum *sound = sound_get(pitch_range_sounds[pitch_range_index]);
									c_track_sound track_sound(pitch_range_sounds[pitch_range_index]);
									s_looping_sound_component_track_data *track_data = track_sound.get_track_data();

									sound->gain_db = pitch_range_gains[pitch_range_index] + track_definition->gain_db;
									track_data->interpolate_on_playing_sound_count = NONE;
								}
							}
						}
						else if (new_best_range_index != primary_sound->pitch_range_index)
						{
							long sound_index = looping_sound_find_or_create_sound(primary_sound->source_identifier, primary_sound->definition_index, new_best_range_index, (short)track_index, _sound_loop_track, &frame_random_seed);

							if (sound_index != NONE)
							{
								sound_datum *new_sound = sound_get(sound_index);

								new_sound->pitch = primary_sound->pitch;
								sound_start_fade(_sound_fade_mode_crossfade, _sound_fade_crossfade_to_more_appropriate_pitch, sound_pitch_range_fade_time, sound_index, track->primary_sound_index);
								track->primary_sound_index = sound_index;
							}
						}
					}
				}
			}

			if (loop->last_refresh_state != _looping_sound_refresh_stop && loop->can_play_details())
			{
				for (long detail_index = 0; detail_index < definition->details.count; detail_index++)
				{
					looping_sound_detail_datum *detail = &loop->details[detail_index];
					looping_sound_detail *detail_definition = TAG_BLOCK_GET_ELEMENT(&definition->details, detail_index, looping_sound_detail);

					if (detail_definition->sound.index != NONE && detail->next_play_time < g_sound_manager_globals->render_time)
					{
						if ((!TEST_BIT(detail_definition->flags, _detail_dont_play_with_alternate_bit) || !loop->alternate())
							&& (!TEST_BIT(detail_definition->flags, _detail_dont_play_without_alternate_bit) || loop->alternate()))
						{
							s_sound_impulse_definition impulse_definition;

							if (detail_sound_build_impulse_definition(detail_definition, loop_index, &impulse_definition))
							{
								e_sound_impulse_new_failure_reason reason;
								long detail_sound_index = sound_impulse_new(detail_definition->sound.index, &impulse_definition, &reason);

								if (detail_sound_index != NONE || reason == _sound_impulse_skipped)
								{
									real period = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1423, detail_definition->period_lower_bound, detail_definition->period_upper_bound);

									detail->next_play_time = (long)(g_sound_manager_globals->render_time + 1000.0f * period);
								}
							}
						}
					}
				}
			}
		}
	}
}

static long looping_sound_find_sound(long looping_sound_index, long definition_index, long override_pitch_range_index, short track_index)
{
	long sound_index = NONE;
	looping_sound_datum *looping_sound = looping_sound_get(looping_sound_index);
	looping_sound_track_datum const *track_datum = &looping_sound->tracks[track_index];
	c_track_sound_iterator track_sound_iterator(track_datum->primary_sound_index);

	while (track_sound_iterator.next())
	{
		sound_datum const *sound = sound_get(track_sound_iterator.get_index());

		if (sound->definition_index == definition_index && (override_pitch_range_index == NONE || sound->pitch_range_index == override_pitch_range_index))
		{
			sound_index = track_sound_iterator.get_index();
			break;
		}
	}

	return sound_index;
}

static long looping_sound_find_or_create_sound(long looping_sound_index, long definition_index, long override_pitch_range_index, short track_index, short type, unsigned long *in_out_random_seed)
{
	long sound_index = looping_sound_find_sound(looping_sound_index, definition_index, override_pitch_range_index, track_index);

	if (sound_index == NONE)
	{
		sound_index = looping_sound_new_sound(looping_sound_index, definition_index, override_pitch_range_index, track_index, type, in_out_random_seed);
	}

	return sound_index;
}

static long looping_sound_new_sound(long looping_sound_index, long definition_index, long override_pitch_range_index, short track_index, short type, unsigned long *in_out_random_seed)
{
	long sound_index = NONE;
	looping_sound_datum *looping_sound = looping_sound_get(looping_sound_index);
	looping_sound_definition *loop_definition = looping_sound_definition_get(looping_sound->definition_index);
	looping_sound_track *track_definition = TAG_BLOCK_GET_ELEMENT(&loop_definition->tracks, track_index, looping_sound_track);

	match_assert(THIS_FILE, 1507, in_out_random_seed);

	if (sound_definition_is_playable(definition_index, &looping_sound->source))
	{
		s_cache_file_sound_definition *definition = sound_definition_get(definition_index);
		real maximum_distance = sound_source_get_maximum_distance(&looping_sound->source, definition_index);
		long listener_index = source_audible(&looping_sound->source, maximum_distance, NULL);

		if (listener_index != NONE)
		{
			sound_index = datum_new(g_sound_data);

			if (sound_index != NONE)
			{
				s_sound_definition_playback_parameters const *playback = sound_definition_get_playback_parameters(definition);
				looping_sound_track_datum const *track_datum = &looping_sound->tracks[track_index];
				sound_datum *sound = sound_get(sound_index);

				sound->playing_channel_index = NONE;
				sound->listener_index = (char)listener_index;
				sound->flags.clear();
				/* Both bounds are the lower one, so the pitch is never random. */
				sound->pitch = _real_random_range(in_out_random_seed, NULL, THIS_FILE, 1530, playback->pitch_bounds.lower_bound, playback->pitch_bounds.lower_bound);
				sound->gain_db = track_definition->gain_db;
				sound->random_seed = *in_out_random_seed;
				sound->source_identifier = looping_sound_index;
				sound->source = looping_sound->source;
				sound->type = (char)type;
				sound->playback_flags = looping_sound->playback_flags.get_unsafe();
				sound->start_time = g_sound_manager_globals->render_time;
				sound->tracker = &g_loop_track_tracker;
				sound->fade_upper_time = 0;
				sound->fade_lower_time = 0;
				sound->override_voice_index = NONE;
				sound->override_speaker_index = NONE;
				sound->playback_controller_index = NONE;

				s_looping_sound_component_track_data *track_data = (s_looping_sound_component_track_data *)sound->track_data;

				track_data->track_index = track_index;
				track_data->flags.clear();
				track_data->random_seed = track_datum->deterministic_random_seed;
				track_data->range_permutation_flags = track_datum->deterministic_range_permutation_flags;
				track_data->next_track_sound_index = sound_index;
				track_data->prev_track_sound_index = sound_index;

				if (sound->type == _sound_loop_track && TEST_BIT(definition->flags, _sound_definition_overlapping_pitch_ranges_bit))
				{
					track_data->flags.set(_track_component_cannot_transition_bit, true);
				}

				if (TEST_BIT(loop_definition->flags, _looping_sound_synchronize_tracks_bit))
				{
					c_sound_playback_controller *controller = sound_playback_controller_get(looping_sound->playback_controller_index);

					controller->add_synch_count(1);
					track_data->playback_controller_index = looping_sound->playback_controller_index;
					track_data->controller_synch_id = NONE;
				}
				else
				{
					track_data->playback_controller_index = NONE;
				}

				{
					short new_pitch_range_index = (short)(override_pitch_range_index != NONE
						? override_pitch_range_index
						: sound_definition_find_pitch_range_by_pitch(definition, sound_definition_map_pitch(definition, sound->pitch, track_datum->pitch_scale), NONE));
					unsigned long range_permutation_flags = looping_sound_track_get_range_permutation_flags(definition, loop_definition, looping_sound, track_index, new_pitch_range_index, type == _sound_loop_track);
					long last_playing_permutation_index = looping_sound_track_get_last_playing_permutation_index(definition, loop_definition, new_pitch_range_index);
					short new_permutation_index = sound_definition_next_permutation_deterministic(definition, new_pitch_range_index, (short)last_playing_permutation_index, &range_permutation_flags, in_out_random_seed, NULL, false);

					looping_sound_track_set_range_permutation_flags(definition, loop_definition, looping_sound, track_index, new_pitch_range_index, new_permutation_index, range_permutation_flags);
					sound_set_playing_permutation(sound_index, definition_index, new_pitch_range_index, new_permutation_index, 0);
				}

				sound_make_permutation_ready(sound);
				looping_sound_link_track_sound(looping_sound_index, track_index, sound_index);

				if (false)
				{
					s_cache_file_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(definition, sound->pitch_range_index);
					s_cache_file_sound_permutation *sound_permutation = sound_get_playing_permutation(sound);
					unsigned long range_flags = sound_pitch_range_get_runtime_permutation_flags(definition, pitch_range);

					console_printf("playing (r:%d, p:%d)('%s') for loop %x range_flags: %x seed: %x",
						sound->pitch_range_index,
						sound->permutation_index,
						string_id_get_string_const(sound_permutation_get_name(sound_permutation)),
						looping_sound_index,
						range_flags,
						*in_out_random_seed);
				}

				match_assert(THIS_FILE, 1636, IN_RANGE(looping_sound->component_sound_count+1, 0, CHAR_MAX));

				looping_sound->component_sound_count += 1;

				if (sound_class_debug_get(definition->class_index)->dump_to_console)
				{
					char const *sound_tag_path = tag_get_name(definition_index);
					char const *sound_tag_name = tag_name_strip_path(sound_tag_path);
					char const *sound_output_name = path_add_parent_directory(sound_tag_path, sound_tag_name);
					char const *sound_permutation_name = string_id_get_string_const(sound_permutation_get_name(sound_get_playing_permutation(sound)));

					error(_error_category_sound, _error_delayed, "%d: playing %s: %s:%s", game_time_get(), sound_class_names[definition->class_index], sound_tag_path, sound_permutation_name);
					terminal_printf(global_real_argb_salmon, "playing %s: %s:%s", sound_class_names[definition->class_index], sound_output_name, sound_permutation_name);
				}
			}
		}
	}

	return sound_index;
}

static void looping_sound_link_track_sound(long looping_sound_index, short track_index, long sound_index)
{
	looping_sound_datum *looping_sound = looping_sound_get(looping_sound_index);
	looping_sound_track_datum const *track_datum = &looping_sound->tracks[track_index];
	sound_datum *sound = sound_get(sound_index);
	s_looping_sound_component_track_data *track_data = (s_looping_sound_component_track_data *)sound->track_data;

	if (track_datum->primary_sound_index != NONE)
	{
		sound_datum *primary_sound = sound_get(track_datum->primary_sound_index);

		match_assert(THIS_FILE, 1671, primary_sound->tracker==&g_loop_track_tracker);

		s_looping_sound_component_track_data *primary_track_data = (s_looping_sound_component_track_data *)primary_sound->track_data;

		track_data->next_track_sound_index = primary_track_data->next_track_sound_index;
		track_data->prev_track_sound_index = track_datum->primary_sound_index;
		primary_track_data->next_track_sound_index = sound_index;

		sound_datum *next_sound = sound_get(track_data->next_track_sound_index);

		match_assert(THIS_FILE, 1681, next_sound->tracker==&g_loop_track_tracker);

		s_looping_sound_component_track_data *next_track_data = (s_looping_sound_component_track_data *)next_sound->track_data;

		match_assert(THIS_FILE, 1684, next_track_data->prev_track_sound_index==track_datum->primary_sound_index);

		next_track_data->prev_track_sound_index = sound_index;
	}
}

static void loop_track_fade_out(sound_event_fade_reason reason, real seconds, long fade_out_sound_index)
{
	if (fade_out_sound_index != NONE)
	{
		c_track_sound_iterator track_iterator(fade_out_sound_index);

		while (track_iterator.next())
		{
			long sound_index = track_iterator.get_index();
			long definition_index = sound_get(sound_index)->definition_index;
			long class_index = sound_definition_get(definition_index)->class_index;
			short mode = sound_class_get((short)class_index)->loop_fade_out_linear() ? _sound_fade_mode_linear : _sound_fade_mode_crossfade;

			sound_start_fade(mode, reason, seconds, NONE, sound_index);
		}
	}
}

static void loop_track_fade_in(short mode, sound_event_fade_reason reason, real seconds, long fade_in_sound_index)
{
	if (fade_in_sound_index != NONE)
	{
		c_track_sound_iterator track_iterator(fade_in_sound_index);

		while (track_iterator.next())
		{
			long sound_index = track_iterator.get_index();
			sound_datum const *sound = sound_get(sound_index);

			if (sound->type == _sound_loop_track)
			{
				sound_start_fade(mode, reason, seconds, sound_index, NONE);
			}
		}
	}
}

static bool track_loop_track_sound(long looping_sound_index, long sound_definition_index, void const *context, s_sound_source *source)
{
	bool continue_tracking = false;
	looping_sound_datum *loop = looping_sound_try_and_get(looping_sound_index);

	if (loop)
	{
		c_sound_playback_controller const *controller = sound_playback_controller_get(loop->playback_controller_index);

		if (loop->playback_controller_index == NONE || controller->started_synchronized_sounds())
		{
			*source = loop->source;
			continue_tracking = true;

			if (loop->loop_identifier == create_sound_identifier(loop->definition_index, _sound_identifier_definition))
			{
				source->spatialization_mode = _sound_spatialization_mode_none;
			}
		}
	}

	return continue_tracking;
}

static bool track_loop_detail_impulse_sound(long looping_sound_index, long definition_index, loop_impulse_sound_tracking_data const *track_data, s_sound_source *source)
{
	looping_sound_datum const *loop = looping_sound_try_and_get(looping_sound_index);
	bool tracked = false;

	if (loop)
	{
		if (loop->source.spatialization_mode != _sound_spatialization_mode_none)
		{
			source->location.translational_velocity = loop->source.location.translational_velocity;
			source->location.quantized_forward = loop->source.location.quantized_forward;
			source->location.game_location = loop->source.location.game_location;
			source->flags.set(_sound_source_overrides_minimum_distance_bit, loop->source.flags.test(_sound_source_overrides_minimum_distance_bit));
			source->override_minimum_distance = loop->source.override_minimum_distance;
			source->flags.set(_sound_source_overrides_maximum_distance_bit, loop->source.flags.test(_sound_source_overrides_maximum_distance_bit));
			source->override_maximum_distance = loop->source.override_maximum_distance;
			source->flags.set(_sound_source_overrides_inner_cone_angle_bit, loop->source.flags.test(_sound_source_overrides_inner_cone_angle_bit));
			source->quantized_override_inner_cone_angle = loop->source.quantized_override_inner_cone_angle;
			source->flags.set(_sound_source_overrides_outer_cone_angle_bit, loop->source.flags.test(_sound_source_overrides_outer_cone_angle_bit));
			source->quantized_override_outer_cone_angle = loop->source.quantized_override_outer_cone_angle;
			source->flags.set(_sound_source_overrides_outer_cone_gain_bit, loop->source.flags.test(_sound_source_overrides_outer_cone_gain_bit));
			source->override_outer_cone_gain_db = loop->source.override_outer_cone_gain_db;
		}
		else
		{
			source->location.quantized_forward = game_sound_quantize_normal3d(global_forward3d);
			source->location.translational_velocity = *global_zero_vector3d;
		}

		source->location.position = *(real_point3d const *)&track_data->position_offset;

		if (source->spatialization_mode == _sound_spatialization_mode_absolute)
		{
			source->location.position.x = source->location.position.x + loop->source.location.position.x;
			source->location.position.y = source->location.position.y + loop->source.location.position.y;
			source->location.position.z = source->location.position.z + loop->source.location.position.z;
		}

		tracked = true;
	}

	return tracked;
}

static bool are_detail_sounds_equivalent(loop_impulse_sound_tracking_data const *lhs_track_data, loop_impulse_sound_tracking_data const *rhs_track_data)
{
	return realcmp(lhs_track_data->position_offset.i, rhs_track_data->position_offset.i)
		&& realcmp(lhs_track_data->position_offset.j, rhs_track_data->position_offset.j)
		&& realcmp(lhs_track_data->position_offset.k, rhs_track_data->position_offset.k);
}

static bool are_loop_tracks_equivalent(void const *lhs_unused, void const *rhs_unused)
{
	return true;
}

void update_channel_for_looping_sound(short channel_index, real_decibel fade_db, s_sound_output_parameters const *channel_output_parameters)
{
	match_assert(THIS_FILE, 1956, channel_output_parameters);

	sound_channel_datum const *channel = channel_get(channel_index);
	sound_datum *sound = sound_get(channel->sound_index);
	s_looping_sound_component_track_data *track_data = (s_looping_sound_component_track_data *)sound->track_data;
	s_cache_file_sound_definition *definition = sound_definition_get(sound->definition_index);
	s_cache_file_sound_pitch_range *range = sound_definition_get_pitch_range(definition, sound->pitch_range_index);
	looping_sound_datum *loop = looping_sound_get(sound->source_identifier);
	looping_sound_track_datum *track = &loop->tracks[track_data->track_index];
	looping_sound_definition *loop_definition = looping_sound_definition_get(loop->definition_index);
	looping_sound_track *track_definition = TAG_BLOCK_GET_ELEMENT(&loop_definition->tracks, track_data->track_index, looping_sound_track);
	c_sound_playback_controller *controller = sound_playback_controller_get(loop->playback_controller_index);
	real scale = sound->source.scale;
	real pitch = sound_definition_map_pitch(definition, sound->pitch, track->pitch_scale);
	real_decibel sound_gain_db = sound->gain_db;
	bool sound_is_primary_sound = track->primary_sound_index == channel->sound_index;

	match_assert(THIS_FILE, 2008, sound->type!=_sound_impulse);

	s_sound_channel_properties channel_properties = { 0 };

	channel_properties.source.gain_db = sound_definition_map_gain_db(definition, fade_db + sound_gain_db + sound->source.gain_db, scale);
	channel_properties.source.effect_type = track_definition->output_effect;

	if (channel_properties.source.effect_type != _sound_effect_none)
	{
		channel_properties.source.flags.set(_platform_sound_source_suppress_default_output_bit, channel_properties.source.effect_type != _sound_effect_none);
	}

	if (TEST_BIT(loop_definition->flags, _looping_sound_synchronize_tracks_bit))
	{
		channel_properties.source.hardware_synch_id = loop->playback_controller_index;
	}
	else
	{
		channel_properties.source.hardware_synch_id = NONE;
	}

	channel_properties.source.pitch_in_cents = pitch - sound_pitch_range_get_natural_pitch(range);

	if (TEST_BIT(sound->playback_flags, _sound_playback_3d_bit))
	{
		sound_class_definition const *sound_class = sound_class_get(definition->class_index);
		real doppler_shift = loop->playback_controller_index != NONE
			? sound_playback_controller_get(loop->playback_controller_index)->get_doppler_shift(sound->listener_index)
			: calculate_doppler_shift_cents(sound->listener_index, &sound->source.location);

		channel_properties.source.pitch_in_cents += doppler_shift * sound_class->doppler_factor * channel_output_parameters->doppler_factor;
	}

	channel_properties_initialize_from_sound(channel_index, sound, channel_output_parameters, &channel_properties);

	if (!sound->flags.test(_sound_playing_bit))
	{
		s_cache_file_sound_permutation *permutation = sound_pitch_range_get_permutation(range, sound->permutation_index);
		s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(permutation, sound->chunk_index);

		channel_properties.source.gain_db += sound_permutation_get_gain_db(permutation);

		match_assert(THIS_FILE, 2057, sound_permutation_available_to_start(chunk));

		channel_initialize(channel_index, &channel_properties);
		channel_queue_sound(channel_index, permutation, sound->chunk_index);

		if (TEST_BIT(loop_definition->flags, _looping_sound_synchronize_tracks_bit))
		{
			track_data->controller_synch_id = controller->synchronized_sound_ready(NONE);
		}

		sound->flags.set(_sound_playing_bit, true);
	}
	else
	{
		if (sound->type == _sound_loop_track || sound->type == _sound_stopping_track || sound->type == _sound_start_track)
		{
			short state = channel_get_state(sound->playing_channel_index);

			if (!sound->flags.test(_sound_waiting_to_play_linked_permutations_bit)
				&& (state != _sound_source_full || track->state_change_pending(track_definition)))
			{
				unsigned long *frame_random_seed = looping_sound_track_get_random_seed(loop_definition, track, track_data, sound_is_primary_sound);
				short new_permutation_index = sound->permutation_index;
				short new_chunk_index = sound_permutation_get_next_chunk_index(sound_get_playing_permutation(sound), sound->chunk_index);
				bool no_more_chunks = new_chunk_index == NONE;
				bool track_can_transition_on_marker = track->can_use_marker_transition();

				if (debug_sound_impulse_spam && no_more_chunks)
				{
					new_chunk_index = 0;
				}

				if (!track_data->flags.test(_track_component_cannot_transition_bit)
					&& sound_is_primary_sound
					&& track->state_change_pending(track_definition)
					&& (no_more_chunks
						|| (track_can_transition_on_marker
							&& sound_permutation_get_chunk(sound_get_playing_permutation(sound), sound->chunk_index)->test_flag(_sound_chunk_can_transition_bit))))
				{
					bool stopped_sound = sound_commit_looping_definition(loop, track, channel->sound_index, frame_random_seed);

					if (!stopped_sound)
					{
						definition = sound_definition_get(sound->definition_index);
						range = sound_definition_get_pitch_range(definition, sound->pitch_range_index);
						sound->flags.set(_sound_waiting_to_play_linked_permutations_bit, true);
					}
					else
					{
						return;
					}
				}
				else
				{
					if (no_more_chunks)
					{
						match_assert(THIS_FILE, 2126, TEST_BIT(definition->flags, _sound_definition_linked_permutations_bit));

						if (!TEST_BIT(loop_definition->flags, _looping_sound_fake_impulse_sound_bit))
						{
							unsigned long range_permutation_flags = sound_is_primary_sound
								? looping_sound_track_get_range_permutation_flags(definition, loop_definition, loop, track_data->track_index, sound->pitch_range_index, false)
								: track_data->range_permutation_flags;

							new_permutation_index = sound_definition_next_permutation_deterministic(definition, sound->pitch_range_index, sound->permutation_index, &range_permutation_flags, frame_random_seed, NULL, false);

							if (sound_is_primary_sound)
							{
								looping_sound_track_set_range_permutation_flags(definition, loop_definition, loop, track_data->track_index, sound->pitch_range_index, new_permutation_index, range_permutation_flags);
							}
							else
							{
								track_data->range_permutation_flags = range_permutation_flags;
							}

							new_chunk_index = 0;
						}
						else
						{
							sound->type = _sound_stop_track;

							if (sound_is_primary_sound)
							{
								loop->loop_flags.set(_looping_sound_datum_ordered_permutations_finished_bit, true);
							}

							new_permutation_index = NONE;
						}
					}

					if (new_permutation_index != NONE)
					{
						sound_set_playing_permutation(channel->sound_index, sound->definition_index, sound->pitch_range_index, new_permutation_index, new_chunk_index);
						sound->flags.set(_sound_waiting_to_play_linked_permutations_bit, true);
					}
					else
					{
						sound->flags.set(_sound_finished_streaming_bit, true);
						channel_signal_complete(channel_index);
					}
				}
			}

			if (sound->flags.test(_sound_waiting_to_play_linked_permutations_bit))
			{
				s_cache_file_sound_permutation *permutation = sound_pitch_range_get_permutation(range, sound->permutation_index);

				match_assert(THIS_FILE, 2205, permutation==sound_get_playing_permutation(sound));

				if (sound_update_readiness(channel->sound_index) && state != _sound_source_full)
				{
					channel_queue_sound(channel_index, permutation, sound->chunk_index);
					sound->flags.set(_sound_waiting_to_play_linked_permutations_bit, false);

					if (sound_is_primary_sound
						&& !track->state_change_pending(track_definition)
						&& sound_permutation_get_next_chunk_index(permutation, sound->chunk_index) == NONE)
					{
						if (sound->type == _sound_start_track)
						{
							sound->type = _sound_loop_track;
						}
						else if (sound->type == _sound_stopping_track)
						{
							sound->type = _sound_stop_track;
						}
					}
				}
			}
		}
		else
		{
			sound->flags.set(_sound_finished_streaming_bit, true);
			channel_signal_complete(channel_index);
		}

		{
			s_cache_file_sound_permutation *permutation = sound_pitch_range_get_permutation(range, sound->permutation_index);

			channel_properties.source.gain_db += sound_permutation_get_gain_db(permutation);
			channel_update_properties(channel_index, &channel_properties, false);
		}
	}

	if (sound_is_primary_sound)
	{
		track_data->random_seed = track->deterministic_random_seed;
		track_data->range_permutation_flags = track->deterministic_range_permutation_flags;
	}
}

static bool sound_commit_looping_definition(looping_sound_datum *looping_sound, looping_sound_track_datum *track, long sound_index, unsigned long *in_out_random_seed)
{
	sound_datum *sound = sound_get(sound_index);
	looping_sound_definition *loop_definition = looping_sound_definition_get(looping_sound->definition_index);
	s_looping_sound_component_track_data const *track_data = (s_looping_sound_component_track_data const *)sound->track_data;
	looping_sound_track *track_definition = TAG_BLOCK_GET_ELEMENT(&loop_definition->tracks, track_data->track_index, looping_sound_track);
	long queued_definition_index = track->get_queued_definition_index(track_definition);
	s_cache_file_sound_definition *definition = sound_definition_get(queued_definition_index);
	long kill_sound_index = NONE;
	bool killed_sound = false;
	e_sound_event_stop_reason stop_reason = _sound_stopped_unknown;

	sound->flags.set(_sound_waiting_to_play_linked_permutations_bit, true);

	{
		short new_pitch_range_index = sound_definition_find_pitch_range_by_pitch(definition, sound->pitch, sound->pitch_range_index);
		unsigned long range_permutation_flags = looping_sound_track_get_range_permutation_flags(definition, loop_definition, looping_sound, track_data->track_index, new_pitch_range_index, true);
		/* an original bug: this is the pitch range of the old definition, so the last permutation can be that of another range */
		long last_permutation_index = looping_sound_track_get_last_playing_permutation_index(definition, loop_definition, sound->pitch_range_index);
		short new_permutation_index = sound_definition_next_permutation_deterministic(definition, new_pitch_range_index, (short)last_permutation_index, &range_permutation_flags, in_out_random_seed, NULL, false);

		looping_sound_track_set_range_permutation_flags(definition, loop_definition, looping_sound, track_data->track_index, new_pitch_range_index, new_permutation_index, range_permutation_flags);
		sound_set_playing_permutation(sound_index, queued_definition_index, new_pitch_range_index, new_permutation_index, 0);
	}

	if (sound->playing_channel_index != NONE && definition->class_index != _sound_class_test)
	{
		sound_channel_summary summary;
		short kill_channel_count = 0;
		short *kill_channel_indices = NULL;

		sound_channel_summary_build(&summary, sound_index);

		if (summary.like_source_count >= summary.maximum_source_instance_count)
		{
			stop_reason = _sound_stopped_too_many_same_attached_to_object;
			kill_channel_count = summary.like_source_count;
			kill_channel_indices = summary.like_source_channels;
		}
		else if (summary.like_definition_count >= summary.maximum_instance_count)
		{
			stop_reason = _sound_stopped_too_many_same_playing;
			kill_channel_count = summary.like_definition_count;
			kill_channel_indices = summary.like_definition_channels;
		}

		if (kill_channel_count > 0)
		{
			short kill_channel_index = sound_find_like_channel(sound_index, kill_channel_indices, kill_channel_count);

			if (kill_channel_index == NONE)
			{
				kill_sound_index = sound_index;
			}
			else
			{
				kill_sound_index = channel_get(kill_channel_index)->sound_index;
			}
		}
	}

	if (kill_sound_index != NONE)
	{
		sound_stop(kill_sound_index, stop_reason);
		killed_sound = kill_sound_index == sound_index;
	}

	track->current_playback_state = track->queued_playback_state;

	return killed_sound;
}

static unsigned long looping_sound_track_get_range_permutation_flags(s_cache_file_sound_definition *definition, looping_sound_definition *loop_definition, looping_sound_datum *looping_sound, long track_index, short range_index, bool reset_flags)
{
	unsigned long range_permutation_flags = 0;

	if ((TEST_BIT(loop_definition->flags, _looping_sound_synchronize_tracks_bit) || TEST_BIT(loop_definition->flags, _looping_sound_synchronize_bit))
		&& looping_sound->playback_controller_index != NONE)
	{
		range_permutation_flags = looping_sound->tracks[track_index].deterministic_range_permutation_flags;

		if (reset_flags)
		{
			looping_sound->tracks[track_index].deterministic_range_permutation_flags = 0;
		}
	}
	else
	{
		s_cache_file_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(definition, range_index);

		range_permutation_flags = sound_pitch_range_get_runtime_permutation_flags(definition, pitch_range);
	}

	return range_permutation_flags;
}

static void looping_sound_track_set_range_permutation_flags(s_cache_file_sound_definition *definition, looping_sound_definition *loop_definition, looping_sound_datum *looping_sound, long track_index, short range_index, short new_permutation_index, unsigned long new_range_permutation_flags)
{
	if ((TEST_BIT(loop_definition->flags, _looping_sound_synchronize_tracks_bit) || TEST_BIT(loop_definition->flags, _looping_sound_synchronize_bit))
		&& looping_sound->playback_controller_index != NONE)
	{
		looping_sound->tracks[track_index].deterministic_range_permutation_flags = new_range_permutation_flags;
	}
	else
	{
		s_cache_file_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(definition, range_index);

		sound_pitch_range_set_runtime_permutation_flags(definition, pitch_range, new_range_permutation_flags);
		pitch_range->set_last_permutation_index(definition, new_permutation_index);
	}
}

static long looping_sound_track_get_last_playing_permutation_index(s_cache_file_sound_definition *definition, looping_sound_definition *loop_definition, long pitch_range_index)
{
	long last_permutation_index;

	if (!TEST_BIT(loop_definition->flags, _looping_sound_synchronize_tracks_bit) && !TEST_BIT(loop_definition->flags, _looping_sound_synchronize_bit))
	{
		last_permutation_index = sound_definition_get_pitch_range(definition, pitch_range_index)->get_last_permutation_index(definition);
	}
	else
	{
		last_permutation_index = NONE;
	}

	return last_permutation_index;
}

static unsigned long *looping_sound_track_get_random_seed(looping_sound_definition *definition, looping_sound_track_datum *track, s_looping_sound_component_track_data *track_data, bool sound_is_primary_sound)
{
	match_assert(THIS_FILE, 2330, definition);
	match_assert(THIS_FILE, 2331, track);

	unsigned long *random_seed = get_local_random_seed_address();

	if (TEST_BIT(definition->flags, _looping_sound_synchronize_tracks_bit) || TEST_BIT(definition->flags, _looping_sound_synchronize_bit))
	{
		if (track_data)
		{
			random_seed = sound_is_primary_sound ? &track->deterministic_random_seed : &track_data->random_seed;
		}
		else
		{
			random_seed = &track->deterministic_random_seed;
		}
	}

	return random_seed;
}

static bool detail_sound_build_impulse_definition(looping_sound_detail *detail_definition, long loop_index, s_sound_impulse_definition *out_impulse_definition)
{
	bool success = false;

	match_assert(THIS_FILE, 2360, out_impulse_definition);

	looping_sound_datum const *loop = looping_sound_get(loop_index);
	s_cache_file_sound_definition const *detail_sound_definition = sound_definition_get(detail_definition->sound.index);
	s_sound_source *out_source = &out_impulse_definition->source;

	*out_source = loop->source;
	out_source->volume_type = _sound_volume_sphere;
	out_impulse_definition->sound_playback_flags = detail_sound_definition->encoding == _sound_encoding_mono ? FLAG(_sound_playback_3d_bit) : 0;
	out_impulse_definition->sound_internal_flags = FLAG(_sound_force_postponement_bit);

	if (loop->source.spatialization_mode == _sound_spatialization_mode_absolute)
	{
		loop_impulse_sound_tracking_data track_data;

		out_source->spatialization_mode = _sound_spatialization_mode_absolute;
		detail_sound_random_offset(detail_definition, &track_data.position_offset);
		track_loop_detail_impulse_sound(loop_index, detail_definition->sound.index, &track_data, out_source);
		out_impulse_definition->valid_flags = FLAG(_sound_impulse_playback_flags_valid_bit) | FLAG(_sound_impulse_internal_flags_valid_bit) | FLAG(_sound_impulse_source_valid_bit) | FLAG(_sound_impulse_identifier_valid_bit) | FLAG(_sound_impulse_tracking_valid_bit);
		out_impulse_definition->source_identifier = loop_index;
		out_impulse_definition->sound_tracker = &g_loop_detail_tracker;
		csmemcpy(out_impulse_definition->track_data, &track_data, sizeof(track_data));
		out_impulse_definition->track_data_size = sizeof(track_data);
		success = true;
	}
	else
	{
		long active_user_count = players_user_active_count();

		if (active_user_count > 0)
		{
			long user_skip_count = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 2406, 0, (short)active_user_count);
			long user_index;

			for (user_index = players_first_active_user(); user_skip_count > 0; user_skip_count--)
			{
				user_index = players_next_active_user(user_index);
			}

			s_sound_listener const *listener = sound_manager_get_listener(user_index);

			match_assert(THIS_FILE, 2417, listener->valid);

			real_vector3d random_offset;

			out_source->spatialization_mode = _sound_spatialization_mode_absolute;
			detail_sound_random_offset(detail_definition, &random_offset);
			point_from_line3d(&listener->matrix.position, &random_offset, 1.0f, &out_source->location.position);
			scenario_location_from_point(&out_source->location.game_location, &listener->matrix.position);
			out_source->location.quantized_forward = game_sound_quantize_normal3d(global_forward3d);
			out_source->location.translational_velocity = *global_zero_vector3d;
			out_impulse_definition->valid_flags = FLAG(_sound_impulse_playback_flags_valid_bit) | FLAG(_sound_impulse_internal_flags_valid_bit) | FLAG(_sound_impulse_source_valid_bit);
			success = true;
		}
	}

	out_source->default_spatialization_mode = out_source->spatialization_mode;
	out_source->flags.set(_sound_source_dont_obstruct_with_objects_bit, true);

	return success;
}

static void detail_sound_random_offset(looping_sound_detail *detail_definition, real_vector3d *offset)
{
	real_euler_angles2d random_angles;
	real random_distance = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 2452, detail_definition->distance_lower_bound, detail_definition->distance_upper_bound);

	if (random_distance != 0.0f)
	{
		random_angles.pitch = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 2456, detail_definition->phi_lower_bound, detail_definition->phi_upper_bound);
		random_angles.yaw = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 2457, detail_definition->theta_lower_bound, detail_definition->theta_upper_bound);

		vector3d_from_euler_angles2d(offset, &random_angles);
		offset->i *= random_distance;
		offset->j *= random_distance;
		offset->k *= random_distance;
	}
	else
	{
		*offset = *global_zero_vector3d;
	}
}

static long looping_sound_find(long definition_index, long identifier)
{
	long loop_index;

	for (loop_index = data_next_index(g_looping_sound_data, NONE); loop_index != NONE; loop_index = data_next_index(g_looping_sound_data, loop_index))
	{
		looping_sound_datum const *loop = looping_sound_get(loop_index);

		if (loop->definition_index == definition_index && loop->loop_identifier == identifier)
		{
			break;
		}
	}

	return loop_index;
}

static void render_debug_looping_sound(long definition_index, s_sound_source const *source)
{
	if (debug_looping_sound && source->spatialization_mode == _sound_spatialization_mode_absolute)
	{
		looping_sound_definition const *definition = looping_sound_definition_get(definition_index);
		real minimum_distance = 0.0f;
		real maximum_distance = 0.0f;
		short track_index;

		for (track_index = 0; track_index < definition->tracks.count; track_index++)
		{
			/* This looks at the first track every time. */
			looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&definition->tracks, 0, looping_sound_track);

			if (track->loop_sound.index != NONE)
			{
				minimum_distance = sound_source_get_minimum_distance(source, track->loop_sound.index);
				maximum_distance = sound_source_get_maximum_distance(source, track->loop_sound.index);
				break;
			}
		}

		if (minimum_distance == 0.0f)
		{
			for (long detail_index = 0; detail_index < definition->details.count; detail_index++)
			{
				looping_sound_detail *detail = TAG_BLOCK_GET_ELEMENT(&definition->details, detail_index, looping_sound_detail);

				if (detail->sound.index != NONE)
				{
					minimum_distance = sound_source_get_minimum_distance(source, detail->sound.index);
					maximum_distance = sound_source_get_maximum_distance(source, detail->sound.index);
					break;
				}
			}
		}

		render_debug_string_at_point(&source->location.position, tag_get_name(definition_index), global_real_argb_white);
		render_debug_sphere(false, &source->location.position, maximum_distance, global_real_argb_cyan);
		render_debug_sphere(false, &source->location.position, minimum_distance, global_real_argb_blue);
	}
}

void looping_sound_render_debug(void)
{
}
