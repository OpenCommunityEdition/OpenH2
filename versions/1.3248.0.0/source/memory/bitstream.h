#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"
#include "math/real_math.h"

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

/* ---------- forward declarations */

struct s_transport_secure_address;
struct s_uuid;

/* ---------- types */

class c_bitstream
{
public:
	c_bitstream()
	{
		m_structure_descriptions_enabled = false;
		reset(_bitstream_state_none);
	}

	c_bitstream(byte *data, long data_length)
	{
		m_data_size_alignment = 1;
		m_untrusted_data = false;
		m_structure_descriptions_enabled = false;
		set_data(data, data_length);
	}

	template<size_t count>
	void read_integer_array(char const *name, unsigned long (&values)[count])
	{
		auto first = values;
		auto last = first + count;
		if (m_structure_descriptions_enabled)
		{
			push_structure_internal(name, NONE, 0, _bitstream_value_integer);
		}
		for (; first != last; ++first)
		{
			*first = read_value_internal(LONG_BITS);
		}
		if (m_structure_descriptions_enabled)
		{
			pop_structure_internal(name, NONE, _bitstream_value_integer);
		}
	}

	template<size_t count>
	void write_integer_array(char const *name, unsigned long const (&values)[count])
	{
		auto first = values;
		auto last = first + count;
		if (m_structure_descriptions_enabled)
		{
			push_structure_internal(name, NONE, 0, _bitstream_value_integer);
		}
		for (; first != last; ++first)
		{
			write_value_internal(*first, LONG_BITS);
		}
		if (m_structure_descriptions_enabled)
		{
			pop_structure_internal(name, NONE, _bitstream_value_integer);
		}
	}

	bool read_only_for_consistency() const;
	bool reading() const;
	bool writing() const;
	bool was_reading() const;
	bool was_writing() const;
	long get_space_used_in_bits() const;
	long get_space_used_in_bytes() const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\bitstream.h", 825, was_writing());
		return (get_space_used_in_bits() + 7) / 8;
	}
	long get_space_left_in_bits() const;
	bool overflowed() const;
	bool would_overflow(long desired_value_size_in_bits) const;
	bool error_occurred() const;
	byte const *get_data(long *data_length) const;
	void set_data(byte *data, long data_length);
	void push_structure(char const *name, long instance, unsigned long attributes);
	void pop_structure(char const *name, long instance);
	void push_position();
	void pop_position(bool reset_to_pushed_state);
	void write_identifier(char const *debug_string);
	void read_identifier(char const *debug_string);
	void begin_writing(long data_size_alignment, long bitstream_debug_mode, bool enable_structure_capture);
	void begin_reading();
	bool begin_consistency_check();
	void finish_writing(long *bits_wasted);
	void finish_reading();
	void finish_consistency_check();
	void data_is_untrusted(bool untrusted_data);
	void discard_remaining_data();
	void write_integer64(char const *debug_string, unsigned __int64 value, long size_in_bits); // the names of the four functions that are new in 2007 are guesses
	void write_integer(char const *debug_string, unsigned long value, long size_in_bits);
	void write_signed_integer(char const *debug_string, long value, long size_in_bits);
	void write_point3d(char const *debug_string, long_point3d const *point, long axis_encoding_size_in_bits);
	void write_bool(char const *debug_string, bool value);
	void write_raw_data(char const *debug_string, void const *raw_data, long size_in_bits);
	void write_string(char const *debug_string, char const *string, long max_string_size);
	void write_string_utf8(char const *debug_string, char const *char_string, long max_string_size);
	void write_string_wchar(char const *debug_string, wchar_t const *string, long max_string_size);
	void write_secure_address(char const *debug_string, s_transport_secure_address const *address);
	void write_secure_map_id(void const *void_secure_map_id);
	static void axes_compute_reference_internal(real_vector3d const *up, real_vector3d *forward_reference, real_vector3d *left_reference);
	static real axes_to_angle_internal(real_vector3d const *forward, real_vector3d const *up);
	static void angle_to_axes_internal(real_vector3d const *up, real angle, real_vector3d *forward);
	void write_quantized_real(char const *debug_string, real value, real min_value, real max_value, long size_in_bits, bool exact_midpoint);
	void write_logarithmic_quantized_real(char const *debug_string, real value, real min_value, real max_value, long size_in_bits);
	void write_unit_vector(char const *debug_string, real_vector3d const *value);
	void write_vector(char const *debug_string, real_vector3d const *value, real min_magnitude, real max_magnitude, long magnitude_size_in_bits);
	void write_uuid(char const *debug_string, s_uuid const *uuid);
	void write_axes(char const *debug_string, real_vector3d const *forward, real_vector3d const *up);
	unsigned __int64 read_integer64(char const *debug_string, long size_in_bits);
	unsigned long read_integer(char const *debug_string, long size_in_bits);
	long read_signed_integer(char const *debug_string, long size_in_bits);
	void read_point3d(char const *debug_string, long_point3d *point, long axis_encoding_size_in_bits);
	bool read_bool(char const *debug_string);
	void read_raw_data(char const *debug_string, void *raw_data, long size_in_bits);
	void read_string(char const *debug_string, char *string, long max_string_size);
	void read_string_utf8(char const *debug_string, char *char_string, long max_string_size);
	void read_string_wchar(char const *debug_string, wchar_t *string, long max_string_size);
	void read_secure_address(char const *debug_string, s_transport_secure_address *address);
	void read_secure_map_id(void *out_void_secure_map_id);
	real read_quantized_real(char const *debug_string, real min_value, real max_value, long size_in_bits, bool exact_midpoint);
	real read_logarithmic_quantized_real(char const *debug_string, real min_value, real max_value, long size_in_bits);
	void read_unit_vector(char const *debug_string, real_vector3d *value);
	void read_vector(char const *debug_string, real_vector3d *value, real min_magnitude, real max_magnitude, long magnitude_size_in_bits);
	void read_axes(char const *debug_string, real_vector3d *forward, real_vector3d *up);
	static bool compare_quantized_reals(real value1, real value2, real min_value, real max_value, long size_in_bits, bool exact_midpoint, bool circular_comparison);
	static bool compare_logarithmic_quantized_reals(real value1, real value2, real min_value, real max_value, long size_in_bits);
	static bool compare_vectors(real_vector3d const *vector1, real_vector3d const *vector2, real min_magnitude, real max_magnitude, long magnitude_size_in_bits);
	static bool compare_unit_vectors(real_vector3d const *value1, real_vector3d const *value2);
	static bool compare_axes(real_vector3d const *forward1, real_vector3d const *up1, real_vector3d const *forward2, real_vector3d const *up2);
	static void set_debug_parameters(bool const *display_read_errors);
	void append(c_bitstream const *stream);
	void dump_structure();
	long get_current_bit_position();

