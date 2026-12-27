#include "memory/bitstream.h"
#include "math/unit_vector_quantization.h"
#include "networking/transport/transport_security.h"
#include "cseries/cseries_errors.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\bitstream.cpp"

#define match_unreachable(file, line) match_vassert(file, line, false, "unreachable")

enum
{
	k_bitstream_debug_sentinel = 'debg',
	k_bitstream_debug_sentinel_bits = LONG_BITS,

	k_consistency_check_sentinel = 'X',
	k_consistency_check_sentinel_bits = CHAR_BITS,
	k_consistency_check_tag_bits = LONG_BITS,
	k_consistency_check_value_type_bits = 4,

	/* sentinel, tag, value type and size; padding would really make it 72 */
	k_consistency_check_bits = 64,
	k_consistency_check_padded_bits = 64,

	/* what is behind the end of a string that was read */
	k_bitstream_string_fill = 0xFD
};

/* ---------- types */

struct s_bitstream_secure_map_id
{
	wchar_t name[32];
	byte hash[32];
};

/* ---------- globals */

bool const *c_bitstream::m_debug_print_errors;

static char const *g_bitstream_value_names[] =
{
	"none",
	"identifier",
	"integer",
	"signed-integer",
	"point3d",
	"boolean",
	"raw-data",
	"string",
	"wchar-string",
	"secure-address",
	"quantized-real",
	"logarithmic-quantized-real",
	"unit-vector",
	"vector",
	"axes"
};

extern "C" __declspec(dllimport) int isalnum(int c);
extern "C" float logf(float x), expf(float x);

#define UNSIGNED_LONG_MAX 0xffffffffUL
#define strnlen csstrnlen
char *tag_to_string(unsigned long tag, char *buffer);

template<long k_maximum_count>
class c_static_string
{
public:
	c_static_string()
	{
		m_string[0] = '\0';
	}

	char const *print(char const *format, ...);

	char const *get_string() const
	{
		return m_string;
	}

private:
	char m_string[k_maximum_count];
};

#define strcmp strcmp_debug

#define SWAP2(q) (((q) >> 8) | (((q) << 8) & 0xFF00))
#define SWAP4(q) (((q) >> 24) | (((q) >> 8) & 0xFF00) | (((q) << 8) & 0xFF0000) | ((q) << 24))
#define SWAP8(q) (((q) >> 56) \
	| (((q) >> 40) & 0xFF00) \
	| (((q) >> 24) & 0xFF0000) \
	| (((q) >> 8) & 0xFF000000) \
	| (((q) << 8) & 0xFF00000000) \
	| (((q) << 24) & 0xFF0000000000) \
	| (((q) << 40) & 0xFF000000000000) \
	| ((q) << 56))

struct s_uuid
{
	unsigned long data1;
	unsigned short data2;
	unsigned short data3;
	unsigned __int64 data4;
};

long c_bitstream::get_space_used_in_bits() const
{
	match_assert(THIS_FILE, 100, was_writing());

	return m_current_bit_position;
}

long c_bitstream::get_space_left_in_bits() const
{
	match_assert(THIS_FILE, 108, writing());

	return m_data_size_bytes * CHAR_BITS - m_current_bit_position;
}

bool c_bitstream::overflowed() const
{
	match_assert(THIS_FILE, 123, was_reading() || was_writing());

	return m_current_bit_position > (m_data_size_bytes << 3);
}

bool c_bitstream::would_overflow(long desired_value_size_in_bits) const
{
	match_assert(THIS_FILE, 134, reading() || writing());

	if (m_consistency_checks_stored_inline)
	{
		desired_value_size_in_bits += m_human_readable_padding_enabled ? k_consistency_check_padded_bits : k_consistency_check_bits;
	}

	return m_current_bit_position + desired_value_size_in_bits > m_data_size_bytes * CHAR_BITS;
}

bool c_bitstream::error_occurred() const
{
	bool has_error = overflowed();

	if (m_consistency_check_error_detected)
	{
		has_error = true;
	}

	if (m_structure_descriptions_enabled && m_structure_error_detected)
	{
		has_error = true;
	}

	if (m_data_error_detected)
	{
		has_error = true;
	}

	return has_error;
}

byte const *c_bitstream::get_data(long *data_length) const
{
	match_assert(THIS_FILE, 183, !writing());
	match_assert(THIS_FILE, 184, data_length);

	*data_length = m_data_size_bytes;

	return m_data;
}

void c_bitstream::set_data(byte *data, long data_length)
{
	match_assert(THIS_FILE, 195, data);
	match_assert(THIS_FILE, 196, data_length>0);

	m_data = data;
	m_data_size_bytes = data_length;

	reset(_bitstream_state_none);
}

void c_bitstream::push_position()
{
	match_assert(THIS_FILE, 212, reading() || writing());
	long depth = m_position_stack_depth;
	if (depth >= k_bitstream_maximum_position_stack_size)
	{
		match_vassert(THIS_FILE, 215, false, "m_position_stack_depth<k_bitstream_maximum_position_stack_size");
		depth = m_position_stack_depth;
	}

	m_position_stack[depth].bit_position = m_current_bit_position;

	if (m_structure_descriptions_enabled)
	{
		m_position_stack[m_position_stack_depth].structure_description_position = m_structure_description_position;
		m_position_stack[m_position_stack_depth].structure_stack_depth = m_structure_stack_depth;
	}

	m_position_stack_depth++;
}

void c_bitstream::pop_position(bool reset_to_pushed_state)
{
	long stored_bit_position;
	long stored_structure_description_position;
	long stored_structure_stack_position;

	match_assert(THIS_FILE, 243, reading() || writing());
	long depth = m_position_stack_depth;
	if (depth <= 0)
	{
		match_vassert(THIS_FILE, 246, false, "m_position_stack_depth>0");
		depth = m_position_stack_depth;
	}

	m_position_stack_depth = --depth;
	stored_bit_position = m_position_stack[depth].bit_position;

	if (m_structure_descriptions_enabled)
	{
		stored_structure_description_position = m_position_stack[depth].structure_description_position;
		stored_structure_stack_position = m_position_stack[depth].structure_stack_depth;
	}

	if (reset_to_pushed_state)
	{
		if (writing())
		{
			if (m_structure_descriptions_enabled)
			{
				match_assert(THIS_FILE, 269, stored_structure_description_position<=m_structure_description_count);
				m_structure_description_count = stored_structure_description_position;
			}

			if (stored_bit_position < m_current_bit_position)
			{
				byte mask;
				long bytes_to_clear;

				m_number_of_position_resets++;
				m_number_of_bits_rewound = m_current_bit_position - stored_bit_position;

				/* writing only sets bits, so everything after the stored position has to be zero again */
				if (stored_bit_position / CHAR_BITS < m_data_size_bytes)
				{
					mask = (1 << (stored_bit_position % CHAR_BITS)) - 1;
					m_data[stored_bit_position / CHAR_BITS] &= mask;
				}

				bytes_to_clear = MAX(0, m_data_size_bytes - (stored_bit_position / CHAR_BITS + 1));
				if (bytes_to_clear > 0)
				{
					csmemset(&m_data[stored_bit_position / CHAR_BITS + 1], 0, bytes_to_clear);
				}
			}
		}

		m_current_bit_position = stored_bit_position;

		if (m_structure_descriptions_enabled)
		{
			match_assert(THIS_FILE, 306, stored_structure_description_position<=m_structure_description_position);
			m_structure_description_position = stored_structure_description_position;

			match_assert(THIS_FILE, 309, stored_structure_stack_position<=m_structure_stack_depth);
			m_structure_stack_depth = stored_structure_stack_position;
		}
	}
}

