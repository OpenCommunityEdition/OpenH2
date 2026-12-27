/* ---------- headers */

#include "stdafx.h"
#include "cutscene/recorded_animation_initialize.h"
#include "cutscene/recorded_animation_playback_v1.h"
#include "math/real_math.h"
#include "sapien/recorded_animation_compress.h"

/* The allocations of the library were tracked, too, in xlocale, but not in xdebug, which stdafx.h includes in front of cseries.h. */
#define XLOCALE "e:\\h2v\\main\\external_libraries\\vs2005\\crt\\inc\\xlocale"
#define free(pointer) match_free(XLOCALE, __LINE__, pointer)

#include <fstream>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\recorded_animation_compress.cpp"

/* Vectors that point nearly in the same direction are stored once. */
#define SAME_DIRECTION_COSINE 0.95f

enum
{
	k_controller_full_circle = 2000
};

enum
{
	_facing_and_aiming_bit = 0,
	_facing_and_looking_bit,
	_aiming_and_looking_bit
};

enum
{
	/* this file does not know the index of the secondary weapon, the last event */
	NUMBER_OF_KNOWN_PLAYBACK_V1_EVENTS = _playback_v1_secondary_weapon_index_set
};

/* ---------- macros */

#define WRITE_VECTOR_DIFFERENCE(vector_flags) \
if (delta_yaw < CHAR_MIN || delta_yaw > CHAR_MAX || delta_pitch < CHAR_MIN || delta_pitch > CHAR_MAX) \
{ \
	vector_short_difference_data data; \
	\
	data.delta_yaw = delta_yaw; \
	data.delta_pitch = delta_pitch; \
	write_header(_playback_vector_short_difference_set + (vector_flags)); \
	write_to_stream(data); \
} \
else \
{ \
	vector_char_difference_data data; \
	\
	data.delta_yaw = (char)delta_yaw; \
	data.delta_pitch = (char)delta_pitch; \
	write_header(_playback_vector_char_difference_set + (vector_flags)); \
	write_to_stream(data); \
}

