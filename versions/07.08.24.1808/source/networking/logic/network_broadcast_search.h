#ifndef __NETWORK_BROADCAST_SEARCH_H__
#define __NETWORK_BROADCAST_SEARCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_network_link;
class c_network_message_gateway;
struct s_available_session;
struct s_network_message_broadcast_reply;
struct s_transport_secure_nonce;
struct transport_address;

/* ---------- prototypes */

bool network_broadcast_search_begin(long maximum_session_count, s_available_session *session_storage);
void network_broadcast_search_end();
bool network_broadcast_search_active(s_transport_secure_nonce *search_nonce);
void network_broadcast_search_handle_reply(transport_address const *incoming_address, s_network_message_broadcast_reply const *message);
bool network_broadcast_search_initialize(c_network_link *link, c_network_message_gateway *message_gateway);
void network_broadcast_search_dispose();
void network_broadcast_search_update();
bool network_broadcast_search_sessions_updated();

#endif // __NETWORK_BROADCAST_SEARCH_H__
