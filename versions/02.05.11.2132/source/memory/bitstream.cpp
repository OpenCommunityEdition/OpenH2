/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/bitstream.h"
#include <ctype.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\memory\\bitstream.cpp"

#define CHAR_BITS_BITS 3

enum
{
	k_consistency_check_sentinel = 'X',
	k_consistency_check_sentinel_bits = CHAR_BITS,
	k_consistency_check_tag_bits = LONG_BITS,
	k_consistency_check_value_type_bits = 3,
	k_consistency_check_value_size_bits = 13,

	/* sentinel, tag, value type and size */
	k_consistency_check_bits = k_consistency_check_sentinel_bits + k_consistency_check_tag_bits + k_consistency_check_value_type_bits + k_consistency_check_value_size_bits,
	k_consistency_check_padded_bits = 64
};

/* ---------- globals */

/* The last three have no name. */
static char const *g_bitstream_value_names[k_bitstream_value_count] =
{
	"identifier",
	"integer",
	"signed-integer",
	"boolean"
};

/* ---------- public code */

long c_bitstream::get_space_used_in_bits() const
{
	match_assert(THIS_FILE, 64, writing());

	return m_current_bit_position;
}

long c_bitstream::get_space_left_in_bits() const
{
	match_assert(THIS_FILE, 72, writing());

	return m_data_size_bytes * CHAR_BITS - m_current_bit_position;
}

bool c_bitstream::overflowed() const
{
	match_assert(THIS_FILE, 80, reading() || writing());

	return m_current_bit_position > m_data_size_bytes * CHAR_BITS;
}

bool c_bitstream::would_overflow(long desired_value_size_in_bits) const
{
	match_assert(THIS_FILE, 91, reading() || writing());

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

	if (m_data_error_detected)
	{
		has_error = true;
	}

	return has_error;
}

byte const *c_bitstream::get_data(long *data_length) const
{
	match_assert(THIS_FILE, 130, !writing());
	match_assert(THIS_FILE, 131, data_length);

	*data_length = m_data_size_bytes;

	return m_data;
}

void c_bitstream::set_data(byte *data, long data_length)
{
	match_assert(THIS_FILE, 142, data);
	match_assert(THIS_FILE, 143, data_length>0);

	m_data = data;
	m_data_size_bytes = data_length;

	reset(_bitstream_state_none);
}

void c_bitstream::push_position()
{
	match_assert(THIS_FILE, 159, reading() || writing());
	match_assert(THIS_FILE, 162, m_position_stack_depth<k_bitstream_maximum_position_stack_size);

	m_position_stack[m_position_stack_depth].bit_position = m_current_bit_position;
#ifdef DEBUG
	m_position_stack[m_position_stack_depth].value_description_position = m_value_description_position;
#endif
	m_position_stack_depth++;
}

