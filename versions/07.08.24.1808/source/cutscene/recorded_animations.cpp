/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animation_playback.h"
#include "cutscene/recorded_animation_playback_v1.h"
#include "cutscene/recorded_animations.h"
#include "game/game_time.h"
#include "hs/hs.h"
#include "hs/hs_library_external.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "text/draw_string.h"
#include "units/unit_control.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\cutscene\\recorded_animations.cpp"

enum
{
	_recording_thread_finished_bit = 0,
	_recording_thread_killed_bit,
	_recording_thread_unit_was_controlled_bit,
	_recording_thread_delete_unit_on_complete_bit,
	_recording_thread_hover_vehicle_on_complete_bit,
	NUMBER_OF_RECORDING_THREAD_FLAGS
};

enum
{
	MAX_RECORDINGS_PLAYING = 1,
	DEBUG_RECORDING_STRING_SIZE = 10 * 1024
};

/* ---------- structures */

typedef void (*initialize_event_stream_proc)(animation_playback_controller *animation_state, unit_control_data *control, char const **playback_stream, unsigned char unit_control_version);
typedef bool (*apply_event_stream_proc)(animation_playback_controller *animation_state, unit_control_data *control, long *ticks, char const **playback_stream);

struct animation_playback
{
	initialize_event_stream_proc initialize_event_stream;
	apply_event_stream_proc apply_event_stream;
};

struct animation_thread
{
	short identifier;
	long unit_index;
	word ticks_left;
	word flags;
	long relative_ticks;
	char const *event_stream;
	unit_control_data controller;
	animation_playback_controller animation_state;
	short version;
};

#ifdef DEBUG
struct animation_thread_debug
{
	bool valid;
	char const *event_stream_start;
	long stream_length;
	short animation_index;
};
#endif

/* ---------- prototypes */

static bool recorded_animation_play_internal(long unit_index, short animation_index, word extra_flags);
static animation_thread *get_controlling_thread(long unit_index, long *thread_index_reference);

/* ---------- globals */

static animation_playback current_playback =
{
	recorded_animation_initialize_event_stream,
	recorded_animation_apply_event_stream
};

static animation_playback v1_playback =
{
	recorded_animation_initialize_event_stream_v1,
	recorded_animation_apply_event_stream_v1
};

static animation_playback *playback_codec[RECORDED_ANIMATION_VERSION] =
{
	&v1_playback,
	&v1_playback,
	&v1_playback,
	&current_playback
};

static s_data_array *animation_threads = NULL;

bool debug_recording = false;
short debug_recording_newlines = 10;

#ifdef DEBUG
static animation_thread_debug *animation_threads_debug = NULL;
#endif

/* ---------- code */

void recorded_animations_initialize(void)
{
	animation_threads = data_new("recorded animations", MAX_RECORDINGS_PLAYING, sizeof(animation_thread), 0, THIS_FILE, 111, g_gamestate_allocation);
	match_assert(THIS_FILE, 112, animation_threads);

#ifdef DEBUG
	animation_threads_debug = (animation_thread_debug *)match_malloc(THIS_FILE, 115, MAX_RECORDINGS_PLAYING * sizeof(animation_thread_debug));
	match_malloc_assert(THIS_FILE, 116, animation_threads_debug);
#endif
}

void recorded_animations_dispose(void)
{
#ifdef DEBUG
	if (animation_threads_debug)
	{
		match_free(THIS_FILE, 127, animation_threads_debug);
		animation_threads_debug = NULL;
	}
#endif
}

void recorded_animations_initialize_for_new_map(void)
{
	data_make_valid(animation_threads);
	recorded_animations_clear_debug_storage(0);
}

void recorded_animations_dispose_from_old_map(void)
{
	data_make_invalid(animation_threads);
}

