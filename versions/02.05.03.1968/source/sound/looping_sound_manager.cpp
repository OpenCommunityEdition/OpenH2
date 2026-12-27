/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_state.h"
#include "game/players.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "render/old_render_debug.h"
#include "sound/looping_sound_manager.h"
#include "sound/sound_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_events.h"
#include "sound/sound_manager_internals.h"
#include "tag_files/tag_groups.h"
#include <limits.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\sound\\looping_sound_manager.cpp"

enum
{
	k_maximum_looping_sounds = 128,
	k_maximum_looping_sound_controllers = 64
};

enum
{
	k_looping_sound_refresh_create_flags = FLAG(_looping_sound_refresh_start) | FLAG(_looping_sound_refresh_loop)
};

/* ---------- macros */

#define looping_sound_get(index) DATUM_GET(g_looping_sound_data, index, looping_sound_datum)
#define looping_sound_try_and_get(index) ((looping_sound_datum *)datum_try_and_get(g_looping_sound_data, index))

/* ---------- classes */

class c_looping_sound_controller
{
public:
	void initialize(long controller_identifier, unsigned long starting_seed, bool flip_flop)
	{
		m_controller_identifier = controller_identifier;
		m_next_random_seed = starting_seed;
		m_random_seed = starting_seed;
		m_flip_flop = !flip_flop;
		m_ready_count = 0;
		m_synchronized_yet = true;
	}

	bool matches_identifier(long controller_identifier) const
	{
		return m_controller_identifier == controller_identifier;
	}

	char add_reference()
	{
		match_vassert(THIS_FILE, 91, m_reference_count < CHAR_MAX, "looping sound controller reference count overflow");
		m_reference_count += 1;

		return m_reference_count;
	}

	char release_reference()
	{
		match_vassert(THIS_FILE, 99, m_reference_count > 0, "looping sound controller reference count underflow");
		m_reference_count -= 1;

		return m_reference_count;
	}

	unsigned long get_random_seed() const
	{
		return m_random_seed;
	}

	void update_random_seed(unsigned long random_seed)
	{
		m_next_random_seed = random_seed;
		if (m_controller_identifier == NONE)
		{
			update();
		}
	}

	void update()
	{
		m_random_seed = m_next_random_seed;
	}

	void update_controller_source(sound_source const *source, bool flip_flop)
	{
		if (m_controller_identifier != NONE && m_flip_flop != flip_flop)
		{
			m_flip_flop = flip_flop;
		}
	}

	real get_doppler_shift() const
	{
		return 0.0f;
	}

	char synchronized_sound_ready(char synchronized_marker)
	{
		if (m_controller_identifier != NONE)
		{
			if (synchronized_marker == NONE)
			{
				match_assert(THIS_FILE, 148, m_ready_count>0);
				synchronized_marker = m_ready_count;
				m_ready_count -= 1;
				m_synchronized_yet = false;
			}
			else
			{
				match_assert(THIS_FILE, 155, synchronized_marker>m_ready_count);
			}
		}

		return synchronized_marker;
	}

	void add_synch_count(long additional_sounds)
	{
		if (m_controller_identifier != NONE)
		{
			match_vassert(THIS_FILE, 166, m_ready_count + additional_sounds <= CHAR_MAX, "can't synchronize more than 127 tracks at once");
			m_ready_count += additional_sounds;
		}
	}

	bool can_start_synchronized_sounds() const
	{
		return !m_synchronized_yet && m_controller_identifier != NONE && m_ready_count == 0;
	}

	void on_synch_playback()
	{
		m_synchronized_yet = true;
	}

private:
	short identifier;
	byte m_reference_count : 7;
	bool m_flip_flop : 1;
	byte m_ready_count : 7;
	bool m_synchronized_yet : 1;
	long m_controller_identifier;
	unsigned long m_random_seed;
	unsigned long m_next_random_seed;
};

/* ---------- types */

struct s_looping_sound_manager_globals
{
	c_looping_sound_controller default_controller;
	bool initialized;
	bool flip_flop;
};

struct loop_impulse_sound_tracking_data
{
	real_vector3d position_offset;
	long unused[4];
};

/* The track_data of a sound that belongs to a track. */
struct s_looping_sound_component_track_data
{
	long controller_index;
	char controller_synch_id;
};

struct looping_sound_detail_datum
{
	long next_play_time;
};

struct looping_sound_track_datum
{
	long primary_sound_index;
	unsigned long deterministic_range_permutation_flags;
	long next_definition_index;
};

struct looping_sound_datum
{
	short identifier;
	unsigned short playback_flags;
	long definition_index;
	long loop_identifier;
	sound_source source;
	bool flip_flop;
	bool alternate;
	bool ordered_permutations_finished;
	long controller_index;
	short component_sound_count;
	short last_refresh_state;
	looping_sound_detail_datum details[MAXIMUM_DETAIL_SOUNDS_PER_LOOPING_SOUND];
	looping_sound_track_datum tracks[MAXIMUM_TRACKS_PER_LOOPING_SOUND];
};

/* ---------- prototypes */

