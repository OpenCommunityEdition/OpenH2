#ifndef __NETWORK_CONNECTIVITY_MODEL_H__
#define __NETWORK_CONNECTIVITY_MODEL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/online_nat.h"

/* ---------- constants */

enum e_network_connectivity_model_region
{
	_network_connectivity_model_region_none = NONE,
	k_network_connectivity_model_region_count = 4,
};

enum e_network_connectivity_model_connection
{
	_network_connectivity_model_connection_none = NONE,
	_network_connectivity_model_connection_slow_dsl_open = 0,
	_network_connectivity_model_connection_fast_dsl_open,
	_network_connectivity_model_connection_cable_open,
	k_network_connectivity_model_connection_count,
};

/* ---------- prototypes */

void network_connectivity_model_initialize();
void network_connectivity_model_dispose();
bool network_connectivity_model_get_enabled();
void network_connectivity_model_set_enabled(bool enabled);
e_network_connectivity_model_region network_connectivity_model_get_local_region();
void network_connectivity_model_set_local_region(e_network_connectivity_model_region region);
e_network_connectivity_model_connection network_connectivity_model_get_local_connection();
void network_connectivity_model_set_local_connection(e_network_connectivity_model_connection connection);
char const *network_connectivity_model_get_local_connection_string();
long network_connectivity_model_get_local_upstream_bandwidth_bps();
long network_connectivity_model_get_local_downstream_bandwidth_bps();
e_online_nat_type network_connectivity_model_get_local_nat_type();
void network_connectivity_model_calculate_connectivity(e_network_connectivity_model_region region, e_network_connectivity_model_connection connection, long *latency_msec, long *upstream_bandwidth_kbps, long *downstream_bandwidth_kbps);

#endif // __NETWORK_CONNECTIVITY_MODEL_H__