void c_bitstream::write_identifier(char const *debug_string)
{
	match_assert(THIS_FILE, 324, writing());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, 1, 0, _bitstream_value_identifier);
		pop_structure_internal(debug_string, 0, _bitstream_value_identifier);
	}
}

void c_bitstream::read_identifier(char const *debug_string)
{
	match_assert(THIS_FILE, 341, reading());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, 1, 0, _bitstream_value_identifier);
		pop_structure_internal(debug_string, 0, _bitstream_value_identifier);
	}
}

void c_bitstream::begin_writing(long data_size_alignment, long bitstream_debug_mode, bool enable_structure_capture)
{
	switch (data_size_alignment)
	{
	case 1:
	case 2:
	case 4:
	case 8:
		match_assert(THIS_FILE, 372, m_data_size_bytes % data_size_alignment == 0);
		break;

	default:
		match_vassert(THIS_FILE, 375, false, "c_bitstream::begin_writing: bad data alignment");
	}

	m_data_size_alignment = data_size_alignment;

	if (bitstream_debug_mode >= 0 && bitstream_debug_mode < k_bitstream_debug_count)
	{
		m_debug_mode = bitstream_debug_mode;
	}
	else
	{
		error(_error_silent, "### ERROR unknown bitstream debug mode '%d'", bitstream_debug_mode);
		m_debug_mode = _bitstream_debug_mode_none;
	}

	m_structure_descriptions_enabled = enable_structure_capture;

	reset(_bitstream_state_write);
}

void c_bitstream::begin_reading()
{
	match_assert(THIS_FILE, 409, !writing());

	reset(_bitstream_state_read);
}

bool c_bitstream::begin_consistency_check()
{
	match_assert(THIS_FILE, 423, !writing());

	reset(_bitstream_state_read_consistency_check);

	return true;
}

void c_bitstream::finish_reading()
{
	match_assert(THIS_FILE, 473, reading());

	if (overflowed())
	{
		generate_read_error("finish_reading: bitstream read off the end of the stream (%d bits > %d max-size)",
			m_current_bit_position, m_data_size_bytes * CHAR_BITS);
	}

	if (m_current_bit_position < (m_data_size_bytes << 3))
	{
		long byte_index;

		if (m_current_bit_position % CHAR_BITS != 0)
		{
			byte mask = ~((1 << (m_current_bit_position % CHAR_BITS)) - 1);

			if (m_data[m_current_bit_position / CHAR_BITS] & mask)
			{
				generate_read_error("finish_reading: there is still non-zero data in the buffer (posn %d of %d)",
					m_current_bit_position, m_data_size_bytes * CHAR_BITS);
			}
		}

		for (byte_index = m_current_bit_position / CHAR_BITS + 1; byte_index < m_data_size_bytes; byte_index++)
		{
			if (m_data[byte_index])
			{
				generate_read_error("finish_reading: there is still non-zero data in the buffer (posn %d of %d)",
					m_current_bit_position, m_data_size_bytes * CHAR_BITS);
			}
		}
	}

	if (m_structure_descriptions_enabled)
	{
		match_assert(THIS_FILE, 517, m_structure_stack_depth==0);

		if (m_structure_descriptions_available && m_structure_description_position != m_structure_description_count)
		{
			generate_read_error("finish_reading: there is still structure not read from the stream (read %d of %d total)",
				m_structure_description_position, m_structure_description_count);
		}
	}

	m_state = _bitstream_state_read_finished;
}

void c_bitstream::finish_consistency_check()
{
	finish_reading();
}

void c_bitstream::data_is_untrusted(bool untrusted_data)
{
	m_untrusted_data = untrusted_data;
}

void c_bitstream::discard_remaining_data()
{
	match_assert(THIS_FILE, 562, reading());

	if (m_structure_descriptions_enabled && m_structure_descriptions_available)
	{
		m_structure_description_position = m_structure_description_count;
	}

	m_current_bit_position = m_data_size_bytes * CHAR_BITS;
}

void c_bitstream::write_integer64(char const *debug_string, unsigned __int64 value, long size_in_bits)
{
	match_assert(THIS_FILE, 598, writing());
	match_assert(THIS_FILE, 599, size_in_bits>0 && size_in_bits<=64);

	if (size_in_bits < 64 && value >= ((unsigned __int64)1 << size_in_bits))
	{
		c_static_string<256> assert_string;

		assert_string.print("%I64u %s max value of %I64u (writing %s)", value, value > ((unsigned __int64)1 << size_in_bits) ? "exceeds" : "equal to", ((unsigned __int64)1 << size_in_bits), debug_string);
		match_vassert(THIS_FILE, 608, false, assert_string.get_string());
	}

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_integer);
	}

	if (size_in_bits > LONG_BITS)
	{
		write_value_internal((unsigned long)(value & UNSIGNED_LONG_MAX), LONG_BITS);
		write_value_internal((unsigned long)(value >> LONG_BITS), size_in_bits - LONG_BITS);
	}
	else
	{
		write_value_internal((unsigned long)value, size_in_bits);
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_integer);
	}
}

void c_bitstream::write_integer(char const *debug_string, unsigned long value, long size_in_bits)
{
	match_assert(THIS_FILE, 647, writing());
	match_assert(THIS_FILE, 648, size_in_bits>0 && size_in_bits<=LONG_BITS);

	if (size_in_bits < LONG_BITS && value >= FLAG(size_in_bits))
	{
		c_static_string<256> assert_string;

		assert_string.print("%u %s max value of %u (writing %s)", value, value > FLAG(size_in_bits) ? "exceeds" : "equal to", (unsigned long)(((unsigned __int64)1 << size_in_bits) - 1), debug_string);
		match_vassert(THIS_FILE, 657, false, assert_string.get_string());
	}

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_integer);
	}

	write_value_internal(value, size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_integer);
	}
}

void c_bitstream::write_signed_integer(char const *debug_string, long value, long size_in_bits)
{
	unsigned long raw_value;
	long range = FLAG(size_in_bits - 1);

	match_assert(THIS_FILE, 692, writing());
	match_assert(THIS_FILE, 693, size_in_bits>0 && size_in_bits<=LONG_BITS);
	match_assert(THIS_FILE, 694, value>=-range && value<range);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_signed_integer);
	}

	raw_value = value;

	raw_value &= MASK(size_in_bits);
	write_value_internal(raw_value, size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_signed_integer);
	}
}

void c_bitstream::write_point3d(char const *debug_string, long_point3d const *point, long axis_encoding_size_in_bits)
{
	match_assert(THIS_FILE, 720, axis_encoding_size_in_bits>=0&&axis_encoding_size_in_bits<=SIZEOF_BITS(point->n[0]));

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_point3d);
	}

	for (long axis = 0; axis < 3; axis++)
	{
		if (axis_encoding_size_in_bits < LONG_BITS)
		{
			match_assert(THIS_FILE, 733, point->n[axis] < (1 << axis_encoding_size_in_bits));
		}

		write_value_internal(point->n[axis], axis_encoding_size_in_bits);
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_point3d);
	}
}

void c_bitstream::write_bool(char const *debug_string, bool value)
{
	match_assert(THIS_FILE, 752, writing());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_bool);
	}

	write_bit_internal(value);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_bool);
	}
}