static long looping_sound_controller_find_existing(long controller_identifier);
static long looping_sound_new(long definition_index, unsigned long playback_flags, long identifier, long controller_identifier, sound_source const *source);
static long looping_sound_controller_find_or_create(long controller_identifier);
static void looping_sound_delete(long loop_index);
static long looping_sound_new_sound(long looping_sound_index, long definition_index, short track_index, short type, unsigned long *in_out_random_seed);
static bool track_loop_track_sound(long looping_sound_index, void const *unused, sound_source *source);
static void sound_queue_looping_definition(looping_sound_track_datum *track, long sound_index, long definition_index);
static bool sound_commit_looping_definition(looping_sound_datum *looping_sound, looping_sound_track_datum *track, long sound_index, unsigned long *in_out_random_seed);
static unsigned long *looping_sound_track_get_range_permutation_flags(sound_definition *definition, looping_sound_datum *looping_sound, long track_index, short range_index, bool reset_flags);
static void detail_sound_random_offset(looping_sound_detail *detail_definition, real_vector3d *offset);
static long looping_sound_find(long identifier);
static void render_debug_looping_sound(long definition_index, sound_source const *source);

/* ---------- globals */

s_data_array *g_looping_sound_controller_data;
s_data_array *g_looping_sound_data;
static s_looping_sound_manager_globals *g_looping_sound_manager_globals;

static real const sound_pitch_range_fade_time = 0.75f;
static real const sound_inaudible_fade_back_in_time = 2.0f;

/* ---------- code */

c_looping_sound_controller *get_looping_controller(looping_sound_datum *datum, long controller_identifier)
{
	c_looping_sound_controller *controller = &g_looping_sound_manager_globals->default_controller;

	if (controller_identifier != NONE)
	{
		controller = DATUM_GET(g_looping_sound_controller_data, datum->controller_index, c_looping_sound_controller);
	}
	else
	{
		match_assert(THIS_FILE, 260, datum->controller_index==NONE);
	}

	match_assert(THIS_FILE, 263, controller->matches_identifier(controller_identifier));

	return controller;
}

c_looping_sound_controller *looping_sound_controller_get(long controller_index)
{
	c_looping_sound_controller *controller = &g_looping_sound_manager_globals->default_controller;

	if (controller_index != NONE)
	{
		controller = DATUM_GET(g_looping_sound_controller_data, controller_index, c_looping_sound_controller);
	}

	return controller;
}

bool looping_sound_initialize(void)
{
	if (!g_looping_sound_manager_globals)
	{
		g_looping_sound_manager_globals = (s_looping_sound_manager_globals *)runtime_state_malloc("looping sound globals", NULL, sizeof(s_looping_sound_manager_globals));
		match_assert(THIS_FILE, 285, g_looping_sound_manager_globals);
		csmemset(g_looping_sound_manager_globals, 0, sizeof(s_looping_sound_manager_globals));

		g_looping_sound_data = runtime_state_data_new("looping sounds", k_maximum_looping_sounds, sizeof(looping_sound_datum));
		g_looping_sound_controller_data = runtime_state_data_new("looping sound controllers", k_maximum_looping_sound_controllers, sizeof(c_looping_sound_controller));

		if (g_looping_sound_data && g_looping_sound_controller_data)
		{
			data_make_valid(g_looping_sound_data);
			data_make_valid(g_looping_sound_controller_data);
			csmemset(g_looping_sound_manager_globals, 0, sizeof(s_looping_sound_manager_globals));
			g_looping_sound_manager_globals->default_controller.initialize(NONE, get_number_suitable_for_initializing_random_seed(), g_looping_sound_manager_globals->flip_flop);
			g_looping_sound_manager_globals->initialized = true;
		}

		if (!g_looping_sound_manager_globals->initialized)
		{
			looping_sound_dispose();
		}
	}

	return g_looping_sound_manager_globals && g_looping_sound_manager_globals->initialized;
}

void looping_sound_dispose_from_old_map(void)
{
	if (g_looping_sound_data)
	{
		data_delete_all(g_looping_sound_data);
	}

	if (g_looping_sound_controller_data)
	{
		data_delete_all(g_looping_sound_controller_data);
	}
}

void looping_sound_dispose(void)
{
	if (g_looping_sound_manager_globals)
	{
		g_looping_sound_manager_globals = NULL;
	}
}

void sound_refresh_looping_controller(long controller_identifier, sound_source const *source)
{
	if (sound_is_active() && controller_identifier != NONE)
	{
		long controller_index = looping_sound_controller_find_existing(controller_identifier);

		if (controller_index != NONE)
		{
			c_looping_sound_controller *controller = (c_looping_sound_controller *)datum_try_and_get(g_looping_sound_controller_data, controller_index);

			if (controller)
			{
				controller->update_controller_source(source, g_looping_sound_manager_globals->flip_flop);
			}
		}
	}
}

