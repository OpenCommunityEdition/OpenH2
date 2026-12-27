#ifndef __SHELL_H__
#define __SHELL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define BUILD_NUMBER 1968
#define BUILD_STRING "02.05.03.1968"
#ifdef _XBOX
#ifdef DEBUG
#define BUILD_CONFIGURATION "symbols"
#else
#define BUILD_CONFIGURATION "profile"
#endif
#define BUILD_PLATFORM "xbox"
#define BUILD_APPLICATION "halo2"
#else
#define BUILD_CONFIGURATION "debug"
#define BUILD_PLATFORM "pc"
#endif

/* The original has __DATE__ and __TIME__ here: a file that uses this defines BUILD_TIME. For Windows it also defines BUILD_APPLICATION, the project that it belongs to. */
#define BUILD_DATE "May  3 2003"
#define BUILD_VERSION_STRING BUILD_APPLICATION "  " BUILD_CONFIGURATION " " BUILD_PLATFORM " " BUILD_STRING "  " BUILD_DATE " " BUILD_TIME

enum e_shell_application_type
{
	_shell_application_tool = 0,
	_shell_application_editor,
	_shell_application_game,
	k_shell_application_count
};

/* ---------- prototypes */

unsigned char shell_initialize(void);
void shell_dispose(void);
unsigned char shell_application_is_paused(void);
void shell_application_pause(unsigned char paused);
long shell_application_type(void);
char const *shell_get_version(void);
long shell_application_type(void);

unsigned char shell_platform_initialize(void);
void shell_platform_verify(void);
void shell_platform_dispose(void);
void shell_screen_pause(unsigned char paused);
char *shell_get_command_line(void);
void shell_idle(void);

#endif // __SHELL_H__
