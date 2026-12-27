#ifndef __SHELL_XBOX_H__
#define __SHELL_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_shell_user_query
{
	_shell_query_yes_no = 0,
	_shell_query_yes_no_cancel,
	_shell_query_message,
	k_number_of_shell_user_queries
};

enum e_shell_user_choice
{
	_shell_user_cancel = 0,
	_shell_user_no,
	_shell_user_yes,
	_shell_user_ok,
	k_number_of_shell_user_choices
};

/* ---------- forward declarations */

struct HINSTANCE__;
struct HWND__;

/* ---------- types */

/* Left over from Windows: an Xbox has no windows, and all of it stays zero. */
struct window_data
{
	HINSTANCE__ *hInstance;
	HWND__ *hWnd;
	HWND__ *hWndPresentTarget;
	int nCmdShow;
	void *MainWndProc;
	wchar_t class_name[64];
	wchar_t window_title[64];
};

/* ---------- prototypes */

e_shell_user_choice shell_ask_user(char const *message, char const *caption, e_shell_user_query query_type);
bool shell_check_version(void);
#ifdef TAG_BUILD
bool shell_has_console_window(void);
#else
bool shell_is_remote_session(void);
#endif
bool shell_get_system_identifier(char *string, long string_length);
void shell_idle(void);
char *shell_get_command_line(void);

/* ---------- globals */

extern window_data window_globals;
#ifndef TAG_BUILD
extern long shell_exit_code;
#endif

#endif // __SHELL_XBOX_H__