void c_bitstream::pop_position(bool reset_to_pushed_state)
{
	long stored_bit_position;
#ifdef DEBUG
	long stored_value_description_position;
#endif

	match_assert(THIS_FILE, 182, reading() || writing());
	match_assert(THIS_FILE, 185, m_position_stack_depth>0);

	m_position_stack_depth--;
	stored_bit_position = m_position_stack[m_position_stack_depth].bit_position;
#ifdef DEBUG
	stored_value_description_position = m_position_stack[m_position_stack_depth].value_description_position;
#endif

	if (reset_to_pushed_state)
	{
		if (writing())
		{
#ifdef DEBUG
			if (stored_value_description_position < m_value_description_position)
			{
				m_value_description_count = stored_value_description_position;
			}
#endif

			if (stored_bit_position < m_current_bit_position)
			{
				byte mask;
				long bytes_to_clear;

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
#ifdef DEBUG
		m_value_description_position = stored_value_description_position;
#endif
	}
}

#ifdef DEBUG
void c_bitstream::write_identifier(char const *debug_string)
{
	match_assert(THIS_FILE, 244, writing());

	store_consistency_check(debug_string, _bitstream_value_identifier, LONG_BITS);
}

void c_bitstream::read_identifier(char const *debug_string)
{
	match_assert(THIS_FILE, 254, reading());

	perform_consistency_check(debug_string, _bitstream_value_identifier, LONG_BITS);
}
#endif

void c_bitstream::begin_writing(long data_size_alignment, long bitstream_debug_mode)
{
	switch (data_size_alignment)
	{
	case 1:
	case 2:
	case 4:
	case 8:
		match_assert(THIS_FILE, 273, m_data_size_bytes % data_size_alignment == 0);
		break;

	default:
		match_vassert(THIS_FILE, 276, false, "c_bitstream::begin_writing: bad data alignment");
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

	reset(_bitstream_state_write);
}

void c_bitstream::begin_reading()
{
	match_assert(THIS_FILE, 306, !writing());

	reset(_bitstream_state_read);
}

#ifdef DEBUG
bool c_bitstream::begin_consistency_check()
{
	match_assert(THIS_FILE, 320, !writing());

	reset(_bitstream_state_read_consistency_check);

	return true;
}
#endif

void c_bitstream::finish_writing(long *bits_wasted)
{
	match_assert(THIS_FILE, 333, writing());
	match_vassert(THIS_FILE, 338, !overflowed(), csprintf(temporary,
		"bitstream overflowed (%d bits > %d max-size), cannot be written successfully",
		m_current_bit_position, m_data_size_bytes << CHAR_BITS_BITS));

	m_data_size_bytes = (m_current_bit_position + CHAR_BITS - 1) / CHAR_BITS;

	if (m_data_size_bytes % m_data_size_alignment != 0)
	{
		m_data_size_bytes += m_data_size_alignment - m_data_size_bytes % m_data_size_alignment;
	}

#ifdef DEBUG
	m_value_descriptions_available = true;
#endif
	m_state = _bitstream_state_write_finished;

	if (bits_wasted)
	{
		*bits_wasted = m_data_size_bytes * CHAR_BITS - m_current_bit_position;
	}
}

void c_bitstream::finish_reading()
{
	match_assert(THIS_FILE, 369, reading());
	match_vassert(THIS_FILE, 373, !overflowed(), csprintf(temporary,
		"bitstream overflowed (%d bits > %d max-size), reading has failed",
		m_current_bit_position, m_data_size_bytes << CHAR_BITS_BITS));

#ifdef DEBUG
	if (m_value_descriptions_available)
	{
		match_vassert(THIS_FILE, 380, m_value_description_position==m_value_description_count, csprintf(temporary,
			"bitstream finish_reading: there are still values not read from the stream (read %d of %d total)",
			m_value_description_position, m_value_description_count));
	}
#endif

	if (m_current_bit_position < m_data_size_bytes * CHAR_BITS)
	{
		long byte_index;

		if (m_current_bit_position % CHAR_BITS != 0)
		{
			byte mask = ~((1 << (m_current_bit_position % CHAR_BITS)) - 1);

			match_vassert(THIS_FILE, 396, (m_data[m_current_bit_position / CHAR_BITS] & mask) == 0, csprintf(temporary,
				"bitstream finish_reading: there is still non-zero data in the buffer (posn %d of %d)",
				m_current_bit_position, m_data_size_bytes << CHAR_BITS_BITS));
		}

		for (byte_index = m_current_bit_position / CHAR_BITS + 1; byte_index < m_data_size_bytes; byte_index++)
		{
			match_vassert(THIS_FILE, 404, m_data[byte_index] == 0, csprintf(temporary,
				"bitstream finish_reading: there is still non-zero data in the buffer (posn %d of %d)",
				m_current_bit_position, m_data_size_bytes << CHAR_BITS_BITS));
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
#ifdef DEBUG
	m_untrusted_data = untrusted_data;
#endif
}

void c_bitstream::write_integer(char const *debug_string, unsigned long value, long size_in_bits)
{
	match_assert(THIS_FILE, 439, writing());
	match_assert(THIS_FILE, 440, size_in_bits>0 && size_in_bits<=LONG_BITS);

	if (size_in_bits < LONG_BITS)
	{
		match_assert(THIS_FILE, 443, value < (1 << size_in_bits));
	}

#ifdef DEBUG
	store_consistency_check(debug_string, _bitstream_value_integer, size_in_bits);
#endif
	write_value_internal(value, size_in_bits);
}

void c_bitstream::write_signed_integer(char const *debug_string, long value, long size_in_bits)
{
	long range = FLAG(size_in_bits - 1);
	unsigned long raw_value;

	match_assert(THIS_FILE, 462, writing());
	match_assert(THIS_FILE, 463, size_in_bits>0 && size_in_bits<=LONG_BITS);
	match_assert(THIS_FILE, 464, value>=-range && value<range);

#ifdef DEBUG
	store_consistency_check(debug_string, _bitstream_value_signed_integer, size_in_bits);
#endif

	raw_value = value;
	raw_value &= MASK(size_in_bits);
	write_value_internal(raw_value, size_in_bits);
}

void c_bitstream::write_bool(char const *debug_string, bool value)
{
	match_assert(THIS_FILE, 481, writing());

#ifdef DEBUG
	store_consistency_check(debug_string, _bitstream_value_bool, 1);
#endif
	write_bit_internal(value);
}

void c_bitstream::write_raw_data(char const *debug_string, byte const *raw_data, long size_in_bytes)
{
	match_assert(THIS_FILE, 494, writing());

#ifdef DEBUG
	store_consistency_check(debug_string, _bitstream_value_raw_data, size_in_bytes * CHAR_BITS);
#endif
	write_bytes_internal(raw_data, size_in_bytes);
}

void c_bitstream::write_string(char const *debug_string, char const *string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 509, writing());
	match_assert(THIS_FILE, 510, string);
	match_assert(THIS_FILE, 511, max_string_size>0);
	match_vassert(THIS_FILE, 512, csstrnlen(string, max_string_size) < max_string_size, "strnlen(string, max_string_size)<max_string_size");

#ifdef DEBUG
	store_consistency_check(debug_string, _bitstream_value_string, max_string_size * CHAR_BITS);
#endif

	for (character_index = 0; character_index < max_string_size; character_index++)
	{
		write_value_internal(string[character_index], CHAR_BITS);

		if (string[character_index] == '\0')
		{
			break;
		}
	}

	match_vassert(THIS_FILE, 524, character_index < max_string_size, "bitstream::write_string: string was not NULL-terminated!");
}

void c_bitstream::write_string_wchar(char const *debug_string, wchar_t const *string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 537, writing());
	match_assert(THIS_FILE, 538, string);
	match_assert(THIS_FILE, 539, max_string_size>0);

#ifdef DEBUG
	store_consistency_check(debug_string, _bitstream_value_string_wchar, max_string_size * SHORT_BITS);
#endif

	for (character_index = 0; character_index < max_string_size; character_index++)
	{
		write_value_internal(string[character_index], SHORT_BITS);

		if (string[character_index] == L'\0')
		{
			break;
		}
	}

	match_vassert(THIS_FILE, 551, character_index < max_string_size, "bitstream::write_string_wchar: string was not NULL-terminated!");
}

unsigned long c_bitstream::read_integer(char const *debug_string, long size_in_bits)
{
	unsigned long value;

	match_assert(THIS_FILE, 563, reading());
	match_assert(THIS_FILE, 564, size_in_bits>0 && size_in_bits<=LONG_BITS);

#ifdef DEBUG
	perform_consistency_check(debug_string, _bitstream_value_integer, size_in_bits);
#endif
	value = read_value_internal(size_in_bits);

	if (size_in_bits < LONG_BITS)
	{
		match_assert(THIS_FILE, 570, value < (1 << size_in_bits));
	}

	return value;
}

long c_bitstream::read_signed_integer(char const *debug_string, long size_in_bits)
{
	long range = FLAG(size_in_bits - 1);
	unsigned long raw_value;
	long value;

	match_assert(THIS_FILE, 585, reading());
	match_assert(THIS_FILE, 586, size_in_bits>0 && size_in_bits<=LONG_BITS);

#ifdef DEBUG
	perform_consistency_check(debug_string, _bitstream_value_signed_integer, size_in_bits);
#endif
	raw_value = read_value_internal(size_in_bits);

	if (size_in_bits < LONG_BITS && (raw_value & FLAG(size_in_bits - 1)))
	{
		unsigned long mask = -FLAG(size_in_bits);

		raw_value |= mask;
	}

	value = raw_value;

	match_assert(THIS_FILE, 600, value >= -range && value < range);

	return value;
}

bool c_bitstream::read_bool(char const *debug_string)
{
	match_assert(THIS_FILE, 609, reading());

#ifdef DEBUG
	perform_consistency_check(debug_string, _bitstream_value_bool, 1);
#endif

	return read_bit_internal();
}

void c_bitstream::read_raw_data(char const *debug_string, byte *raw_data, long size_in_bytes)
{
	match_assert(THIS_FILE, 621, reading());

#ifdef DEBUG
	perform_consistency_check(debug_string, _bitstream_value_raw_data, size_in_bytes * CHAR_BITS);
#endif
	read_bytes_internal(raw_data, size_in_bytes);
}

void c_bitstream::read_string(char const *debug_string, char *string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 636, reading());
	match_assert(THIS_FILE, 637, string);
	match_assert(THIS_FILE, 638, max_string_size>0);

#ifdef DEBUG
	perform_consistency_check(debug_string, _bitstream_value_string, max_string_size * CHAR_BITS);
#endif

	for (character_index = 0; character_index < max_string_size; character_index++)
	{
		string[character_index] = (char)read_value_internal(CHAR_BITS);

		if (string[character_index] == '\0')
		{
			break;
		}
	}

	if (character_index >= max_string_size)
	{
		string[max_string_size - 1] = '\0';

#ifdef DEBUG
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
			error(_error_silent, "bitstream reading string '%s': string appears to be corrupt (size > %d)", debug_string, max_string_size);
		}
#endif

		m_data_error_detected = true;
	}
}

void c_bitstream::read_string_wchar(char const *debug_string, wchar_t *string, long max_string_size)
{
	long character_index;

	match_assert(THIS_FILE, 686, reading());
	match_assert(THIS_FILE, 687, string);
	match_assert(THIS_FILE, 688, max_string_size>0);

#ifdef DEBUG
	perform_consistency_check(debug_string, _bitstream_value_string_wchar, max_string_size * SHORT_BITS);
#endif

	for (character_index = 0; character_index < max_string_size; character_index++)
	{
		string[character_index] = (wchar_t)read_value_internal(SHORT_BITS);

		if (string[character_index] == L'\0')
		{
			break;
		}
	}

	if (character_index >= max_string_size)
	{
		string[max_string_size - 1] = L'\0';

#ifdef DEBUG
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
			error(_error_silent, "bitstream reading wchar string '%s': string appears to be corrupt (size > %d)", debug_string, max_string_size);
		}
#endif

		m_data_error_detected = true;
	}
}

