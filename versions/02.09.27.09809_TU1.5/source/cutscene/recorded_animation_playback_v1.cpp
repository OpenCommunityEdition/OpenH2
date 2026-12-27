/* ---------- headers */

#include "cseries/cseries.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animation_initialize.h"
#include "cutscene/recorded_animation_playback_v1.h"
#include "math/real_math.h"
#include "memory/byte_swapping.h"
#include "units/unit_control.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\cutscene\\recorded_animation_playback_v1.cpp"

/* ---------- macros */

#define APPLY_EVENT(line, field) \
static void apply_##field(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream) \
{ \
	field##_set_event_v1 const *event = (field##_set_event_v1 const *)anim_event_v1; \
	\
	match_assert(THIS_FILE, line, control); \
	match_assert(THIS_FILE, line, anim_event_v1); \
	match_assert(THIS_FILE, line, anim_event_v1->type==_playback_v1_##field##_set); \
	match_assert(THIS_FILE, line, playback_stream); \
	\
	control->field = event->field; \
	*playback_stream += sizeof(field##_set_event_v1); \
}

/* ---------- types */

typedef void (*apply_event_v1_proc)(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);

/* ---------- prototypes */

static void apply_animation_seat(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_aiming_speed(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_control_flags(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_primary_weapon_index(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_secondary_weapon_index(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_throttle(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_facing_vector(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_aiming_vector(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_looking_vector(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_angle_vector(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_multi_vector(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream);

/* ---------- globals */

/* The secondary weapon index sits in front of the angle vectors here, but comes after them in the event types. */
static apply_event_v1_proc apply_funcs[NUMBER_OF_PLAYBACK_V1_EVENTS] =
{
	NULL,
	NULL,
	apply_animation_seat,
	apply_aiming_speed,
	apply_control_flags,
	apply_primary_weapon_index,
	apply_throttle,
	NULL,
	NULL,
	apply_facing_vector,
	apply_aiming_vector,
	apply_looking_vector,
	apply_multi_vector,
	apply_multi_vector,
	apply_multi_vector,
	apply_multi_vector,
	apply_secondary_weapon_index,
	apply_angle_vector,
	apply_angle_vector,
	apply_angle_vector,
	apply_angle_vector,
	apply_angle_vector,
	apply_angle_vector,
	apply_angle_vector
};

static byte_swap_code animation_event_v1_bs_codes[] =
{
	_2byte,
	_2byte
};

static byte_swap_definition animation_event_v1_bs_definition =
{
	"animation_event_v1",
	sizeof(animation_event_v1),
	animation_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code animation_seat_set_event_v1_bs_codes[] =
{
	_1byte
};

static byte_swap_definition animation_seat_set_event_v1_bs_definition =
{
	"animation_seat_set_event_v1",
	sizeof(animation_seat_set_event_v1),
	animation_seat_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code aiming_speed_set_event_v1_bs_codes[] =
{
	_1byte
};

static byte_swap_definition aiming_speed_set_event_v1_bs_definition =
{
	"aiming_speed_set_event_v1",
	sizeof(aiming_speed_set_event_v1),
	aiming_speed_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code control_flags_set_event_v1_bs_codes[] =
{
	_2byte
};

static byte_swap_definition control_flags_set_event_v1_bs_definition =
{
	"control_flags_set_event_v1",
	sizeof(control_flags_set_event_v1),
	control_flags_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code primary_weapon_index_set_event_v1_bs_codes[] =
{
	_2byte
};

static byte_swap_definition primary_weapon_index_set_event_v1_bs_definition =
{
	"primary_weapon_index_set_event_v1",
	sizeof(primary_weapon_index_set_event_v1),
	primary_weapon_index_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code secondary_weapon_index_set_event_v1_bs_codes[] =
{
	_2byte
};

static byte_swap_definition secondary_weapon_index_set_event_v1_bs_definition =
{
	"secondary_weapon_index_set_event_v1",
	sizeof(secondary_weapon_index_set_event_v1),
	secondary_weapon_index_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code throttle_set_event_v1_bs_codes[] =
{
	_4byte,
	_4byte
};

static byte_swap_definition throttle_set_event_v1_bs_definition =
{
	"throttle_set_event_v1",
	sizeof(throttle_set_event_v1),
	throttle_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code multi_vector_set_event_v1_bs_codes[] =
{
	_4byte,
	_4byte,
	_4byte
};

static byte_swap_definition multi_vector_set_event_v1_bs_definition =
{
	"multi_vector_set_event_v1",
	sizeof(multi_vector_set_event_v1),
	multi_vector_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code angle_vector_set_event_v1_bs_codes[] =
{
	_4byte,
	_4byte
};

static byte_swap_definition angle_vector_set_event_v1_bs_definition =
{
	"angle_vector_set_event_v1",
	sizeof(angle_vector_set_event_v1),
	angle_vector_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

/* ---------- code */

APPLY_EVENT(28, animation_seat)
APPLY_EVENT(29, aiming_speed)
APPLY_EVENT(30, control_flags)

static void apply_primary_weapon_index(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream)
{
	primary_weapon_index_set_event_v1 const *event = (primary_weapon_index_set_event_v1 const *)anim_event_v1;

	match_assert(THIS_FILE, 36, control);
	match_assert(THIS_FILE, 37, anim_event_v1);
	match_assert(THIS_FILE, 38, anim_event_v1->type==_playback_v1_primary_weapon_index_set);
	match_assert(THIS_FILE, 39, playback_stream);

	control->weapon_set.weapon_indices[_unit_weapon_set_primary] = (char)event->weapon_index;
	*playback_stream += sizeof(primary_weapon_index_set_event_v1);
}

static void apply_secondary_weapon_index(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream)
{
	secondary_weapon_index_set_event_v1 const *event_data = (secondary_weapon_index_set_event_v1 const *)anim_event_v1;

	match_assert(THIS_FILE, 47, control);
	match_assert(THIS_FILE, 48, anim_event_v1);
	match_assert(THIS_FILE, 49, anim_event_v1->type==_playback_v1_secondary_weapon_index_set);
	match_assert(THIS_FILE, 50, playback_stream);

	control->weapon_set.weapon_indices[_unit_weapon_set_secondary] = (char)event_data->weapon_index;
	*playback_stream += sizeof(secondary_weapon_index_set_event_v1);
}

static void apply_throttle(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream)
{
	throttle_set_event_v1 const *event_data = (throttle_set_event_v1 const *)anim_event_v1;

	match_assert(THIS_FILE, 60, control);
	match_assert(THIS_FILE, 61, anim_event_v1);
	match_assert(THIS_FILE, 62, anim_event_v1->type==_playback_v1_throttle_set);
	match_assert(THIS_FILE, 63, playback_stream);

	control->throttle.i = event_data->throttle.i;
	control->throttle.j = event_data->throttle.j;
	control->throttle.k = 0.0f;
	*playback_stream += sizeof(throttle_set_event_v1);
}

APPLY_EVENT(71, facing_vector)
APPLY_EVENT(72, aiming_vector)
APPLY_EVENT(73, looking_vector)

static void apply_angle_vector(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream)
{
	angle_vector_set_event_v1 const *event = (angle_vector_set_event_v1 const *)anim_event_v1;
	real_vector3d vector;

	match_assert(THIS_FILE, 83, control);
	match_assert(THIS_FILE, 84, anim_event_v1);
	match_assert(THIS_FILE, 85, anim_event_v1->type>=_playback_v1_facing_angles_set && anim_event_v1->type<=_playback_v1_facing_aiming_looking_angles_set);
	match_assert(THIS_FILE, 86, playback_stream);

	vector3d_from_euler_angles2d(&vector, &event->angles);

	/* an original bug: an event for one vector alone passes all three tests, so facing, aiming and looking are all turned to its angles */
	if (event->type != _playback_v1_aiming_looking_angles_set || event->type == _playback_v1_facing_angles_set)
	{
		control->facing_vector = vector;
	}

	if (event->type != _playback_v1_facing_looking_angles_set || event->type == _playback_v1_aiming_angles_set)
	{
		control->aiming_vector = vector;
	}

	if (event->type != _playback_v1_facing_aiming_angles_set || event->type == _playback_v1_looking_angles_set)
	{
		control->looking_vector = vector;
	}

	*playback_stream += sizeof(angle_vector_set_event_v1);
}

static void apply_multi_vector(unit_control_data *control, animation_event_v1 const *anim_event_v1, char const **playback_stream)
{
	multi_vector_set_event_v1 const *event = (multi_vector_set_event_v1 const *)anim_event_v1;

	match_assert(THIS_FILE, 113, control);
	match_assert(THIS_FILE, 114, anim_event_v1);
	match_assert(THIS_FILE, 115, anim_event_v1->type>=_playback_v1_facing_aiming_vector_set&&anim_event_v1->type<=_playback_v1_facing_aiming_looking_vector_set);
	match_assert(THIS_FILE, 116, playback_stream);

	if (event->type != _playback_v1_aiming_looking_vector_set)
	{
		control->facing_vector = event->vector;
	}

	if (event->type != _playback_v1_facing_looking_vector_set)
	{
		control->aiming_vector = event->vector;
	}

	if (event->type != _playback_v1_facing_aiming_vector_set)
	{
		control->looking_vector = event->vector;
	}

	*playback_stream += sizeof(multi_vector_set_event_v1);
}

void recorded_animation_initialize_event_stream_v1(animation_playback_controller *animation_state, unit_control_data *control, char const **playback_stream, unsigned char unit_control_version)
{
	recorded_animation_initialize_unit_control(control, playback_stream, unit_control_version);
}

bool recorded_animation_apply_event_stream_v1(animation_playback_controller *animation_state, unit_control_data *control, long *ticks, char const **playback_stream)
{
	animation_event_v1 const *event;
	bool success = true;

	match_assert(THIS_FILE, 190, control);
	match_assert(THIS_FILE, 191, ticks);
	match_assert(THIS_FILE, 192, playback_stream);
	match_assert(THIS_FILE, 193, *playback_stream);

	event = (animation_event_v1 const *)*playback_stream;

	while (*ticks >= event->time_delta && event->type != _playback_v1_end)
	{
		if (apply_funcs[event->type])
		{
			apply_funcs[event->type](control, event, playback_stream);
		}
		else
		{
			*playback_stream += sizeof(animation_event_v1);
		}

		*ticks -= event->time_delta;
		event = (animation_event_v1 const *)*playback_stream;
	}

	success = !(event->type == _playback_v1_end && *ticks == event->time_delta);

	return success;
}

void byte_swap_recording_stream_v1(void *data, long size, unsigned char unit_control_version)
{
}
