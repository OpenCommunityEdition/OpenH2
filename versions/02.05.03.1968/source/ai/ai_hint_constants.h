#ifndef __AI_HINT_CONSTANTS_H__
#define __AI_HINT_CONSTANTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_hint_type_intersection = 0,
	_hint_type_jump,
	_hint_type_climb,
	_hint_type_vault,
	_hint_type_mount,
	_hint_type_hoist,
	_hint_type_wall_jump,
	_hint_type_breakable_floor,
	k_hint_type_count
};

#endif // __AI_HINT_CONSTANTS_H__