/* ---------- private code */

void c_bitstream::reset(long state)
{
	match_assert(THIS_FILE, 734, state>=0 && state<k_bitstream_state_count);

	m_state = state;

	if (writing())
	{
		csmemset(m_data, 0, m_data_size_bytes);
	}

	m_current_bit_position = 0;
	m_position_stack_depth = 0;
	m_data_error_detected = false;

#ifdef DEBUG
	if (writing())
	{
		write_value_internal(m_debug_mode, k_bitstream_debug_mode_bits);
	}
	else if (reading())
	{
		m_debug_mode = read_value_internal(k_bitstream_debug_mode_bits);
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
			match_unreachable(THIS_FILE, 798);
		}
		else
		{
			if (!m_untrusted_data)
			{
				error(_error_silent, "bitstream read: inline debug header appears to be corrupt (unknown mode %d)", m_debug_mode);
			}

			m_debug_mode = _bitstream_debug_mode_none;
			m_consistency_check_error_detected = true;
		}
	}

	m_value_description_position = 0;

	if (!reading())
	{
		m_value_descriptions_available = false;
		m_value_description_count = 0;
	}
#endif
}

void c_bitstream::write_bit_internal(bool value)
{
	match_assert(THIS_FILE, 832, writing());

	if (get_space_left_in_bits() >= 1)
	{
		match_assert(THIS_FILE, 836, (m_data[m_current_bit_position / CHAR_BITS] & (1 << (m_current_bit_position % CHAR_BITS))) == 0);

		if (value)
		{
			m_data[m_current_bit_position / CHAR_BITS] |= 1 << (m_current_bit_position % CHAR_BITS);
		}
	}

	m_current_bit_position++;
}