void recorded_animations_clear_debug_storage(long game_state_proc_flags)
{
#ifdef DEBUG
	match_assert(THIS_FILE, 157, animation_threads_debug);
	csmemset(animation_threads_debug, 0, MAX_RECORDINGS_PLAYING * sizeof(animation_thread_debug));
#endif
}

void recorded_animation_kill(long unit_index)
{
	animation_thread *thread = get_controlling_thread(unit_index, NULL);

	if (thread)
	{
		SET_FLAG(thread->flags, _recording_thread_finished_bit, true);
		SET_FLAG(thread->flags, _recording_thread_killed_bit, true);
	}
}

bool recorded_animation_play(long unit_index, short animation_index)
{
	return recorded_animation_play_internal(unit_index, animation_index, 0);
}

bool recorded_animation_play_and_delete(long unit_index, short animation_index)
{
	return recorded_animation_play_internal(unit_index, animation_index, FLAG(_recording_thread_delete_unit_on_complete_bit));
}

bool recorded_animation_play_and_hover(long vehicle_index, short animation_index)
{
	return recorded_animation_play_internal(vehicle_index, animation_index, FLAG(_recording_thread_hover_vehicle_on_complete_bit));
}

static bool recorded_animation_play_internal(long unit_index, short animation_index, word extra_flags)
{
	bool success = false;

	if (unit_index != NONE)
	{
		if (animation_index != NONE && animation_index < global_scenario_get()->recorded_animations.count)
		{
			long thread_index;
			animation_thread *thread = get_controlling_thread(unit_index, &thread_index);
			recorded_animation_definition *animation = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->recorded_animations, animation_index, recorded_animation_definition);
			bool valid_unit = !recorded_animation_controlling_unit(unit_index);

			if (valid_unit)
			{
				if (!thread)
				{
					thread_index = datum_new(animation_threads);

					if (thread_index != NONE)
					{
						thread = DATUM_GET(animation_threads, thread_index, animation_thread);
					}
				}

				if (thread)
				{
					match_assert(THIS_FILE, 235, animation->version>0&&animation->version<=RECORDED_ANIMATION_VERSION&&playback_codec[animation->version-1]);

					thread->unit_index = unit_index;
					thread->relative_ticks = 0;
					thread->ticks_left = animation->ticks;
					thread->event_stream = TAG_DATA_GET_POINTER(&animation->animation_data, 0, animation->animation_data.size, char const);

#ifdef DEBUG
					animation_thread_debug *thread_debug = &animation_threads_debug[DATUM_INDEX_TO_ABSOLUTE_INDEX(thread_index)];

					thread_debug->valid = true;
					thread_debug->event_stream_start = thread->event_stream;
					thread_debug->stream_length = animation->animation_data.size;
					thread_debug->animation_index = animation_index;
#endif

					thread->version = animation->version - 1;
					SET_FLAG(thread->flags, _recording_thread_finished_bit, false);
					playback_codec[thread->version]->initialize_event_stream(
						&thread->animation_state,
						&thread->controller,
						&thread->event_stream,
						animation->unit_control_data_version);

					unit_set_actively_controlled(unit_index, true);
					SET_FLAG(thread->flags, _recording_thread_unit_was_controlled_bit, unit_controllable(unit_index));
					unit_set_controllable(unit_index, false);
					unit_set_possessed(unit_index, true);
					thread->flags |= extra_flags;
					success = true;
				}
				else
				{
					error(_error_silent, "Could not allocate space for a new animation");
				}
			}
#ifdef DEBUG
			else if (thread)
			{
				animation_thread_debug const *thread_debug = &animation_threads_debug[DATUM_INDEX_TO_ABSOLUTE_INDEX(thread_index)];
				char const *name = "<unknown>";

				if (thread_debug->valid)
				{
					recorded_animation_definition *current_animation = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->recorded_animations, thread_debug->animation_index, recorded_animation_definition);

					name = current_animation->name;
				}

				error(_error_silent, "trying to play %s while %s is playing", animation->name, name);
			}
			else
			{
				error(_error_silent, "can't play animation on unit");
			}
#endif
		}
		else
		{
			error(_error_silent, "this animation doesn't exist");
		}
	}
	else
	{
		error(_error_silent, "unit doesn't exist");
	}

	return success;
}