void c_bitstream::write_raw_data(char const *debug_string, void const *raw_data, long size_in_bits)
{
	match_assert(THIS_FILE, 778, writing());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_raw_data);
	}

	write_bits_internal((byte const *)raw_data, size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_raw_data);
	}
}

void c_bitstream::write_string(char const *debug_string, char const *string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 806, writing());
	match_assert(THIS_FILE, 807, string);
	match_assert(THIS_FILE, 808, max_string_size>0);
	match_assert(THIS_FILE, 809, strnlen(string, max_string_size)<max_string_size);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_string);
	}

	for (character_index = 0; character_index < max_string_size; character_index++)
	{
		byte character = string[character_index];

		write_value_internal(character, CHAR_BITS);

		if (character == '\0')
		{
			break;
		}
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_string);
	}

	match_vassert(THIS_FILE, 835, character_index < max_string_size, "bitstream::write_string: string was not NULL-terminated!");
}

void c_bitstream::write_string_wchar(char const *debug_string, wchar_t const *string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 904, writing());
	match_assert(THIS_FILE, 905, string);
	match_assert(THIS_FILE, 906, max_string_size>0);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_string_wchar);
	}

	for (character_index = 0; character_index < max_string_size; character_index++)
	{
		word character = string[character_index];

		write_value_internal(character, SIZEOF_BITS(wchar_t));

		if (character == L'\0')
		{
			break;
		}
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_string_wchar);
	}

	match_vassert(THIS_FILE, 932, character_index < max_string_size, "bitstream::write_string_wchar: string was not NULL-terminated!");
}

void c_bitstream::write_secure_address(char const *debug_string, s_transport_secure_address const *address)
{
	match_assert(THIS_FILE, 957, writing());
	match_assert(THIS_FILE, 958, address);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_secure_address);
	}

	write_bits_internal((byte const *)address, SIZEOF_BITS(*address));

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_secure_address);
	}
}

void c_bitstream::axes_compute_reference_internal(real_vector3d const *up, real_vector3d *forward_reference, real_vector3d *left_reference)
{
	match_assert(THIS_FILE, 994, up);
	match_assert(THIS_FILE, 995, forward_reference);
	match_assert(THIS_FILE, 996, left_reference);
	match_assert_valid_real_normal3d(THIS_FILE, 997, up);

	{
		real up_dot_forward = dot_product3d(up, global_forward3d);
		real up_dot_left = dot_product3d(up, global_left3d);

		if ((real)fabs(up_dot_forward) < (real)fabs(up_dot_left))
		{
			cross_product3d(up, global_forward3d, forward_reference);
		}
		else
		{
			cross_product3d(global_left3d, up, forward_reference);
		}
	}

	{
		real forward_magnitude = normalize3d(forward_reference);

		match_assert(THIS_FILE, 1023, forward_magnitude>_real_epsilon);

		cross_product3d(up, forward_reference, left_reference);

		real left_magnitude = normalize3d(left_reference);

		match_assert(THIS_FILE, 1027, left_magnitude>_real_epsilon);
	}

	match_assert_valid_real_vector3d_axes3(THIS_FILE, 1030, forward_reference, left_reference, up);
}

real c_bitstream::axes_to_angle_internal(real_vector3d const *forward, real_vector3d const *up)
{
	real_vector3d forward_reference;
	real_vector3d left_reference;

	axes_compute_reference_internal(up, &forward_reference, &left_reference);

	real forward_projection = dot_product3d(&forward_reference, forward);
	real left_projection = dot_product3d(&left_reference, forward);

	real forward_angle = arctangent(left_projection, forward_projection);

	return forward_angle;
}

void c_bitstream::angle_to_axes_internal(real_vector3d const *up, real angle, real_vector3d *forward)
{
	real_vector3d forward_reference;
	real_vector3d left_reference;

	match_assert(THIS_FILE, 1068, up);
	match_assert(THIS_FILE, 1069, forward);

	axes_compute_reference_internal(up, &forward_reference, &left_reference);

	*forward = forward_reference;
	real sine, cosine;
	if (angle == k_pi || angle == -k_pi)
	{
		sine = 0.0f;
		cosine = -1.0f;
	}
	else
	{
		sine = sinf(angle);
		cosine = cosf(angle);
	}
	rotate_vector_about_axis(forward, up, sine, cosine);
	normalize3d(forward);

	match_assert(THIS_FILE, 1099, valid_real_vector3d_axes2(forward, up));
}

void c_bitstream::write_quantized_real(char const *debug_string, real value, real min_value, real max_value, long size_in_bits, bool exact_midpoint)
{
	match_assert(THIS_FILE, 1115, writing());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_quantized_real);
	}

	long quantized_value = quantize_real(value, min_value, max_value, size_in_bits, exact_midpoint);

	write_value_internal(quantized_value, size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_quantized_real);
	}
}

void c_bitstream::write_logarithmic_quantized_real(char const *debug_string, real value, real min_value, real max_value, long size_in_bits)
{
	match_assert(THIS_FILE, 1149, writing());
	match_assert(THIS_FILE, 1150, size_in_bits>0);
	match_assert(THIS_FILE, 1151, max_value>min_value);
	match_assert(THIS_FILE, 1152, min_value>0.0f);
	match_assert(THIS_FILE, 1153, value<=max_value);
	match_assert(THIS_FILE, 1154, value>=min_value);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_logarithmic_quantized_real);
	}

	long quantized_value;

	{
		real log_value;
		real log_max_value = logf(max_value);
		real log_min_value = logf(min_value);
		log_value = logf(value);

		quantized_value = quantize_real(log_value, log_min_value, log_max_value, size_in_bits, false);
	}

	write_value_internal(quantized_value, size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_logarithmic_quantized_real);
	}
}

void c_bitstream::write_unit_vector(char const *debug_string, real_vector3d const *value)
{
	long direction_quantization = quantize_unit_vector3d(value);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_unit_vector);
	}

	write_integer("unit-vector", direction_quantization, k_unit_vector_quantization_bit_count);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_unit_vector);
	}
}

void c_bitstream::write_vector(char const *debug_string, real_vector3d const *value, real min_magnitude, real max_magnitude, long magnitude_size_in_bits)
{
	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_vector);
	}

	match_assert(THIS_FILE, 1279, magnitude_size_in_bits>0);

	real magnitude;
	real_vector3d direction = *value;
	magnitude = normalize3d(&direction);

	real_bounds2d generous_magnitude_bounds;
	generous_magnitude_bounds.min = min_magnitude * (1 - _real_epsilon);
	generous_magnitude_bounds.max = max_magnitude * (1 + _real_epsilon);

	match_assert(THIS_FILE, 1295, magnitude<generous_magnitude_bounds.max);

	if (magnitude - max_magnitude >= 0.0f)
	{
		magnitude = max_magnitude;
	}
	if (magnitude >= generous_magnitude_bounds.min && !(magnitude - min_magnitude >= 0.0f))
	{
		magnitude = min_magnitude;
	}

	if (magnitude >= min_magnitude)
	{
		write_bool("vector-is-zero", false);
		write_unit_vector("direction", &direction);
		write_logarithmic_quantized_real("magnitude", magnitude, min_magnitude, max_magnitude, magnitude_size_in_bits);
	}
	else
	{
		write_bool("vector-is-zero", true);
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_vector);
	}
}

