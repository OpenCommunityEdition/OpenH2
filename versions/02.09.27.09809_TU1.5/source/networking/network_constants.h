#ifndef __NETWORK_CONSTANTS_H__
#define __NETWORK_CONSTANTS_H__
#pragma once

/* ---------- constants */

enum
{
	k_network_maximum_machines_per_session = 16,
	k_network_maximum_players_per_session = 16
};

enum
{
	k_network_port_channel = 1000,
	k_network_port_out_of_band = 1001,
	k_network_port_loopback_client = 1005,
	k_network_port_loopback_server = 1006,
};

#endif // __NETWORK_CONSTANTS_H__
