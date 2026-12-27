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

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\network_bandwidth.cpp"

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

static void network_bandwidth_tracking_begin();
static void network_bandwidth_tracking_end();
static void network_bandwidth_update_estimate();
static void network_bandwidth_format_samples(char *buffer, long buffer_length, long sample_count, long const *sample_values);
static void network_bandwidth_read_stored_data();
static void network_bandwidth_write_stored_data();

/* ---------- globals */

static s_network_bandwidth_globals network_bandwidth_globals;

/* ---------- public code */

bool network_bandwidth_initialize(
	c_network_observer *observer,
	s_bandwidth_configuration const *configuration)
{
	match_assert(THIS_FILE, 57, observer);
	match_assert(THIS_FILE, 58, configuration);

	network_bandwidth_globals.observer = observer;
	network_bandwidth_globals.configuration = configuration;
	network_bandwidth_globals.online_environment = false;
	network_bandwidth_globals.estimate_based_on_measurement = false;
	network_bandwidth_globals.estimated_bps = NONE;
	network_bandwidth_globals.estimated_max_machine_count = k_network_maximum_players_per_session;
	network_bandwidth_globals.data_valid = false;
	csmemset(&network_bandwidth_globals.data, 0, sizeof(network_bandwidth_globals.data));
	network_bandwidth_globals.initialized = true;

	return true;
}

void network_bandwidth_dispose()
{
	network_bandwidth_globals.initialized = false;
}

void network_bandwidth_update()
{
	bool track_bandwidth = false;

	if (network_bandwidth_globals.online_environment
		&& game_in_progress()
		&& game_is_distributed()
		&& game_is_server())
	{
		track_bandwidth = true;
	}

	if (track_bandwidth && !network_bandwidth_globals.tracking_bandwidth)
	{
		network_bandwidth_tracking_begin();
	}
	else if (!track_bandwidth && network_bandwidth_globals.tracking_bandwidth)
	{
		network_bandwidth_tracking_end();
	}
}

long network_bandwidth_get_estimated_host_capacity_machines()
{
	match_assert(THIS_FILE, 116, network_bandwidth_globals.initialized);
	return network_bandwidth_globals.estimated_max_machine_count;
}

long network_bandwidth_get_estimated_bandwidth_bps(
	bool *out_measured_bandwidth)
{
	match_assert(THIS_FILE, 123, network_bandwidth_globals.initialized);
	if (out_measured_bandwidth != NULL)
	{
		*out_measured_bandwidth = network_bandwidth_globals.estimate_based_on_measurement;
	}
	return network_bandwidth_globals.estimated_bps;
}

void network_bandwidth_set_online_network_environment(
	bool online_environment)
{
	match_assert(THIS_FILE, 133, network_bandwidth_globals.observer);
	network_bandwidth_globals.observer->set_online_network_environment(online_environment);
	network_bandwidth_globals.online_environment = online_environment;
	network_bandwidth_update_estimate();
}

bool network_bandwidth_get_online_network_environment()
{
	return network_bandwidth_globals.online_environment;
}

void network_bandwidth_notify_live_service_qos_measurement(
	s_transport_qos_result const *qos_result)
{
	match_assert(THIS_FILE, 151, qos_result);
	match_assert(THIS_FILE, 152, network_bandwidth_globals.initialized);

	NETWORK_EVENT(_network_event_level_message, ("logic:bandwidth: record qos measurement (%d)", qos_result->bandwidth_upstream_bps));

	network_bandwidth_read_stored_data();
	match_assert(THIS_FILE, 158, network_bandwidth_globals.data_valid);

	if (network_bandwidth_globals.data.qos_sample_count >= k_network_bandwidth_stored_sample_count)
	{
		network_bandwidth_globals.data.qos_sample_count = k_network_bandwidth_stored_sample_count - 1;
		csmemmove(
			&network_bandwidth_globals.data.qos_sample_bps[0],
			&network_bandwidth_globals.data.qos_sample_bps[1],
			network_bandwidth_globals.data.qos_sample_count * sizeof(long));
	}

	match_assert(THIS_FILE, 170, network_bandwidth_globals.data.qos_sample_count<k_network_bandwidth_stored_sample_count);
	network_bandwidth_globals.data.qos_sample_bps[network_bandwidth_globals.data.qos_sample_count] = qos_result->bandwidth_upstream_bps;
	network_bandwidth_globals.data.qos_sample_count++;

	network_bandwidth_update_estimate();

	if (network_bandwidth_globals.estimate_based_on_measurement
		&& qos_result->bandwidth_upstream_bps > network_bandwidth_globals.estimated_bps + network_bandwidth_globals.configuration->bandwidth_dispute_threshold_bps)
	{
		network_bandwidth_globals.data.bandwidth_dispute_count++;
		NETWORK_EVENT(_network_event_level_message, (
			"logic:bandwidth: add bandwidth dispute (%d) due to qos (%d > estimate %d + %d)",
			network_bandwidth_globals.data.bandwidth_dispute_count,
			qos_result->bandwidth_upstream_bps,
			network_bandwidth_globals.estimated_bps,
			network_bandwidth_globals.configuration->bandwidth_dispute_threshold_bps));
		network_bandwidth_update_estimate();
	}

	network_bandwidth_write_stored_data();
}