void c_bitstream::write_axes(char const *debug_string, real_vector3d const *forward, real_vector3d const *up)
{
	real_vector3d quantized_up;
	real forward_angle;

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_axes);
	}

	if (((real)fabs(up->i - global_up3d->i) < k_real_epsilon) && ((real)fabs(up->j - global_up3d->j) < k_real_epsilon) && ((real)fabs(up->k - global_up3d->k) < k_real_epsilon))
	{
		write_bool("up-is-global-up3d", true);
		quantized_up = *global_up3d;
	}
	else
	{
		long up_quantization = quantize_unit_vector3d(up);

		write_bool("up-is-global-up3d", false);
		write_integer("up-quantization", up_quantization, k_unit_vector_quantization_bit_count);
		dequantize_unit_vector3d(up_quantization, &quantized_up);
	}

	forward_angle = axes_to_angle_internal(forward, &quantized_up);

	write_quantized_real("forward-angle", forward_angle, -k_pi, k_pi, k_bistream_forward_reference_bit_count, true);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_axes);
	}
}

unsigned __int64 c_bitstream::read_integer64(char const *debug_string, long size_in_bits)
{
	unsigned __int64 value;

	match_assert(THIS_FILE, 1416, reading());
	match_assert(THIS_FILE, 1417, size_in_bits>0 && size_in_bits<=64);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_integer);
	}

	if (size_in_bits > LONG_BITS)
	{
		value = read_value_internal(LONG_BITS);
		value += (unsigned __int64)read_value_internal(size_in_bits - LONG_BITS) << LONG_BITS;
	}
	else
	{
		value = read_value_internal(size_in_bits);
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_integer);
	}

	if (size_in_bits < 64)
	{
		match_vassert(THIS_FILE, 1445, value < ((unsigned __int64)1 << size_in_bits), "value < ((uint64)1 << size_in_bits)");
	}

	return value;
}

unsigned long c_bitstream::read_integer(char const *debug_string, long size_in_bits)
{
	match_assert(THIS_FILE, 1457, reading());
	match_assert(THIS_FILE, 1458, size_in_bits>0 && size_in_bits<=LONG_BITS);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_integer);
	}

	unsigned long value = read_value_internal(size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_integer);
	}

	if (size_in_bits < LONG_BITS)
	{
		match_assert(THIS_FILE, 1477, value < (1 << size_in_bits));
	}

	return value;
}

long c_bitstream::read_signed_integer(char const *debug_string, long size_in_bits)
{
	long range = FLAG(size_in_bits - 1);

	match_assert(THIS_FILE, 1494, reading());
	match_assert(THIS_FILE, 1495, size_in_bits>0 && size_in_bits<=LONG_BITS);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_signed_integer);
	}

	unsigned long raw_value = read_value_internal(size_in_bits);
	long value;

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_signed_integer);
	}

	if (size_in_bits < LONG_BITS && (raw_value & FLAG(size_in_bits - 1)))
	{
		unsigned long mask = -FLAG(size_in_bits);

		raw_value |= mask;
	}

	value = raw_value;

	match_assert(THIS_FILE, 1521, value >= -range && value < range);

	return value;
}

void c_bitstream::read_point3d(char const *debug_string, long_point3d *point, long axis_encoding_size_in_bits)
{
	match_assert(THIS_FILE, 1528, reading());
	match_assert(THIS_FILE, 1529, axis_encoding_size_in_bits>=0&&axis_encoding_size_in_bits<=SIZEOF_BITS(point->n[0]));

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_point3d);
	}

	for (long axis = 0; axis < 3; axis++)
	{
		point->n[axis] = read_value_internal(axis_encoding_size_in_bits);

		if (axis_encoding_size_in_bits < LONG_BITS)
		{
			match_assert(THIS_FILE, 1544, point->n[axis] < (1 << axis_encoding_size_in_bits));
		}
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_point3d);
	}
}

bool c_bitstream::read_bool(char const *debug_string)
{
	match_assert(THIS_FILE, 1564, reading());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_bool);
	}

	bool value = read_bit_internal();

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_bool);
	}

	return value;
}

void c_bitstream::read_raw_data(char const *debug_string, void *raw_data, long size_in_bits)
{
	match_assert(THIS_FILE, 1590, reading());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_raw_data);
	}

	read_bits_internal((byte *)raw_data, size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_raw_data);
	}
}

void c_bitstream::read_string(char const *debug_string, char *string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 1618, reading());
	match_assert(THIS_FILE, 1619, string);
	match_assert(THIS_FILE, 1620, max_string_size>0);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_string);
	}

	for (character_index = 0; character_index < max_string_size; character_index++)
	{
		string[character_index] = (char)read_value_internal(CHAR_BITS);

		if (string[character_index] == '\0')
		{
			break;
		}
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_string);
	}

	if (character_index >= max_string_size)
	{
		string[max_string_size - 1] = '\0';

		if (m_untrusted_data)
		{
			/* bad data is expected here */
		}
		else if (error_occurred())
		{
			/* the first error was reported already */
		}
		else
		{
			generate_read_error("reading string '%s': string appears to be corrupt (size > %d)", debug_string, max_string_size);
		}

		m_data_error_detected = true;
	}
	else if (max_string_size - character_index)
	{
		csmemset(&string[character_index], 0, (max_string_size - character_index) * sizeof(*string));
	}
}

void c_bitstream::read_string_wchar(char const *debug_string, wchar_t *string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 1766, reading());
	match_assert(THIS_FILE, 1767, string);
	match_assert(THIS_FILE, 1768, max_string_size>0);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_string_wchar);
	}

	for (character_index = 0; character_index < max_string_size; character_index++)
	{
		string[character_index] = (wchar_t)read_value_internal(SIZEOF_BITS(wchar_t));

		if (string[character_index] == L'\0')
		{
			break;
		}
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_string_wchar);
	}

	if (character_index >= max_string_size)
	{
		string[max_string_size - 1] = L'\0';

		if (m_untrusted_data)
		{
			/* bad data is expected here */
		}
		else if (error_occurred())
		{
			/* the first error was reported already */
		}
		else
		{
			generate_read_error("reading wchar string '%s': string appears to be corrupt (size > %d)", debug_string, max_string_size);
		}

		m_data_error_detected = true;
	}
	else if (max_string_size - character_index)
	{
		csmemset(&string[character_index], 0, (max_string_size - character_index) * sizeof(*string));
	}
}

void c_bitstream::read_secure_address(char const *debug_string, s_transport_secure_address *address)
{
	match_assert(THIS_FILE, 1843, reading());
	match_assert(THIS_FILE, 1844, address);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_secure_address);
	}

	read_bits_internal((byte *)address, SIZEOF_BITS(*address));

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_secure_address);
	}
}

void c_bitstream::read_secure_map_id(void *out_void_secure_map_id)
{
	match_assert(THIS_FILE, 1868, out_void_secure_map_id!=NULL);

	s_bitstream_secure_map_id *secure_map_id = (s_bitstream_secure_map_id *)out_void_secure_map_id;

	read_string_wchar("secure-map-name", secure_map_id->name, NUMBEROF(secure_map_id->name));
	read_raw_data("secure-map-hash", secure_map_id->hash, SIZEOF_BITS(secure_map_id->hash));
}

real c_bitstream::read_quantized_real(char const *debug_string, real min_value, real max_value, long size_in_bits, bool exact_midpoint)
{
	match_assert(THIS_FILE, 1886, reading());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_quantized_real);
	}

	real decoded_value;
	long quantized_value = read_value_internal(size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_quantized_real);
	}

	decoded_value = dequantize_real(quantized_value, min_value, max_value, size_in_bits, exact_midpoint);

	match_assert(THIS_FILE, 1908, decoded_value>=min_value && decoded_value<=max_value);

	return decoded_value;
}

