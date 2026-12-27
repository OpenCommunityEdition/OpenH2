#ifndef __SHELL_H__
#define __SHELL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define BUILD_NUMBER 9809
#define BUILD_STRING "02.09.27.09809"
#if defined(TAG_BUILD)
#define BUILD_CONFIGURATION "debug"
#elif defined(DEBUG)
#define BUILD_CONFIGURATION "symbols"
#else
#define BUILD_CONFIGURATION "profile"
#endif

/* The names are those of Halo 3. */
enum e_shell_tool_type
{
	_shell_tool_invalid = 0,
	_shell_tool_interactive,
	_shell_tool_command_line,
	k_shell_tool_count
};

enum e_shell_application_type
{
	_shell_application_tool = 0,
	_shell_application_editor,
	_shell_application_game,
	k_shell_application_count
};

/* ---------- prototypes */

bool shell_initialize(void);
void shell_dispose(void);
bool shell_application_is_paused(void);
void shell_application_pause(bool paused);
e_shell_application_type shell_application_type(void);
e_shell_tool_type shell_tool_type(void);
char const *shell_get_version(void);
char const *shell_get_target(void);
bool shell_build_number_is_compatible(long build_number);
bool shell_build_string_is_compatible(char const *build_string);

bool shell_platform_initialize(void);
void shell_platform_verify(void);
void shell_platform_dispose(void);
void shell_screen_pause(bool paused);

#endif // __SHELL_H__
