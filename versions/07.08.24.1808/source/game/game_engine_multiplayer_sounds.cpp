/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine_events.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_time.h"
#include "sound/game_sound.h"
#include "sound/sound_manager_events.h"

/* ---------- constants */

enum
{
	k_maximum_queued_sounds = 5,
	k_maximum_recent_sound_events = 4,
	k_maximum_sounds_per_event = 4
};

/* ---------- types */

struct s_queued_multiplayer_sound
{
	long sound_tag_index;
	long sound_datum_index;
	bool playing;
	short delay_ticks;
};

struct s_recent_sound_event
{
	long hash;
	long sound_indices[k_maximum_sounds_per_event];
	long event_time;
};

struct s_multiplayer_sound_globals
{
	s_queued_multiplayer_sound queued_sounds[k_maximum_queued_sounds];
	s_recent_sound_event recent_sound_events[k_maximum_recent_sound_events];
	long queued_sound_count;
};

/* ---------- prototypes */

static long _game_engine_play_multiplayer_sound(long sound_tag_index);
static void push_queued_sound(long sound_tag_index, long delay_in_ticks);
static s_recent_sound_event *get_sound_event(s_game_engine_event_data const *event_data);
static long hash_from_event(s_game_engine_event_data const *event_data);
static bool sound_can_be_played(s_recent_sound_event *sound_event, long sound_tag_index);

/* ---------- globals */

static s_multiplayer_sound_globals multiplayer_sound_globals;

/* ---------- public code */

void game_engine_play_multiplayer_sound(long sound_tag_index, long delay_in_ticks, s_game_engine_event_data const *event_data, bool is_announcer)
{
	s_recent_sound_event *sound_event = get_sound_event(event_data);
	bool play = sound_can_be_played(sound_event, sound_tag_index);

	if (event_data->event_type == _game_engine_event_type_general &&
		(event_data->event == _game_engine_general_event_respawn_tick || event_data->event == _game_engine_general_event_respawn_final_tick))
	{
		play = true;
	}

	if (play && sound_tag_index != NONE)
	{
		if (is_announcer)
		{
			push_queued_sound(sound_tag_index, delay_in_ticks);
		}
		else
		{
			unspatialized_impulse_sound_new(sound_tag_index, 1.0f);
		}
	}
}

void game_engine_update_multiplayer_sound(void)
{
	if (multiplayer_sound_globals.queued_sound_count)
	{
		s_queued_multiplayer_sound *queued_sound = &multiplayer_sound_globals.queued_sounds[0];

		if (queued_sound->delay_ticks >= 0)
		{
			queued_sound->delay_ticks--;
			if (queued_sound->delay_ticks == NONE)
			{
				multiplayer_sound_globals.queued_sounds[0].sound_datum_index = _game_engine_play_multiplayer_sound(multiplayer_sound_globals.queued_sounds[0].sound_tag_index);
				if (multiplayer_sound_globals.queued_sounds[0].sound_datum_index != NONE)
				{
					multiplayer_sound_globals.queued_sounds[0].playing = true;
				}
			}
		}
		else if (!multiplayer_sound_globals.queued_sounds[0].playing)
		{
			long i;

			for (i = 1; i < multiplayer_sound_globals.queued_sound_count; i++)
			{
				multiplayer_sound_globals.queued_sounds[i - 1] = multiplayer_sound_globals.queued_sounds[i];
			}
			multiplayer_sound_globals.queued_sound_count--;
		}
	}
}

void game_engine_intialize_queued_sounds(void)
{
	real k_initial_delay_in_ticks = 2.0f;
	long index;

	csmemset(&multiplayer_sound_globals, 0, sizeof(multiplayer_sound_globals));
	multiplayer_sound_globals.queued_sound_count = 0;
	multiplayer_sound_globals.queued_sound_count = 1;
	multiplayer_sound_globals.queued_sounds[0].sound_tag_index = NONE;
	multiplayer_sound_globals.queued_sounds[0].playing = false;
	multiplayer_sound_globals.queued_sounds[0].delay_ticks = (short)game_seconds_to_ticks_round(k_initial_delay_in_ticks);
	for (index = 0; index < k_maximum_recent_sound_events; index++)
	{
		multiplayer_sound_globals.recent_sound_events[index].event_time = -1000;
	}
}

void game_engine_on_announcer_sound_stop_proc(long source_identifier, long sound_datum_index, e_sound_event_stop_reason reason)
{
	if (multiplayer_sound_globals.queued_sounds[0].sound_datum_index == sound_datum_index)
	{
		multiplayer_sound_globals.queued_sounds[0].playing = false;
	}
}

/* ---------- private code */

static long _game_engine_play_multiplayer_sound(long sound_tag_index)
{
	long result = NONE;

	if (sound_tag_index != NONE)
	{
		result = multiplayer_announcer_sound_impulse_new(sound_tag_index, 1.0f);
	}

	return result;
}

static void push_queued_sound(long sound_tag_index, long delay_in_ticks)
{
	if (multiplayer_sound_globals.queued_sound_count >= 0 && multiplayer_sound_globals.queued_sound_count < k_maximum_queued_sounds)
	{
		multiplayer_sound_globals.queued_sounds[multiplayer_sound_globals.queued_sound_count].sound_tag_index = sound_tag_index;
		multiplayer_sound_globals.queued_sounds[multiplayer_sound_globals.queued_sound_count].delay_ticks = (short)delay_in_ticks;
		multiplayer_sound_globals.queued_sound_count++;
	}
}

static s_recent_sound_event *get_sound_event(s_game_engine_event_data const *event_data)
{
	long too_long = game_seconds_to_ticks_round(0.9f);
	long hash = hash_from_event(event_data);
	long current_time = game_time_get();
	long best_index = NONE;
	long best_time = NONE;
	long index;
	bool reset_event = true;

	for (index = 0; index < k_maximum_recent_sound_events; index++)
	{
		if (multiplayer_sound_globals.recent_sound_events[index].hash == hash && current_time - multiplayer_sound_globals.recent_sound_events[index].event_time < too_long)
		{
			best_index = index;
			reset_event = false;
			break;
		}
		else
		{
			long time_ago = current_time - multiplayer_sound_globals.recent_sound_events[index].event_time;
			if (time_ago > best_time)
			{
				best_time = time_ago;
				best_index = index;
			}
		}
	}

	multiplayer_sound_globals.recent_sound_events[best_index].event_time = current_time;
	if (reset_event)
	{
		multiplayer_sound_globals.recent_sound_events[best_index].hash = hash;
		csmemset(multiplayer_sound_globals.recent_sound_events[best_index].sound_indices, NONE, sizeof(multiplayer_sound_globals.recent_sound_events[best_index].sound_indices));
	}

	return &multiplayer_sound_globals.recent_sound_events[best_index];
}

static long hash_from_event(s_game_engine_event_data const *event_data)
{
	return (event_data->event << 16) ^ event_data->event_type ^ (event_data->cause_team_index << 4) ^ ~(event_data->effect_team_index << 8) ^ event_data->cause_player_index ^ ~event_data->effect_player_index;
}

static bool sound_can_be_played(s_recent_sound_event *sound_event, long sound_tag_index)
{
	bool can_be_played = false;
	long sound_index;

	for (sound_index = 0; sound_index < k_maximum_sounds_per_event; sound_index++)
	{
		if (sound_event->sound_indices[sound_index] == sound_tag_index)
		{
			break;
		}
		else if (sound_event->sound_indices[sound_index] == NONE)
		{
			sound_event->sound_indices[sound_index] = sound_tag_index;
			can_be_played = true;
			break;
		}
	}

	return can_be_played;
}