bool sound_refresh_looping(long definition_index, unsigned long playback_flags, long identifier, long controller_identifier, sound_source *source, short refresh_state, bool alternate, real force_stop_time)
{
	bool stopped = refresh_state == _looping_sound_refresh_stop;

	match_assert(THIS_FILE, 393, source->spatialization_mode==_sound_spatialization_mode_none || valid_real_normal3d(&source->location.forward));

	render_debug_looping_sound(definition_index, source);

	if (sound_is_active())
	{
		long loop_index = looping_sound_find(identifier);
		bool created = false;

		stopped = true;

		if (loop_index == NONE && TEST_FLAG(k_looping_sound_refresh_create_flags, refresh_state))
		{
			loop_index = looping_sound_new(definition_index, playback_flags, identifier, controller_identifier, source);
			created = true;
		}

		if (loop_index != NONE)
		{
			looping_sound_datum *loop = looping_sound_get(loop_index);
			looping_sound_definition *definition_a = looping_sound_definition_get(definition_index);

			match_assert(THIS_FILE, 420, loop->definition_index==definition_index);

			loop->source = *source;
			loop->flip_flop = g_looping_sound_manager_globals->flip_flop;

			if ((refresh_state == _looping_sound_refresh_stop || loop->ordered_permutations_finished) && loop->component_sound_count == 0)
			{
				looping_sound_delete(loop_index);
			}
			else
			{
				short track_index;
				c_looping_sound_controller *controller = get_looping_controller(loop, controller_identifier);
				unsigned long frame_random_seed = controller->get_random_seed();

				stopped = false;

				for (track_index = 0; track_index < definition_a->tracks.count; track_index++)
				{
					looping_sound_track *track_definition = TAG_BLOCK_GET_ELEMENT(&definition_a->tracks, track_index, looping_sound_track);
					looping_sound_track_datum *track = &loop->tracks[track_index];

					if (TEST_FLAG(definition_a->flags, _looping_sound_synchronize_tracks_bit))
					{
						frame_random_seed = controller->get_random_seed();
					}

					if (created)
					{
						track->primary_sound_index = NONE;
						track->next_definition_index = NONE;
					}

					if (refresh_state == _looping_sound_refresh_start && track_definition->start_sound.index != NONE)
					{
						track->primary_sound_index = looping_sound_new_sound(loop_index, track_definition->start_sound.index, track_index, _sound_start_track, &frame_random_seed);
					}

					if (refresh_state != _looping_sound_refresh_stop && !loop->ordered_permutations_finished)
					{
						long loop_definition_index = track_definition->loop_sound.index;

						if (alternate && track_definition->alternate_loop_sound.index != NONE)
						{
							loop_definition_index = track_definition->alternate_loop_sound.index;
						}

						if (loop_definition_index != NONE)
						{
							if (track->primary_sound_index == NONE || (refresh_state == _looping_sound_refresh_start && TEST_FLAG(track_definition->flags, _fade_in_at_start_bit)))
							{
								long sound_index = looping_sound_new_sound(loop_index, loop_definition_index, track_index, _sound_loop_track, &frame_random_seed);

								if (sound_index != NONE)
								{
									if (refresh_state == _looping_sound_refresh_start)
									{
										if (TEST_FLAG(track_definition->flags, _fade_in_at_start_bit))
										{
											sound_start_fade(_sound_fade_mode_linear, _sound_fade_in_loop_start, track_definition->fade_in_duration, sound_index, NONE);
										}
									}
									else
									{
										sound_start_fade(_sound_fade_mode_linear, _sound_fade_in_loop_component, sound_inaudible_fade_back_in_time, sound_index, NONE);
									}

									track->primary_sound_index = sound_index;
								}
							}
							else if (alternate != loop->alternate && TEST_FLAG(track_definition->flags, _fade_in_alternate_bit))
							{
								long sound_index = looping_sound_new_sound(loop_index, loop_definition_index, track_index, _sound_loop_track, &frame_random_seed);

								if (sound_index != NONE)
								{
									sound_start_fade(_sound_fade_mode_linear, _sound_fade_in_alternate_loop, track_definition->fade_out_duration, sound_index, track->primary_sound_index);
									track->primary_sound_index = sound_index;
								}
							}
							else if (!created)
							{
								sound_queue_looping_definition(track, track->primary_sound_index, loop_definition_index);
							}
						}
					}
					else if (loop->last_refresh_state != _looping_sound_refresh_stop)
					{
						if (force_stop_time != 0.0f)
						{
							sound_start_fade(_sound_fade_mode_linear, _sound_fade_out_loop_forced_stop, force_stop_time, NONE, track->primary_sound_index);
						}
						else
						{
							if (track->primary_sound_index != NONE
								&& (TEST_FLAG(track_definition->flags, _fade_out_at_stop_bit)
									|| (track_definition->stop_sound.index == NONE && !TEST_FLAG(definition_a->flags, _looping_sound_fake_impulse_sound_bit))))
							{
								sound_start_fade(_sound_fade_mode_linear, _sound_fade_out_loop_by_definition, track_definition->fade_out_duration, NONE, track->primary_sound_index);
							}

							if (track_definition->stop_sound.index != NONE)
							{
								long stop_definition_index = track_definition->stop_sound.index;

								if (alternate && track_definition->alternate_stop_sound.index != NONE)
								{
									stop_definition_index = track_definition->alternate_stop_sound.index;
								}

								if (TEST_FLAG(track_definition->flags, _fade_out_at_stop_bit))
								{
									looping_sound_new_sound(loop_index, stop_definition_index, track_index, _sound_stop_track, &frame_random_seed);
								}
								else if (track->primary_sound_index != NONE)
								{
									sound_datum *sound = sound_get(track->primary_sound_index);

									if (sound->playing_channel_index != NONE)
									{
										sound_queue_looping_definition(track, track->primary_sound_index, stop_definition_index);
										sound->type = _sound_stopping_track;
									}
								}
							}
						}
					}
				}

				controller->update_random_seed(frame_random_seed);

				if (loop->component_sound_count == 0 && source_audible(source, definition_a->runtime_maximum_distance) == 0x7f)
				{
					looping_sound_delete(loop_index);
				}
				else
				{
					loop->alternate = alternate;
					loop->last_refresh_state = refresh_state;
				}
			}
		}
		else if (created)
		{
			stopped = false;
		}
	}

	return stopped;
}