long network_bandwidth_compute_average(
	long sample_count,
	long const *sample_values)
{
	match_assert(THIS_FILE, 207, sample_count>0 && sample_count<=k_network_bandwidth_maximum_samples_to_average_count);

	long good_samples[k_network_bandwidth_maximum_samples_to_average_count];
	long outlier_count = real_to_long_chop(static_cast<real>(sample_count) * network_bandwidth_globals.configuration->bandwidth_outlier_discard_fraction);
	long good_sample_count;
	long average_value;

	if (outlier_count > 0)
	{
		good_sample_count = 0;
		for (long sample_index = 0; sample_index < sample_count; sample_index++)
		{
			for (long insert_index = good_sample_count; insert_index >= 0; insert_index--)
			{
				if (insert_index > 0 && good_samples[insert_index - 1] > sample_values[sample_index])
				{
					good_samples[insert_index] = good_samples[insert_index - 1];
				}
				else
				{
					good_samples[insert_index] = sample_values[sample_index];
					break;
				}
			}
			good_sample_count++;
		}

		good_sample_count -= 2 * outlier_count;
		match_assert(THIS_FILE, 239, good_sample_count>0);
		csmemmove(good_samples, &good_samples[outlier_count], good_sample_count * sizeof(long));
	}
	else
	{
		csmemcpy(good_samples, sample_values, sample_count * sizeof(long));
		good_sample_count = sample_count;
	}

	{
		long value_sum = 0;
		for (long sample_index = 0; sample_index < good_sample_count; sample_index++)
		{
			value_sum += good_samples[sample_index];
		}

		match_assert(THIS_FILE, 259, good_sample_count>0);
		average_value = value_sum / good_sample_count;
	}

	return average_value;
}

/* ---------- private code */

static void network_bandwidth_tracking_begin()
{
	if (network_bandwidth_globals.initialized)
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:bandwidth: begin bandwidth tracking"));

		network_bandwidth_globals.observer->reset_bandwidth();
		network_bandwidth_globals.tracking_bandwidth = true;
		network_bandwidth_globals.tracking_start_timestamp = network_time_get();
	}
}

