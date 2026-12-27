#ifndef __NETWORK_GAME_GLOBALS_H__
#define __NETWORK_GAME_GLOBALS_H__
#pragma once

/* ---------- types */

struct network_game_client;
struct network_game_data;
struct network_game_server;
struct network_player;

/* ---------- prototypes */

bool network_game_is_active(void);
void network_game_set_number_of_games_played(long number_of_games_played);
void network_game_set_map_name_direct(char const *map_name);
long network_game_get_number_of_games_played(void);
void network_game_set_random_seed(unsigned long seed);
unsigned long network_game_get_random_seed(void);
network_game_data *network_game_get_game(void);
bool network_game_player_is_local(network_player *player);
void network_game_accept_remote_connections(bool accept);
bool network_game_should_accept_remote_connections(void);
bool network_game_is_splitscreen_local(void);
void network_game_set_quickstart_local(void);
bool network_game_is_quickstart_local(void);
void network_game_abort_with_error(void);
void network_game_update(void);
void network_game_process_input(void);
network_game_server *global_network_game_server_get(void);
bool create_global_network_game_server(void);
void dispose_global_network_game_server(void);
bool network_game_server_start_frame(void);
network_game_client *global_network_game_client_get(void);
bool create_global_network_game_client(void);
void dispose_global_network_game_client(void);
bool network_game_client_start_frame(void);
bool network_game_client_end_frame(void);
short network_game_client_get_local_machine_index(void);
void network_game_client_player_quit(char controller_index);
void network_game_abort(void);
void network_game_client_request_immediate_start(void);
void network_game_client_map_loaded(void);

#endif // __NETWORK_GAME_GLOBALS_H__