long recorded_animation_get_time_left_for_scripting(long unit_index)
{
	animation_thread *thread = get_controlling_thread(unit_index, NULL);
	long hs_ticks_left = 0;

	match_assert(THIS_FILE, 313, !thread||thread->unit_index==unit_index);

	if (thread && thread->unit_index == unit_index)
	{
		real seconds_left = game_ticks_to_seconds(thread->ticks_left);

		hs_ticks_left = hs_seconds_to_ticks(seconds_left);
	}

	return hs_ticks_left;
}

void recorded_animations_update(void)
{
	c_data_iterator<animation_thread> animation_thread_iterator;

	animation_thread_iterator.begin(animation_threads);

	while (animation_thread_iterator.next())
	{
		animation_thread *thread = animation_thread_iterator.get_datum();
		bool finished;
		unit_datum const *unit = (unit_datum const *)object_try_and_get_and_verify_type(thread->unit_index, _object_mask_unit);

		if (unit)
		{
			if (!TEST_FLAG(thread->flags, _recording_thread_finished_bit))
			{
				thread->ticks_left--;
				finished = !playback_codec[thread->version]->apply_event_stream(
					&thread->animation_state,
					&thread->controller,
					&thread->relative_ticks,
					&thread->event_stream);
				match_assert(THIS_FILE, 349, thread->ticks_left>=0);
				match_assert(THIS_FILE, 350, thread->relative_ticks>=0);

#ifdef DEBUG
				animation_thread_debug const *thread_debug = &animation_threads_debug[DATUM_INDEX_TO_ABSOLUTE_INDEX(animation_thread_iterator.get_index())];

				if (thread_debug->valid)
				{
					match_assert(THIS_FILE, 357, thread->event_stream-thread_debug->event_stream_start<thread_debug->stream_length||(thread->event_stream-thread_debug->event_stream_start==thread_debug->stream_length&&finished));
				}
#endif

				thread->relative_ticks++;
				unit_control(thread->unit_index, &thread->controller);
				SET_FLAG(thread->flags, _recording_thread_finished_bit, finished);
			}
			else
			{
#ifdef DEBUG
				animation_thread_debug *thread_debug = &animation_threads_debug[DATUM_INDEX_TO_ABSOLUTE_INDEX(animation_thread_iterator.get_index())];

				if (thread_debug->valid)
				{
					match_vassert(THIS_FILE, 376, TEST_FLAG(thread->flags, _recording_thread_killed_bit) || thread->ticks_left == 0 || !unit,
						csnzprintf(temporary, sizeof(temporary), "animation %s appears corrupt",
							TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->recorded_animations, thread_debug->animation_index, recorded_animation_definition)->name));
				}

				thread_debug->valid = false;
#endif

				if (unit)
				{
					unit_set_controllable(thread->unit_index, TEST_FLAG(thread->flags, _recording_thread_unit_was_controlled_bit));
					unit_set_possessed(thread->unit_index, false);
					unit_set_actively_controlled(thread->unit_index, false);

					if (TEST_FLAG(thread->flags, _recording_thread_delete_unit_on_complete_bit))
					{
						hs_object_destroy(thread->unit_index);
					}

					if (TEST_FLAG(thread->flags, _recording_thread_hover_vehicle_on_complete_bit))
					{
						vehicle_hover(thread->unit_index, true);
					}
				}

				datum_delete(animation_threads, animation_thread_iterator.get_index());
			}
		}
		else
		{
			datum_delete(animation_threads, animation_thread_iterator.get_index());
		}
	}
}

