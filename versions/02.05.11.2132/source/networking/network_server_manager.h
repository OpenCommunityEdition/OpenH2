#ifndef __NETWORK_SERVER_MANAGER_H__
#define __NETWORK_SERVER_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_game_manager.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	_network_game_server_state_pregame = 0,
	_network_game_server_state_ingame,
	_network_game_server_state_postgame,
	NUMBER_OF_NETWORK_GAME_SERVER_STATES
};

enum
{
	_network_game_server_game_open_bit = 0,
	_network_game_server_game_valid_bit,
	NUMBER_OF_NETWORK_GAME_SERVER_FLAGS
};

enum
{
	_client_machine_connected_bit = 0,
	_client_machine_joined_bit,
	_client_machine_loaded_bit,
	_client_machine_precached_bit,
	_client_machine_local_bit,
	NUMBER_OF_CLIENT_MACHINE_FLAGS
};

/* ---------- types */

struct game_variant;
struct message_client_game_update;
struct network_connection;
struct transport_address;

struct countdown_timer
{
	long time_remaining;
	long last_update_time;
};

struct network_client_machine
{
	long channel_index;
	bool channel_lost;
	long last_received_update_sequence_number;
	unsigned long stall_start_time;
	short machine_index;
	word flags;
};

struct network_game_server_countdown
{
	countdown_timer timer;
	unsigned long last_message_time;
	bool active;
	bool paused;
	bool adjusted_this_tick;
};

struct network_game_server
{
	word state;
	word flags;
	network_game_data game;
	network_client_machine client_machines[MAXIMUM_NETWORK_MACHINE_COUNT];
	long next_update_number;
	unsigned long time_of_last_keep_alive;
	s_transport_secure_nonce nonce;
	unsigned long time_of_first_client_loading_completion;
	network_game_server_countdown countdown;
	network_player queued_player;
	bool queued_player_valid;
	bool sent_start_game_message;
};

/* ---------- prototypes */

network_game_server *network_game_server_create(void);
void network_game_server_dispose(network_game_server *server);
bool network_game_server_idle(network_game_server *server);
bool network_game_server_set_game_name(network_game_server *server, wchar_t *const name);
wchar_t *network_game_server_get_game_name(network_game_server *server);
unsigned short network_game_server_get_state(network_game_server *server, unsigned short *progress);
void network_game_server_open_game(network_game_server *server);
void network_game_server_close_game(network_game_server *server);
bool network_game_server_game_is_open(network_game_server *server);
bool network_game_server_game_is_valid(network_game_server *server);
bool network_game_server_desire_new_client(network_game_server *server, transport_address const *client_address);
bool network_game_server_add_new_client(network_game_server *server, transport_address const *new_address, network_connection *new_connection, long new_channel_index);
bool network_game_server_remove_client_machine_from_game(network_game_server *server, network_client_machine *client);
bool network_game_server_remove_machine_from_game(network_game_server *server, network_machine *machine);
bool network_game_server_start_network_game(network_game_server *server);
void network_game_server_switch_to_postgame(network_game_server *server);
bool network_game_server_reset_to_pregame(network_game_server *server);
bool network_game_server_graceful_shutdown(network_game_server *server);
bool network_game_server_client_machine_is_joined_to_game(network_game_server *server, network_client_machine *machine);
bool network_game_server_accept_client_machine_into_game(network_game_server *server, network_client_machine *machine);
void get_unique_random_name(network_game_server *server, network_player *player);
void get_unique_random_color(network_game_server *server, network_player *player);
bool network_game_server_add_player_to_game(network_game_server *server, network_client_machine *machine, network_player *player, bool *game_updated);
bool network_game_server_remove_player_from_game(network_game_server *server, network_client_machine *machine, network_player *player);
bool network_game_server_adjust_machine_settings(network_game_server *server, network_client_machine *machine, network_machine *machine_description);
void network_game_server_all_machines_have_loaded(network_game_server *server);
void network_game_server_client_machine_game_loading_complete(network_game_server *server, network_client_machine *machine);
void network_game_server_client_machine_is_precached(network_game_server *server, network_client_machine *machine, char *map_name);
void network_game_server_handle_client_update_packet(network_game_server *server, network_client_machine *machine, message_client_game_update *message_packet);
bool network_game_server_switch_machine_from_postgame_to_pregame(network_game_server *server, network_client_machine *machine);
void network_game_server_update_ticks(network_game_server *server, short tick_count);
void network_game_server_stalled_on_client(network_game_server *server, bool stalled);
void network_game_server_queue_player_for_addition(network_game_server *server, network_player *player);
void network_game_server_begin_game_start_countdown(network_game_server *server, unsigned long time_remaining);
bool server_needs_more_teams(network_game_server *server);
bool server_has_a_player_on_each_machine(network_game_server *server);
bool server_has_enough_machines(network_game_server *server);
bool server_ok_to_countdown(network_game_server *server);
void network_game_server_update_countdown(network_game_server *server, short countdown_event);
void network_game_server_invalidate_network_machine(network_machine *machine);
void network_game_generate_join_game_token(byte *const join_token);
void network_game_server_get_nonce(network_game_server *server, s_transport_secure_nonce *nonce);
network_machine *network_game_server_get_client_machine(network_game_server *server, network_client_machine *client_machine);
void network_game_server_get_client_machine_address(network_game_server *server, network_client_machine *client_machine, transport_address *address);
network_client_machine *network_game_server_get_client_machine_at_index(network_game_server *server, int index);
network_client_machine *network_game_server_get_client_machine_at_address(network_game_server *server, transport_address const *client_address);
network_client_machine *network_game_server_get_client_machine_at_connection(network_game_server *server, network_connection const *connection, long channel_index);
network_game_data *network_game_server_get_game(network_game_server *server);
unsigned long network_game_server_get_oldest_client_update_received(network_game_server *server);
bool network_game_server_game_can_start(network_game_server *server);
void network_game_server_pause_countdown(network_game_server *server, bool pause);
void network_game_server_change_map_name(network_game_server *server, char const *map_name);
void network_game_server_change_game_variant(network_game_server *server, game_variant *variant);
bool network_game_server_build_rejection_message(long message_buffer_size, long *message_length, void *message_buffer);
bool network_game_server_send_message_to_all_machines(network_game_server *server, unsigned short *message);
bool network_game_server_send_message_to_machine(network_game_server *server, network_client_machine *client_machine, unsigned short *message);
bool network_game_server_send_message_unreliable(network_game_server *server, transport_address const *address, unsigned short *message);

#endif // __NETWORK_SERVER_MANAGER_H__
