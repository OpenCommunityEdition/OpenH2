#ifndef __NETWORK_SERVER_MESSAGE_HANDLER_H__
#define __NETWORK_SERVER_MESSAGE_HANDLER_H__
#pragma once

/* ---------- types */

struct network_client_machine;
struct network_game_server;
struct network_player;
struct transport_address;

/* ---------- prototypes */

bool network_game_server_handle_datagram(network_game_server *server, unsigned short *message, short datagram_size, transport_address const *source_address);
bool network_game_server_handle_client_message(network_game_server *server, network_client_machine *machine, unsigned short *message, short message_buffer_size);
bool network_game_server_send_player_joined_info_ingame(network_game_server *server, network_player *player);
bool network_game_server_send_join_rejection(network_game_server *server, network_client_machine *machine, long rejection_code);
bool network_game_server_send_game_data_pregame(network_game_server *server);

#endif // __NETWORK_SERVER_MESSAGE_HANDLER_H__
