#ifndef __NETWORK_BANDWIDTH_H__
#define __NETWORK_BANDWIDTH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_network_bandwidth_stored_sample_count = 8
};

/* ---------- forward declarations */

class c_network_observer;
struct s_bandwidth_configuration;
struct s_transport_qos_result;

/* ---------- types */

struct s_network_bandwidth_persistent_data
{
	long qos_sample_count;
	long qos_sample_bps[k_network_bandwidth_stored_sample_count];
	long bandwidth_measurement_count;
	long bandwidth_measurement_successful_bps[k_network_bandwidth_stored_sample_count];
	long bandwidth_measurement_unsafe_bps[k_network_bandwidth_stored_sample_count];
	long bandwidth_dispute_count;
};

/* ---------- prototypes */

void network_bandwidth_notify_live_service_qos_measurement(s_transport_qos_result const *qos_result);
bool network_bandwidth_get_online_network_environment();
long network_bandwidth_get_estimated_bandwidth_bps(bool *out_measured_bandwidth);
long network_bandwidth_get_estimated_host_capacity_machines();
long network_bandwidth_compute_average(long sample_count, long const *sample_values);
bool network_bandwidth_initialize(c_network_observer *observer, s_bandwidth_configuration const *configuration);
void network_bandwidth_dispose();
void network_bandwidth_update();
void network_bandwidth_set_online_network_environment(bool online_environment);

#endif // __NETWORK_BANDWIDTH_H__
