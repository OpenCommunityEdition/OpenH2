#ifndef __NETWORK_MESSAGES_TEXT_CHAT_H__
#define __NETWORK_MESSAGES_TEXT_CHAT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_network_message_type_collection;

/* ---------- prototypes */

void network_message_types_register_text_chat(c_network_message_type_collection *message_collection);

#endif // __NETWORK_MESSAGES_TEXT_CHAT_H__
