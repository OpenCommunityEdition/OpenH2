/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/unit_vector_quantization.h"
#include "memory/bitstream.h"
#include "memory/static_arrays.h"
#include "networking/transport/transport.h"

#include <ctype.h>
#include <stdarg.h>

/* ---------- constants */

#define THIS_FILE "..\\memory\\bitstream.cpp"

/* ---------- macros */

#define strnlen csstrnlen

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

/* the names of the structure and of its members are guesses after "secure-map-name" and "secure-map-hash" */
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

/* ---------- public code */

long c_bitstream::get_space_used_in_bits() const
{
	match_assert(THIS_FILE, 93, writing());

	return m_current_bit_position;
}

long c_bitstream::get_space_left_in_bits() const
{
	match_assert(THIS_FILE, 101, writing());

	return m_data_size_bytes * CHAR_BITS - m_current_bit_position;
}

bool c_bitstream::overflowed() const
{
	match_assert(THIS_FILE, 109, reading() || writing());

	return m_current_bit_position > (m_data_size_bytes << 3);
}

bool c_bitstream::would_overflow(long desired_value_size_in_bits) const
{
	match_assert(THIS_FILE, 120, reading() || writing());

#ifdef DEBUG
	if (m_consistency_checks_stored_inline)
	{
		desired_value_size_in_bits += m_human_readable_padding_enabled ? k_consistency_check_padded_bits : k_consistency_check_bits;
	}
#endif

	return m_current_bit_position + desired_value_size_in_bits > m_data_size_bytes * CHAR_BITS;
}

bool c_bitstream::error_occurred() const
{
	bool has_error = overflowed();

#ifdef DEBUG
	if (m_consistency_check_error_detected)
	{
		has_error = true;
	}
#endif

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
	match_assert(THIS_FILE, 169, !writing());
	match_assert(THIS_FILE, 170, data_length);

	*data_length = m_data_size_bytes;

	return m_data;
}

void c_bitstream::set_data(byte *data, long data_length)
{
	match_assert(THIS_FILE, 181, data);
	match_assert(THIS_FILE, 182, data_length>0);

	m_data = data;
	m_data_size_bytes = data_length;

	reset(_bitstream_state_none);
}

void c_bitstream::push_position()
{
	match_assert(THIS_FILE, 198, reading() || writing());
	match_assert(THIS_FILE, 201, m_position_stack_depth<k_bitstream_maximum_position_stack_size);

	m_position_stack[m_position_stack_depth].bit_position = m_current_bit_position;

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

	match_assert(THIS_FILE, 229, reading() || writing());
	match_assert(THIS_FILE, 232, m_position_stack_depth>0);

	m_position_stack_depth--;
	stored_bit_position = m_position_stack[m_position_stack_depth].bit_position;

	if (m_structure_descriptions_enabled)
	{
		stored_structure_description_position = m_position_stack[m_position_stack_depth].structure_description_position;
		stored_structure_stack_position = m_position_stack[m_position_stack_depth].structure_stack_depth;
	}

	if (reset_to_pushed_state)
	{
		if (writing())
		{
			if (m_structure_descriptions_enabled)
			{
				match_assert(THIS_FILE, 255, stored_structure_description_position<=m_structure_description_count);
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
			match_assert(THIS_FILE, 292, stored_structure_description_position<=m_structure_description_position);
			m_structure_description_position = stored_structure_description_position;

			match_assert(THIS_FILE, 295, stored_structure_stack_position<=m_structure_stack_depth);
			m_structure_stack_depth = stored_structure_stack_position;
		}
	}
}

#ifdef DEBUG
void c_bitstream::write_identifier(char const *debug_string)
{
	match_assert(THIS_FILE, 310, writing());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, 1, 0, _bitstream_value_identifier);
		pop_structure_internal(debug_string, 0, _bitstream_value_identifier);
	}
}

void c_bitstream::read_identifier(char const *debug_string)
{
	match_assert(THIS_FILE, 327, reading());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, 1, 0, _bitstream_value_identifier);
		pop_structure_internal(debug_string, 0, _bitstream_value_identifier);
	}
}
#endif

