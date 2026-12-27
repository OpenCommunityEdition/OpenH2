#ifndef __NETWORK_MESSAGES_SIMULATION_SYNCHRONOUS_H__
#define __NETWORK_MESSAGES_SIMULATION_SYNCHRONOUS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/player_control.h"
#include "input/controllers.h"
#include "networking/messages/network_messages.h"
#include "simulation/simulation_update.h"

/* ---------- forward declarations */

class c_network_message_type_collection;

/* ---------- types */

struct s_network_message_synchronous_update
{
	struct simulation_update update;
};

struct s_network_message_synchronous_actions
{
	long action_number;
	long current_update_number;
	bool out_of_sync;
	unsigned long valid_user_mask;
	player_action user_actions[k_number_of_users];
};

struct s_network_message_synchronous_join
{
	long next_update_number;
};

/* ---------- prototypes */

void network_message_types_register_simulation_synchronous(c_network_message_type_collection *message_collection);

#endif // __NETWORK_MESSAGES_SIMULATION_SYNCHRONOUS_H__