void looping_sound_stop(long looping_sound_index, long loop_track_index, long sound_index)
{
	looping_sound_datum *loop = looping_sound_try_and_get(looping_sound_index);
	sound_datum *sound = sound_get(sound_index);
	s_looping_sound_component_track_data *track_data = (s_looping_sound_component_track_data *)sound->track_data;

	if (loop)
	{
		loop->component_sound_count -= 1;

		if (loop->tracks[loop_track_index].primary_sound_index == sound_index)
		{
			loop->tracks[loop_track_index].primary_sound_index = NONE;
		}
	}

	if (track_data->controller_index != NONE)
	{
		c_looping_sound_controller *controller = (c_looping_sound_controller *)datum_try_and_get(g_looping_sound_controller_data, track_data->controller_index);

		if (controller && track_data->controller_synch_id == NONE)
		{
			controller->synchronized_sound_ready(NONE);
		}
	}
}

static long looping_sound_controller_find_existing(long controller_identifier)
{
	long controller_index = NONE;

	if (sound_is_active() && controller_identifier != NONE)
	{
		for (controller_index = data_next_index(g_looping_sound_controller_data, NONE);
			controller_index != NONE;
			controller_index = data_next_index(g_looping_sound_controller_data, controller_index))
		{
			c_looping_sound_controller *controller = looping_sound_controller_get(controller_index);

			if (controller->matches_identifier(controller_identifier))
			{
				break;
			}
		}
	}

	return controller_index;
}

static long looping_sound_new(long definition_index, unsigned long playback_flags, long identifier, long controller_identifier, sound_source const *source)
{
	long loop_index = NONE;

	if (sound_is_active())
	{
		loop_index = datum_new(g_looping_sound_data);

		if (loop_index != NONE)
		{
			looping_sound_datum *looping_sound = looping_sound_get(loop_index);

			looping_sound->definition_index = definition_index;
			looping_sound->playback_flags = (unsigned short)playback_flags;
			looping_sound->loop_identifier = identifier;
			looping_sound->controller_index = looping_sound_controller_find_or_create(controller_identifier);
			looping_sound->component_sound_count = 0;
			looping_sound->ordered_permutations_finished = false;

			looping_sound_definition *definition = looping_sound_definition_get(definition_index);
			short detail_index;

			for (detail_index = 0; detail_index < definition->details.count; detail_index++)
			{
				looping_sound_detail_datum *detail = &looping_sound->details[detail_index];
				looping_sound_detail *detail_definition = TAG_BLOCK_GET_ELEMENT(&definition->details, detail_index, looping_sound_detail);
				real scale = source->scale;

				detail->next_play_time = (long)(g_sound_manager_globals->render_time + sound_scale_random_value(detail_definition->period_lower_bound, detail_definition->period_upper_bound, definition->zero_detail_sound_period, definition->one_detail_sound_period, scale) * 1000.0f);
			}
		}
	}

	return loop_index;
}

static long looping_sound_controller_find_or_create(long controller_identifier)
{
	long controller_index = NONE;

	if (sound_is_active() && controller_identifier != NONE)
	{
		controller_index = looping_sound_controller_find_existing(controller_identifier);

		if (controller_index == NONE)
		{
			controller_index = datum_new(g_looping_sound_controller_data);
		}

		if (controller_index != NONE)
		{
			c_looping_sound_controller *controller = looping_sound_controller_get(controller_index);
			char new_reference_count = controller->add_reference();

			if (new_reference_count == 1)
			{
				controller->initialize(controller_identifier, get_number_suitable_for_initializing_random_seed(), g_looping_sound_manager_globals->flip_flop);
			}
		}
	}

	return controller_index;
}

static void looping_sound_delete(long loop_index)
{
	looping_sound_datum *loop = looping_sound_get(loop_index);

	if (loop->controller_index != NONE)
	{
		c_looping_sound_controller *controller = looping_sound_controller_get(loop->controller_index);
		char reference_count = controller->release_reference();

		if (reference_count == 0)
		{
			datum_delete(g_looping_sound_controller_data, loop->controller_index);
		}
	}

	datum_delete(g_looping_sound_data, loop_index);
}

