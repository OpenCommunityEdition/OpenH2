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

struct s_start_sound_command
{
	s_sound_command_header header;
	real scale;
};

struct s_stop_sound_command
{
	s_sound_command_header header;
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

/* ---------- prototypes */

bool send_remote_sound_command(long sound_command, void const *command_data, long command_length);
bool process_remote_sound_command(long sound_command, void const *command_data, long command_length);

#endif // __SOUND_REMOTE_H__
