#ifndef __NETWORK_CLIENT_MESSAGE_HANDLER_H__
#define __NETWORK_CLIENT_MESSAGE_HANDLER_H__
#pragma once

/* ---------- types */

struct network_game_client;
struct transport_address;

/* ---------- prototypes */

bool network_game_client_handle_message(network_game_client *client, unsigned short *message, short message_size, transport_address const *source_address);

#endif // __NETWORK_CLIENT_MESSAGE_HANDLER_H__