private:
	static long const k_bistream_forward_reference_bit_count = 8;
	static long const k_bitstream_maximum_structure_count = 4096;
	static long const k_bitstream_maximum_translation_table_size = 512;
	static long const k_bitstream_maximum_value_count = 2048;
	static long const k_bitstream_maximum_position_stack_size = 4;
	static long const k_bitstream_maximum_structure_stack_size = 16;
	static long const k_bitstream_structure_description_size_bits = 20;
	static bool const *m_debug_print_errors;

	enum e_bitstream_value_type
	{
		_bitstream_value_none = 0,
		_bitstream_value_identifier,
		_bitstream_value_integer,
		_bitstream_value_signed_integer,
		_bitstream_value_point3d,
		_bitstream_value_bool,
		_bitstream_value_raw_data,
		_bitstream_value_string,
		_bitstream_value_string_wchar,
		_bitstream_value_secure_address,
		_bitstream_value_quantized_real,
		_bitstream_value_logarithmic_quantized_real,
		_bitstream_value_unit_vector,
		_bitstream_value_vector,
		_bitstream_value_axes,
		k_bitstream_value_count
	};

	struct s_bitstream_structure_description
	{
		char const *block_name;
		long instance;
		word attributes : 8;
		word depth : 4;
		word value_type : 4;
		long size_in_bits;
	};

	struct s_bitstream_structure_stack_entry
	{
		long bit_position;
		long description_index;
	};

	struct s_bitstream_position_stack_entry
	{
		long bit_position;
		long structure_description_position;
		long structure_stack_depth;
	};

	void reset(long state);
	void write_bit_internal(bool value);
	void write_bits_internal(byte const *data, long size_in_bits);
	void write_bool_internal(bool value);
	void write_value_internal(unsigned long value, long size_in_bits);
	bool read_bit_internal();
	void read_bits_internal(byte *data, long size_in_bits);
	bool read_bool_internal();
	unsigned long read_value_internal(long size_in_bits);
	void push_structure_internal(char const *block_name, long instance, unsigned long attributes, e_bitstream_value_type value_type);
	void pop_structure_internal(char const *block_name, long instance, e_bitstream_value_type value_type);
	void append_structure_descriptions(c_bitstream const *stream);
	static char const *value_type_to_string(e_bitstream_value_type value_type);
	static unsigned long convert_string_to_tag(char const *debug_string);
	void write_consistency_check_inline(unsigned long debug_tag, e_bitstream_value_type value_type, unsigned long value_size_in_bits);
	bool read_consistency_check_inline(unsigned long *debug_tag, e_bitstream_value_type *value_type, unsigned long *value_size_in_bits, char *error_buf, long error_bufsize);
	void handle_value_alignment();
	void generate_read_error(char const *format, ...);

	byte *m_data;
	long m_data_size_bytes;
	long m_data_size_alignment;
	long m_state;
	long m_current_bit_position;
	bool m_data_error_detected;
	bool m_untrusted_data;
	long m_debug_mode;
	bool m_consistency_checks_stored_inline;
	bool m_consistency_check_error_detected;
	bool m_human_readable_padding_enabled;
	bool m_structure_descriptions_enabled;
	bool m_structure_descriptions_available;
	bool m_structure_error_detected;
	long m_structure_description_count;
	long m_structure_description_position;
	s_bitstream_structure_description m_structure_descriptions[k_bitstream_maximum_structure_count];
	long m_structure_stack_depth;
	s_bitstream_structure_stack_entry m_structure_stack[k_bitstream_maximum_structure_stack_size];
	long m_position_stack_depth;
	s_bitstream_position_stack_entry m_position_stack[k_bitstream_maximum_position_stack_size];
	long m_number_of_bits_rewound;
	long m_number_of_position_resets;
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

inline void c_bitstream::push_structure(char const *name, long instance, unsigned long attributes)
{
	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(name, instance, attributes, _bitstream_value_none);
	}
}

inline void c_bitstream::pop_structure(char const *name, long instance)
{
	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(name, instance, _bitstream_value_none);
	}
}

inline bool c_bitstream::was_reading() const
{
	return reading() || m_state == _bitstream_state_read_finished;
}

inline bool c_bitstream::was_writing() const
{
	return writing() || m_state == _bitstream_state_write_finished;
}
