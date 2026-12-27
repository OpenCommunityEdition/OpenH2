#ifndef __ONLINE_CHEATER_H__
#define __ONLINE_CHEATER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

/* only online_cheater_caught writes what the strings speak of; the names of all these are guesses */
bool online_cheater_initialize();
void online_cheater_dispose();
void online_cheater_caught(long cheat_type, unsigned long cheat_data);
bool online_cheater_detected();
void online_cheater_update();
void test_cheating_detect();
void online_cheater_test_enable();
void online_cheater_test_disable();

#endif // __ONLINE_CHEATER_H__