#ifdef DEBUG
void recorded_animation_verify(recorded_animation_definition const *recording)
{
	char const *stream = (char const *)tag_data_get_address(&recording->animation_data);
	char const *playback_stream = stream;
	long size = recording->animation_data.size;
	unit_control_data controller;
	animation_playback_controller animation_state;
	bool finished = false;
	long ticks_left = recording->ticks;
	long relative_ticks = 0;

	playback_codec[recording->version - 1]->initialize_event_stream(
		&animation_state,
		&controller,
		&playback_stream,
		recording->unit_control_data_version);

	while (!finished)
	{
		ticks_left--;
		finished = !playback_codec[recording->version - 1]->apply_event_stream(
			&animation_state,
			&controller,
			&relative_ticks,
			&playback_stream);
		match_assert(THIS_FILE, 430, ticks_left>=0);
		match_assert(THIS_FILE, 431, relative_ticks>=0);
		match_assert(THIS_FILE, 432, playback_stream-stream<size||(playback_stream-stream==size&&finished));
		relative_ticks++;
	}
}
#endif

bool recorded_animation_controlling_unit(long unit_index)
{
	bool controlling_unit = false;
	c_data_iterator<animation_thread> thread_iterator;

	thread_iterator.begin(animation_threads);

	while (thread_iterator.next())
	{
		animation_thread const *thread = thread_iterator.get_datum();

		if (thread->unit_index == unit_index && !TEST_FLAG(thread->flags, _recording_thread_finished_bit))
		{
			controlling_unit = true;
			break;
		}
	}

	return controlling_unit;
}

static animation_thread *get_controlling_thread(long unit_index, long *thread_index_reference)
{
	animation_thread *thread = NULL;
	long thread_index = NONE;
	c_data_iterator<animation_thread> thread_iterator;

	thread_iterator.begin(animation_threads);

	while (thread_iterator.next())
	{
		if (thread_iterator.m_datum->unit_index == unit_index)
		{
			thread = thread_iterator.get_datum();
			thread_index = thread_iterator.get_index();
			break;
		}
	}

	if (thread_index_reference)
	{
		*thread_index_reference = thread_index;
	}

	return thread;
}

#ifdef DEBUG
void render_debug_recording(void)
{
	if (debug_recording)
	{
		c_data_iterator<animation_thread> thread_iterator;
		short const tab_stops[] = { 200, 300 };
		char buffer[DEBUG_RECORDING_STRING_SIZE];

		csstrnzcpy(buffer, "", sizeof(buffer));

		for (short new_line = 0; new_line < debug_recording_newlines; new_line++)
		{
			csstrnzcat(buffer, "|n", sizeof(buffer));
		}

		csstrnzcat(buffer, "recording name|tticks left|tobject name", sizeof(buffer));

		thread_iterator.begin(animation_threads);

		while (thread_iterator.next())
		{
			animation_thread const *thread = thread_iterator.get_datum();
			object_datum const *object = (object_datum const *)object_try_and_get_and_verify_type(thread->unit_index, NONE);
			animation_thread_debug const *thread_debug = &animation_threads_debug[DATUM_INDEX_TO_ABSOLUTE_INDEX(thread_iterator.get_index())];

			if (!TEST_FLAG(thread->flags, _recording_thread_finished_bit) && object && object->object.name_index != NONE)
			{
				scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 526, global_scenario_get())->object_names, object->object.name_index, scenario_object_name);
				char const *animation_name = "<unknown>";

				if (thread_debug->valid)
				{
					recorded_animation_definition *animation = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->recorded_animations, thread_debug->animation_index, recorded_animation_definition);

					animation_name = animation->name;
				}

				csnzappendf(buffer, sizeof(buffer), "|n%s|t", animation_name);
				csnzappendf(buffer, sizeof(buffer), "%d|t", thread->ticks_left);
				csnzappendf(buffer, sizeof(buffer), "%s", object_name->name);
			}
		}

		draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
		render_debug_string(buffer);
		draw_string_set_tab_stops(tab_stops, 0);
	}
}
#endif