static void network_bandwidth_tracking_end()
{
	if (network_bandwidth_globals.tracking_bandwidth)
	{
		long bandwidth_successful_bps;
		real bandwidth_satiation_fraction;
		long bandwidth_unsafe_bps;

		if (network_bandwidth_globals.observer->get_bandwidth_results(
			&bandwidth_successful_bps,
			&bandwidth_satiation_fraction,
			&bandwidth_unsafe_bps))
		{
			long period_duration = network_time_since(network_bandwidth_globals.tracking_start_timestamp);
			bool record_bandwidth = period_duration >= network_bandwidth_globals.configuration->bandwidth_tracking_minimum_duration_msec;
			bool bandwidth_limiting = bandwidth_satiation_fraction < network_bandwidth_globals.configuration->bandwidth_tracking_maximum_satiation;

			NETWORK_EVENT(_network_event_level_message, (
				"logic:bandwidth: end bandwidth tracking (%d msec, good:%d[satiation %.2f %s] unsafe:%d) %s",
				period_duration,
				bandwidth_successful_bps,
				static_cast<double>(bandwidth_satiation_fraction),
				bandwidth_limiting ? "BW-LIMITING" : "BW-SATIATED",
				bandwidth_unsafe_bps,
				record_bandwidth ? "RECORD" : "DISCARD"));

			network_bandwidth_read_stored_data();
			match_assert(THIS_FILE, 307, network_bandwidth_globals.data_valid);

			if (record_bandwidth
				&& !bandwidth_limiting
				&& (bandwidth_successful_bps < network_bandwidth_globals.estimated_bps
					|| bandwidth_unsafe_bps < network_bandwidth_globals.estimated_bps))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"logic:bandwidth: discarding satiated bandwidth measurement as detrimental (%d/%d < %d bps)",
					bandwidth_successful_bps,
					bandwidth_unsafe_bps,
					network_bandwidth_globals.estimated_bps));
				record_bandwidth = false;
			}

			if (record_bandwidth)
			{
				if (network_bandwidth_globals.data.bandwidth_measurement_count >= k_network_bandwidth_stored_sample_count)
				{
					network_bandwidth_globals.data.bandwidth_measurement_count = k_network_bandwidth_stored_sample_count - 1;
					csmemmove(
						&network_bandwidth_globals.data.bandwidth_measurement_successful_bps[0],
						&network_bandwidth_globals.data.bandwidth_measurement_successful_bps[1],
						network_bandwidth_globals.data.bandwidth_measurement_count * sizeof(long));
					csmemmove(
						&network_bandwidth_globals.data.bandwidth_measurement_unsafe_bps[0],
						&network_bandwidth_globals.data.bandwidth_measurement_unsafe_bps[1],
						network_bandwidth_globals.data.bandwidth_measurement_count * sizeof(long));
				}

				match_assert(THIS_FILE, 347, network_bandwidth_globals.data.bandwidth_measurement_count<k_network_bandwidth_stored_sample_count);
				network_bandwidth_globals.data.bandwidth_measurement_successful_bps[network_bandwidth_globals.data.bandwidth_measurement_count] = bandwidth_successful_bps;
				network_bandwidth_globals.data.bandwidth_measurement_unsafe_bps[network_bandwidth_globals.data.bandwidth_measurement_count] = bandwidth_unsafe_bps;
				network_bandwidth_globals.data.bandwidth_measurement_count++;
				network_bandwidth_globals.data.bandwidth_dispute_count = 0;

				NETWORK_EVENT(_network_event_level_message, (
					"logic:bandwidth: clearing bandwidth dispute count due to measurement (now %d)",
					network_bandwidth_globals.data.bandwidth_measurement_count));

				network_bandwidth_write_stored_data();
				network_bandwidth_update_estimate();
			}
		}

		network_bandwidth_globals.observer->reset_bandwidth();
		network_bandwidth_globals.tracking_bandwidth = false;
	}
}

