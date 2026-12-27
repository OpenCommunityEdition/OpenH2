#ifndef __BEHAVIOR_ALERT_H__
#define __BEHAVIOR_ALERT_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_ALERT.CPP */

short behavior_alert_get_desire(long actor_index);
short behavior_alert_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_alert_activate(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_ALERT_H__
