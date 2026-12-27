#ifndef __NETWORK_MESSAGES_SESSION_PROTOCOL_H__
#define __NETWORK_MESSAGES_SESSION_PROTOCOL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_network_message_type_collection;

/* ---------- prototypes */

char const *network_message_election_refuse_get_reason_string(long election_refuse_reason);
char const *network_message_join_refuse_get_reason_string(long join_refuse_reason);
void network_message_types_register_session_protocol(c_network_message_type_collection *message_collection);

#endif // __NETWORK_MESSAGES_SESSION_PROTOCOL_H__
