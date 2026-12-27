#ifndef __NETWORK_CLIENT_MANAGER_H__
#define __NETWORK_CLIENT_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_game_manager.h"
#include "networking/network_messages.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	_network_game_client_state_searching = 0,
	_network_game_client_state_joining,
	_network_game_client_state_pregame,
	_network_game_client_state_ingame,
	_network_game_client_state_postgame,
	NUMBER_OF_NETWORK_GAME_CLIENT_STATES
};

enum
{
	_network_game_client_error_none = 0,
	_network_game_client_error_unknown,
	_network_game_client_error_bad_password,
	_network_game_client_error_bad_version,
	_network_game_client_error_bad_join_token,
	_network_game_client_error_game_full,
	_network_game_client_error_game_closed,
	_network_game_client_error_connection_lost,
	_network_game_client_error_host_closed_down,
	NUMBER_OF_NETWORK_GAME_CLIENT_ERROR_CODES
};

enum
{
	_network_game_client_connected_to_server_bit = 0,
	_network_game_client_sent_join_request_to_server_bit,
	NUMBER_OF_NETWORK_GAME_CLIENT_FLAGS
};

enum
{
	MAXIMUM_NETWORK_ADVERTISED_GAMES = 9,
	NETWORK_GAME_CLIENT_GAME_SEARCH_INTERVAL_MILLISECONDS = 2000,
	NETWORK_GAME_CLIENT_GAME_ADVERTISED_GAME_TIMEOUT = 6000,
	NETWORK_GAME_CLIENT_GAME_PING_INTERVAL_MILLISECONDS = 1000,
	NETWORK_GAME_CLIENT_MESSAGE_BUFFER_SIZE = 2048
};

/* ---------- types */

struct network_game_join_parameters
{
	word version;
	wchar_t password[MAXIMUM_NETWORK_GAME_SERVER_PASSWORD_LENGTH];
	byte join_token[NETWORK_JOIN_GAME_TOKEN_SIZE];
};

struct advertised_game_data
{
	s_transport_secure_identifier key_id;
	s_transport_secure_key key;
	s_transport_secure_address host_address;
	s_transport_secure_nonce server_nonce;
	long time_in_milliseconds_of_last_news;
	wchar_t name[MAXIMUM_NETWORK_GAME_NAME_LENGTH];
	char map_name[MAXIMUM_NETWORK_MAP_NAME_LENGTH];
	short game_engine;
	word current_number_of_machines;
	word current_number_of_players;
	word maximum_number_of_players;
	short score_to_win;
	word platform;
	bool open;
	bool valid;
	bool teams_enabled;
	bool terminator;
};

struct network_game_client
{
	word machine_index;
	advertised_game_data available_games[MAXIMUM_NETWORK_ADVERTISED_GAMES];
	transport_address ping_address;
	unsigned long last_ping_time;
	word unused;
	word ping_count;
	word average_ping;
	bool pinging;
	long channel_index;
	network_game_join_parameters join_parameters;
	network_game_data game;
	bool game_loaded;
	s_transport_secure_nonce nonce;
	long last_sent_update_number;
	long next_update_number;
	unsigned long last_broadcast_search_time;
	unsigned long last_update_time;
	long last_precache_time;
	short seconds_to_game_start;
	word state;
	word error;
	word flags;
	bool out_of_sync;
	bool connection_going_stale;
};

/* ---------- prototypes */

network_game_client *network_game_client_create(void);
void network_game_client_dispose(network_game_client *client);
void network_game_client_keep_alive(network_game_client *client);
bool network_game_client_idle(network_game_client *client);
unsigned short network_game_client_get_state(network_game_client *client, unsigned short *progress);
bool network_game_client_has_loaded_game(network_game_client *client);
bool network_game_client_initiate_join_game(network_game_client *client, advertised_game_data *game, network_game_join_parameters *join_parameters, transport_address *address);
bool network_game_client_leave_game(network_game_client *client);
bool network_game_client_set_machine(network_game_client *client, network_machine *machine);
network_machine *network_game_client_get_machine(network_game_client *client);
short network_game_client_get_machine_index(network_game_client *client);
bool network_game_client_request_remove_player(network_game_client *client, network_player *player);
bool network_game_client_remove_player(network_game_client *client, network_player *player, long time_of_death);
advertised_game_data *network_game_client_get_available_games(network_game_client *client, short *count);
void network_game_client_get_nonce(network_game_client *client, s_transport_secure_nonce *nonce);
unsigned short network_game_client_get_error(network_game_client *client);
short network_game_client_get_seconds_to_game_start(network_game_client *client);
bool network_game_client_address_matches_server(network_game_client *client, transport_address *address);
void network_game_client_game_out_of_sync(network_game_client *client);
void network_game_client_send_update_packet(network_game_client *client, message_client_game_update const *message_packet);
void network_game_client_new_advertised_game(network_game_client *client, message_server_game_advertise *message_packet);
void network_game_client_ponged(network_game_client *client, transport_address *source_address, unsigned long sent_time_system_milliseconds);
void network_game_client_accepted_into_game(network_game_client *client, transport_address *source_address, message_server_machine_accepted *message_packet);
void network_game_client_rejected_by_game(network_game_client *client, transport_address *source_address, unsigned short rejection_code);
bool network_game_client_game_settings_updated(network_game_client *client, message_server_game_settings_update *message_packet);
long unstrip_player_index(long stripped_player_index);
bool network_game_client_game_has_started(network_game_client *client);
void network_game_client_game_shutdown(network_game_client *client);
bool network_game_client_handle_game_update(network_game_client *client, message_server_game_update *message_packet);
bool network_game_client_add_player_to_game(network_game_client *client, network_player *player);
void network_game_client_switch_to_postgame(network_game_client *client);
bool network_game_client_switch_to_pregame(network_game_client *client);
void network_game_client_get_remote_server_address(network_game_client *client, transport_address *remote_address);
network_game_data *network_game_client_get_game(network_game_client *client);
bool network_game_client_server_has_started_game(network_game_client *client);
bool network_game_client_game_completed_initial_startup(network_game_client *client);
long network_game_client_get_next_update_number(network_game_client *client);
bool network_client_get_oos(network_game_client *client);
void network_game_client_reset(network_game_client *client, bool teardown_connection);
bool network_game_client_add_player(network_game_client *client, char controller_index);
bool network_game_client_update_player(network_game_client *client, char controller_index, network_player *player);
bool network_game_client_request_start_time_change(network_game_client *client, short request_type);
void network_game_client_countdown_timer_update(network_game_client *client, short seconds_to_start);
bool network_game_client_advertised_game_is_valid(advertised_game_data *advertised_game);
bool network_game_client_advertised_game_is_available(advertised_game_data *advertised_game);

/* ---------- globals */

extern bool allow_out_of_sync;

#endif // __NETWORK_CLIENT_MANAGER_H__