void process_looping_sounds(void)
{
	for (long controller_index = data_next_index(g_looping_sound_controller_data, NONE);
		controller_index != NONE;
		controller_index = data_next_index(g_looping_sound_controller_data, controller_index))
	{
		c_looping_sound_controller *controller = looping_sound_controller_get(controller_index);

		controller->update();
	}

	for (long loop_index = data_next_index(g_looping_sound_data, NONE);
		loop_index != NONE;
		loop_index = data_next_index(g_looping_sound_data, loop_index))
	{
		looping_sound_datum *loop = looping_sound_get(loop_index);

		if (loop->flip_flop != g_looping_sound_manager_globals->flip_flop)
		{
			looping_sound_delete(loop_index);
		}
		else if (loop->last_refresh_state != _looping_sound_refresh_stop)
		{
			looping_sound_definition *definition_a = looping_sound_definition_get(loop->definition_index);
			short detail_index;

			for (detail_index = 0; detail_index < definition_a->details.count; detail_index++)
			{
				looping_sound_detail_datum *detail = &loop->details[detail_index];
				looping_sound_detail *detail_definition = TAG_BLOCK_GET_ELEMENT(&definition_a->details, detail_index, looping_sound_detail);

				if (detail_definition->sound.index != NONE && detail->next_play_time < g_sound_manager_globals->render_time)
				{
					sound_definition *detail_sound_definition = sound_definition_get(detail_definition->sound.index);
					real scale = loop->source.scale;

					if (!(TEST_FLAG(detail_definition->flags, _detail_dont_play_with_alternate_bit) && loop->alternate)
						&& !(TEST_FLAG(detail_definition->flags, _detail_dont_play_without_alternate_bit) && !loop->alternate))
					{
						loop_impulse_sound_tracking_data track_data;
						sound_source detail_source;

						detail_source.spatialization_mode = loop->source.spatialization_mode == _sound_spatialization_mode_none ? _sound_spatialization_mode_relative : _sound_spatialization_mode_absolute;
						detail_source.gain = detail_definition->gain;
						detail_source.scale = scale;
						detail_sound_random_offset(detail_definition, &track_data.position_offset);
						track_loop_impulse_sound(loop_index, &track_data, &detail_source);
						sound_new_impulse(detail_definition->sound.index, FLAG(_sound_playback_3d_bit), &detail_source, loop_index, (sound_track_proc)track_loop_impulse_sound, NULL, &track_data, sizeof(track_data));
					}

					detail->next_play_time = (long)(g_sound_manager_globals->render_time + sound_scale_random_value(detail_definition->period_lower_bound, detail_definition->period_upper_bound, definition_a->zero_detail_sound_period, definition_a->one_detail_sound_period, scale) * 1000.0f + detail_sound_definition->runtime_maximum_play_time);
				}
			}
		}
	}

	g_looping_sound_manager_globals->flip_flop = !g_looping_sound_manager_globals->flip_flop;

	for (long controller_index = data_next_index(g_looping_sound_controller_data, NONE);
		controller_index != NONE;
		controller_index = data_next_index(g_looping_sound_controller_data, controller_index))
	{
		c_looping_sound_controller *controller = looping_sound_controller_get(controller_index);

		if (controller->can_start_synchronized_sounds())
		{
			platform_sound_synch_playback(controller_index);
			controller->on_synch_playback();
		}
	}
}

