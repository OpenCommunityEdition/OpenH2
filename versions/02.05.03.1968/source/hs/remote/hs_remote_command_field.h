#ifndef __HS_REMOTE_COMMAND_FIELD_H__
#define __HS_REMOTE_COMMAND_FIELD_H__
#pragma once

/* ---------- constants */

/* the names are guesses; the numbers are those the dialogs of guerilla pass */
enum hs_remote_type
{
	_hs_remote_type_string = 0,
	_hs_remote_type_boolean,
	_hs_remote_type_real,
	_hs_remote_type_long_integer
};

/* ---------- types */

/* a parameter of a remote command. The names of the methods are guesses; no program implements the two unknown ones */
class c_hs_remote_command_field
{
public:
	virtual void unknown_0() = 0;
	virtual const char* get_name() = 0;
	virtual bool update(bool active, bool* changed) = 0;
	virtual void get_text(char* buffer, long buffer_size) = 0;
	virtual void unknown_10() = 0;
	virtual bool set_value(bool active, hs_remote_type type, const void* value) = 0;
	virtual const void* get_range(hs_remote_type type) = 0;
};

#endif // __HS_REMOTE_COMMAND_FIELD_H__
