#ifndef __WEB_FUNCTIONS_H__
#define __WEB_FUNCTIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_damage_aftermath_result_data;

/* ---------- prototypes */

void test_web_map_snapshot(char const *name);
void test_telnet_status_enable(bool enable);
void test_telnet_status_interval(long interval_milliseconds);
void test_telnet_update(void);
void test_telnet_multiplayer_death(long dead_player_index, s_damage_aftermath_result_data const *result_data);

#endif // __WEB_FUNCTIONS_H__