static long looping_sound_new_sound(long looping_sound_index, long definition_index, short track_index, short type, unsigned long *in_out_random_seed)
{
	long sound_index = NONE;
	looping_sound_datum *looping_sound = looping_sound_get(looping_sound_index);
	looping_sound_definition *loop_definition = looping_sound_definition_get(looping_sound->definition_index);
	real scale = looping_sound->source.scale;

	match_assert(THIS_FILE, 890, in_out_random_seed);

	if (sound_definition_is_playable(definition_index))
	{
		sound_definition *definition = sound_definition_get(definition_index);
		real maximum_distance = sound_definition_get_maximum_distance(definition_index);
		long listener_index = source_audible(&looping_sound->source, maximum_distance);

		if (listener_index != NONE)
		{
			sound_index = datum_new(g_sound_data);

			if (sound_index != NONE)
			{
				sound_datum *sound = sound_get(sound_index);

				sound->playing_channel_index = NONE;
				sound->listener_index = listener_index;
				sound->flags = 0;
				sound->pitch = _real_random_range(in_out_random_seed, THIS_FILE, 911, definition->pitch_lower_bound, definition->pitch_upper_bound);
				sound->source_identifier = looping_sound_index;
				sound->source = looping_sound->source;
				sound->type = type;
				sound->playback_flags = looping_sound->playback_flags;
				sound->start_time = g_sound_manager_globals->render_time;
				sound->loop_track_index = track_index;
				sound->track_proc = track_loop_track_sound;
				sound->fade_stop_time = 0;
				sound->fade_start_time = 0;

				if (TEST_FLAG(loop_definition->flags, _looping_sound_synchronize_tracks_bit))
				{
					c_looping_sound_controller *controller = looping_sound_controller_get(looping_sound->controller_index);

					controller->add_synch_count(1);

					s_looping_sound_component_track_data *track_data = (s_looping_sound_component_track_data *)sound->track_data;

					track_data->controller_index = looping_sound->controller_index;
					track_data->controller_synch_id = NONE;
				}
				else
				{
					s_looping_sound_component_track_data *track_data = (s_looping_sound_component_track_data *)sound->track_data;

					track_data->controller_index = NONE;
				}

				{
					short new_pitch_range_index = sound_definition_find_pitch_range_by_pitch(definition, sound_scale_value(sound->pitch, definition->scale_lower_bound.pitch, definition->scale_upper_bound.pitch, scale), NONE);
					unsigned long *range_permutation_flags = looping_sound_track_get_range_permutation_flags(definition, looping_sound, track_index, new_pitch_range_index, true);
					short new_permutation_index = sound_definition_next_permutation_deterministic(definition, new_pitch_range_index, NONE, range_permutation_flags, in_out_random_seed);

					sound_set_playing_permutation(sound_index, definition_index, new_pitch_range_index, new_permutation_index);
				}

				sound_permutation_make_ready(sound_get_playing_permutation(sound));

				if (false)
				{
					sound_pitch_range *pitch_range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, sound->pitch_range_index, sound_pitch_range);
					sound_permutation *permutation = sound_get_playing_permutation(sound);

					console_printf("playing (r:%d, p:%d)('%s') for loop %x range_flags: %x seed: %x", sound->pitch_range_index, sound->permutation_index, permutation->name, looping_sound_index, pitch_range->runtime_permutation_flags, *in_out_random_seed);
				}

				looping_sound->component_sound_count++;
			}
		}
	}

	return sound_index;
}

static bool track_loop_track_sound(long looping_sound_index, void const *unused, sound_source *source)
{
	looping_sound_datum *loop = looping_sound_try_and_get(looping_sound_index);

	if (loop)
	{
		*source = loop->source;

		return true;
	}

	return false;
}

bool track_loop_impulse_sound(long looping_sound_index, loop_impulse_sound_tracking_data const *track_data, sound_source *source)
{
	looping_sound_datum *loop = looping_sound_try_and_get(looping_sound_index);
	bool result = false;

	if (loop)
	{
		source->obstruction = loop->source.obstruction;
		source->occlusion = loop->source.occlusion;

		if (loop->source.spatialization_mode != _sound_spatialization_mode_none)
		{
			source->location.translational_velocity = loop->source.location.translational_velocity;
			source->location.forward = loop->source.location.forward;
			source->location.game_location = loop->source.location.game_location;
		}
		else
		{
			source->location.forward = *global_forward3d;
			source->location.translational_velocity = *global_zero_vector3d;
		}

		*(real_vector3d *)&source->location.position = track_data->position_offset;

		if (source->spatialization_mode == _sound_spatialization_mode_absolute)
		{
			source->location.position.x += loop->source.location.position.x;
			source->location.position.y += loop->source.location.position.y;
			source->location.position.z += loop->source.location.position.z;
		}

		result = true;
	}

	return result;
}

static void sound_queue_looping_definition(looping_sound_track_datum *track, long sound_index, long definition_index)
{
	sound_datum *sound = sound_get(sound_index);

	if (sound->definition_index != definition_index)
	{
		track->next_definition_index = definition_index;
	}
}

