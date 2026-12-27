#ifndef __MOUSE_CURSOR_DEFINITION_H__
#define __MOUSE_CURSOR_DEFINITION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	MOUSE_CURSOR_DEFINITION_TAG = 'mcsr'
};

/* ---------- forward declarations */

struct mouse_cursor_definition;

/* ---------- prototypes */

mouse_cursor_definition *mouse_cursor_definition_get(long definition_index);

#endif // __MOUSE_CURSOR_DEFINITION_H__