static void network_bandwidth_update_estimate()
{
	long max_machine_count = k_network_maximum_players_per_session;
	long bandwidth_bps = NONE;
	bool bandwidth_based_on_measurement = false;

	network_bandwidth_read_stored_data();
	match_assert(THIS_FILE, 385, network_bandwidth_globals.data_valid);

	if (network_bandwidth_globals.online_environment)
	{
		long successful_bps = 0;
		long unsafe_bps = 0;
		long qos_bps = 0;

		if (network_bandwidth_globals.data.bandwidth_measurement_count >= network_bandwidth_globals.configuration->bandwidth_minimum_measurement_count)
		{
			successful_bps = network_bandwidth_compute_average(
				network_bandwidth_globals.data.bandwidth_measurement_count,
				network_bandwidth_globals.data.bandwidth_measurement_successful_bps);
			unsafe_bps = network_bandwidth_compute_average(
				network_bandwidth_globals.data.bandwidth_measurement_count,
				network_bandwidth_globals.data.bandwidth_measurement_unsafe_bps);
		}

		if (network_bandwidth_globals.data.qos_sample_count > 0)
		{
			qos_bps = network_bandwidth_compute_average(
				network_bandwidth_globals.data.qos_sample_count,
				network_bandwidth_globals.data.qos_sample_bps);
		}

		if (successful_bps > 0)
		{
			char good_string[256];
			char unsafe_string[256];

			bandwidth_bps = MIN(successful_bps, unsafe_bps - network_bandwidth_globals.configuration->bandwidth_safety_margin_bps);
			bandwidth_bps = MAX(bandwidth_bps, network_bandwidth_globals.configuration->bandwidth_minimum_known_good_bps);
			bandwidth_based_on_measurement = true;

			network_bandwidth_format_samples(
				good_string,
				sizeof(good_string),
				network_bandwidth_globals.data.bandwidth_measurement_count,
				network_bandwidth_globals.data.bandwidth_measurement_successful_bps);
			network_bandwidth_format_samples(
				unsafe_string,
				sizeof(unsafe_string),
				network_bandwidth_globals.data.bandwidth_measurement_count,
				network_bandwidth_globals.data.bandwidth_measurement_unsafe_bps);

			NETWORK_EVENT(_network_event_level_message, (
				"logic:bandwidth: estimating from %d measurements (good: %d [%s] unsafe: %d [%s]) -> %d",
				network_bandwidth_globals.data.bandwidth_measurement_count,
				successful_bps,
				good_string,
				unsafe_bps,
				unsafe_string,
				bandwidth_bps));

			if (qos_bps > bandwidth_bps
				&& network_bandwidth_globals.data.bandwidth_dispute_count > network_bandwidth_globals.configuration->bandwidth_dispute_minimum_count)
			{
				long dispute_increment_count = network_bandwidth_globals.data.bandwidth_dispute_count - network_bandwidth_globals.configuration->bandwidth_dispute_minimum_count;
				long disputed_bps = bandwidth_bps + dispute_increment_count * network_bandwidth_globals.configuration->bandwidth_dispute_increase_bps;
				disputed_bps = MIN(disputed_bps, qos_bps);

				NETWORK_EVENT(_network_event_level_message, (
					"logic:bandwidth: disputing bandwidth (%d events): %d + %d*%d -> %d (qos %d)",
					network_bandwidth_globals.data.bandwidth_dispute_count,
					bandwidth_bps,
					dispute_increment_count,
					network_bandwidth_globals.configuration->bandwidth_dispute_increase_bps,
					disputed_bps,
					qos_bps));

				bandwidth_bps = disputed_bps;
			}
		}
		else if (qos_bps > 0)
		{
			char qos_string[256];

			bandwidth_bps = MAX(qos_bps, network_bandwidth_globals.configuration->bandwidth_minimum_known_good_bps);
			network_bandwidth_format_samples(
				qos_string,
				sizeof(qos_string),
				network_bandwidth_globals.data.qos_sample_count,
				network_bandwidth_globals.data.qos_sample_bps);

			NETWORK_EVENT(_network_event_level_message, (
				"logic:bandwidth: estimating from %d qos results (up: %d [%s]) -> %d",
				network_bandwidth_globals.data.qos_sample_count,
				qos_bps,
				qos_string,
				bandwidth_bps));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("logic:bandwidth: no bandwidth estimate available"));
		}
	}

	if (bandwidth_bps != NONE)
	{
		max_machine_count = 0;
		for (long machine_num = k_network_maximum_players_per_session; machine_num > 0; machine_num--)
		{
			if (bandwidth_bps >= g_network_configuration.bandwidth.upstream_bandwidth_requirement_bps[machine_num])
			{
				max_machine_count = machine_num;
				break;
			}
		}
		match_assert(THIS_FILE, 487, max_machine_count>=1);
	}

	network_bandwidth_globals.estimated_bps = bandwidth_bps;
	network_bandwidth_globals.estimate_based_on_measurement = bandwidth_based_on_measurement;
	network_bandwidth_globals.estimated_max_machine_count = max_machine_count;
	network_bandwidth_globals.observer->set_estimated_bandwidth(
		network_bandwidth_globals.estimated_bps,
		network_bandwidth_globals.estimate_based_on_measurement);
}

static void network_bandwidth_format_samples(
	char *buffer,
	long buffer_length,
	long sample_count,
	long const *sample_values)
{
	csstrnzcpy(buffer, "", buffer_length);
	for (long sample_index = 0; sample_index < sample_count; sample_index++)
	{
		csnzappendf(buffer, buffer_length, "%d", sample_values[sample_index]);
		if (sample_index < sample_count - 1)
		{
			csstrnzcat(buffer, "/", buffer_length);
		}
	}
}

static void network_bandwidth_read_stored_data()
{
	match_assert(THIS_FILE, 528, network_bandwidth_globals.initialized);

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

static void network_bandwidth_write_stored_data()
{
	match_assert(THIS_FILE, 547, network_bandwidth_globals.initialized);
	match_assert(THIS_FILE, 548, network_bandwidth_globals.data_valid);
	global_preferences_set_bandwidth_persistent_data(&network_bandwidth_globals.data);
}