void c_bitstream::begin_writing(long data_size_alignment, long bitstream_debug_mode, bool enable_structure_capture)
{
	switch (data_size_alignment)
	{
	case 1:
	case 2:
	case 4:
	case 8:
		match_assert(THIS_FILE, 358, m_data_size_bytes % data_size_alignment == 0);
		break;

	default:
		match_vassert(THIS_FILE, 361, false, "c_bitstream::begin_writing: bad data alignment");
	}

	m_data_size_alignment = data_size_alignment;

#ifdef DEBUG
	if (bitstream_debug_mode >= 0 && bitstream_debug_mode < k_bitstream_debug_count)
	{
		m_debug_mode = bitstream_debug_mode;
	}
	else
	{
		error(_error_silent, "### ERROR unknown bitstream debug mode '%d'", bitstream_debug_mode);
		m_debug_mode = _bitstream_debug_mode_none;
	}
#endif

	m_structure_descriptions_enabled = enable_structure_capture;

	reset(_bitstream_state_write);
}

void c_bitstream::begin_reading()
{
	match_assert(THIS_FILE, 395, !writing());

	reset(_bitstream_state_read);
}

#ifdef DEBUG
bool c_bitstream::begin_consistency_check()
{
	match_assert(THIS_FILE, 409, !writing());

	reset(_bitstream_state_read_consistency_check);

	return true;
}
#endif

void c_bitstream::finish_writing(long *bits_wasted)
{
	match_assert(THIS_FILE, 422, writing());
	match_vassert(THIS_FILE, 427, !overflowed(), csnzprintf(temporary, sizeof(temporary),
		"bitstream overflowed (%d bits > %d max-size), cannot be written successfully",
		m_current_bit_position, m_data_size_bytes * CHAR_BITS));

	m_data_size_bytes = (m_current_bit_position + CHAR_BITS - 1) / CHAR_BITS;

	if (m_data_size_bytes % m_data_size_alignment != 0)
	{
		m_data_size_bytes += m_data_size_alignment - m_data_size_bytes % m_data_size_alignment;
	}

	if (m_structure_descriptions_enabled)
	{
		m_structure_descriptions_available = true;
	}

	m_state = _bitstream_state_write_finished;

	if (bits_wasted)
	{
		*bits_wasted = m_data_size_bytes * CHAR_BITS - m_current_bit_position;
	}
}

void c_bitstream::finish_reading()
{
	match_assert(THIS_FILE, 459, reading());

#ifdef DEBUG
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
#endif

	if (m_structure_descriptions_enabled)
	{
		match_assert(THIS_FILE, 503, m_structure_stack_depth==0);

		if (m_structure_descriptions_available && m_structure_description_position != m_structure_description_count)
		{
			generate_read_error("finish_reading: there is still structure not read from the stream (read %d of %d total)",
				m_structure_description_position, m_structure_description_count);
		}
	}

	m_state = _bitstream_state_read_finished;
}

#ifdef DEBUG
void c_bitstream::finish_consistency_check()
{
	finish_reading();
}
#endif

void c_bitstream::data_is_untrusted(bool untrusted_data)
{
	m_untrusted_data = untrusted_data;
}

void c_bitstream::discard_remaining_data()
{
	match_assert(THIS_FILE, 548, reading());

	if (m_structure_descriptions_enabled && m_structure_descriptions_available)
	{
		m_structure_description_position = m_structure_description_count;
	}

	m_current_bit_position = m_data_size_bytes * CHAR_BITS;
}