real c_bitstream::read_logarithmic_quantized_real(char const *debug_string, real min_value, real max_value, long size_in_bits)
{
	real decoded_value;
	long step_count = MASK(size_in_bits);

	match_assert(THIS_FILE, 1924, reading());
	match_assert(THIS_FILE, 1925, size_in_bits>0);
	match_assert(THIS_FILE, 1926, max_value>min_value);
	match_assert(THIS_FILE, 1927, min_value>0);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_logarithmic_quantized_real);
	}

	long quantized_log_value = read_value_internal(size_in_bits);

	match_assert(THIS_FILE, 1940, step_count>0);

	if (quantized_log_value == 0)
	{
		decoded_value = min_value;
	}
	else if (quantized_log_value >= step_count)
	{
		decoded_value = max_value;
	}
	else
	{
		real log_min_value = logf(min_value);
		real log_max_value = logf(max_value);
		real log_value = dequantize_real(quantized_log_value, log_min_value, log_max_value, size_in_bits, false);

		decoded_value = expf(log_value);
	}

	match_assert(THIS_FILE, 1962, decoded_value>=min_value && decoded_value<=max_value);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_logarithmic_quantized_real);
	}

	return decoded_value;
}

void c_bitstream::read_unit_vector(char const *debug_string, real_vector3d *value)
{
	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_unit_vector);
	}

	long direction_quantization = read_integer("unit-vector", k_unit_vector_quantization_bit_count);

	dequantize_unit_vector3d(direction_quantization, value);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_unit_vector);
	}
}

void c_bitstream::read_vector(char const *debug_string, real_vector3d *value, real min_magnitude, real max_magnitude, long magnitude_size_in_bits)
{
	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_vector);
	}

	if (!read_bool("vector-is-zero"))
	{
		real magnitude;
		real_vector3d direction;

		read_unit_vector("direction", &direction);

		magnitude = read_logarithmic_quantized_real("magnitude", min_magnitude, max_magnitude, magnitude_size_in_bits);

		scale_vector3d(&direction, magnitude, value);
	}
	else
	{
		*value = *global_zero_vector3d;
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_vector);
	}
}

void c_bitstream::read_axes(char const *debug_string, real_vector3d *forward, real_vector3d *up)
{
	real forward_angle;

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_axes);
	}

	if (read_bool("up-is-global-up3d"))
	{
		*up = *global_up3d;
	}
	else
	{
		long up_quantization = read_integer("up-quantization", k_unit_vector_quantization_bit_count);

		dequantize_unit_vector3d(up_quantization, up);
	}

	forward_angle = read_quantized_real("forward-angle", -k_pi, k_pi, k_bistream_forward_reference_bit_count, true);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_axes);
	}

	angle_to_axes_internal(up, forward_angle, forward);
}

bool c_bitstream::compare_quantized_reals(real value1, real value2, real min_value, real max_value, long size_in_bits, bool exact_midpoint, bool circular_comparison)
{
	long step_count = MASK(size_in_bits);
	real step;
	real difference;
	bool values_equal = false;

	match_assert(THIS_FILE, 2162, size_in_bits>0);
	match_assert(THIS_FILE, 2163, max_value>min_value);
	match_assert(THIS_FILE, 2164, !exact_midpoint || size_in_bits>1);

	if (exact_midpoint)
	{
		step_count -= step_count % 2;
	}

	match_assert(THIS_FILE, 2172, step_count>0);

	step = (max_value - min_value) / step_count;
	difference = (real)fabs(value2 - value1);

	if (difference < step)
	{
		values_equal = true;
	}
	else if (circular_comparison)
	{
		real circular_difference = (real)fabs(difference - (max_value - min_value));

		values_equal = circular_difference < step;
	}

	return values_equal;
}

bool c_bitstream::compare_logarithmic_quantized_reals(real value1, real value2, real min_value, real max_value, long size_in_bits)
{
	bool values_equal = false;

	if (value1 >= 0.0f && value2 >= 0.0f)
	{
		real log_value;
		real log_value2;
		real log_max_value = logf(max_value);
		real log_min_value = logf(min_value);
		log_value = logf(value1);
		log_value2 = logf(value2);

		values_equal = compare_quantized_reals(log_value, log_value2, log_min_value, log_max_value, size_in_bits, false, false);
	}

	return values_equal;
}

bool c_bitstream::compare_vectors(real_vector3d const *vector1, real_vector3d const *vector2, real min_magnitude, real max_magnitude, long magnitude_size_in_bits)
{
	bool values_equal = false;

	match_assert(THIS_FILE, 2241, vector1);
	match_assert(THIS_FILE, 2242, vector2);

	real_vector3d unit_vector1 = *vector1;
	real_vector3d unit_vector2 = *vector2;
	real magnitude1 = normalize3d(&unit_vector1);
	real magnitude2 = normalize3d(&unit_vector2);
	bool vector1_is_zero = magnitude1 < min_magnitude;
	bool vector2_is_zero = magnitude2 < min_magnitude;
	bool vector1_could_be_zero = !vector1_is_zero
		&& compare_logarithmic_quantized_reals(magnitude1, min_magnitude, min_magnitude, max_magnitude, magnitude_size_in_bits);
	bool vector2_could_be_zero = !vector2_is_zero
		&& compare_logarithmic_quantized_reals(magnitude2, min_magnitude, min_magnitude, max_magnitude, magnitude_size_in_bits);

	if (vector1_is_zero && vector2_is_zero)
	{
		values_equal = true;
	}
	else if ((vector1_is_zero && !vector2_could_be_zero) || (vector2_is_zero && !vector1_could_be_zero))
	{
		/* only one of them is zero, and the other is too long to be quantized to zero */
	}
	else
	{
		values_equal = compare_unit_vectors(&unit_vector1, &unit_vector2);
		values_equal = values_equal
			&& compare_logarithmic_quantized_reals(magnitude1, magnitude2, min_magnitude, max_magnitude, magnitude_size_in_bits);
	}

	return values_equal;
}

bool c_bitstream::compare_unit_vectors(real_vector3d const *value1, real_vector3d const *value2)
{
	return compare_quantized_unit_vectors3d(value1, value2);
}

bool c_bitstream::compare_axes(real_vector3d const *forward1, real_vector3d const *up1, real_vector3d const *forward2, real_vector3d const *up2)
{
	bool values_equal = false;

	if (compare_unit_vectors(up1, up2))
	{
		real angle1 = axes_to_angle_internal(forward1, up1);
		real angle2 = axes_to_angle_internal(forward2, up1);

		values_equal = compare_quantized_reals(angle1, angle2, -k_pi, k_pi, k_bistream_forward_reference_bit_count, true, true);
	}

	return values_equal;
}

void c_bitstream::set_debug_parameters(bool const *display_read_errors)
{
	m_debug_print_errors = display_read_errors;
}