#define UPDATE_VECTOR(name) \
if (m_successful && control.name##_vector != m_control.name##_vector) \
{ \
	direction_playback_controller controller; \
	\
	compress_vector_to_controller(control.name##_vector, controller); \
	\
	if (controller.yaw != m_controller.name##_control.yaw || controller.pitch != m_controller.name##_control.pitch) \
	{ \
		short delta_yaw = controller.yaw - m_controller.name##_control.yaw; \
		short delta_pitch = controller.pitch - m_controller.name##_control.pitch; \
		\
		if (delta_yaw > 0) \
		{ \
			if (abs(delta_yaw) > abs(delta_yaw - k_controller_full_circle)) \
			{ \
				delta_yaw -= k_controller_full_circle; \
			} \
		} \
		else \
		{ \
			if (abs(delta_yaw) > abs(delta_yaw + k_controller_full_circle)) \
			{ \
				delta_yaw += k_controller_full_circle; \
			} \
		} \
		\
		WRITE_VECTOR_DIFFERENCE(FLAG(_control_vector_##name##_bit)) \
		m_controller.name##_control = controller; \
	} \
	\
	uncompress_vector_from_controller(control.name##_vector, m_controller.name##_control); \
	m_control.name##_vector = control.name##_vector; \
}

/* Does not look for the shorter way around the circle. */
#define UPDATE_COMMON_VECTOR(name, vector_flags) \
if (m_successful) \
{ \
	direction_playback_controller controller; \
	\
	compress_vector_to_controller(control.name##_vector, controller); \
	\
	if (controller.yaw != m_controller.name##_control.yaw || controller.pitch != m_controller.name##_control.pitch) \
	{ \
		short delta_yaw = controller.yaw - m_controller.name##_control.yaw; \
		short delta_pitch = controller.pitch - m_controller.name##_control.pitch; \
		\
		WRITE_VECTOR_DIFFERENCE(vector_flags) \
		m_controller.name##_control = controller; \
	} \
	\
	uncompress_vector_from_controller(control.name##_vector, m_controller.name##_control); \
	m_control.name##_vector = control.name##_vector; \
}

#define PRINT_EVENT(line, name, member) \
static void print_##name(animation_event_v1 const *anim_event, std::ofstream &stream) \
{ \
	match_assert(THIS_FILE, line, anim_event); \
	match_assert(THIS_FILE, line, anim_event->type==_playback_v1_##name##_set); \
	name##_set_event_v1 const *event = (name##_set_event_v1 const *)anim_event; \
	\
	stream << event->member; \
}

/* ---------- types */

typedef void (*print_event_proc)(animation_event_v1 const *anim_event, std::ofstream &stream);

struct animation_stream_codec
{
	void (*analyze_stream)(char const *stream);
	void (*dump_stream)(char const *stream, char const *file_name);
};

/* ---------- prototypes */

static void compress_vector_to_controller(real_vector3d const &vector, direction_playback_controller &controller);
static void uncompress_vector_from_controller(real_vector3d &vector, direction_playback_controller const &controller);
static void analyze_stream_v1(char const *stream);
static void print_animation_seat(animation_event_v1 const *anim_event, std::ofstream &stream);
static void print_aiming_speed(animation_event_v1 const *anim_event, std::ofstream &stream);
static void print_control_flags(animation_event_v1 const *anim_event, std::ofstream &stream);
static void print_primary_weapon_index(animation_event_v1 const *anim_event, std::ofstream &stream);
static void print_throttle(animation_event_v1 const *anim_event, std::ofstream &stream);
static void print_facing_vector(animation_event_v1 const *anim_event, std::ofstream &stream);
static void print_aiming_vector(animation_event_v1 const *anim_event, std::ofstream &stream);
static void print_looking_vector(animation_event_v1 const *anim_event, std::ofstream &stream);
void print_multi_vector(animation_event_v1 const *anim_event, std::ofstream &stream);
void print_angle_vector(animation_event_v1 const *anim_event, std::ofstream &stream);
static void dump_stream_v1(char const *stream, char const *file_name);

/* ---------- globals */

static animation_stream_codec stream_codec_v1 =
{
	analyze_stream_v1,
	dump_stream_v1
};

/* by version, like playback_codec of recorded_animations.cpp; it has no entry for the fourth */
static animation_stream_codec *stream_codec[RECORDED_ANIMATION_VERSION] =
{
	&stream_codec_v1,
	&stream_codec_v1,
	&stream_codec_v1
};

short event_size[NUMBER_OF_KNOWN_PLAYBACK_V1_EVENTS] =
{
	sizeof(animation_event_v1),
	sizeof(animation_event_v1),
	sizeof(animation_seat_set_event_v1),
	sizeof(aiming_speed_set_event_v1),
	sizeof(control_flags_set_event_v1),
	sizeof(primary_weapon_index_set_event_v1),
	sizeof(throttle_set_event_v1),
	sizeof(animation_event_v1),
	sizeof(animation_event_v1),
	sizeof(facing_vector_set_event_v1),
	sizeof(aiming_vector_set_event_v1),
	sizeof(looking_vector_set_event_v1),
	sizeof(multi_vector_set_event_v1),
	sizeof(multi_vector_set_event_v1),
	sizeof(multi_vector_set_event_v1),
	sizeof(multi_vector_set_event_v1),
	sizeof(angle_vector_set_event_v1),
	sizeof(angle_vector_set_event_v1),
	sizeof(angle_vector_set_event_v1),
	sizeof(angle_vector_set_event_v1),
	sizeof(angle_vector_set_event_v1),
	sizeof(angle_vector_set_event_v1),
	sizeof(angle_vector_set_event_v1)
};

char const *event_name[NUMBER_OF_KNOWN_PLAYBACK_V1_EVENTS] =
{
	"nothing",
	"end",
	"animation_seat_set",
	"aiming_speed_set",
	"control_flags_set",
	"weapon_index_set",
	"throttle_set",
	"vectors_synchronize",
	"vectors_desynchronize",
	"facing_vector_set",
	"aiming_vector_set",
	"looking_vector_set",
	"facing_aiming_vector_set",
	"facing_looking_vector_set",
	"aiming_looking_vector_set",
	"facing_aiming_looking_vector_set",
	"facing_angles_set",
	"aiming_angles_set",
	"looking_angles_set",
	"facing_aiming_angles_set",
	"facing_looking_angles_set",
	"aiming_looking_angles_set",
	"facing_aiming_looking_angles_set"
};

/* From _playback_v1_vectors_synchronize on, the entries do not agree with the numbers of the events. */
print_event_proc print_funcs[] =
{
	NULL,
	NULL,
	print_animation_seat,
	print_aiming_speed,
	print_control_flags,
	print_primary_weapon_index,
	print_throttle,
	print_facing_vector,
	print_aiming_vector,
	print_looking_vector,
	NULL,
	NULL,
	print_multi_vector,
	print_multi_vector,
	print_multi_vector,
	print_multi_vector,
	print_multi_vector,
	print_multi_vector,
	print_multi_vector,
	print_angle_vector,
	print_angle_vector,
	print_angle_vector,
	print_angle_vector,
	print_angle_vector,
	print_angle_vector,
	print_angle_vector
};

/* ---------- code */

/* What is left of the recorder: nothing calls the functions up to recorded_animation_analyze_stream.
   The program does not show the names of the first five, nor what they once did. */
void recorded_animation_recorder_initialize()
{
}

void recorded_animation_recorder_dispose()
{
}

LRESULT CALLBACK recorded_animation_recorder_window_proc(HWND window, UINT message, WPARAM wParam, LPARAM lParam, BOOL *handled)
{
	switch (message)
	{
	case WM_MOUSEMOVE:
		break;

	case WM_LBUTTONDOWN:
		break;

	case WM_RBUTTONDOWN:
		break;

	default:
		*handled = FALSE;
		break;
	}

	return 0;
}

void recorded_animation_recorder_update()
{
}

bool recorded_animation_recorder_idle()
{
	return true;
}

void recorded_animation_dump_stream(long version, char const *stream, char const *file_name)
{
	if (stream_codec[version - 1])
	{
		stream_codec[version - 1]->dump_stream(stream, file_name);
	}
}

void recorded_animation_analyze_stream(long version, char const *stream)
{
	if (stream_codec[version - 1])
	{
		stream_codec[version - 1]->analyze_stream(stream);
	}
}

namespace hack
{
	bool operator!=(real_vector2d const &a, real_vector2d const &b)
	{
		return !(realcmp(a.i, b.i) && realcmp(a.j, b.j));
	}

	bool operator!=(real_vector3d const &a, real_vector3d const &b)
	{
		return !(realcmp(a.i, b.i) && realcmp(a.j, b.j) && realcmp(a.k, b.k));
	}
}

using namespace hack;

void animation_compressor::start_recording_stream(unit_control_data &control)
{
	m_stream_size = 0;
	m_successful = true;
	m_control = control;
	compress_vector_to_controller(control.facing_vector, m_controller.facing_control);
	compress_vector_to_controller(control.aiming_vector, m_controller.aiming_control);
	compress_vector_to_controller(control.looking_vector, m_controller.looking_control);

	m_successful = m_successful && grow_stream(m_stream_size + sizeof(unit_control_data));

	if (m_successful)
	{
		char *stream = &m_stream[m_stream_size];

		recorded_animation_write_unit_control(&control, &stream, RECORDED_ANIMATION_UNIT_CONTROL_DATA_VERSION);
		m_stream_size += stream - &m_stream[m_stream_size];
	}

	write_to_stream(m_controller);
	time_delta = 0;
}

static void compress_vector_to_controller(real_vector3d const &vector, direction_playback_controller &controller)
{
	real_euler_angles2d t;

	euler_angles2d_from_vector3d(&t, &vector);
	controller.yaw = (short)floor(t.yaw / (2.0f * _pi) * k_controller_full_circle + 0.5f);
	controller.pitch = (short)floor(t.pitch / (2.0f * _pi) * k_controller_full_circle + 0.5f);
}

void animation_compressor::end_recording()
{
	write_header(_playback_end);
}

bool animation_compressor::write_header(byte event_type)
{
	match_line_base(125);
	animation_event_header header;

	header.event_type = event_type;

	if (time_delta == 0)
	{
		header.event_time_type = _time_delta_zero;
		write_to_stream(header);
	}
	else if (time_delta == 1)
	{
		header.event_time_type = _time_delta_one;
		write_to_stream(header);
	}
	else if (time_delta <= UNSIGNED_CHAR_MAX)
	{
		match_assert(THIS_FILE, __LINE__Var + 15, time_delta>1);
		header.event_time_type = _time_delta_byte;
		write_to_stream(header);
		write_to_stream((byte)time_delta);
	}
	else
	{
		match_assert(THIS_FILE, __LINE__Var + 23, time_delta>UNSIGNED_CHAR_MAX);
		header.event_time_type = _time_delta_word;
		write_to_stream(header);
		write_to_stream((word)time_delta);
	}

	time_delta = 0;

	return m_successful;
}

void animation_compressor::update_frame(unit_control_data &control)
{
	match_line_base(161);

	time_delta++;

	if (m_successful && control.animation_seat != m_control.animation_seat)
	{
		animation_seat_event_data event_data;

		write_header(_playback_animation_seat_set);
		event_data.animation_seat = (char)control.animation_seat;
		write_to_stream(event_data);
		m_control.animation_seat = control.animation_seat;
	}

	if (m_successful && control.aiming_speed != m_control.aiming_speed)
	{
		aiming_speed_event_data event_data;

		write_header(_playback_aiming_speed_set);
		event_data.aiming_speed = (char)control.aiming_speed;
		write_to_stream(event_data);
		m_control.aiming_speed = control.aiming_speed;
	}

	if (m_successful && control.control_flags != m_control.control_flags)
	{
		control_flags_event_data event_data;

		write_header(_playback_control_flags_set);
		event_data.control_flags = control.control_flags;
		write_to_stream(event_data);
		m_control.control_flags = control.control_flags;
	}

	if (m_successful && control.weapon_set.weapon_indices[_unit_weapon_set_primary] != m_control.weapon_set.weapon_indices[_unit_weapon_set_primary])
	{
		primary_weapon_index_event_data event_data;

		write_header(_playback_primary_weapon_index_set);
		event_data.weapon_index = control.weapon_set.weapon_indices[_unit_weapon_set_primary];
		write_to_stream(event_data);
		m_control.weapon_set.weapon_indices[_unit_weapon_set_primary] = control.weapon_set.weapon_indices[_unit_weapon_set_primary];
	}

	if (m_successful && control.weapon_set.weapon_indices[_unit_weapon_set_secondary] != m_control.weapon_set.weapon_indices[_unit_weapon_set_secondary])
	{
		secondary_weapon_index_event_data event_data;

		write_header(_playback_secondary_weapon_index_set);
		event_data.weapon_index = control.weapon_set.weapon_indices[_unit_weapon_set_secondary];
		write_to_stream(event_data);
		m_control.weapon_set.weapon_indices[_unit_weapon_set_secondary] = control.weapon_set.weapon_indices[_unit_weapon_set_secondary];
	}

	if (m_successful && control.throttle != m_control.throttle)
	{
		throttle_event_data event_data;

		write_header(_playback_throttle_set);
		event_data.throttle.i = control.throttle.i;
		event_data.throttle.j = control.throttle.j;
		write_to_stream(event_data);
		m_control.throttle = control.throttle;
	}

	if (m_successful)
	{
		real facing_aiming = dot_product3d(&control.facing_vector, &control.aiming_vector);
		real facing_looking = dot_product3d(&control.facing_vector, &control.looking_vector);
		real aiming_looking = dot_product3d(&control.aiming_vector, &control.looking_vector);
		short common_flags = 0;

		SET_FLAG(common_flags, _facing_and_aiming_bit, facing_aiming > SAME_DIRECTION_COSINE);
		SET_FLAG(common_flags, _facing_and_looking_bit, facing_looking > SAME_DIRECTION_COSINE);
		SET_FLAG(common_flags, _aiming_and_looking_bit, aiming_looking > SAME_DIRECTION_COSINE);

		switch (common_flags)
		{
		case 0:
			UPDATE_VECTOR(facing)
			UPDATE_VECTOR(aiming)
			UPDATE_VECTOR(looking)
			break;

		case FLAG(_facing_and_aiming_bit):
		case FLAG(_facing_and_aiming_bit) | FLAG(_facing_and_looking_bit):
			UPDATE_COMMON_VECTOR(facing, FLAG(_control_vector_facing_bit) | FLAG(_control_vector_aiming_bit))
			m_controller.aiming_control = m_controller.facing_control;
			m_control.aiming_vector = control.facing_vector;
			UPDATE_VECTOR(looking)
			break;

		case FLAG(_facing_and_looking_bit):
			UPDATE_COMMON_VECTOR(facing, FLAG(_control_vector_facing_bit) | FLAG(_control_vector_looking_bit))
			m_controller.looking_control = m_controller.facing_control;
			m_control.looking_vector = control.facing_vector;
			UPDATE_VECTOR(aiming)
			break;

		case FLAG(_aiming_and_looking_bit):
		case FLAG(_facing_and_aiming_bit) | FLAG(_aiming_and_looking_bit):
		case FLAG(_facing_and_looking_bit) | FLAG(_aiming_and_looking_bit):
			UPDATE_COMMON_VECTOR(aiming, FLAG(_control_vector_aiming_bit) | FLAG(_control_vector_looking_bit))
			m_controller.looking_control = m_controller.aiming_control;
			m_control.looking_vector = control.aiming_vector;
			UPDATE_VECTOR(facing)
			break;

		case FLAG(_facing_and_aiming_bit) | FLAG(_facing_and_looking_bit) | FLAG(_aiming_and_looking_bit):
			UPDATE_COMMON_VECTOR(facing, FLAG(_control_vector_facing_bit) | FLAG(_control_vector_aiming_bit) | FLAG(_control_vector_looking_bit))
			m_controller.aiming_control = m_controller.facing_control;
			m_controller.looking_control = m_controller.facing_control;
			m_control.aiming_vector = control.facing_vector;
			m_control.looking_vector = control.facing_vector;
			break;

		default:
			match_unreachable(THIS_FILE, __LINE__Var + 177);
		}
	}

	if (time_delta == UNSIGNED_SHORT_MAX)
	{
		write_header(_playback_nothing);
	}
}

static void uncompress_vector_from_controller(real_vector3d &vector, direction_playback_controller const &controller)
{
	real_euler_angles2d t;

	t.yaw = controller.yaw * (2.0f * _pi) / k_controller_full_circle;
	t.pitch = controller.pitch * (2.0f * _pi) / k_controller_full_circle;
	vector3d_from_euler_angles2d(&vector, &t);
}

bool animation_compressor::recording_successful()
{
	return m_successful;
}

long animation_compressor::stream_size()
{
	return m_stream_size;
}

char *animation_compressor::stream()
{
	return &m_stream[0];
}

/* empty in 2007 */
static void analyze_stream_v1(char const *stream)
{
}

namespace dump
{
	inline std::ostream &operator<<(std::ostream &stream, real_vector2d const &vector)
	{
		stream << "x:\t" << vector.i << "\ty:\t" << vector.j;

		return stream;
	}

	std::ostream &operator<<(std::ostream &stream, real_vector3d const &vector)
	{
		stream << "x:\t" << vector.i << "\ty:\t" << vector.j << "\tz:\t" << vector.k;

		return stream;
	}

	std::ostream &operator<<(std::ostream &stream, real_euler_angles2d const &angles)
	{
		stream << "yaw:\t" << (real)(angles.yaw / (2.0f * _pi) * k_controller_full_circle) << "\tpitch:\t" << (real)(angles.pitch / (2.0f * _pi) * k_controller_full_circle);

		return stream;
	}
}

using namespace dump;

PRINT_EVENT(530, animation_seat, animation_seat)
PRINT_EVENT(531, aiming_speed, aiming_speed)
PRINT_EVENT(532, control_flags, control_flags)
PRINT_EVENT(533, primary_weapon_index, weapon_index)
PRINT_EVENT(534, secondary_weapon_index, weapon_index)
PRINT_EVENT(535, throttle, throttle)
PRINT_EVENT(536, facing_vector, facing_vector)
PRINT_EVENT(537, aiming_vector, aiming_vector)
PRINT_EVENT(538, looking_vector, looking_vector)

void print_multi_vector(animation_event_v1 const *anim_event, std::ofstream &stream)
{
	match_line_base(541);

	match_assert(THIS_FILE, __LINE__Var + 1, anim_event);
	multi_vector_set_event_v1 const *event = (multi_vector_set_event_v1 const *)anim_event;

	stream << event->vector;
}

void print_angle_vector(animation_event_v1 const *anim_event, std::ofstream &stream)
{
	match_line_base(549);

	match_assert(THIS_FILE, __LINE__Var + 1, anim_event);
	angle_vector_set_event_v1 const *event = (angle_vector_set_event_v1 const *)anim_event;

	stream << event->angles;
}

static void dump_stream_v1(char const *stream, char const *file_name)
{
	std::ofstream file;
	animation_event_v1 const *anim_event;

	file.open(file_name);
	file.precision(15);
	stream += sizeof(unit_control_data);
	file << "type\ttime_delta\textra info\n";

	do
	{
		anim_event = (animation_event_v1 const *)stream;
		file << event_name[anim_event->type] << "\t" << anim_event->time_delta << "\t";

		if (print_funcs[anim_event->type])
		{
			print_funcs[anim_event->type](anim_event, file);
		}

		file << "\n";
		stream += event_size[anim_event->type];
	}
	while (anim_event->type != _playback_v1_end);

	file.close();
}
