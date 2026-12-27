#ifndef __NETWORK_MESSAGES_CONNECT_H__
#define __NETWORK_MESSAGES_CONNECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_network_message_type_collection;

/* ---------- prototypes */

char const *network_message_connect_refuse_get_reason_string(long connect_refuse_reason);
void network_message_types_register_connect(c_network_message_type_collection *message_collection);

#endif // __NETWORK_MESSAGES_CONNECT_H__