void c_bitstream::reset(long state)
{
	match_assert(THIS_FILE, 2351, state>=0 && state<k_bitstream_state_count);

	m_state = state;

	if (writing())
	{
		csmemset(m_data, 0, m_data_size_bytes);
	}

	m_current_bit_position = 0;
	m_position_stack_depth = 0;
	m_data_error_detected = false;

	if (writing())
	{
		if (m_debug_mode != _bitstream_debug_mode_none)
		{
			write_value_internal(k_bitstream_debug_sentinel, k_bitstream_debug_sentinel_bits);
			write_value_internal(m_debug_mode, k_bitstream_debug_mode_bits);
		}

		m_number_of_bits_rewound = 0;
		m_number_of_position_resets = 0;
	}
	else if (reading())
	{
		unsigned long bitstream_sentinel = read_value_internal(k_bitstream_debug_sentinel_bits);

		if (bitstream_sentinel == k_bitstream_debug_sentinel)
		{
			m_debug_mode = read_value_internal(k_bitstream_debug_mode_bits);
		}
		else
		{
			m_current_bit_position = 0;
			m_data_error_detected = false;
			m_debug_mode = _bitstream_debug_mode_none;
		}
	}
	else
	{
		m_debug_mode = _bitstream_debug_mode_none;
	}

	m_consistency_check_error_detected = false;
	m_consistency_checks_stored_inline = false;
	m_human_readable_padding_enabled = false;

	switch (m_debug_mode)
	{
	case _bitstream_debug_mode_none:
		break;

	case _bitstream_debug_mode_padded:
		m_human_readable_padding_enabled = true;
		break;

	case _bitstream_debug_mode_inline_checks:
		m_consistency_checks_stored_inline = true;
		break;

	case _bitstream_debug_mode_inline_checks_padded:
		m_consistency_checks_stored_inline = true;
		m_human_readable_padding_enabled = true;
		break;

	default:
		if (writing())
		{
			match_unreachable(THIS_FILE, 2445);
		}
		else
		{
			if (!m_untrusted_data)
			{
				generate_read_error("inline debug header appears to be corrupt (unknown mode %d)", m_debug_mode);
			}

			m_debug_mode = _bitstream_debug_mode_none;
			m_consistency_check_error_detected = true;
		}
	}

	if (m_structure_descriptions_enabled)
	{
		m_structure_error_detected = false;
		m_structure_description_position = 0;

		if (!reading())
		{
			m_structure_descriptions_available = false;
			m_structure_description_count = 0;
			m_structure_stack_depth = 0;
		}
	}
}

void c_bitstream::write_bits_internal(byte const *data, long size_in_bits)
{
	long bit_position = m_current_bit_position;
	long space_remaining = m_data_size_bytes * CHAR_BITS - bit_position;
	long bits_to_write = MIN(space_remaining, size_in_bits);

	if (!writing())
	{
		match_vassert(THIS_FILE, 2509, false, "writing()");
		bit_position = m_current_bit_position;
	}

	if (bits_to_write > 0)
	{
		if (bit_position % CHAR_BITS == 0)
		{
			long partial_bits;

			csmemcpy(m_data + (bit_position >> 3), data, (bits_to_write + 7) >> 3);

			partial_bits = (m_current_bit_position + bits_to_write) & 7;
			if (partial_bits)
			{
				m_data[(m_current_bit_position + bits_to_write) >> 3] &= 0xff >> (CHAR_BITS - partial_bits);
			}
		}
		else
		{
			long offset = bit_position % LONG_BITS;
			long last_bit = bit_position + bits_to_write - 1;
			dword *end = (dword *)m_data + ((last_bit >> LONG_BITS_BITS) + 1);
			dword const *src = (dword const *)data;
			dword *dst = (dword *)m_data + (bit_position >> LONG_BITS_BITS);
			long partial_bits;

			dword first_word = *dst;
			if (first_word & (0xffffffff << offset))
			{
				match_vassert(THIS_FILE, 2535, false, "(*dst&0xffffffff<<offset)==0");
				first_word = *dst;
			}

			*dst = first_word | (*src << offset);
			dst++;

			while (dst < end)
			{
				*dst = *src >> (LONG_BITS - offset);
				src++;
				*dst |= *src << offset;
				dst++;
			}

			partial_bits = (m_current_bit_position + bits_to_write) & (LONG_BITS - 1);
			if (partial_bits)
			{
				dword mask = 0xffffffff;

				mask >>= LONG_BITS - partial_bits;
				((dword *)m_data)[(m_current_bit_position + bits_to_write) >> LONG_BITS_BITS] &= mask;
			}
		}
	}

	m_current_bit_position += size_in_bits;
	handle_value_alignment();
}

void c_bitstream::write_bool_internal(bool value)
{
	write_bit_internal(value);
	handle_value_alignment();
}

void c_bitstream::write_value_internal(unsigned long value, long size_in_bits)
{
	long space_remaining = m_data_size_bytes * CHAR_BITS - m_current_bit_position;
	long bits_to_write = MIN(space_remaining, size_in_bits);

	match_assert(THIS_FILE, 2585, size_in_bits>0 && size_in_bits<=LONG_BITS);
	match_assert(THIS_FILE, 2586, writing());

	if (bits_to_write > 0)
	{
		long offset = m_current_bit_position & (LONG_BITS - 1);
		long dword_index = m_current_bit_position >> LONG_BITS_BITS;

		value &= 0xffffffff >> (LONG_BITS - bits_to_write);

		if (dword_index == (m_current_bit_position + bits_to_write - 1) >> LONG_BITS_BITS)
		{
			((dword *)m_data)[dword_index] |= value << offset;
		}
		else
		{
			((dword *)m_data)[dword_index] |= value << offset;
			((dword *)m_data)[dword_index + 1] = value >> (LONG_BITS - offset);
		}
	}

	m_current_bit_position += size_in_bits;
	handle_value_alignment();
}

bool c_bitstream::read_bit_internal()
{
	bool value = false;

	match_assert(THIS_FILE, 2621, reading());

	if (!overflowed())
	{
		value = (m_data[m_current_bit_position / CHAR_BITS] & (1 << (m_current_bit_position % CHAR_BITS))) != 0;
	}

	m_current_bit_position++;

	return value;
}

bool c_bitstream::read_bool_internal()
{
	bool value = read_bit_internal();

	handle_value_alignment();

	return value;
}

unsigned long c_bitstream::read_value_internal(long size_in_bits)
{
	unsigned long value = 0;
	long space_remaining;
	long bits_to_read;

	match_assert(THIS_FILE, 2713, reading());
	match_assert(THIS_FILE, 2714, size_in_bits>0 && size_in_bits<=LONG_BITS);

	space_remaining = m_data_size_bytes * CHAR_BITS - m_current_bit_position;
	bits_to_read = MIN(space_remaining, size_in_bits);

	if (bits_to_read > 0)
	{
		long offset = m_current_bit_position & (LONG_BITS - 1);
		long dword_index = m_current_bit_position >> LONG_BITS_BITS;

		if (dword_index == (m_current_bit_position + bits_to_read - 1) >> LONG_BITS_BITS)
		{
			value = ((dword *)m_data)[dword_index] >> offset;
		}
		else
		{
			value = ((dword *)m_data)[dword_index] >> offset;
			value |= ((dword *)m_data)[dword_index + 1] << (LONG_BITS - offset);
		}

		value &= 0xffffffff >> (LONG_BITS - bits_to_read);
	}

	m_current_bit_position += size_in_bits;
	handle_value_alignment();

	return value;
}

void c_bitstream::append(c_bitstream const *stream)
{
	match_assert(THIS_FILE, 2749, stream->m_state==_bitstream_state_write_finished);
	match_assert(THIS_FILE, 2750, writing());

	if (m_structure_descriptions_enabled)
	{
		append_structure_descriptions(stream);
	}

	write_bits_internal(stream->m_data, stream->m_current_bit_position);

	m_number_of_bits_rewound += stream->m_number_of_bits_rewound;
	m_number_of_position_resets += stream->m_number_of_position_resets;
}

