#ifndef __DAMAGE_OWNER_H__
#define __DAMAGE_OWNER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct s_damage_owner
{
	long damage_owner_player_index;
	long damage_owner_object_index;
	short damage_owner_team_index;
	short pad;
};

#endif // __DAMAGE_OWNER_H__
