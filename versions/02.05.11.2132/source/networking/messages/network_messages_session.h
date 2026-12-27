#ifndef __NETWORK_MESSAGES_SESSION_H__
#define __NETWORK_MESSAGES_SESSION_H__
#pragma once

/* ---------- types */

class c_network_message_type_collection;

/* ---------- prototypes */

void network_message_types_register_session(c_network_message_type_collection *message_collection);
char const *network_message_join_refuse_get_reason_string(long join_refuse_reason);

#endif // __NETWORK_MESSAGES_SESSION_H__