void c_bitstream::write_integer64(char const *debug_string, unsigned __int64 value, long size_in_bits)
{
	match_assert(THIS_FILE, 570, writing());
	match_assert(THIS_FILE, 571, size_in_bits>0 && size_in_bits<=64);

	if (size_in_bits < 64 && value >= ((unsigned __int64)1 << size_in_bits))
	{
		c_static_string<256> assert_string;

		assert_string.print("%u exceeds max value of %u", value, FLAG(size_in_bits));
		match_vassert(THIS_FILE, 580, false, assert_string.get_string());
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
	match_assert(THIS_FILE, 617, writing());
	match_assert(THIS_FILE, 618, size_in_bits>0 && size_in_bits<=LONG_BITS);

	if (size_in_bits < LONG_BITS && value >= FLAG(size_in_bits))
	{
		c_static_string<256> assert_string;

		assert_string.print("%u exceeds max value of %u", value, FLAG(size_in_bits));
		match_vassert(THIS_FILE, 627, false, assert_string.get_string());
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

	match_assert(THIS_FILE, 662, writing());
	match_assert(THIS_FILE, 663, size_in_bits>0 && size_in_bits<=LONG_BITS);
	match_assert(THIS_FILE, 664, value>=-range && value<range);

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
	match_assert(THIS_FILE, 689, axis_encoding_size_in_bits>=0&&axis_encoding_size_in_bits<=SIZEOF_BITS(point->n[0]));

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_point3d);
	}

	for (long axis = 0; axis < 3; axis++)
	{
		if (axis_encoding_size_in_bits < LONG_BITS)
		{
			match_assert(THIS_FILE, 702, point->n[axis] < (1 << axis_encoding_size_in_bits));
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
	match_assert(THIS_FILE, 721, writing());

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
	match_assert(THIS_FILE, 747, writing());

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

	match_assert(THIS_FILE, 775, writing());
	match_assert(THIS_FILE, 776, string);
	match_assert(THIS_FILE, 777, max_string_size>0);
	match_assert(THIS_FILE, 778, strnlen(string, max_string_size)<max_string_size);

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

	match_vassert(THIS_FILE, 804, character_index < max_string_size, "bitstream::write_string: string was not NULL-terminated!");
}

void c_bitstream::write_string_wchar(char const *debug_string, wchar_t const *string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 817, writing());
	match_assert(THIS_FILE, 818, string);
	match_assert(THIS_FILE, 819, max_string_size>0);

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

	match_vassert(THIS_FILE, 845, character_index < max_string_size, "bitstream::write_string_wchar: string was not NULL-terminated!");
}

void c_bitstream::write_secure_address(char const *debug_string, s_transport_secure_address const *address)
{
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 864, writing());
	match_assert(THIS_FILE, 865, address);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_secure_address);
	}

	write_bits_internal((byte const *)address, SIZEOF_BITS(*address));

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_secure_address);
	}
#endif
}

void c_bitstream::write_secure_map_id(void const *void_secure_map_id)
{
	match_assert(THIS_FILE, 891, void_secure_map_id != NULL);

	s_bitstream_secure_map_id const *secure_map_id = (s_bitstream_secure_map_id const *)void_secure_map_id;

	write_string_wchar("secure-map-name", secure_map_id->name, NUMBEROF(secure_map_id->name));
	write_raw_data("secure-map-hash", secure_map_id->hash, SIZEOF_BITS(secure_map_id->hash));
}

void c_bitstream::axes_compute_reference_internal(real_vector3d const *up, real_vector3d *forward_reference, real_vector3d *left_reference)
{
	match_assert(THIS_FILE, 904, up);
	match_assert(THIS_FILE, 905, forward_reference);
	match_assert(THIS_FILE, 906, left_reference);
	match_assert_valid_real_normal3d(THIS_FILE, 907, up);

	{
		real up_dot_forward = dot_product3d(up, global_forward3d);
		real up_dot_left = dot_product3d(up, global_left3d);

		if (fabs(up_dot_forward) < fabs(up_dot_left))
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

		match_assert(THIS_FILE, 933, forward_magnitude>_real_epsilon);

		cross_product3d(up, forward_reference, left_reference);

		real left_magnitude = normalize3d(left_reference);

		match_assert(THIS_FILE, 937, left_magnitude>_real_epsilon);
	}

	match_assert_valid_real_vector3d_axes3(THIS_FILE, 940, forward_reference, left_reference, up);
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

	match_assert(THIS_FILE, 978, up);
	match_assert(THIS_FILE, 979, forward);

	axes_compute_reference_internal(up, &forward_reference, &left_reference);

	*forward = forward_reference;
	rotate_vector_about_axis(forward, up, sin(angle), cos(angle));
	normalize3d(forward);

	match_assert(THIS_FILE, 990, valid_real_vector3d_axes2(forward, up));
}

