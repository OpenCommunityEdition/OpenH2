#ifndef __NETWORK_LIFE_CYCLE_H__
#define __NETWORK_LIFE_CYCLE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_network_squad_state
{
	_network_squad_state_none = 0,
	_network_squad_state_joining,
	_network_squad_state_established,
	_network_squad_state_leaving,
	k_network_squad_state_count
};

/* ---------- forward declarations */

class c_network_message_gateway;
class c_network_observer;
class c_network_session;
struct s_player_configuration;
struct s_transport_secure_address;
struct s_transport_secure_identifier;
struct s_transport_secure_key;

/* ---------- prototypes */

bool network_life_cycle_initialize(c_network_message_gateway *message_gateway, c_network_observer *observer, c_network_session *squad_session, c_network_session *game_session);
void network_life_cycle_dispose();
bool network_life_cycle_hosting_system_link_session(c_network_session **session);
bool network_life_cycle_in_live_advertisable_session(c_network_session **session);
bool network_life_cycle_create_offline_squad();
bool network_life_cycle_create_system_link_squad();
bool network_life_cycle_join_system_link_squad(long secure_key_flags, s_transport_secure_identifier const *session_id, s_transport_secure_key const *key, s_transport_secure_address const *remote_address);
long network_life_cycle_get_squad_state();
void network_life_cycle_leave_squad(bool graceful);
long network_life_cycle_add_local_user_to_squad(char controller_index, s_player_configuration const *player_configuration);

#endif // __NETWORK_LIFE_CYCLE_H__
