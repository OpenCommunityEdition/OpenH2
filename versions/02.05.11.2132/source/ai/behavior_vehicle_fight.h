#ifndef __BEHAVIOR_VEHICLE_FIGHT_H__
#define __BEHAVIOR_VEHICLE_FIGHT_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_VEHICLE_FIGHT.CPP */

short behavior_vehicle_fight_get_desire(long actor_index);
short behavior_vehicle_fight_next(long actor_index, behavior_state *data, behavior_state *next_data);
bool behavior_vehicle_fight_perform(long actor_index, behavior_state *data);
void behavior_vehicle_fight_update(long actor_index, behavior_state *data);
void behavior_vehicle_fight_control(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_VEHICLE_FIGHT_H__