void update_channel_for_looping_sound(short channel_index, real fade)
{
	sound_pitch_range *range;
	sound_permutation *permutation;
	bool killed_sound;
	sound_channel_datum *channel = channel_get(channel_index);
	sound_datum *sound = sound_get(channel->sound_index);
	sound_definition *definition = sound_definition_get(sound->definition_index);
	looping_sound_datum *loop = looping_sound_get(sound->source_identifier);
	looping_sound_track_datum *track = &loop->tracks[sound->loop_track_index];
	looping_sound_definition *loop_definition = looping_sound_definition_get(loop->definition_index);
	looping_sound_track *track_definition = TAG_BLOCK_GET_ELEMENT(&loop_definition->tracks, sound->loop_track_index, looping_sound_track);
	c_looping_sound_controller *controller = looping_sound_controller_get(loop->controller_index);
	unsigned long frame_random_seed = controller->get_random_seed();
	real scale = sound->source.scale;
	real pitch = sound_scale_value(sound->pitch, definition->scale_lower_bound.pitch, definition->scale_upper_bound.pitch, scale);

	killed_sound = false;
	match_assert(THIS_FILE, 1144, sound->type!=_sound_impulse);

	s_sound_channel_properties channel_properties = { 0 };

	channel_properties_initialize_from_sound_definition(channel_index, sound->definition_index, &channel_properties);
	channel_properties.source.gain = sound_scale_value(fade * sound->source.gain * definition->gain * track_definition->gain * sound_manager_master_gain(definition->class_index), definition->scale_lower_bound.gain, definition->scale_upper_bound.gain, scale);
	channel_properties.voice.doppler_shift = controller->get_doppler_shift();
	channel_properties.source.output_effect = track_definition->output_effect;
	SET_FLAG(channel_properties.source.flags, _platform_sound_source_suppress_default_output_bit, channel_properties.source.output_effect != _platform_sound_output_effect_none);

	if (TEST_FLAG(loop_definition->flags, _looping_sound_synchronize_tracks_bit))
	{
		channel_properties.source.hardware_synch_id = loop->controller_index;
	}
	else
	{
		channel_properties.source.hardware_synch_id = NONE;
	}

	if (sound->playing_channel_index == NONE)
	{
		range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, sound->pitch_range_index, sound_pitch_range);
		permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, sound->permutation_index, sound_permutation);
		channel_properties.source.gain *= permutation->gain;
		channel_properties.source.pitch = pitch * range->runtime_oo_natural_pitch;

		match_assert(THIS_FILE, 1172, sound_permutation_available_to_start(permutation));

		channel_initialize(channel_index, &channel_properties);
		channel_queue_sound(channel_index, permutation);

		if (TEST_FLAG(loop_definition->flags, _looping_sound_synchronize_tracks_bit))
		{
			((s_looping_sound_component_track_data *)sound->track_data)->controller_synch_id = controller->synchronized_sound_ready(NONE);
		}

		sound->playing_channel_index = channel_index;
	}
	else
	{
		range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, sound->pitch_range_index, sound_pitch_range);
		pitch = limit_pitch(pitch, channel_get(sound->playing_channel_index)->pitch * range->natural_pitch, definition->maximum_bend);
		channel_properties.source.pitch = pitch * range->runtime_oo_natural_pitch;

		if (sound->type == _sound_loop_track && (sound->fade_start_time == sound->fade_stop_time || sound->fade_interpolation_end != 0.0f))
		{
			short new_pitch_range_index = sound_definition_find_pitch_range_by_pitch(definition, pitch, sound->pitch_range_index);

			if (new_pitch_range_index != sound->pitch_range_index && channel->sound_index == track->primary_sound_index && !g_sound_manager_globals->idling)
			{
				long new_sound_index = looping_sound_new_sound(sound->source_identifier, sound->definition_index, sound->loop_track_index, _sound_loop_track, &frame_random_seed);

				if (new_sound_index != NONE)
				{
					sound_start_fade(_sound_fade_mode_crossfade, _sound_fade_crossfade_to_more_appropriate_pitch, sound_pitch_range_fade_time, new_sound_index, channel->sound_index);
					track->primary_sound_index = new_sound_index;
				}
			}
		}

		if ((sound->type != _sound_stop_track || channel->playing_permutation->next_permutation_index != NONE)
			&& (sound->type != _sound_start_track || !TEST_FLAG(track_definition->flags, _fade_in_at_start_bit)))
		{
			short state = channel_get_state(sound->playing_channel_index);

			if (state != _sound_source_full
				|| TEST_FLAG(sound->flags, _sound_waiting_to_play_linked_permutations_bit)
				|| (state == _sound_source_full && channel->playing_permutation->next_permutation_index == NONE && track->next_definition_index != NONE))
			{
				if (track->next_definition_index != NONE && (!channel->playing_permutation || channel->playing_permutation->next_permutation_index == NONE))
				{
					killed_sound = sound_commit_looping_definition(loop, track, channel->sound_index, &frame_random_seed);
					track->next_definition_index = NONE;

					if (!killed_sound)
					{
						definition = sound_definition_get(sound->definition_index);
						range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, sound->pitch_range_index, sound_pitch_range);
					}
				}
				else if (!TEST_FLAG(sound->flags, _sound_waiting_to_play_linked_permutations_bit))
				{
					unsigned long *range_permutation_flags = looping_sound_track_get_range_permutation_flags(definition, loop, sound->loop_track_index, sound->pitch_range_index, false);
					short new_permutation_index = sound_definition_next_permutation_deterministic(definition, sound->pitch_range_index, sound->permutation_index, range_permutation_flags, &frame_random_seed);

					if (new_permutation_index == NONE)
					{
						match_assert(THIS_FILE, 1258, TEST_FLAG(definition->flags, _sound_definition_linked_permutations_bit));

						if (!TEST_FLAG(loop_definition->flags, _looping_sound_fake_impulse_sound_bit))
						{
							new_permutation_index = sound_definition_next_permutation_deterministic(definition, sound->pitch_range_index, NONE, range_permutation_flags, &frame_random_seed);
						}
						else
						{
							sound->type = _sound_stop_track;
							loop->ordered_permutations_finished = true;
						}
					}

					if (new_permutation_index != NONE)
					{
						SET_FLAG(sound->flags, _sound_waiting_for_cache_bit, true);
						sound_set_playing_permutation(channel->sound_index, sound->definition_index, sound->pitch_range_index, new_permutation_index);
						SET_FLAG(sound->flags, _sound_waiting_to_play_linked_permutations_bit, true);
					}
				}

				if (!killed_sound)
				{
					permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, sound->permutation_index, sound_permutation);
					match_assert(THIS_FILE, 1286, permutation==sound_get_playing_permutation(sound));

					if (sound_permutation_make_ready(permutation))
					{
						sound_datum_lock(sound);
						channel_queue_sound(channel_index, permutation);
						SET_FLAG(sound->flags, _sound_waiting_to_play_linked_permutations_bit, false);

						if (track->next_definition_index == NONE && permutation->next_permutation_index == NONE)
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
		}

		if (!killed_sound)
		{
			permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, sound->permutation_index, sound_permutation);
			channel_properties.source.gain *= permutation->gain;
			channel_update_properties(channel_index, &channel_properties, false);
		}
	}

	controller->update_random_seed(frame_random_seed);
}

