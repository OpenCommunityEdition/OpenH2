#ifndef __LOGIC_MATCHMAKING_ADVERTISEMENT_H__
#define __LOGIC_MATCHMAKING_ADVERTISEMENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_life_cycle_state_handler_matchmaking;
class c_life_cycle_state_manager;

/* ---------- prototypes */

void logic_matchmaking_advertisement_initialize(c_life_cycle_state_manager *manager, c_life_cycle_state_handler_matchmaking *handler);
void logic_matchmaking_advertisement_dispose();
void logic_matchmaking_advertisement_update();

#endif // __LOGIC_MATCHMAKING_ADVERTISEMENT_H__
