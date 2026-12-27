#ifndef __AI_PLAYER_H__
#define __AI_PLAYER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	NUMBER_OF_AI_PLAYERS = 2
};

/* ---------- types */

struct ai_player_state
{
	long player_index;
	long recent_vehicle_index;
	short recent_seat_index;
	short recent_vehicle_ticks;
	long last_shooting_time;
	long last_friendly_vehicle_shoot_time;
	long last_friendly_vehicle_shoot_index;
	char last_vehicle_airborne_ticks;
	bool crazy_vehicle_vocalized;
};

#endif // __AI_PLAYER_H__
