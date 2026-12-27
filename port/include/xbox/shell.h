#ifndef __XBOX_SHELL_H__
#define __XBOX_SHELL_H__
#pragma once

#include "xbox/code_pages.h"

/* The host owns executable page protection and the exception boundary.
   Return the title launch string for this startup, or NULL for a normal boot. */
void write_protect_code(void);
bool shell_platform_mount(void);
void shell_platform_unmount(void);
void shell_platform_run(void (*run)(void), void (*halt)(void));
char const *shell_platform_launch_title(void);

#endif // __XBOX_SHELL_H__
