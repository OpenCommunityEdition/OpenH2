#ifndef __NETWORK_GAME_MESSAGES_H__
#define __NETWORK_GAME_MESSAGES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/player_control.h"
#include "game/players.h"
#include "networking/bungiexnet/message_header.h"
#include "networking/network_game_manager.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

enum
{
	_message_type_client_broadcast_game_search = 0,
	_message_type_client_ping,
	_message_type_server_game_advertise,
	_message_type_server_pong,
	_message_type_server_machine_accepted,
	_message_type_server_machine_rejected,
	_message_type_server_game_settings_update,
	_message_type_server_pregame_countdown,
	_message_type_server_begin_game,
	_message_type_server_graceful_game_exit_pregame,
	_message_type_server_pregame_keep_alive,
	_message_type_server_postgame_keep_alive,
	_message_type_client_join_game_request,
	_message_type_client_add_player_request_pregame,
	_message_type_client_remove_player_request_pregame,
	_message_type_client_settings_request,
	_message_type_client_player_settings_request,
	_message_type_client_game_start_request,
	_message_type_client_graceful_game_exit_pregame,
	_message_type_client_map_is_precached_pregame,
	_message_type_server_game_update,
	_message_type_server_add_player_ingame,
	_message_type_server_remove_player_ingame,
	_message_type_server_game_over,
	_message_type_client_loaded,
	_message_type_client_game_update,
	_message_type_client_add_player_request_ingame,
	_message_type_client_remove_player_request_ingame,
	_message_type_client_host_crashed_cry_for_help,
	_message_type_client_join_new_host,
	_message_type_server_switch_to_pregame,
	_message_type_server_graceful_game_exit_postgame,
	_message_type_client_remove_player_request_postgame,
	_message_type_client_switch_to_pregame,
	_message_type_client_graceful_game_exit_postgame,
	NUMBER_OF_NETWORK_GAME_MESSAGE_TYPES
};

enum
{
	NETWORK_GAME_MESSAGE_VERSION = 1,
	NETWORK_JOIN_GAME_TOKEN_SIZE = 16,
	MAXIMUM_PRECACHED_MAP_NAME_LENGTH = 256
};

enum
{
	_rejection_code_version_too_old = 0,
	_rejection_code_version_too_new,
	_rejection_code_bad_join_token,
	_rejection_code_bad_password,
	_rejection_code_game_is_full,
	_rejection_code_game_is_closed,
	_rejection_code_blacklisted_machine,
	NUMBER_OF_SERVER_REJECTION_CODES
};

enum
{
	_game_start_request_delay_countdown = 0,
	_game_start_request_speed_countdown,
	_game_start_request_defer_countdown,
	_game_start_request_start_now,
	NUMBER_OF_GAME_START_REQUESTS
};

enum
{
	_game_advertise_open_bit = 1,
	_game_advertise_teams_enabled_bit,
	_game_advertise_terminator_bit
};

enum
{
	_client_update_out_of_sync_bit = 31,
	CLIENT_UPDATE_NUMBER_MASK = FLAG(_client_update_out_of_sync_bit) - 1
};

/* ---------- types */

struct message_client_broadcast_game_search
{
	word port;
	word version;
	s_transport_secure_nonce client_nonce;
};

struct message_client_ping
{
	unsigned long timestamp;
	word port;
	word pad;
};

struct message_server_game_advertise
{
	s_transport_secure_nonce client_nonce;
	s_transport_secure_nonce server_nonce;
	s_transport_secure_identifier key_id;
	s_transport_secure_key key;
	s_transport_secure_address host_address;
	word port;
	word version;
	word platform;
	wchar_t name[MAXIMUM_NETWORK_GAME_NAME_LENGTH];
	wchar_t human_readable_game_description[MAXIMUM_GAME_VARIANT_NAME_LENGTH];
	char map_name[MAXIMUM_NETWORK_MAP_NAME_LENGTH];
	short game_engine;
	short current_number_of_machines;
	short current_number_of_players;
	short maximum_number_of_players;
	short score_to_win;
	word flags;
	byte join_token[NETWORK_JOIN_GAME_TOKEN_SIZE];
};

struct message_server_pong
{
	unsigned long timestamp;
};

struct message_server_machine_accepted
{
	unsigned long server_random_seed;
	short machine_index;
	word pad;
};

struct message_server_machine_rejected
{
	word rejection_code;
};

struct message_server_game_settings_update
{
	network_game_data game;
};

struct message_server_pregame_countdown
{
	short seconds_to_game_start;
};

struct message_server_begin_game
{
	long unused;
};

struct message_server_graceful_game_exit_pregame
{
	long unused;
};

struct message_server_pregame_keep_alive
{
	short unused;
};

struct message_server_postgame_keep_alive
{
	short unused;
};

struct message_client_join_game_request
{
	wchar_t machine_name[MAXIMUM_NETWORK_GAME_MACHINE_NAME_LENGTH];
	byte join_token[NETWORK_JOIN_GAME_TOKEN_SIZE];
};

struct message_client_add_player_request_pregame
{
	network_player player;
};

struct message_client_remove_player_request_pregame
{
	network_player player;
};

struct message_client_settings_request
{
	network_machine machine;
};

struct message_client_player_settings_request
{
	network_player player;
};

struct message_client_game_start_request
{
	short request_type;
};

struct message_client_graceful_game_exit_pregame
{
	long unused;
};

struct message_client_map_is_precached_pregame
{
	char map_name[MAXIMUM_PRECACHED_MAP_NAME_LENGTH];
};

struct message_server_game_update
{
	long update_number;
	unsigned long debug_random_seed;
	long debug_game_time;
	long client_update_numbers[MAXIMUM_NETWORK_MACHINE_COUNT];
	word pad;
	short player_count;
	player_action action_update[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
};

struct message_server_add_player_ingame
{
	network_player player;
};

struct message_server_remove_player_ingame
{
	network_player player;
	long quit_out_of_game_time;
};

struct message_server_game_over
{
	long unused;
};

struct message_client_loaded
{
	long unused;
};

struct message_client_game_update
{
	unsigned long bits;
	word pad;
	short player_count;
	player_action action_update[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
};

struct message_client_add_player_request_ingame
{
	network_player player;
};

struct message_client_remove_player_request_ingame
{
	network_player player;
};

struct message_client_host_crashed_cry_for_help
{
	long unused[4];
};

struct message_client_join_new_host
{
	long unused[4];
};

struct message_server_switch_to_pregame
{
	long unused;
};

struct message_server_graceful_game_exit_postgame
{
	long unused;
};

struct message_client_remove_player_request_postgame
{
	network_player player;
};

struct message_client_switch_to_pregame
{
	long unused;
};

struct message_client_graceful_game_exit_postgame
{
	long unused;
};

/* ---------- forward declarations */

struct s_network_message_raw_data;

/* ---------- prototypes */

unsigned short *create_network_game_message(short packet_type, void *message_struct, unsigned short message_struct_size);
bool decode_network_game_message(void *message_struct, void *encoded_message, short *encoded_message_size, short *expected_packet_type);
bool pack_network_game_message_into_raw_message(unsigned short const *message, s_network_message_raw_data *raw_message);
unsigned short *unpack_network_game_message_from_raw_message(s_network_message_raw_data const *raw_message, void *buffer, unsigned short buffer_size);
#ifdef DEBUG
void network_event(char *format, ...);
#else
inline void network_event(char *format, ...)
{
}
#endif

#endif // __NETWORK_GAME_MESSAGES_H__
