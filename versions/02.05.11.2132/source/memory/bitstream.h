#ifndef __BITSTREAM_H__
#define __BITSTREAM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_bitstream_state_none = 0,
	_bitstream_state_write,
	_bitstream_state_write_finished,
	_bitstream_state_read,
	_bitstream_state_read_consistency_check,
	_bitstream_state_read_finished,
	k_bitstream_state_count
};

enum
{
	_bitstream_debug_mode_none = 0,
	_bitstream_debug_mode_padded,
	_bitstream_debug_mode_inline_checks,
	_bitstream_debug_mode_inline_checks_padded,
	k_bitstream_debug_count,
	k_bitstream_debug_mode_bits = 8
};

enum
{
	_bitstream_value_identifier = 0,
	_bitstream_value_integer,
	_bitstream_value_signed_integer,
	_bitstream_value_bool,
	_bitstream_value_raw_data,
	_bitstream_value_string,
	_bitstream_value_string_wchar,
	k_bitstream_value_count
};

/* ---------- types */

class c_bitstream
{
public:
	c_bitstream(byte *data, long data_length)
	{
		m_data_size_alignment = 1;
#ifdef DEBUG
		m_untrusted_data = false;
#endif
		set_data(data, data_length);
	}

	~c_bitstream()
	{
	}

	bool read_only_for_consistency() const;
	bool reading() const;
	bool writing() const;
	long get_space_used_in_bits() const;
	long get_space_left_in_bits() const;
	bool overflowed() const;
	bool would_overflow(long desired_value_size_in_bits) const;
	bool error_occurred() const;
	byte const *get_data(long *data_length) const;
	void set_data(byte *data, long data_length);
	void push_position();
	void pop_position(bool reset_to_pushed_state);
#ifdef DEBUG
	void write_identifier(char const *debug_string);
	void read_identifier(char const *debug_string);
#else
	void write_identifier(char const *debug_string) {}
	void read_identifier(char const *debug_string) {}
#endif
	void begin_writing(long data_size_alignment, long bitstream_debug_mode);
	void begin_reading();
#ifdef DEBUG
	bool begin_consistency_check();
#else
	bool begin_consistency_check() { return false; }
#endif
	void finish_writing(long *bits_wasted);
	void finish_reading();
#ifdef DEBUG
	void finish_consistency_check();
#else
	void finish_consistency_check() {}
#endif
	void data_is_untrusted(bool untrusted_data);
	void write_integer(char const *debug_string, unsigned long value, long size_in_bits);
	void write_signed_integer(char const *debug_string, long value, long size_in_bits);
	void write_bool(char const *debug_string, bool value);
	void write_raw_data(char const *debug_string, byte const *raw_data, long size_in_bytes);
	void write_string(char const *debug_string, char const *string, long max_string_size);
	void write_string_wchar(char const *debug_string, wchar_t const *string, long max_string_size);
	unsigned long read_integer(char const *debug_string, long size_in_bits);
	long read_signed_integer(char const *debug_string, long size_in_bits);
	bool read_bool(char const *debug_string);
	void read_raw_data(char const *debug_string, byte *raw_data, long size_in_bytes);
	void read_string(char const *debug_string, char *string, long max_string_size);
	void read_string_wchar(char const *debug_string, wchar_t *string, long max_string_size);

private:
	static long const k_bitstream_maximum_value_count = 2048;
	static long const k_bitstream_maximum_position_stack_size = 4;
	static long const k_bitstream_maximum_translation_table_size = 512;

	struct s_bitstream_value_description
	{
		char const *debug_string;
		unsigned long debug_tag;
		short value_type;
		short size_in_bits;
	};

	struct s_bitstream_position_stack_entry
	{
		long bit_position;
#ifdef DEBUG
		long value_description_position;
#endif
	};

	void reset(long state);
	void write_bit_internal(bool value);
	void write_bytes_internal(byte const *value, long length_bytes);
	void write_bool_internal(bool value);
	void write_value_internal(unsigned long value, long size_in_bits);
	bool read_bit_internal();
	void read_bytes_internal(byte *value, long length_bytes);
	bool read_bool_internal();
	unsigned long read_value_internal(long size_in_bits);
	static char const *value_type_to_string(long value_type);
	static unsigned long convert_string_to_tag(char const *debug_string);
	void write_consistency_check_internal(unsigned long debug_tag, long value_type, long value_size_in_bits);
	bool read_consistency_check_internal(unsigned long *debug_tag, long *value_type, long *value_size_in_bits, char *error_buf, long error_bufsize);
	void store_consistency_check(char const *debug_string, long value_type, long value_size_in_bits);
	void perform_consistency_check(char const *debug_string, long value_type, long value_size_in_bits);
	void handle_value_alignment();

	byte *m_data;
	long m_data_size_bytes;
	long m_data_size_alignment;
	long m_state;
	long m_current_bit_position;
	bool m_data_error_detected;
#ifdef DEBUG
	bool m_value_descriptions_available;
	long m_value_description_count;
	long m_value_description_position;
	s_bitstream_value_description m_value_descriptions[k_bitstream_maximum_value_count];
	long m_debug_mode;
	bool m_consistency_checks_stored_inline;
	bool m_consistency_check_error_detected;
	bool m_untrusted_data;
	bool m_human_readable_padding_enabled;
#endif
	long m_position_stack_depth;
	s_bitstream_position_stack_entry m_position_stack[k_bitstream_maximum_position_stack_size];
};

/* ---------- inline code */

inline bool c_bitstream::reading() const
{
	return m_state == _bitstream_state_read || m_state == _bitstream_state_read_consistency_check;
}

inline bool c_bitstream::writing() const
{
	return m_state == _bitstream_state_write;
}

inline bool c_bitstream::read_only_for_consistency() const
{
	return m_state == _bitstream_state_read_consistency_check;
}

#endif // __BITSTREAM_H__
