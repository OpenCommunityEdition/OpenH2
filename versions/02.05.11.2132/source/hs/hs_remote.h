#ifndef __HS_REMOTE_H__
#define __HS_REMOTE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* the types that follow name references to tags and objects */
enum hs_remote_type
{
	_hs_remote_type_string = 0,
	_hs_remote_type_bool,
	_hs_remote_type_real,
	_hs_remote_type_long,
	_hs_remote_type_command,

	/* how the dialogs of the following fields are arranged; which of the two is vertical is a guess, after the order of September 2004 */
	_hs_remote_type_horizontal_layout,
	_hs_remote_type_vertical_layout,
	_hs_remote_type_end_layout
};

/* ---------- types */

struct s_hs_remote_real_bounds
{
	real lower;
	real upper;
	long step_count;
};

struct s_hs_remote_long_bounds
{
	long lower;
	long upper;
};

/* a parameter of a remote command, which a dialog of guerilla edits */
class c_hs_remote_command_field
{
public:
	virtual hs_remote_type get_type() = 0;
	virtual char const *get_name() = 0;
	virtual void update(bool active, bool *changed) = 0;
	virtual void to_string(char *string, long string_size) = 0;
	virtual void const *get_value(hs_remote_type type) = 0;
	virtual bool set_value(bool active, hs_remote_type type, void const *value) = 0;
	virtual void const *get_bounds(hs_remote_type type) = 0;
};

/* ---------- prototypes */

/* sends the command with the values of its fields to the game */
bool hs_send_remote_command(char const *name, c_hs_remote_command_field **fields, long field_count);

/* runs an expression that came from the editor */
bool hs_process_remote_command(char const *expression);

#endif // __HS_REMOTE_H__
