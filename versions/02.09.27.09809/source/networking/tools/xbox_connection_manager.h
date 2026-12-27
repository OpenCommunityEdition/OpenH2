#ifndef __XBOX_CONNECTION_MANAGER_H__
#define __XBOX_CONNECTION_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#ifndef _XBOX

/* ---------- constants */

/* The names are inferred. */
enum e_xbox_connection_state
{
	_xbox_connection_state_none = 0,
	_xbox_connection_state_execution_started,
	_xbox_connection_state_rebooting,
	_xbox_connection_state_title_started
};

#endif // _XBOX

/* ---------- prototypes */

void xbox_connection_update(void);
void xbox_connection_initialize(void);
void xbox_connection_dispose(void);
void xbox_connection_reset(void);
void xbox_connection_set_xbox_name(char const *name);
#ifndef _XBOX
void xbox_connection_state_changed(long connection_state);
#endif

#endif // __XBOX_CONNECTION_MANAGER_H__