void c_bitstream::write_quantized_real(char const *debug_string, real value, real min_value, real max_value, long size_in_bits, bool exact_midpoint)
{
	match_assert(THIS_FILE, 1006, writing());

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
	match_assert(THIS_FILE, 1040, writing());
	match_assert(THIS_FILE, 1041, size_in_bits>0);
	match_assert(THIS_FILE, 1042, max_value>min_value);
	match_assert(THIS_FILE, 1043, min_value>0.0f);
	match_assert(THIS_FILE, 1044, value<=max_value);
	match_assert(THIS_FILE, 1045, value>=min_value);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_logarithmic_quantized_real);
	}

	long quantized_value;

	{
		real log_value;
		real log_max_value = log(max_value);
		real log_min_value = log(min_value);
		log_value = log(value);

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

	match_assert(THIS_FILE, 1170, magnitude_size_in_bits>0);

	real magnitude;
	real_vector3d direction = *value;
	magnitude = normalize3d(&direction);

	match_assert(THIS_FILE, 1178, magnitude<max_magnitude*(1+_real_epsilon));

	magnitude = MIN(magnitude, max_magnitude);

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

	if (realcmp(up->i, global_up3d->i) && realcmp(up->j, global_up3d->j) && realcmp(up->k, global_up3d->k))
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

	match_assert(THIS_FILE, 1250, reading());
	match_assert(THIS_FILE, 1251, size_in_bits>0 && size_in_bits<=64);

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
		match_vassert(THIS_FILE, 1279, value < ((unsigned __int64)1 << size_in_bits), "value < ((uint64)1 << size_in_bits)");
	}

	return value;
}

unsigned long c_bitstream::read_integer(char const *debug_string, long size_in_bits)
{
	match_assert(THIS_FILE, 1291, reading());
	match_assert(THIS_FILE, 1292, size_in_bits>0 && size_in_bits<=LONG_BITS);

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
		match_assert(THIS_FILE, 1311, value < (1 << size_in_bits));
	}

	return value;
}

long c_bitstream::read_signed_integer(char const *debug_string, long size_in_bits)
{
	long range = FLAG(size_in_bits - 1);

	match_assert(THIS_FILE, 1328, reading());
	match_assert(THIS_FILE, 1329, size_in_bits>0 && size_in_bits<=LONG_BITS);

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

	match_assert(THIS_FILE, 1355, value >= -range && value < range);

	return value;
}

void c_bitstream::read_point3d(char const *debug_string, long_point3d *point, long axis_encoding_size_in_bits)
{
	match_assert(THIS_FILE, 1362, reading());
	match_assert(THIS_FILE, 1363, axis_encoding_size_in_bits>=0&&axis_encoding_size_in_bits<=SIZEOF_BITS(point->n[0]));

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_point3d);
	}

	for (long axis = 0; axis < 3; axis++)
	{
		point->n[axis] = read_value_internal(axis_encoding_size_in_bits);

		if (axis_encoding_size_in_bits < LONG_BITS)
		{
			match_assert(THIS_FILE, 1378, point->n[axis] < (1 << axis_encoding_size_in_bits));
		}
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_point3d);
	}
}

bool c_bitstream::read_bool(char const *debug_string)
{
	match_assert(THIS_FILE, 1398, reading());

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
	match_assert(THIS_FILE, 1424, reading());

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

	match_assert(THIS_FILE, 1452, reading());
	match_assert(THIS_FILE, 1453, string);
	match_assert(THIS_FILE, 1454, max_string_size>0);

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

#ifdef TAG_BUILD
	if (character_index + 1 < max_string_size)
	{
		csmemset(&string[character_index + 1], k_bitstream_string_fill, max_string_size - (character_index + 1));
	}
#endif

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
}

void c_bitstream::read_string_wchar(char const *debug_string, wchar_t *string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 1522, reading());
	match_assert(THIS_FILE, 1523, string);
	match_assert(THIS_FILE, 1524, max_string_size>0);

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

#ifdef TAG_BUILD
	for (character_index++; character_index < max_string_size; character_index++)
	{
		string[character_index] = (wchar_t)((k_bitstream_string_fill << CHAR_BITS) | k_bitstream_string_fill);
	}
#endif
}

void c_bitstream::read_secure_address(char const *debug_string, s_transport_secure_address *address)
{
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 1598, reading());
	match_assert(THIS_FILE, 1599, address);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_secure_address);
	}

	read_bits_internal((byte *)address, SIZEOF_BITS(*address));

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_secure_address);
	}
#endif
}

void c_bitstream::read_secure_map_id(void *out_void_secure_map_id)
{
	match_assert(THIS_FILE, 1626, out_void_secure_map_id!=NULL);

	s_bitstream_secure_map_id *secure_map_id = (s_bitstream_secure_map_id *)out_void_secure_map_id;

	read_string_wchar("secure-map-name", secure_map_id->name, NUMBEROF(secure_map_id->name));
	read_raw_data("secure-map-hash", secure_map_id->hash, SIZEOF_BITS(secure_map_id->hash));
}

