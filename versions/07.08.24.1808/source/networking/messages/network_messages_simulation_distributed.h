#ifndef __NETWORK_MESSAGES_SIMULATION_DISTRIBUTED_H__
#define __NETWORK_MESSAGES_SIMULATION_DISTRIBUTED_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_network_message_type_collection;

/* ---------- prototypes */

void network_message_types_register_simulation_distributed(c_network_message_type_collection *message_collection);

#endif // __NETWORK_MESSAGES_SIMULATION_DISTRIBUTED_H__
