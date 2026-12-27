#ifndef __PLAYER_CACHED_UNIT_DATA_H__
#define __PLAYER_CACHED_UNIT_DATA_H__
#pragma once

#include "cseries/cseries.h"
#include "math/real_math.h"

struct s_cached_unit_data
{
	bool valid;
	byte unknown01[3];
	long unit_index;
	real_point3d camera_position;
	real_vector3d camera_forward;
	byte unknown20[0x1C];
	long weapon_index;
	byte unknown40[4];
};

static_assert(sizeof(s_cached_unit_data) == 0x44);

s_cached_unit_data *player_get_cached_unit_data(long player_index);

#endif // __PLAYER_CACHED_UNIT_DATA_H__
