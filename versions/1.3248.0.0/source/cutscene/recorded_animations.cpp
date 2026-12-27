#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cutscene\\recorded_animations.cpp"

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

void recorded_animation_kill(long unit_index)
{
	animation_thread *thread = get_controlling_thread(unit_index, NULL);

	if (thread)
	{
		SET_FLAG(thread->flags, _recording_thread_finished_bit, true);
		SET_FLAG(thread->flags, _recording_thread_killed_bit, true);
	}
}

long recorded_animation_get_time_left_for_scripting(long unit_index)
{
	animation_thread *thread = get_controlling_thread(unit_index, NULL);
	long hs_ticks_left = 0;

	match_assert(THIS_FILE, 329, !thread||thread->unit_index==unit_index);

	if (thread && thread->unit_index == unit_index)
	{
		real seconds_left = game_ticks_to_seconds(thread->ticks_left);

		hs_ticks_left = hs_seconds_to_ticks(seconds_left);
	}

	return hs_ticks_left;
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
		match_assert(THIS_FILE, 451, ticks_left>=0);
		match_assert(THIS_FILE, 452, relative_ticks>=0);
		match_assert(THIS_FILE, 453, playback_stream-stream<size||(playback_stream-stream==size&&finished));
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