void c_bitstream::push_structure_internal(char const *block_name, long instance, unsigned long attributes, e_bitstream_value_type value_type)
{
	match_assert(THIS_FILE, 2775, block_name);
	match_assert(THIS_FILE, 2776, m_structure_descriptions_enabled);

	if (writing())
	{
		long depth = m_structure_stack_depth;
		if (depth >= k_bitstream_maximum_structure_stack_size)
		{
			match_vassert(THIS_FILE, 2780, false, "m_structure_stack_depth<k_bitstream_maximum_structure_stack_size");
			depth = m_structure_stack_depth;
		}

		m_structure_stack[depth].description_index = m_structure_description_count;
		m_structure_stack[m_structure_stack_depth].bit_position = m_current_bit_position;

		if (m_structure_description_count < k_bitstream_maximum_structure_count)
		{
			static bool warned;

			m_structure_descriptions[m_structure_description_count].block_name = block_name;
			m_structure_descriptions[m_structure_description_count].instance = instance;
			m_structure_descriptions[m_structure_description_count].attributes = attributes;
			m_structure_descriptions[m_structure_description_count].value_type = value_type;
			m_structure_descriptions[m_structure_description_count].depth = m_structure_stack_depth;
			m_structure_description_count++;

			if (m_structure_description_count == k_bitstream_maximum_structure_count && !warned)
			{
				error(_error_delayed, "### BITSTREAM WARNING: structure description limit reached (it should be increased)");
				warned = true;
			}
		}

		m_structure_description_position = m_structure_description_count;
		m_structure_stack_depth++;
	}
	else if (reading() && m_structure_descriptions_available)
	{
		char error_buffer[1024];
		bool error_detected = error_occurred();

		if (!error_detected)
		{
			if (m_structure_description_position == m_structure_description_count &&
				m_structure_description_count < k_bitstream_maximum_structure_count)
			{
				csnzprintf(error_buffer, sizeof(error_buffer),
					"structure mismatch: pushing '%s' but no more structure in stream exists", block_name);
				error_detected = true;
			}

			if (m_structure_description_position < m_structure_description_count)
			{
				if (m_structure_descriptions[m_structure_description_position].block_name != block_name &&
					strcmp(m_structure_descriptions[m_structure_description_position].block_name, block_name) != 0)
				{
					csnzprintf(error_buffer, sizeof(error_buffer),
						"structure mismatch: pushing '%s' but expected '%s'",
						block_name, m_structure_descriptions[m_structure_description_position].block_name);
					error_detected = true;
				}

				if (m_structure_descriptions[m_structure_description_position].value_type != value_type)
				{
					csnzprintf(error_buffer, sizeof(error_buffer),
						"reading '%s' %s: value type mismatch (actually '%s' %s)",
						block_name, value_type_to_string(value_type),
						m_structure_descriptions[m_structure_description_position].block_name,
						value_type_to_string((e_bitstream_value_type)m_structure_descriptions[m_structure_description_position].value_type));
					error_detected = true;
				}
			}
		}

		if (error_detected)
		{
			if (error_occurred())
			{
				/* only the first error is reported */
			}
			else
			{
				generate_read_error("read-back error: %s", error_buffer);
			}

			m_structure_error_detected = true;
		}

		long depth = m_structure_stack_depth;
		if (depth >= k_bitstream_maximum_structure_stack_size)
		{
			match_vassert(THIS_FILE, 2871, false, "m_structure_stack_depth<k_bitstream_maximum_structure_stack_size");
			depth = m_structure_stack_depth;
		}

		m_structure_stack[depth].description_index = m_structure_description_position;
		m_structure_stack[m_structure_stack_depth].bit_position = m_current_bit_position;
		m_structure_stack_depth++;

		if (m_structure_description_position < m_structure_description_count)
		{
			m_structure_description_position++;
		}
	}
}

void c_bitstream::dump_structure()
{
	if (m_structure_descriptions_enabled)
	{
		for (long structure_description_index = 0; structure_description_index < m_structure_description_count; structure_description_index++)
		{
			error(_error_category_networking, _error_delayed, "%*s%s %d",
				m_structure_descriptions[structure_description_index].depth * 4, "",
				m_structure_descriptions[structure_description_index].block_name,
				m_structure_descriptions[structure_description_index].size_in_bits);
		}
	}
}

long c_bitstream::get_current_bit_position()
{
	return m_current_bit_position;
}

void c_bitstream::append_structure_descriptions(c_bitstream const *stream)
{
	long number_of_descriptions_available = k_bitstream_maximum_structure_count - m_structure_description_count;
	long number_of_descriptions_to_append;

	match_assert(THIS_FILE, 3077, m_structure_descriptions_enabled);
	match_assert(THIS_FILE, 3078, writing());

	number_of_descriptions_to_append = MIN(stream->m_structure_description_count, number_of_descriptions_available);

	match_assert(THIS_FILE, 3082, (m_structure_description_count + number_of_descriptions_to_append) <= k_bitstream_maximum_structure_count);
	match_assert(THIS_FILE, 3085, stream->m_structure_stack_depth==0);

	csmemcpy(&m_structure_descriptions[m_structure_description_count], stream->m_structure_descriptions,
		number_of_descriptions_to_append * sizeof(s_bitstream_structure_description));

	for (long index = m_structure_description_count;
		index < m_structure_description_count + number_of_descriptions_to_append;
		index++)
	{
		m_structure_descriptions[index].depth += m_structure_stack_depth;
	}

	m_structure_description_count += number_of_descriptions_to_append;
	m_structure_description_position = m_structure_description_count;
}

char const *c_bitstream::value_type_to_string(e_bitstream_value_type value_type)
{
	char const *name = "<unknown>";

	if (value_type >= 0 && value_type < k_bitstream_value_count)
	{
		name = g_bitstream_value_names[value_type];
	}

	return name;
}

unsigned long c_bitstream::convert_string_to_tag(char const *debug_string)
{
	char const *ptr = debug_string;
	long characters_written = 0;
	unsigned long debug_tag;

	while (ptr && *ptr)
	{
		if (isalnum(static_cast<unsigned char>(*ptr)))
		{
			((char *)&debug_tag)[characters_written] = *ptr;
			characters_written++;

			if (characters_written >= sizeof(debug_tag))
			{
				break;
			}
		}

		ptr++;
	}

	while (characters_written < sizeof(debug_tag))
	{
		((char *)&debug_tag)[characters_written] = '.';
		characters_written++;
	}

	return debug_tag;
}

void c_bitstream::write_consistency_check_inline(unsigned long debug_tag, e_bitstream_value_type value_type, unsigned long value_size_in_bits)
{
	match_assert(THIS_FILE, 3159, m_consistency_checks_stored_inline);
	match_assert(THIS_FILE, 3160, writing());

	for (long tag_character_index = 0; tag_character_index < sizeof(debug_tag); tag_character_index++)
	{
		char tag_character = ((char *)&debug_tag)[tag_character_index];

		match_assert(THIS_FILE, 3170, isalnum( static_cast<unsigned char>(tag_character) ) || tag_character=='.');
	}

	switch (value_type)
	{
	case _bitstream_value_identifier:
		match_assert(THIS_FILE, 3178, value_size_in_bits==LONG_BITS);
		break;

	case _bitstream_value_integer:
	case _bitstream_value_signed_integer:
		match_assert(THIS_FILE, 3183, value_size_in_bits>0 && value_size_in_bits<=LONG_BITS);
		break;

	case _bitstream_value_bool:
		match_assert(THIS_FILE, 3187, value_size_in_bits==1);
		break;

	default:
		match_unreachable(THIS_FILE, 3191);
	}

	write_value_internal(k_consistency_check_sentinel, k_consistency_check_sentinel_bits);
	write_value_internal(debug_tag, k_consistency_check_tag_bits);
	write_value_internal(value_type, k_consistency_check_value_type_bits);
	write_value_internal(value_size_in_bits, k_bitstream_structure_description_size_bits);
}

