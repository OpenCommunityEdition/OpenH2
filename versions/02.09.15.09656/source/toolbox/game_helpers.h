#ifndef __GAME_HELPERS_H__
#define __GAME_HELPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point3d;

/* ---------- prototypes */

bool user_get_look_at_point(long user_index, real_point3d *result_point);

#endif // __GAME_HELPERS_H__
