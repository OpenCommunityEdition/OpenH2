/*
NETWORK_CONNECTIVITY_MODEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "networking/network_connectivity_model.h"
#include "networking/network_globals.h"
#include "networking/online/online_nat.h"

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\networking\\network_connectivity_model.cpp"

/* ---------- types */

struct s_network_connectivity_globals
{
	bool initialized;
	e_network_connectivity_model_region local_region;
	e_network_connectivity_model_connection local_connection;
};

/* ---------- globals */

long g_connectivity_matrix[k_network_connectivity_model_region_count][k_network_connectivity_model_region_count] =
{
	{ 70,  200, 300, 250 },
	{ 200, 120, 500, 300 },
	{ 300, 500, 110, 550 },
	{ 250, 300, 550, 160 }
};

char const *g_connection_string_table[k_network_connectivity_model_connection_count] =
{
	"slow-dsl-open",
	"fast-dsl-open",
	"cable-open"
};

long g_connection_downstream_bps_table[k_network_connectivity_model_connection_count] =
{
	128,
	768,
	1000
};

long g_connection_upstream_bps_table[k_network_connectivity_model_connection_count] =
{
	128,
	368,
	128
};

e_online_nat_type g_connection_nat_type_table[k_network_connectivity_model_connection_count] =
{
	_online_nat_type_open,
	_online_nat_type_open,
	_online_nat_type_open
};

s_network_connectivity_globals g_network_connectivity_model_globals;

/* ---------- public code */

void network_connectivity_model_initialize(
	void)
{
	match_assert(THIS_FILE, 82, !g_network_connectivity_model_globals.initialized);
	g_network_connectivity_model_globals.local_region = (e_network_connectivity_model_region)_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 83, 0, k_network_connectivity_model_region_count);
	g_network_connectivity_model_globals.local_connection = (e_network_connectivity_model_connection)_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 84, 0, k_network_connectivity_model_connection_count);
	g_network_connectivity_model_globals.initialized = true;
}

void network_connectivity_model_dispose(
	void)
{
	match_assert(THIS_FILE, 90, g_network_connectivity_model_globals.initialized);
	g_network_connectivity_model_globals.initialized = false;
}

bool network_connectivity_model_get_enabled(
	void)
{
	match_assert(THIS_FILE, 96, g_network_connectivity_model_globals.initialized);
	return network_globals.connectivity_model_enabled;
}

void network_connectivity_model_set_enabled(
	bool enabled)
{
	network_globals.connectivity_model_enabled = enabled;
}

e_network_connectivity_model_region network_connectivity_model_get_local_region(
	void)
{
	match_assert(THIS_FILE, 107, g_network_connectivity_model_globals.initialized);
	return g_network_connectivity_model_globals.local_region;
}

e_network_connectivity_model_connection network_connectivity_model_get_local_connection(
	void)
{
	match_assert(THIS_FILE, 113, g_network_connectivity_model_globals.initialized);
	return g_network_connectivity_model_globals.local_connection;
}

char const *network_connectivity_model_get_local_connection_string(
	void)
{
	match_assert(THIS_FILE, 119, g_network_connectivity_model_globals.initialized);
	return g_connection_string_table[g_network_connectivity_model_globals.local_connection];
}

long network_connectivity_model_get_local_upstream_bandwidth_bps(
	void)
{
	match_assert(THIS_FILE, 125, g_network_connectivity_model_globals.initialized);
	return g_connection_upstream_bps_table[g_network_connectivity_model_globals.local_connection] << 10;
}

long network_connectivity_model_get_local_downstream_bandwidth_bps(
	void)
{
	match_assert(THIS_FILE, 131, g_network_connectivity_model_globals.initialized);
	return g_connection_downstream_bps_table[g_network_connectivity_model_globals.local_connection] << 10;
}

e_online_nat_type network_connectivity_model_get_local_nat_type(
	void)
{
	match_assert(THIS_FILE, 137, g_network_connectivity_model_globals.initialized);
	return g_connection_nat_type_table[g_network_connectivity_model_globals.local_connection];
}

void network_connectivity_model_set_local_region(
	e_network_connectivity_model_region region)
{
	match_assert(THIS_FILE, 144, g_network_connectivity_model_globals.initialized);
	match_assert(THIS_FILE, 145, region>=0&&region<k_network_connectivity_model_region_count);
	g_network_connectivity_model_globals.local_region = region;
}

void network_connectivity_model_set_local_connection(
	e_network_connectivity_model_connection connection)
{
	match_assert(THIS_FILE, 151, g_network_connectivity_model_globals.initialized);
	match_assert(THIS_FILE, 152, connection>=0&&connection<k_network_connectivity_model_connection_count);
	g_network_connectivity_model_globals.local_connection = connection;
}

void network_connectivity_model_calculate_connectivity(
	e_network_connectivity_model_region region,
	e_network_connectivity_model_connection connection,
	long *latency_msec,
	long *upstream_bandwidth_kbps,
	long *downstream_bandwidth_kbps)
{
	match_assert(THIS_FILE, 158, g_network_connectivity_model_globals.initialized);
	match_assert(THIS_FILE, 159, connection>=0&&connection<k_network_connectivity_model_connection_count);
	match_assert(THIS_FILE, 160, region>=0&&region<k_network_connectivity_model_region_count);
	*latency_msec = g_connectivity_matrix[g_network_connectivity_model_globals.local_region][region];
	*upstream_bandwidth_kbps = g_connection_upstream_bps_table[connection];
	*downstream_bandwidth_kbps = g_connection_downstream_bps_table[connection];
}
