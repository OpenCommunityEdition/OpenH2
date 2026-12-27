#ifndef __WEB_FUNCTIONS_H__
#define __WEB_FUNCTIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_damage_aftermath_result_data;

/* ---------- prototypes */

#ifdef _XBOX
void test_web_map_snapshot(char const *name);
void test_telnet_status_enable(bool enable);
void test_telnet_status_interval(long interval_milliseconds);
void test_telnet_update(void);
#else
inline void test_web_map_snapshot(char const *name) {}
inline void test_telnet_status_enable(bool enable) {}
inline void test_telnet_status_interval(long interval_milliseconds) {}
inline void test_telnet_update(void) {}
#endif
void test_telnet_multiplayer_death(long dead_player_index, s_damage_aftermath_result_data const *result_data);

#endif // __WEB_FUNCTIONS_H__
