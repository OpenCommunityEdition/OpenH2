/* ---------- headers */

#include "cseries/cseries.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animation_initialize.h"
#include "cutscene/recorded_animation_playback.h"
#include "math/real_math.h"
#include "memory/byte_swapping.h"
#include "units/unit_control.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\cutscene\\recorded_animation_playback.cpp"

enum
{
	k_controller_half_circle = 1000
};

/* ---------- macros */

#define APPLY_EVENT(line, field) \
static void apply_##field(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream) \
{ \
	field##_event_data const *event_data = (field##_event_data const *)*playback_stream; \
	\
	match_assert(THIS_FILE, line, control); \
	match_assert(THIS_FILE, line, playback_stream); \
	match_assert(THIS_FILE, line, header); \
	match_assert(THIS_FILE, line, header->event_type==_playback_##field##_set); \
	\
	control->field = event_data->field; \
	*playback_stream += sizeof(field##_event_data); \
}

/* ---------- types */

typedef void (*apply_event_proc)(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream);

/* ---------- prototypes */

static void apply_animation_seat(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream);
static void apply_aiming_speed(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream);
static void apply_control_flags(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream);
static void apply_primary_weapon_index(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream);
static void apply_secondary_weapon_index(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream);
static void apply_throttle(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream);
static void apply_vector_char_difference(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream);
static void update_controller_char(vector_char_difference_data const *event_data, direction_playback_controller *control);
static void uncompress_vector_from_controller(real_vector3d *vector, direction_playback_controller const *controller);
static void apply_vector_short_difference(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream);
static void update_controller_short(vector_short_difference_data const *event_data, direction_playback_controller *control);

/* ---------- globals */

/* The secondary weapon index is in the last slot, although its event type is one of the vector events. */
static apply_event_proc apply_funcs[NUMBER_OF_PLAYBACK_EVENTS] =
{
	NULL,
	NULL,
	apply_animation_seat,
	apply_aiming_speed,
	apply_control_flags,
	apply_primary_weapon_index,
	apply_throttle,
	apply_vector_char_difference,
	apply_vector_char_difference,
	apply_vector_char_difference,
	apply_vector_char_difference,
	apply_vector_char_difference,
	apply_vector_char_difference,
	apply_vector_char_difference,
	apply_vector_char_difference,
	apply_vector_short_difference,
	apply_vector_short_difference,
	apply_vector_short_difference,
	apply_vector_short_difference,
	apply_vector_short_difference,
	apply_vector_short_difference,
	apply_vector_short_difference,
	apply_vector_short_difference,
	apply_secondary_weapon_index
};

static byte_swap_code animation_seat_event_data_bs_codes[] =
{
	_1byte
};

static byte_swap_definition animation_seat_event_data_bs_definition =
{
	"animation_seat_event_data",
	sizeof(animation_seat_event_data),
	animation_seat_event_data_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code aiming_speed_event_data_bs_codes[] =
{
	_1byte
};

static byte_swap_definition aiming_speed_event_data_bs_definition =
{
	"aiming_speed_event_data",
	sizeof(aiming_speed_event_data),
	aiming_speed_event_data_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code control_flags_event_data_bs_codes[] =
{
	_4byte
};

static byte_swap_definition control_flags_event_data_bs_definition =
{
	"control_flags_event_data",
	sizeof(control_flags_event_data),
	control_flags_event_data_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code primary_weapon_index_event_data_bs_codes[] =
{
	_2byte
};

static byte_swap_definition primary_weapon_index_event_data_bs_definition =
{
	"primary_weapon_index_event_data",
	sizeof(primary_weapon_index_event_data),
	primary_weapon_index_event_data_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code secondary_weapon_index_event_data_bs_codes[] =
{
	_2byte
};

static byte_swap_definition secondary_weapon_index_event_data_bs_definition =
{
	"secondary_weapon_index_event_data",
	sizeof(secondary_weapon_index_event_data),
	secondary_weapon_index_event_data_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code throttle_event_data_bs_codes[] =
{
	_4byte,
	_4byte
};

static byte_swap_definition throttle_event_data_bs_definition =
{
	"throttle_event_data",
	sizeof(throttle_event_data),
	throttle_event_data_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code vector_char_difference_data_bs_codes[] =
{
	_1byte,
	_1byte
};

static byte_swap_definition vector_char_difference_data_bs_definition =
{
	"vector_char_difference_data",
	sizeof(vector_char_difference_data),
	vector_char_difference_data_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code vector_short_difference_data_bs_codes[] =
{
	_2byte,
	_2byte
};

static byte_swap_definition vector_short_difference_data_bs_definition =
{
	"vector_short_difference_data",
	sizeof(vector_short_difference_data),
	vector_short_difference_data_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

/* ---------- code */

APPLY_EVENT(26, animation_seat)
APPLY_EVENT(27, aiming_speed)
APPLY_EVENT(28, control_flags)

static void apply_primary_weapon_index(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream)
{
	primary_weapon_index_event_data const *event_data = (primary_weapon_index_event_data const *)*playback_stream;

	match_assert(THIS_FILE, 32, control);
	match_assert(THIS_FILE, 33, playback_stream);
	match_assert(THIS_FILE, 34, header);
	match_assert(THIS_FILE, 35, header->event_type==_playback_primary_weapon_index_set);

	control->weapon_set.weapon_indices[_unit_weapon_set_primary] = (char)event_data->weapon_index;
	*playback_stream += sizeof(primary_weapon_index_event_data);
}

static void apply_secondary_weapon_index(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream)
{
	secondary_weapon_index_event_data const *event_data = (secondary_weapon_index_event_data const *)*playback_stream;

	match_assert(THIS_FILE, 43, control);
	match_assert(THIS_FILE, 44, playback_stream);
	match_assert(THIS_FILE, 45, header);
	match_assert(THIS_FILE, 46, header->event_type==_playback_secondary_weapon_index_set);

	control->weapon_set.weapon_indices[_unit_weapon_set_secondary] = (char)event_data->weapon_index;
	*playback_stream += sizeof(secondary_weapon_index_event_data);
}

static void apply_throttle(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream)
{
	throttle_event_data const *event_data = (throttle_event_data const *)*playback_stream;

	match_assert(THIS_FILE, 56, control);
	match_assert(THIS_FILE, 57, playback_stream);
	match_assert(THIS_FILE, 58, header);
	match_assert(THIS_FILE, 59, header->event_type==_playback_throttle_set);

	control->throttle.i = event_data->throttle.i;
	control->throttle.j = event_data->throttle.j;
	control->throttle.k = 0.0f;
	*playback_stream += sizeof(throttle_event_data);
}

static void apply_vector_char_difference(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream)
{
	vector_char_difference_data const *event_data = (vector_char_difference_data const *)*playback_stream;
	short vector_flags;

	match_assert(THIS_FILE, 123, control);
	match_assert(THIS_FILE, 124, playback_stream);
	match_assert(THIS_FILE, 125, header);
	match_assert(THIS_FILE, 126, header->event_type>=_playback_vector_char_difference_set&&header->event_type-_playback_vector_char_difference_set<FLAG(NUMBER_OF_CONTROL_VECTORS));

	vector_flags = header->event_type - _playback_vector_char_difference_set;

	if (TEST_BIT(vector_flags, _control_vector_facing_bit))
	{
		update_controller_char(event_data, &animation_state->facing_control);
		uncompress_vector_from_controller(&control->facing_vector, &animation_state->facing_control);
	}

	if (TEST_BIT(vector_flags, _control_vector_aiming_bit))
	{
		if (TEST_BIT(vector_flags, _control_vector_facing_bit))
		{
			animation_state->aiming_control = animation_state->facing_control;
			control->aiming_vector = control->facing_vector;
		}
		else
		{
			update_controller_char(event_data, &animation_state->aiming_control);
			uncompress_vector_from_controller(&control->aiming_vector, &animation_state->aiming_control);
		}
	}

	if (TEST_BIT(vector_flags, _control_vector_looking_bit))
	{
		if (TEST_BIT(vector_flags, _control_vector_facing_bit))
		{
			animation_state->looking_control = animation_state->facing_control;
			control->looking_vector = control->facing_vector;
		}
		else if (TEST_BIT(vector_flags, _control_vector_aiming_bit))
		{
			animation_state->looking_control = animation_state->aiming_control;
			control->looking_vector = control->aiming_vector;
		}
		else
		{
			update_controller_char(event_data, &animation_state->looking_control);
			uncompress_vector_from_controller(&control->looking_vector, &animation_state->looking_control);
		}
	}

	*playback_stream += sizeof(vector_char_difference_data);
}

static void update_controller_char(vector_char_difference_data const *event_data, direction_playback_controller *control)
{
	control->yaw += event_data->delta_yaw;

	if (control->yaw > k_controller_half_circle)
	{
		control->yaw -= k_controller_half_circle;
	}
	else if (control->yaw < -k_controller_half_circle)
	{
		control->yaw += k_controller_half_circle;
	}

	control->pitch += event_data->delta_pitch;
}

static void uncompress_vector_from_controller(real_vector3d *vector, direction_playback_controller const *controller)
{
	real_euler_angles2d t;

	t.yaw = controller->yaw * (2.0f * _pi) / (2 * k_controller_half_circle);
	t.pitch = controller->pitch * (2.0f * _pi) / (2 * k_controller_half_circle);
	vector3d_from_euler_angles2d(vector, &t);
}

static void apply_vector_short_difference(animation_playback_controller *animation_state, unit_control_data *control, animation_event_header const *header, char const **playback_stream)
{
	vector_short_difference_data const *event_data = (vector_short_difference_data const *)*playback_stream;
	short vector_flags;

	match_assert(THIS_FILE, 183, control);
	match_assert(THIS_FILE, 184, playback_stream);
	match_assert(THIS_FILE, 185, header);
	match_assert(THIS_FILE, 186, header->event_type>=_playback_vector_short_difference_set&&header->event_type-_playback_vector_short_difference_set<FLAG(NUMBER_OF_CONTROL_VECTORS));

	vector_flags = header->event_type - _playback_vector_short_difference_set;

	if (TEST_BIT(vector_flags, _control_vector_facing_bit))
	{
		update_controller_short(event_data, &animation_state->facing_control);
		uncompress_vector_from_controller(&control->facing_vector, &animation_state->facing_control);
	}

	if (TEST_BIT(vector_flags, _control_vector_aiming_bit))
	{
		if (TEST_BIT(vector_flags, _control_vector_facing_bit))
		{
			animation_state->aiming_control = animation_state->facing_control;
			control->aiming_vector = control->facing_vector;
		}
		else
		{
			update_controller_short(event_data, &animation_state->aiming_control);
			uncompress_vector_from_controller(&control->aiming_vector, &animation_state->aiming_control);
		}
	}

	if (TEST_BIT(vector_flags, _control_vector_looking_bit))
	{
		if (TEST_BIT(vector_flags, _control_vector_facing_bit))
		{
			animation_state->looking_control = animation_state->facing_control;
			control->looking_vector = control->facing_vector;
		}
		else if (TEST_BIT(vector_flags, _control_vector_aiming_bit))
		{
			animation_state->looking_control = animation_state->aiming_control;
			control->looking_vector = control->aiming_vector;
		}
		else
		{
			update_controller_short(event_data, &animation_state->looking_control);
			uncompress_vector_from_controller(&control->looking_vector, &animation_state->looking_control);
		}
	}

	*playback_stream += sizeof(vector_short_difference_data);
}

static void update_controller_short(vector_short_difference_data const *event_data, direction_playback_controller *control)
{
	control->yaw += event_data->delta_yaw;

	if (control->yaw > k_controller_half_circle)
	{
		control->yaw -= k_controller_half_circle;
	}
	else if (control->yaw < -k_controller_half_circle)
	{
		control->yaw += k_controller_half_circle;
	}

	control->pitch += event_data->delta_pitch;
}

void recorded_animation_initialize_event_stream(animation_playback_controller *animation_state, unit_control_data *control, char const **playback_stream, unsigned char unit_control_version)
{
	recorded_animation_initialize_unit_control(control, playback_stream, unit_control_version);
	*animation_state = *(animation_playback_controller const *)*playback_stream;
	*playback_stream += sizeof(animation_playback_controller);
}

void recorded_animation_initialize_event_stream_with_size(animation_playback_controller *animation_state, unit_control_data *control, char const **playback_stream)
{
	*control = *(unit_control_data const *)*playback_stream;
	*playback_stream += sizeof(unit_control_data);
	*animation_state = *(animation_playback_controller const *)*playback_stream;
	*playback_stream += sizeof(animation_playback_controller);
}

bool recorded_animation_apply_event_stream(animation_playback_controller *animation_state, unit_control_data *control, long *ticks, char const **playback_stream)
{
	animation_event_header const *header;
	word time_delta;
	bool playing = true;

	match_assert(THIS_FILE, 299, control);
	match_assert(THIS_FILE, 300, ticks);
	match_assert(THIS_FILE, 301, playback_stream);
	match_assert(THIS_FILE, 302, *playback_stream);

	time_delta = 0;

	while (true)
	{
		word step = 0;

		header = (animation_event_header const *)*playback_stream;

		switch (header->event_time_type)
		{
			case _time_delta_zero:
				time_delta = 0;
				step = sizeof(animation_event_header);
				break;
			case _time_delta_one:
				time_delta = 1;
				step = sizeof(animation_event_header);
				break;
			case _time_delta_byte:
				time_delta = *(byte const *)(*playback_stream + sizeof(animation_event_header));
				step = sizeof(animation_event_header) + sizeof(byte);
				match_assert(THIS_FILE, 325, time_delta>1&&time_delta<=UNSIGNED_CHAR_MAX);
				break;
			case _time_delta_word:
				time_delta = *(word const *)(*playback_stream + sizeof(animation_event_header));
				step = sizeof(animation_event_header) + sizeof(word);
				match_assert(THIS_FILE, 330, time_delta>UNSIGNED_CHAR_MAX);
				break;
			default:
				match_unreachable(THIS_FILE, 333);
		}

		if (*ticks >= time_delta && header->event_type != _playback_end)
		{
			*playback_stream += step;
			match_assert(THIS_FILE, 339, header->event_type<NUMBEROF(apply_funcs));

			if (apply_funcs[header->event_type])
			{
				apply_funcs[header->event_type](animation_state, control, header, playback_stream);
			}

			*ticks -= time_delta;
		}
		else
		{
			break;
		}
	}

	playing = !(header->event_type == _playback_end && *ticks == time_delta);

	return playing;
}

void byte_swap_recording_stream(void *data, long size, unsigned char unit_control_version)
{
}