void c_bitstream::write_bool_internal(bool value)
{
	write_bit_internal(value);
	handle_value_alignment();
}

void c_bitstream::write_bytes_internal(byte const *value, long length_bytes)
{
	match_assert(THIS_FILE, 867, value);
	match_assert(THIS_FILE, 868, length_bytes>0);
	match_assert(THIS_FILE, 869, writing());

	if (m_current_bit_position / CHAR_BITS >= m_data_size_bytes)
	{
		/* there is no space left; the position moves on, so that overflowed() finds out */
	}
	else if (m_current_bit_position % CHAR_BITS == 0)
	{
		long bytes_to_copy = MIN(length_bytes, m_data_size_bytes - m_current_bit_position / CHAR_BITS);

		if (bytes_to_copy > 0)
		{
			csmemcpy(&m_data[m_current_bit_position / CHAR_BITS], value, bytes_to_copy);
		}
	}
	else
	{
		long dest_byte_index = m_current_bit_position / CHAR_BITS;
		long src_byte_index;
		long lowbyte_shiftleft = m_current_bit_position % CHAR_BITS;
		byte lowbyte_mask = (1 << (CHAR_BITS - lowbyte_shiftleft)) - 1;
		long hibyte_shiftright = CHAR_BITS - lowbyte_shiftleft;
		byte hibyte_mask = ~lowbyte_mask;

		for (src_byte_index = 0; src_byte_index < length_bytes && dest_byte_index < m_data_size_bytes; src_byte_index++)
		{
			byte src_byte = value[src_byte_index];

			match_assert(THIS_FILE, 907, (m_data[dest_byte_index] & (lowbyte_mask << lowbyte_shiftleft)) == 0);
			m_data[dest_byte_index] |= (src_byte & lowbyte_mask) << lowbyte_shiftleft;

			dest_byte_index++;
			if (dest_byte_index >= m_data_size_bytes)
			{
				break;
			}

			match_assert(THIS_FILE, 917, (m_data[dest_byte_index] & (hibyte_mask >> hibyte_shiftright)) == 0);
			m_data[dest_byte_index] |= (src_byte & hibyte_mask) >> hibyte_shiftright;
		}
	}

	m_current_bit_position += length_bytes * CHAR_BITS;
	handle_value_alignment();
}

