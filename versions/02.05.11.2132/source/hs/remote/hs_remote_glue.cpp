/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/remote/hs_remote_glue.h"

/* ---------- prototypes */

bool hs_remote_sound_looping_start(c_hs_remote_command_field **fields, long field_count);
bool hs_remote_sound_looping_set_alternate(c_hs_remote_command_field **fields, long field_count);
bool hs_remote_sound_looping_set_scale(c_hs_remote_command_field **fields, long field_count);
bool hs_remote_sound_looping_stop(c_hs_remote_command_field **fields, long field_count);

/* ---------- constants */

const long c_hs_remote_sound_commands_commands::internal_sound_commands_field_count = 12;

const hs_remote_type c_hs_remote_sound_commands_commands::x_field_types[] =
{
	_hs_remote_type_horizontal_layout,
		_hs_remote_type_real,
		_hs_remote_type_vertical_layout,
			_hs_remote_type_horizontal_layout,
				_hs_remote_type_command,
				_hs_remote_type_command,
				_hs_remote_type_command,
				_hs_remote_type_command,
			_hs_remote_type_end_layout,
			_hs_remote_type_bool,
		_hs_remote_type_end_layout,
	_hs_remote_type_end_layout
};

/* ---------- code */

/* Reconstructed: the linker dropped the functions of this file from guerilla.exe. Left are the constants above and the names of the four commands,
which the map lists as strings of this object. What the functions were called and how they took their fields is not known. */

bool hs_remote_sound_looping_start(c_hs_remote_command_field **fields, long field_count)
{
	return hs_send_remote_command("sound_looping_start", fields, field_count);
}

bool hs_remote_sound_looping_set_alternate(c_hs_remote_command_field **fields, long field_count)
{
	return hs_send_remote_command("sound_looping_set_alternate", fields, field_count);
}

bool hs_remote_sound_looping_set_scale(c_hs_remote_command_field **fields, long field_count)
{
	return hs_send_remote_command("sound_looping_set_scale", fields, field_count);
}

bool hs_remote_sound_looping_stop(c_hs_remote_command_field **fields, long field_count)
{
	return hs_send_remote_command("sound_looping_stop", fields, field_count);
}
