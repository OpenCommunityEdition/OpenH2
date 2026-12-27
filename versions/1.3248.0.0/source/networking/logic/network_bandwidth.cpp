#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "main/game_preferences.h"
#include "math/real_math.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_time.h"
#include "networking/session/network_observer.h"
#include "networking/transport/transport_qos.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\network_bandwidth.cpp"

enum
{
	k_network_bandwidth_maximum_samples_to_average_count = 128,
};

/* ---------- types */

struct s_network_bandwidth_globals
{
	bool initialized;
	c_network_observer *observer;
	s_bandwidth_configuration const *configuration;
	bool data_valid;
	s_network_bandwidth_persistent_data data;
	bool online_environment;
	bool tracking_bandwidth;
	unsigned long tracking_start_timestamp;
	bool estimate_based_on_measurement;
	long estimated_bps;
	long estimated_max_machine_count;
};

/* ---------- prototypes */

void network_bandwidth_update_estimate();
void network_bandwidth_read_stored_data();
void network_bandwidth_write_stored_data();

/* ---------- globals */

static s_network_bandwidth_globals network_bandwidth_globals;

/* ---------- public code */

long network_bandwidth_get_estimated_host_capacity_machines()
{
	match_assert(THIS_FILE, 117, network_bandwidth_globals.initialized);
	return network_bandwidth_globals.estimated_max_machine_count;
}

long network_bandwidth_get_estimated_bandwidth_bps(
	bool *out_measured_bandwidth)
{
	match_assert(THIS_FILE, 124, network_bandwidth_globals.initialized);
	if (out_measured_bandwidth != NULL)
	{
		*out_measured_bandwidth = network_bandwidth_globals.estimate_based_on_measurement;
	}
	return network_bandwidth_globals.estimated_bps;
}

void network_bandwidth_set_online_network_environment(
	bool online_environment)
{
	match_assert(THIS_FILE, 134, network_bandwidth_globals.observer);
	network_bandwidth_globals.observer->set_online_network_environment(online_environment);
	network_bandwidth_globals.online_environment = online_environment;
	network_bandwidth_update_estimate();
}

/* ---------- private code */

void network_bandwidth_read_stored_data()
{
	match_assert(THIS_FILE, 531, network_bandwidth_globals.initialized);

	if (!network_bandwidth_globals.data_valid)
	{
		global_preferences_get_bandwidth_persistent_data(&network_bandwidth_globals.data);
		network_bandwidth_globals.data_valid = true;
		NETWORK_EVENT(_network_event_level_message, (
			"logic:bandwidth: read persistent data: %d qos samples, %d bandwidth measurements",
			network_bandwidth_globals.data.qos_sample_count,
			network_bandwidth_globals.data.bandwidth_measurement_count));
		network_bandwidth_update_estimate();
	}
}

void network_bandwidth_write_stored_data()
{
	match_assert(THIS_FILE, 550, network_bandwidth_globals.initialized);
	match_assert(THIS_FILE, 551, network_bandwidth_globals.data_valid);
	global_preferences_set_bandwidth_persistent_data(&network_bandwidth_globals.data);
}