void c_bitstream::write_value_internal(unsigned long value, long size_in_bits)
{
	unsigned long accumulator = value;
	long bits_remaining = size_in_bits;

	match_assert(THIS_FILE, 942, size_in_bits>0 && size_in_bits<=LONG_BITS);
	match_assert(THIS_FILE, 943, writing());

	do
	{
		write_bit_internal(accumulator & 1);
		accumulator >>= 1;
		bits_remaining--;
	}
	while (bits_remaining != 0);

	match_assert(THIS_FILE, 954, accumulator==0);

	handle_value_alignment();
}

bool c_bitstream::read_bit_internal()
{
	bool value = false;

	match_assert(THIS_FILE, 968, reading());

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

void c_bitstream::read_bytes_internal(byte *value, long length_bytes)
{
	match_assert(THIS_FILE, 996, value);
	match_assert(THIS_FILE, 997, length_bytes>0);
	match_assert(THIS_FILE, 998, reading());

	if (m_current_bit_position / CHAR_BITS >= m_data_size_bytes)
	{
		/* there is nothing left; the position moves on, so that overflowed() finds out */
	}
	else if (m_current_bit_position % CHAR_BITS == 0)
	{
		long bytes_to_copy = MIN(length_bytes, m_data_size_bytes - m_current_bit_position / CHAR_BITS);

		if (bytes_to_copy > 0)
		{
			csmemcpy(value, &m_data[m_current_bit_position / CHAR_BITS], bytes_to_copy);
		}

		if (bytes_to_copy < length_bytes)
		{
			csmemset(&value[bytes_to_copy], 0, length_bytes - bytes_to_copy);
		}
	}
	else
	{
		long dest_byte_index;
		long src_byte_index;
		long lowbyte_shiftright;
		byte lowbyte_mask;
		long hibyte_shiftleft;
		byte hibyte_mask;

		csmemset(value, 0, length_bytes);

		src_byte_index = m_current_bit_position / CHAR_BITS;
		lowbyte_shiftright = m_current_bit_position % CHAR_BITS;
		lowbyte_mask = ~((1 << lowbyte_shiftright) - 1);
		hibyte_shiftleft = CHAR_BITS - lowbyte_shiftright;
		hibyte_mask = ~lowbyte_mask;

		for (dest_byte_index = 0; dest_byte_index < length_bytes; dest_byte_index++)
		{
			value[dest_byte_index] |= (m_data[src_byte_index] & lowbyte_mask) >> lowbyte_shiftright;

			src_byte_index++;
			if (src_byte_index >= m_data_size_bytes)
			{
				break;
			}

			value[dest_byte_index] |= (m_data[src_byte_index] & hibyte_mask) << hibyte_shiftleft;
		}
	}

	m_current_bit_position += length_bytes * CHAR_BITS;
	handle_value_alignment();
}

unsigned long c_bitstream::read_value_internal(long size_in_bits)
{
	unsigned long value = 0;
	long bit_index;

	match_assert(THIS_FILE, 1072, reading());
	match_assert(THIS_FILE, 1073, size_in_bits>0 && size_in_bits<=LONG_BITS);

	for (bit_index = 0; bit_index < size_in_bits; bit_index++)
	{
		if (read_bit_internal())
		{
			value |= FLAG(bit_index);
		}
	}

	handle_value_alignment();

	return value;
}

unsigned long c_bitstream::convert_string_to_tag(char const *debug_string)
{
	char const *ptr = debug_string;
	char debug_tag[4];
	long characters_written = 0;

	while (ptr && *ptr)
	{
		if (isalnum(*ptr))
		{
			debug_tag[characters_written] = *ptr;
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
		debug_tag[characters_written] = '.';
		characters_written++;
	}

	return *(unsigned long *)debug_tag;
}

char const *c_bitstream::value_type_to_string(long value_type)
{
	char const *name = "<unknown>";

	if (value_type >= 0 && value_type < k_bitstream_value_count)
	{
		name = g_bitstream_value_names[value_type];
	}

	return name;
}

#ifdef DEBUG
void c_bitstream::write_consistency_check_internal(unsigned long debug_tag, long value_type, long value_size_in_bits)
{
	match_assert(THIS_FILE, 1142, m_consistency_checks_stored_inline);
	match_assert(THIS_FILE, 1143, writing());

	for (long tag_character_index = 0; tag_character_index < sizeof(debug_tag); tag_character_index++)
	{
		char tag_character = ((char *)&debug_tag)[tag_character_index];

		match_assert(THIS_FILE, 1153, isalnum(tag_character) || tag_character=='.');
	}

	switch (value_type)
	{
	case _bitstream_value_identifier:
		match_assert(THIS_FILE, 1161, value_size_in_bits==LONG_BITS);
		break;

	case _bitstream_value_integer:
	case _bitstream_value_signed_integer:
		match_assert(THIS_FILE, 1166, value_size_in_bits>0 && value_size_in_bits<=LONG_BITS);
		break;

	case _bitstream_value_bool:
		match_assert(THIS_FILE, 1170, value_size_in_bits==1);
		break;

	default:
		match_unreachable(THIS_FILE, 1174);
	}

	write_value_internal(k_consistency_check_sentinel, k_consistency_check_sentinel_bits);
	write_value_internal(debug_tag, k_consistency_check_tag_bits);
	write_value_internal(value_type, k_consistency_check_value_type_bits);
	write_value_internal(value_size_in_bits, k_consistency_check_value_size_bits);
}

bool c_bitstream::read_consistency_check_internal(unsigned long *debug_tag, long *value_type, long *value_size_in_bits, char *error_buf, long error_bufsize)
{
	bool success = true;
	char sentinel;

	match_assert(THIS_FILE, 1197, m_consistency_checks_stored_inline);
	match_assert(THIS_FILE, 1198, reading());
	match_assert(THIS_FILE, 1199, debug_tag);
	match_assert(THIS_FILE, 1200, value_type);
	match_assert(THIS_FILE, 1201, value_size_in_bits);

	sentinel = (char)read_value_internal(k_consistency_check_sentinel_bits);
	*debug_tag = read_value_internal(k_consistency_check_tag_bits);
	*value_type = read_value_internal(k_consistency_check_value_type_bits);
	*value_size_in_bits = read_value_internal(k_consistency_check_value_size_bits);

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

			if (!isalnum(tag_character) && tag_character != '.')
			{
				char tag_string[8];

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

void c_bitstream::store_consistency_check(char const *debug_string, long value_type, long value_size_in_bits)
{
	unsigned long debug_tag;

	match_assert(THIS_FILE, 1291, writing());

	debug_tag = convert_string_to_tag(debug_string);

	match_assert(THIS_FILE, 1296, m_value_description_count < k_bitstream_maximum_value_count);

	m_value_descriptions[m_value_description_count].debug_string = debug_string;
	m_value_descriptions[m_value_description_count].debug_tag = debug_tag;
	m_value_descriptions[m_value_description_count].value_type = (short)value_type;
	m_value_descriptions[m_value_description_count].size_in_bits = (short)value_size_in_bits;
	m_value_description_count++;
	m_value_description_position = m_value_description_count;

	if (m_consistency_checks_stored_inline)
	{
		write_consistency_check_internal(debug_tag, value_type, value_size_in_bits);
	}
}

void c_bitstream::perform_consistency_check(char const *debug_string, long value_type, long value_size_in_bits)
{
	bool error_detected = false;
	bool readback_error;
	char error_message[1024];

	match_assert(THIS_FILE, 1325, reading());

	if (m_value_descriptions_available)
	{
		if (m_value_description_position >= m_value_description_count)
		{
			csnzprintf(error_message, sizeof(error_message), "bitstream reading '%s' %s:%d: tried to read more values than were written to the stream (%d)!",
				debug_string, value_type_to_string(value_type), value_size_in_bits, m_value_description_count);
			error_detected = true;
		}
		else
		{
			s_bitstream_value_description *description = &m_value_descriptions[m_value_description_position];

			m_value_description_position++;

			if (strcmp(debug_string, description->debug_string) != 0)
			{
				csnzprintf(error_message, sizeof(error_message), "bitstream reading '%s' %s:%d: the next value in the stream is really '%s'",
					debug_string, value_type_to_string(value_type), value_size_in_bits,
					description->debug_string, value_type_to_string(description->value_type), description->size_in_bits);
				error_detected = true;
			}

			if (value_type != description->value_type || value_size_in_bits != description->size_in_bits)
			{
				csnzprintf(error_message, sizeof(error_message), "bitstream reading '%s' %s:%d: size/format mismatch (the value is actually '%s' %s:%d)",
					debug_string, value_type_to_string(value_type), value_size_in_bits,
					description->debug_string, value_type_to_string(description->value_type), description->size_in_bits);
				error_detected = true;
			}
		}
	}

	readback_error = error_detected;

	if (m_consistency_checks_stored_inline && !error_detected)
	{
		unsigned long check_tag;
		long check_value_type;
		long check_value_size_in_bits;
		char inline_error_message[256];

		if (read_consistency_check_internal(&check_tag, &check_value_type, &check_value_size_in_bits, inline_error_message, sizeof(inline_error_message)))
		{
			unsigned long debug_tag = convert_string_to_tag(debug_string);

			if (debug_tag != check_tag)
			{
				char debug_tag_string[8];
				char check_tag_string[8];

				csnzprintf(error_message, sizeof(error_message), "bitstream inline consistency check: '%s' %s:%d: check tag mismatch '%s'!='%s'",
					debug_string, value_type_to_string(value_type), value_size_in_bits,
					tag_to_string(debug_tag, debug_tag_string), tag_to_string(check_tag, check_tag_string));
				error_detected = true;
			}

			if (value_type != check_value_type || value_size_in_bits != check_value_size_in_bits)
			{
				char check_tag_string[8];

				csnzprintf(error_message, sizeof(error_message), "bitstream inline consistency check: '%s' %s:%d: check size/format mismatch (actually '%s' %s:%d)",
					debug_string, value_type_to_string(value_type), value_size_in_bits,
					tag_to_string(check_tag, check_tag_string), value_type_to_string(check_value_type), check_value_size_in_bits);
				error_detected = true;
			}
		}
		else
		{
			csnzprintf(error_message, sizeof(error_message), "bitstream inline consistency check: bitstream reading '%s' %s:%d: bad inline check block (%s)",
				debug_string, value_type_to_string(value_type), value_size_in_bits, inline_error_message);
			error_detected = true;
		}
	}

	if (error_detected)
	{
		if (m_untrusted_data && !readback_error)
		{
			/* bad data is expected here */
		}
		else if (error_occurred())
		{
			/* the first error was reported already */
		}
		else
		{
			error(_error_silent, "%s", error_message);

			if (readback_error)
			{
				match_vwarn(THIS_FILE, 1430, false, "c_bitstream::perform_consistency_check - read-back mismatch detected in an outgoing data stream");
			}
			else
			{
				match_vwarn(THIS_FILE, 1434, false, "c_bitstream::perform_consistency_check - inline error detected in a trusted incoming data stream");
			}
		}

		m_consistency_check_error_detected = true;
	}
}
#endif

void c_bitstream::handle_value_alignment()
{
#ifdef DEBUG
	match_assert(THIS_FILE, 1448, reading() || writing());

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

		match_assert(THIS_FILE, 1476, m_current_bit_position%CHAR_BITS == 0);
	}
#endif
}
