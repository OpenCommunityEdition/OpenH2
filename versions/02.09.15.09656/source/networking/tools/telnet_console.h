#ifndef __TELNET_CONSOLE_H__
#define __TELNET_CONSOLE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void telnet_console_print(char *string);
void telnet_console_process(void);
void telnet_console_initialize(void);
void telnet_console_dispose(void);

#endif // __TELNET_CONSOLE_H__