real c_bitstream::read_quantized_real(char const *debug_string, real min_value, real max_value, long size_in_bits, bool exact_midpoint)
{
	match_assert(THIS_FILE, 1644, reading());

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

	match_assert(THIS_FILE, 1666, decoded_value>=min_value && decoded_value<=max_value);

	return decoded_value;
}

real c_bitstream::read_logarithmic_quantized_real(char const *debug_string, real min_value, real max_value, long size_in_bits)
{
	real decoded_value;
	long step_count = MASK(size_in_bits);

	match_assert(THIS_FILE, 1682, reading());
	match_assert(THIS_FILE, 1683, size_in_bits>0);
	match_assert(THIS_FILE, 1684, max_value>min_value);
	match_assert(THIS_FILE, 1685, min_value>0);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_logarithmic_quantized_real);
	}

	long quantized_log_value = read_value_internal(size_in_bits);

	match_assert(THIS_FILE, 1698, step_count>0);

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
		real log_min_value = log(min_value);
		real log_max_value = log(max_value);
		real log_value = dequantize_real(quantized_log_value, log_min_value, log_max_value, size_in_bits, false);

		decoded_value = exp(log_value);
	}

	match_assert(THIS_FILE, 1720, decoded_value>=min_value && decoded_value<=max_value);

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

	match_assert(THIS_FILE, 1889, size_in_bits>0);
	match_assert(THIS_FILE, 1890, max_value>min_value);
	match_assert(THIS_FILE, 1891, !exact_midpoint || size_in_bits>1);

	if (exact_midpoint)
	{
		step_count -= step_count % 2;
	}

	match_assert(THIS_FILE, 1899, step_count>0);

	step = (max_value - min_value) / step_count;
	difference = fabs(value2 - value1);

	if (difference < step)
	{
		values_equal = true;
	}
	else if (circular_comparison)
	{
		real circular_difference = fabs(difference - (max_value - min_value));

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
		real log_max_value = log(max_value);
		real log_min_value = log(min_value);
		log_value = log(value1);
		log_value2 = log(value2);

		values_equal = compare_quantized_reals(log_value, log_value2, log_min_value, log_max_value, size_in_bits, false, false);
	}

	return values_equal;
}

bool c_bitstream::compare_vectors(real_vector3d const *vector1, real_vector3d const *vector2, real min_magnitude, real max_magnitude, long magnitude_size_in_bits)
{
	bool values_equal = false;

	match_assert(THIS_FILE, 1968, vector1);
	match_assert(THIS_FILE, 1969, vector2);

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
	match_assert(THIS_FILE, 2078, state>=0 && state<k_bitstream_state_count);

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
#ifdef DEBUG
		if (m_debug_mode != _bitstream_debug_mode_none)
		{
			write_value_internal(k_bitstream_debug_sentinel, k_bitstream_debug_sentinel_bits);
			write_value_internal(m_debug_mode, k_bitstream_debug_mode_bits);
		}
#endif

		m_number_of_bits_rewound = 0;
		m_number_of_position_resets = 0;
	}
	else if (reading())
	{
		unsigned long bitstream_sentinel = read_value_internal(k_bitstream_debug_sentinel_bits);

		if (bitstream_sentinel == k_bitstream_debug_sentinel)
		{
#ifdef DEBUG
			m_debug_mode = read_value_internal(k_bitstream_debug_mode_bits);
#else
			error(_error_silent, "### WARNING c_bitstream::reset - release version cannot read debug bitstreams");
			m_data_error_detected = true;
#endif
		}
		else
		{
			m_current_bit_position = 0;
			m_data_error_detected = false;
#ifdef DEBUG
			m_debug_mode = _bitstream_debug_mode_none;
#endif
		}
	}
#ifdef DEBUG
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
			match_unreachable(THIS_FILE, 2172);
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
#endif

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

void c_bitstream::write_bit_internal(bool value)
{
	match_assert(THIS_FILE, 2212, writing());

	if (get_space_left_in_bits() >= 1)
	{
		match_assert(THIS_FILE, 2216, (m_data[m_current_bit_position / CHAR_BITS] & (1 << (m_current_bit_position % CHAR_BITS))) == 0);

		if (value)
		{
			m_data[m_current_bit_position / CHAR_BITS] |= 1 << (m_current_bit_position % CHAR_BITS);
		}
	}

	m_current_bit_position++;
}

