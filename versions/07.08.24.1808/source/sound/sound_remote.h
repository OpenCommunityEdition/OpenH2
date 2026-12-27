#ifndef __SOUND_REMOTE_H__
#define __SOUND_REMOTE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_sound_command_start_sound = 0,
	_sound_command_stop_sound,
	_sound_command_set_scale,
	_sound_command_set_alternate,
	NUMBER_OF_REMOTE_SOUND_COMMANDS
};

/* ---------- types */

struct s_sound_command_header
{
	unsigned long group_tag;
	char tag_name[256];
};

#ifdef TAG_BUILD
struct s_start_sound_command
{
	s_sound_command_header header;
	real scale;
};

struct s_stop_sound_command
{
	s_sound_command_header header;
	bool immediately; // a guess: set when the dialog is closed
	byte pad[3];
};

struct s_set_scale_sound_command
{
	s_sound_command_header header;
	real scale;
};

struct s_set_alternate_sound_command
{
	s_sound_command_header header;
	bool alternate;
	byte pad[3];
};
#endif

/* ---------- prototypes */

bool process_remote_sound_command(long sound_command, void const *command_data, long command_length);
bool send_remote_sound_command(long sound_command, void const *command_data, long command_length);
#ifdef TAG_BUILD
void remote_sound_set_tag_parameter(long tag_index, long parameter_type, long parameter_index, long parameter_subindex, real value0, real value1, real value2);
#endif

#ifdef TAG_BUILD
/* tells the Xbox on the other side of the connection a value that changed in a tag */
void remote_sound_set_tag_parameter(long tag_index, long parameter_type, long parameter_index, long parameter_subindex, real value0, real value1, real value2);
#endif

#endif // __SOUND_REMOTE_H__
