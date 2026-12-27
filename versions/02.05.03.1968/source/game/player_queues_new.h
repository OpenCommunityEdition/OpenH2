#ifndef __PLAYER_QUEUES_NEW_H__
#define __PLAYER_QUEUES_NEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/player_control.h"
#include "game/players.h"
#include "networking/network_game_manager.h"

/* ---------- types */

struct player_action_collection
{
	player_action actions[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
};

struct game_update
{
	word number_of_actions;
	player_action actions[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
};

/* ---------- prototypes/PLAYER_QUEUES_NEW.CPP */

void update_queues_reset_time(void);
bool update_server_new(void);
void update_server_delete(void);
void update_server_reset(void);
void update_server_start(long update_number);
void update_server_stop(void);
void update_server_add_player(long player_index);
void update_server_next_update(void);
void update_server_build_server_update(long machine_index, game_update *update, long *update_number);
bool update_client_new(void);
void update_client_delete(void);
void update_client_reset(void);
void update_client_start(long next_update_number);
void update_client_stop(void);
void update_client_add_player(long player_index);
void update_client_queue(long user_index, player_action *action);
void update_client_queue_push(void);
long update_client_get_maximum_actions(void);
void update_client_dequeue(player_action *actions);
long update_client_get_maximum_possible_server_time(void);
void update_client_local_ticks(short ticks_elapsed);
void update_server_handle_client_update(long machine_index, player_action_collection *action_collection);
void update_client_build_client_update(player_action_collection *action_collection);
void update_client_handle_server_update(game_update *new_update, long update_number);

#endif // __PLAYER_QUEUES_NEW_H__