static bool sound_commit_looping_definition(looping_sound_datum *looping_sound, looping_sound_track_datum *track, long sound_index, unsigned long *in_out_random_seed)
{
	sound_datum *sound = sound_get(sound_index);
	sound_definition *definition = sound_definition_get(track->next_definition_index);
	long kill_sound_index = NONE;
	bool killed_sound = false;
	sound_event_stop_reason stop_reason = _sound_stopped_unknown;

	SET_FLAG(sound->flags, _sound_waiting_for_cache_bit, true);
	SET_FLAG(sound->flags, _sound_waiting_to_play_linked_permutations_bit, true);

	{
		short new_pitch_range_index = sound_definition_find_pitch_range_by_pitch(definition, sound->pitch, sound->pitch_range_index);
		unsigned long *range_permutation_flags = looping_sound_track_get_range_permutation_flags(definition, looping_sound, sound->loop_track_index, new_pitch_range_index, true);
		short new_permutation_index = sound_definition_next_permutation_deterministic(definition, new_pitch_range_index, NONE, range_permutation_flags, in_out_random_seed);

		sound_set_playing_permutation(sound_index, track->next_definition_index, new_pitch_range_index, new_permutation_index);
	}

	track->next_definition_index = NONE;

	if (sound->playing_channel_index != NONE)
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

	return killed_sound;
}

static unsigned long *looping_sound_track_get_range_permutation_flags(sound_definition *definition, looping_sound_datum *looping_sound, long track_index, short range_index, bool reset_flags)
{
	unsigned long *range_permutation_flags = &TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, range_index, sound_pitch_range)->runtime_permutation_flags;

	if (looping_sound->controller_index != NONE)
	{
		range_permutation_flags = &looping_sound->tracks[track_index].deterministic_range_permutation_flags;

		if (reset_flags)
		{
			*range_permutation_flags = (unsigned long)NONE;
		}
	}

	return range_permutation_flags;
}

static void detail_sound_random_offset(looping_sound_detail *detail_definition, real_vector3d *offset)
{
	real distance = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 1364, detail_definition->distance_lower_bound, detail_definition->distance_upper_bound);

	if (distance != 0.0f)
	{
		real_euler_angles2d random_angles;

		random_angles.pitch = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 1368, detail_definition->phi_lower_bound, detail_definition->phi_upper_bound);
		random_angles.yaw = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 1369, detail_definition->theta_lower_bound, detail_definition->theta_upper_bound);
		vector3d_from_euler_angles2d(offset, &random_angles);
		offset->i = offset->i * distance;
		offset->j = offset->j * distance;
		offset->k = offset->k * distance;
	}
	else
	{
		*offset = *global_zero_vector3d;
	}
}

static long looping_sound_find(long identifier)
{
	for (long loop_index = data_next_index(g_looping_sound_data, NONE);
		loop_index != NONE;
		loop_index = data_next_index(g_looping_sound_data, loop_index))
	{
		if (looping_sound_get(loop_index)->loop_identifier == identifier)
		{
			return loop_index;
		}
	}

	return NONE;
}

static void render_debug_looping_sound(long definition_index, sound_source const *source)
{
	if (debug_looping_sound && source->spatialization_mode == _sound_spatialization_mode_absolute)
	{
		looping_sound_definition *definition = looping_sound_definition_get(definition_index);
		real minimum_distance = 0.0f;
		real maximum_distance = 0.0f;
		short track_index;

		for (track_index = 0; track_index < definition->tracks.count; track_index++)
		{
			looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&definition->tracks, 0, looping_sound_track);

			if (track->loop_sound.index != NONE)
			{
				minimum_distance = sound_definition_get_minimum_distance(track->loop_sound.index);
				maximum_distance = sound_definition_get_maximum_distance(track->loop_sound.index);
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
					minimum_distance = sound_definition_get_minimum_distance(detail->sound.index);
					maximum_distance = sound_definition_get_maximum_distance(detail->sound.index);
					break;
				}
			}
		}

		OLD_render_debug_string_at_point(&source->location.position, tag_get_name(definition_index), global_real_argb_white);
		OLD_render_debug_sphere(false, &source->location.position, maximum_distance, global_real_argb_cyan);
		OLD_render_debug_sphere(false, &source->location.position, minimum_distance, global_real_argb_blue);
	}
}
