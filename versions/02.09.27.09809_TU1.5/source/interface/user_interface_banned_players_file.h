#ifndef __USER_INTERFACE_BANNED_PLAYERS_FILE_H__
#define __USER_INTERFACE_BANNED_PLAYERS_FILE_H__
#pragma once

/* ---------- headers */

#include "input/controllers.h"

/* ---------- prototypes */

void user_interface_banned_players_initialize();
void user_interface_banned_players_dispose();
void user_interface_banned_players_set_simulation_type(long simulation_type);
void user_interface_banned_players_update();
void user_interface_banned_players_start_download(e_controller_index controller_index);
bool user_interface_banned_players_downloading();
bool user_interface_banned_players_ready();
void user_interface_banned_machine_start_download(e_controller_index controller_index);
bool user_interface_banned_machine_downloading();
bool user_interface_banned_machine_ready();

#endif // __USER_INTERFACE_BANNED_PLAYERS_FILE_H__
