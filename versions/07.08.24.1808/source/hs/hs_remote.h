#ifndef __HS_REMOTE_H__
#define __HS_REMOTE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#include <stdio.h>

/* ---------- constants */

/* the names are guesses; the numbers are those that the dialogs of guerilla pass */
enum hs_remote_type
{
	_hs_remote_type_string = 0,
	_hs_remote_type_bool,
	_hs_remote_type_real,
	_hs_remote_type_long,
	_hs_remote_type_color,
	_hs_remote_type_command,
	_hs_remote_type_explanation
};

/* ---------- types */

struct s_hs_remote_real_bounds
{
	real initial_value;
	real lower;
	real upper;
	long step_count;
	long page_size;
};

struct s_hs_remote_long_bounds
{
	long initial_value;
	long lower;
	long upper;
	long page_size;
};

/* A parameter of a remote command, which a dialog of guerilla edits. The names of most methods are guesses. */
class c_hs_remote_command_field
{
public:
	virtual ~c_hs_remote_command_field()
	{
	}

	virtual char const *get_name() = 0;
	virtual void update(bool active, bool *changed) = 0;
	virtual bool needs_connection() = 0;
	virtual void close(bool active) = 0;

	virtual void to_string(char *string, long string_size)
	{
		get_string(string, string_size);
	}

	virtual void get_string(char *string, long string_size) const = 0;

	virtual bool get_real(real *out_real_value)
	{
		char value_string[64];

		match_assert("e:\\h2v\\main\\source\\hs\\remote\\hs_remote.h", 79, out_real_value);
		get_string(value_string, sizeof(value_string));

		return sscanf_s(value_string, "%f", out_real_value) == 1;
	}

	virtual bool get_long(long *out_integer_value)
	{
		char value_string[64];

		match_assert("e:\\h2v\\main\\source\\hs\\remote\\hs_remote.h", 87, out_integer_value);
		get_string(value_string, sizeof(value_string));

		return sscanf_s(value_string, "%d", out_integer_value) == 1;
	}

	virtual bool is_hidden() = 0;
	virtual bool never_updates() = 0;
	virtual bool set_value(bool active, hs_remote_type type, void const *value) = 0;

	/* the bounds of a number (NULL: none), the text of an explanation */
	virtual void const *get_data(hs_remote_type type) = 0;

	bool set_string(bool active, char const *value)
	{
		return set_value(active, _hs_remote_type_string, value);
	}

	bool set_bool(bool active, bool value)
	{
		return set_value(active, _hs_remote_type_bool, &value);
	}

	bool set_real(bool active, real value)
	{
		return set_value(active, _hs_remote_type_real, &value);
	}

	bool set_long(bool active, long value)
	{
		return set_value(active, _hs_remote_type_long, &value);
	}

	bool set_color(bool active, unsigned long value)
	{
		return set_value(active, _hs_remote_type_color, &value);
	}

	s_hs_remote_real_bounds const *get_real_bounds()
	{
		return static_cast<s_hs_remote_real_bounds const *>(get_data(_hs_remote_type_real));
	}

	s_hs_remote_long_bounds const *get_long_bounds()
	{
		return static_cast<s_hs_remote_long_bounds const *>(get_data(_hs_remote_type_long));
	}

	char const *get_explanation()
	{
		return static_cast<char const *>(get_data(_hs_remote_type_explanation));
	}
};

/* ---------- prototypes */

/* sends the command with the values of its fields to the game */
bool hs_send_remote_command(char const *command, c_hs_remote_command_field **fields, long field_count);
#ifdef TAG_BUILD
bool hs_remote_command_name_valid(char const *name);
#endif

/* runs an expression that came from the editor */
bool hs_process_remote_command(char const *command_string);

#endif // __HS_REMOTE_H__