void c_bitstream::write_bits_internal(byte const *data, long size_in_bits)
{
	long space_remaining = m_data_size_bytes * CHAR_BITS - m_current_bit_position;
	long bits_to_write = MIN(space_remaining, size_in_bits);

	match_assert(THIS_FILE, 2236, writing());

	if (bits_to_write > 0)
	{
		if (m_current_bit_position % CHAR_BITS == 0)
		{
			long partial_bits;

			csmemcpy(m_data + (m_current_bit_position >> 3), data, (bits_to_write + 7) >> 3);

			partial_bits = (m_current_bit_position + bits_to_write) & 7;
			if (partial_bits)
			{
				m_data[(m_current_bit_position + bits_to_write) >> 3] &= 0xff >> (CHAR_BITS - partial_bits);
			}
		}
		else
		{
			long offset = m_current_bit_position % LONG_BITS;
			long last_bit = m_current_bit_position + bits_to_write - 1;
			dword *end = (dword *)m_data + (last_bit >> LONG_BITS_BITS) + 1;
			dword const *src = (dword const *)data;
			dword *dst = (dword *)m_data + (m_current_bit_position >> LONG_BITS_BITS);
			long partial_bits;

			match_assert(THIS_FILE, 2262, (*dst&0xffffffff<<offset)==0);

			*dst |= *src << offset;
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

	match_assert(THIS_FILE, 2312, size_in_bits>0 && size_in_bits<=LONG_BITS);
	match_assert(THIS_FILE, 2313, writing());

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

	match_assert(THIS_FILE, 2348, reading());

	if (!overflowed())
	{
		value = (m_data[m_current_bit_position / CHAR_BITS] & (1 << (m_current_bit_position % CHAR_BITS))) != 0;
	}

	m_current_bit_position++;

	return value;
}

void c_bitstream::read_bits_internal(byte *data, long size_in_bits)
{
	long bits_remaining = m_data_size_bytes * CHAR_BITS - m_current_bit_position;
	long bits_to_read = MIN(bits_remaining, size_in_bits);

	match_assert(THIS_FILE, 2366, reading());

	if (bits_to_read > 0)
	{
		if (m_current_bit_position % CHAR_BITS == 0)
		{
			long partial_bits;

			csmemcpy(data, m_data + (m_current_bit_position >> 3), (bits_to_read + 7) >> 3);

			partial_bits = bits_to_read & 7;
			if (partial_bits)
			{
				data[bits_to_read >> 3] &= 0xff >> (CHAR_BITS - partial_bits);
			}
		}
		else
		{
			long offset = m_current_bit_position % LONG_BITS;
			dword const *src = (dword const *)m_data + (m_current_bit_position >> LONG_BITS_BITS);
			dword *dst = (dword *)data;
			long last_bit = bits_to_read - 1;
			dword *end = (dword *)data + (last_bit >> LONG_BITS_BITS) + 1;
			long partial_bits = bits_to_read & (LONG_BITS - 1);
			dword saved_bits = 0;

			/* the last long may reach past the end of the caller's buffer: keep what is there */
			if (partial_bits > 0)
			{
				long partial_bytes = (partial_bits + 7) >> 3;

				if (partial_bytes < sizeof(dword))
				{
					saved_bits = ((dword *)data)[bits_to_read >> LONG_BITS_BITS];
					saved_bits &= 0xffffffff << (partial_bytes * CHAR_BITS);
				}
			}

			while (dst < end)
			{
				*dst = *src >> offset;
				src++;
				*dst |= *src << (LONG_BITS - offset);
				dst++;
			}

			if (partial_bits)
			{
				dword mask = 0xffffffff;

				mask >>= LONG_BITS - partial_bits;
				((dword *)data)[bits_to_read >> LONG_BITS_BITS] &= mask;
				((dword *)data)[bits_to_read >> LONG_BITS_BITS] |= saved_bits;
			}
		}
	}

	m_current_bit_position += size_in_bits;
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

	match_assert(THIS_FILE, 2440, reading());
	match_assert(THIS_FILE, 2441, size_in_bits>0 && size_in_bits<=LONG_BITS);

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
	match_assert(THIS_FILE, 2476, stream->m_state==_bitstream_state_write_finished);
	match_assert(THIS_FILE, 2477, writing());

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
	match_assert(THIS_FILE, 2502, m_structure_descriptions_enabled);

	if (writing())
	{
		match_assert(THIS_FILE, 2506, m_structure_stack_depth<k_bitstream_maximum_structure_stack_size);

		m_structure_stack[m_structure_stack_depth].description_index = m_structure_description_count;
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

		match_assert(THIS_FILE, 2597, m_structure_stack_depth<k_bitstream_maximum_structure_stack_size);

		m_structure_stack[m_structure_stack_depth].description_index = m_structure_description_position;
		m_structure_stack[m_structure_stack_depth].bit_position = m_current_bit_position;
		m_structure_stack_depth++;

		if (m_structure_description_position < m_structure_description_count)
		{
			m_structure_description_position++;
		}
	}
}

void c_bitstream::pop_structure_internal(char const *block_name, long instance, e_bitstream_value_type value_type)
{
	match_assert(THIS_FILE, 2615, m_structure_descriptions_enabled);

	if (writing())
	{
		long structure_description_index;
		long start_bit_position;
		unsigned long size_bits;

		match_assert(THIS_FILE, 2623, m_structure_stack_depth>0);

		m_structure_stack_depth--;
		structure_description_index = m_structure_stack[m_structure_stack_depth].description_index;
		start_bit_position = m_structure_stack[m_structure_stack_depth].bit_position;

		match_assert(THIS_FILE, 2628, structure_description_index<=k_bitstream_maximum_structure_count);

		size_bits = m_current_bit_position >= start_bit_position ? m_current_bit_position - start_bit_position : 0;

		if (structure_description_index < k_bitstream_maximum_structure_count)
		{
			match_assert(THIS_FILE, 2635, m_current_bit_position>=start_bit_position);
			match_assert(THIS_FILE, 2639, m_structure_descriptions[structure_description_index].block_name==block_name || strcmp(m_structure_descriptions[structure_description_index].block_name, block_name)==0);
			match_assert(THIS_FILE, 2642, (e_bitstream_value_type) m_structure_descriptions[structure_description_index].value_type==value_type);
			match_assert(THIS_FILE, 2644, size_bits<(1<<k_bitstream_structure_description_size_bits));

			m_structure_descriptions[structure_description_index].size_in_bits = size_bits;
		}

#ifdef DEBUG
		if (m_consistency_checks_stored_inline)
		{
			write_consistency_check_inline(convert_string_to_tag(block_name), value_type, size_bits);
		}
#endif
	}
	else if (reading() && m_structure_descriptions_available)
	{
		long structure_description_index;
		long start_bit_position;
		char error_buffer[1024];
		bool error_detected = error_occurred();
		unsigned long size_bits;

		match_assert(THIS_FILE, 2668, m_structure_stack_depth>0);

		m_structure_stack_depth--;
		structure_description_index = m_structure_stack[m_structure_stack_depth].description_index;
		start_bit_position = m_structure_stack[m_structure_stack_depth].bit_position;

		match_assert(THIS_FILE, 2673, structure_description_index<=k_bitstream_maximum_structure_count);

		size_bits = m_current_bit_position >= start_bit_position ? m_current_bit_position - start_bit_position : 0;

		if (!error_detected && structure_description_index < k_bitstream_maximum_structure_count)
		{
			match_assert(THIS_FILE, 2681, m_current_bit_position>=start_bit_position);
			match_assert(THIS_FILE, 2685, m_structure_descriptions[structure_description_index].block_name == block_name || strcmp(m_structure_descriptions[structure_description_index].block_name, block_name)==0);
			match_assert(THIS_FILE, 2688, (e_bitstream_value_type) m_structure_descriptions[structure_description_index].value_type==value_type);
			match_assert(THIS_FILE, 2690, size_bits<(1<<k_bitstream_structure_description_size_bits));

			if (m_structure_descriptions[structure_description_index].size_in_bits != size_bits)
			{
				csnzprintf(error_buffer, sizeof(error_buffer),
					"structure mismatch: popping '%s' with %d bits used but expected %d bits used",
					block_name, size_bits, m_structure_descriptions[structure_description_index].size_in_bits);
				error_detected = true;
			}
		}

#ifdef DEBUG
		if (m_consistency_checks_stored_inline && !error_detected)
		{
			char check_read_buffer[256];
			unsigned long check_tag;
			e_bitstream_value_type check_value_type;
			unsigned long check_value_size_in_bits;

			if (read_consistency_check_inline(&check_tag, &check_value_type, &check_value_size_in_bits, check_read_buffer, sizeof(check_read_buffer)))
			{
				unsigned long expected_tag = convert_string_to_tag(block_name);

				if (expected_tag != check_tag)
				{
					char tagbuf1[5];
					char tagbuf2[5];

					csnzprintf(error_buffer, sizeof(error_buffer),
						"inline check: '%s' %s:%d: check tag mismatch '%s'!='%s'",
						block_name, value_type_to_string(value_type), size_bits,
						tag_to_string(expected_tag, tagbuf1), tag_to_string(check_tag, tagbuf2));
					error_detected = true;
				}

				if (value_type != check_value_type)
				{
					char tagbuf[5];

					csnzprintf(error_buffer, sizeof(error_buffer),
						"inline check: '%s' %s:%d: check format mismatch (actually '%s' %s:%d)",
						block_name, value_type_to_string(value_type), size_bits,
						tag_to_string(check_tag, tagbuf), value_type_to_string(check_value_type), check_value_size_in_bits);
					error_detected = true;
				}

				if (size_bits != check_value_size_in_bits)
				{
					char tagbuf[5];

					csnzprintf(error_buffer, sizeof(error_buffer),
						"inline check: '%s' %s:%d: check size mismatch (actually '%s' %s:%d)",
						block_name, value_type_to_string(value_type), size_bits,
						tag_to_string(check_tag, tagbuf), value_type_to_string(check_value_type), check_value_size_in_bits);
					error_detected = true;
				}
			}
			else
			{
				csnzprintf(error_buffer, sizeof(error_buffer),
					"inline check: '%s' %s:%d: bad inline check block (%s)",
					block_name, value_type_to_string(value_type), size_bits, check_read_buffer);
				error_detected = true;
			}
		}
#endif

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

	match_assert(THIS_FILE, 2802, m_structure_descriptions_enabled);
	match_assert(THIS_FILE, 2803, writing());

	number_of_descriptions_to_append = MIN(stream->m_structure_description_count, number_of_descriptions_available);

	match_assert(THIS_FILE, 2807, (m_structure_description_count + number_of_descriptions_to_append) <= k_bitstream_maximum_structure_count);
	match_assert(THIS_FILE, 2810, stream->m_structure_stack_depth==0);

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
	match_assert(THIS_FILE, 2884, m_consistency_checks_stored_inline);
	match_assert(THIS_FILE, 2885, writing());

	for (long tag_character_index = 0; tag_character_index < sizeof(debug_tag); tag_character_index++)
	{
		char tag_character = ((char *)&debug_tag)[tag_character_index];

		match_assert(THIS_FILE, 2895, isalnum( static_cast<unsigned char>(tag_character) ) || tag_character=='.');
	}

	switch (value_type)
	{
	case _bitstream_value_identifier:
		match_assert(THIS_FILE, 2903, value_size_in_bits==LONG_BITS);
		break;

	case _bitstream_value_integer:
	case _bitstream_value_signed_integer:
		match_assert(THIS_FILE, 2908, value_size_in_bits>0 && value_size_in_bits<=LONG_BITS);
		break;

	case _bitstream_value_bool:
		match_assert(THIS_FILE, 2912, value_size_in_bits==1);
		break;

	default:
		match_unreachable(THIS_FILE, 2916);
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

	match_assert(THIS_FILE, 2939, m_consistency_checks_stored_inline);
	match_assert(THIS_FILE, 2940, reading());
	match_assert(THIS_FILE, 2941, debug_tag);
	match_assert(THIS_FILE, 2942, value_type);
	match_assert(THIS_FILE, 2943, value_size_in_bits);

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
	match_assert(THIS_FILE, 3029, reading() || writing());

#ifdef DEBUG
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

		match_assert(THIS_FILE, 3057, m_current_bit_position%CHAR_BITS == 0);
	}
#endif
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
			match_vassert(THIS_FILE, 3110, false, text_buffer);
		}
		else
		{
			error(_error_silent, "### BITSTREAM ERROR: %s", text_buffer);
		}
	}
}
