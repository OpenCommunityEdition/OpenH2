#ifndef __HS_REMOTE_GLUE_H__
#define __HS_REMOTE_GLUE_H__
#pragma once

/* ---------- headers */

#include "hs/hs_remote.h"

/* ---------- types */

/* a group of remote commands, and how the dialogs of their fields are arranged. No program of May 2003 has it left; the names are guesses */
class c_hs_remote_commands
{
public:
	virtual long get_field_count() = 0;
	virtual hs_remote_type get_field_type(long field_index) = 0;
	virtual c_hs_remote_command_field *get_field(long field_index) = 0;
};

/* the remote commands of looping sounds: sound_looping_start, _stop, _set_scale and _set_alternate */
class c_hs_remote_sound_commands_commands
{
private:
	static const long internal_sound_commands_field_count;
	static const hs_remote_type x_field_types[];
};

#endif // __HS_REMOTE_GLUE_H__