bool c_bitstream::read_consistency_check_inline(unsigned long *debug_tag, e_bitstream_value_type *value_type, unsigned long *value_size_in_bits, char *error_buf, long error_bufsize)
{
	bool success = true;
	char sentinel;

	match_assert(THIS_FILE, 3214, m_consistency_checks_stored_inline);
	match_assert(THIS_FILE, 3215, reading());
	match_assert(THIS_FILE, 3216, debug_tag);
	match_assert(THIS_FILE, 3217, value_type);
	match_assert(THIS_FILE, 3218, value_size_in_bits);

	sentinel = (char)read_value_internal(k_consistency_check_sentinel_bits);
	*debug_tag = read_value_internal(k_consistency_check_tag_bits);
	*value_type = (e_bitstream_value_type)read_value_internal(k_consistency_check_value_type_bits);
	*value_size_in_bits = read_value_internal(k_bitstream_structure_description_size_bits);

	if (success && overflowed())
	{
		csnzprintf(error_buf, error_bufsize, "overflowed the bitstream");
		success = false;
	}

	if (success && sentinel != k_consistency_check_sentinel)
	{
		csnzprintf(error_buf, error_bufsize, "sentinel '%c' is not correct", sentinel);
		success = false;
	}

	if (success)
	{
		for (long tag_character_index = 0; tag_character_index < sizeof(*debug_tag); tag_character_index++)
		{
			char tag_character = ((char *)debug_tag)[tag_character_index];

			if (!isalnum( static_cast<unsigned char>(tag_character) ) && tag_character != '.')
			{
				char tag_string[5];

				csnzprintf(error_buf, error_bufsize, "tag '%s' appears corrupt (non-alphanum '%c' 0x%02X)",
					tag_to_string(*debug_tag, tag_string), tag_character, tag_character);
				success = false;
				break;
			}
		}
	}

	if (success)
	{
		switch (*value_type)
		{
		case _bitstream_value_identifier:
			if (*value_size_in_bits != LONG_BITS)
			{
				csnzprintf(error_buf, error_bufsize, "identifier value bit count %d != %d", *value_size_in_bits, LONG_BITS);
				success = false;
			}
			break;

		case _bitstream_value_integer:
		case _bitstream_value_signed_integer:
			if (*value_size_in_bits < 1 || *value_size_in_bits > LONG_BITS)
			{
				csnzprintf(error_buf, error_bufsize, "integer value bit count %d outside [1, %d]", *value_size_in_bits, LONG_BITS);
				success = false;
			}
			break;

		case _bitstream_value_bool:
			if (*value_size_in_bits != 1)
			{
				csnzprintf(error_buf, error_bufsize, "boolean value bit count %d != 1", *value_size_in_bits);
				success = false;
			}
			break;

		default:
			csnzprintf(error_buf, error_bufsize, "unknown value type %d outside [0, %d)", *value_size_in_bits, k_bitstream_value_count);
			success = false;
		}
	}

	return success;
}

void c_bitstream::handle_value_alignment()
{
	match_assert(THIS_FILE, 3304, reading() || writing());

	if (m_human_readable_padding_enabled)
	{
		if (m_current_bit_position % CHAR_BITS != 0)
		{
			long padding_bits = CHAR_BITS - m_current_bit_position % CHAR_BITS;

			for (long i = 0; i < padding_bits; i++)
			{
				if (writing())
				{
					write_bit_internal(false);
				}
				else
				{
					bool padding_bit = read_bit_internal();

					if (padding_bit)
					{
						/* the writer pads with zeros, but this is not checked */
					}
				}
			}
		}

		match_assert(THIS_FILE, 3332, m_current_bit_position%CHAR_BITS == 0);
	}
}

void c_bitstream::generate_read_error(char const *format, ...)
{
	static bool suppress_errors;
	char text_buffer[4096];
	bool print_errors = false;
	bool fatal_error = false;
	va_list argument_list;

	va_start(argument_list, format);
	cvsnzprintf(text_buffer, sizeof(text_buffer), format, argument_list);
	va_end(argument_list);

	if (reading() && read_only_for_consistency())
	{
		print_errors = true;
		fatal_error = true;
	}
	else if (m_debug_print_errors)
	{
		print_errors = *m_debug_print_errors;
	}

	if (print_errors && !suppress_errors)
	{
		if (fatal_error)
		{
			match_vassert(THIS_FILE, 3385, false, text_buffer);
		}
		else
		{
			error(_error_silent, "### BITSTREAM ERROR: %s", text_buffer);
		}
	}
}

void c_bitstream::write_string_utf8(char const *debug_string, char const *char_string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 862, writing());
	match_assert(THIS_FILE, 863, char_string);
	match_assert(THIS_FILE, 864, max_string_size>0);
	match_assert(THIS_FILE, 865, strnlen(char_string, max_string_size)<max_string_size);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_string);
	}

	for (character_index = 0; character_index < max_string_size; character_index++)
	{
		byte character = char_string[character_index];

		write_value_internal(character, CHAR_BITS);

		if (character == '\0')
		{
			break;
		}
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_string);
	}

	match_vassert(THIS_FILE, 891, character_index < max_string_size, "bitstream::write_string_utf8: string was not NULL-terminated!");
}

void c_bitstream::read_string_utf8(char const *debug_string, char *char_string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 1697, reading());
	match_assert(THIS_FILE, 1698, char_string);
	match_assert(THIS_FILE, 1699, max_string_size>0);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_string);
	}

	for (character_index = 0; character_index < max_string_size; character_index++)
	{
		char_string[character_index] = (char)read_value_internal(CHAR_BITS);

		if (char_string[character_index] == '\0')
		{
			break;
		}
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_string);
	}

	if (character_index >= max_string_size)
	{
		char_string[max_string_size - 1] = '\0';

		if (m_untrusted_data)
		{
			/* bad data is expected here */
		}
		else if (error_occurred())
		{
			/* the first error was reported already */
		}
		else
		{
			generate_read_error("reading utf8 string '%s': string appears to be corrupt (size > %d)", debug_string, max_string_size);
		}

		m_data_error_detected = true;
	}
	else if (max_string_size - character_index)
	{
		csmemset(&char_string[character_index], 0, (max_string_size - character_index) * sizeof(*char_string));
	}
}

void c_bitstream::write_uuid(char const *debug_string, s_uuid const *uuid)
{
	match_assert(THIS_FILE, 1346, writing());
	match_assert(THIS_FILE, 1347, uuid);

	push_structure(debug_string, NONE, 0);

	unsigned long data1 = SWAP4(uuid->data1);
	unsigned short data2 = SWAP2(uuid->data2);
	unsigned short data3 = SWAP2(uuid->data3);
	unsigned __int64 data4 = uuid->data4;

	write_integer("data1", data1, 32);
	write_integer("data2", data2, 16);
	write_integer("data3", data3, 16);
	write_integer64("data4", SWAP8(data4), 64);

	pop_structure(debug_string, NONE);
}
