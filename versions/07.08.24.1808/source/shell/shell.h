#ifndef __SHELL_H__
#define __SHELL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define BUILD_NUMBER 11122
#define BUILD_STRING "11122.07.08.24.1808.main"
#if defined(TAG_BUILD)
#define BUILD_CONFIGURATION "symbols"
#elif defined(DEBUG)
#define BUILD_CONFIGURATION "debug"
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

/* the indices of shell_command_line_flags that shell_initialize sets, by the option */
enum e_shell_command_line_flag
{
	_shell_command_line_flag_windowed = 0,
	_shell_command_line_flag_no_voice = 1, /* no option sets it, the name is ours */
	_shell_command_line_flag_no_sound = 2,
	_shell_command_line_flag_no_vsync = 5,
	_shell_command_line_flag_15 = 15, /* what it is called is unknown: the game asks the locator service at port 1500 */
	_shell_command_line_flag_unknown17 = 17, /* no option sets it; the game asks for it before it goes to Xbox Live */
	_shell_command_line_flag_unknown18 = 18, /* no option sets it; the game then shows no message when it could not start */
	_shell_command_line_flag_unknown20 = 20, /* no option sets it; the game joins the first game that it finds */
	_shell_command_line_flag_monitor = 22,
	_shell_command_line_flag_25 = 25, /* what it is called is unknown: the game runs one tick for each frame */
	_shell_command_line_flag_seconds_before_sign_change = 26, /* no option sets it, the name is ours */
	_shell_command_line_flag_27 = 27, /* network_initialize asks for it without any effect */
	_shell_command_line_flag_high_quality = 28,
	k_number_of_shell_command_line_flags = 29
};

/* ---------- prototypes */

bool shell_initialize(void);
bool shell_initialize(char const *executable_path); // tool of 2007
void shell_dispose(void);
bool shell_application_is_paused(void);
void shell_application_pause(bool paused);
e_shell_application_type shell_application_type(void);
bool is_dedicated_server(void);
e_shell_tool_type shell_tool_type(void);
char const *shell_get_version(void);
char const *shell_get_target(void);
void *shell_get_unknown_data(void);
wchar_t const *shell_get_product_id(void);
long shell_get_title_version(void);
bool shell_command_line_flag_is_set(e_shell_command_line_flag flag);
bool shell_build_number_is_compatible(long build_number);
bool shell_build_string_is_compatible(char const *build_string);
long shell_command_line_flag_get(e_shell_command_line_flag flag);

bool shell_platform_initialize(void);
void shell_platform_verify(void);
void shell_platform_dispose(void);
void shell_screen_pause(bool paused);

#endif // __SHELL_H__
