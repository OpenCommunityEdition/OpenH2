#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/sort.h"
#include "math/real_math.h"
#include "shell/shell.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_link.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_connect.h"
#include "networking/network_configuration.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"
#include "networking/online/voice_xbox.h"
#include "networking/session/network_observer.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"

#include <float.h>

/* ---------- constants */

static real const k_network_observer_unlimited_packet_rate = -1.0f;

enum
{
	k_network_channel_minimum_payload_bytes = 48
};

enum e_stream_growth_result
{
	_stream_growth_result_success = 0,
	_stream_growth_result_failed,
	_stream_growth_result_congested,
	k_stream_growth_result_count
};

/* ---------- macros */

#undef memcmp
#undef memcpy
#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\session\\network_observer.cpp"

/* ---------- prototypes */

bool stream_expansion_compare_candidates(long candidate1_index, long candidate2_index, void const *context);

/* ---------- globals */

extern long g_network_port_channel;

static inline long observer_round(real x)
{
	return x >= 0.0f ? (long)(x + 0.5f) : (long)(x - 0.5f);
}

char const *g_owner_type_strings[k_network_observer_owner_count] =
{
	"squad one",
	"squad two",
	"simulation",
};

char const *g_observer_state_strings[k_observer_state_count] =
{
	"none",
	"dead",
	"idle",
	"securing",
	"waiting",
	"ready",
	"connecting",
	"connected",
	"reconnecting",
	"disconnected",
};

char const *g_observer_brief_state_strings[k_observer_state_count] =
{
	"none",
	"dead",
	"idle",
	"secr",
	"wait",
	"-rdy",
	"c/ng",
	"c/ed",
	"reco",
	"disc",
};

char const *g_expansion_state_strings[k_observer_stream_expansion_state_count] =
{
	"cautious",
	"open",
	"growing",
	"accepted",
};

char const *g_observer_brief_expansion_state_strings[k_observer_stream_expansion_state_count + 1] =
{
	"caut",
	"open",
	"grow",
	"acce",
	NULL,
};

/* ---------- code */

bool c_network_observer::initialize_observer(
	c_network_link *link,
	c_network_message_type_collection *message_types,
	c_network_message_gateway *message_gateway,
	s_observer_configuration const *configuration)
{
	match_assert(THIS_FILE, 108, link);
	match_assert(THIS_FILE, 109, message_types);
	match_assert(THIS_FILE, 110, configuration);
	match_assert(THIS_FILE, 111, m_link==NULL);
	match_assert(THIS_FILE, 112, m_message_types==NULL);
	match_assert(THIS_FILE, 113, m_configuration==NULL);

	m_link = link;
	m_message_types = message_types;
	m_message_gateway = message_gateway;
	m_configuration = configuration;

	memset(m_owners, 0, sizeof(m_owners));
	m_bandwidth_statistics.initialize(m_configuration->bandwidth_interval);
	m_stream_period_restart_flag = true;
	m_stream_period_restart_abort_expansion_flag = false;
	m_stream_period_restart_record_congestion_flag = false;
	m_stream_period_start_timestamp = NONE;
	m_stream_expansion_timestamp = network_time_get();
	m_stream_congestion_offender_timestamp = network_time_get();

	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		clear_observer(observer_index);
	}

	set_online_network_environment(false);
	return true;
}

void c_network_observer::destroy_observer()
{
	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		if (m_channel_observers[observer_index].state != _observer_state_none)
		{
			release_observer(observer_index);
		}
	}

	memset(m_owners, 0, sizeof(m_owners));
	m_configuration = NULL;
	m_message_types = NULL;
	m_link = NULL;
}

void c_network_observer::register_owner(
	e_network_observer_owner owner_type,
	c_network_channel_owner *owner)
{
	match_assert(THIS_FILE, 179, owner);
	match_assert(THIS_FILE, 180, owner_type>=0 && owner_type<k_network_observer_owner_count);
	match_assert(THIS_FILE, 183, m_owners[owner_type].owner==NULL);

	m_owners[owner_type].owner = owner;
	m_owners[owner_type].secure_key_slot = NONE;
	m_owners[owner_type].address_platform = NONE;
}

void c_network_observer::set_owner_secure_key(
	e_network_observer_owner owner_type,
	long secure_key_slot,
	long address_platform,
	s_transport_secure_identifier const *key_id,
	s_transport_secure_key const *key)
{
	match_assert(THIS_FILE, 200, owner_type>=0 && owner_type<k_network_observer_owner_count);
	match_assert(THIS_FILE, 202, m_owners[owner_type].owner!=NULL);

	if (secure_key_slot != NONE)
	{
		match_assert(THIS_FILE, 205, address_platform!=NONE);
		match_assert(THIS_FILE, 206, key_id!=NULL);
		match_assert(THIS_FILE, 207, key!=NULL);

		m_owners[owner_type].secure_key_slot = secure_key_slot;
		m_owners[owner_type].address_platform = address_platform;
		m_owners[owner_type].key_id = *key_id;
		m_owners[owner_type].key = *key;
	}
	else
	{
		match_assert(THIS_FILE, 216, address_platform==NONE);
		match_assert(THIS_FILE, 217, key_id==NULL);
		match_assert(THIS_FILE, 218, key==NULL);

		m_owners[owner_type].secure_key_slot = NONE;
	}
}

void c_network_observer::deregister_owner(
	e_network_observer_owner owner_type,
	c_network_channel_owner *owner)
{
	match_assert(THIS_FILE, 230, owner);
	match_assert(THIS_FILE, 231, owner_type>=0 && owner_type<k_network_observer_owner_count);
	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		if (m_channel_observers[observer_index].state != _observer_state_none)
		{
			match_assert(THIS_FILE, 244, !TEST_BIT(m_channel_observers[observer_index].owner_flags, owner_type));
		}
	}

	match_assert(THIS_FILE, 251, m_owners[owner_type].owner==owner);

	m_owners[owner_type].owner = NULL;
}

void c_network_observer::set_online_network_environment(
	bool online_environment)
{
	m_online_network_environment = online_environment;
}

void c_network_observer::set_estimated_bandwidth(
	long bandwidth_estimate_bps,
	bool bandwidth_based_on_measurement)
{
	if (bandwidth_estimate_bps == NONE)
	{
		m_bandwidth_estimated_bps = k_network_observer_unlimited_bandwidth_bps;
		m_bandwidth_estimate_reliable = true;
	}
	else
	{
		m_bandwidth_estimated_bps = PIN(bandwidth_estimate_bps, m_configuration->minimum_bandwidth_bps, k_network_observer_unlimited_bandwidth_bps);
		m_bandwidth_estimate_reliable = bandwidth_based_on_measurement;
	}

	reset_bandwidth();
	update_voice_channel_count();
}

void c_network_observer::reset_bandwidth()
{
	m_bandwidth_known_good_kbps = m_configuration->bandwidth_known_good_minimum_kbps;
	m_bandwidth_known_bad_kbps = k_network_observer_unlimited_bandwidth_bps / 1024;
	m_bandwidth_maximum_throughput_bps = NONE;
	m_bandwidth_congestion_bps = NONE;
	m_bandwidth_satiation_timestamp = NONE;
	m_bandwidth_satiation_setting = false;
	memset(m_bandwidth_satiation_count, 0, sizeof(m_bandwidth_satiation_count));
	m_bandwidth_statistics.reset();

	m_bandwidth_target_kbps = (m_bandwidth_estimated_bps / 1024) - m_configuration->bandwidth_initial_backoff_kbps;
	m_bandwidth_target_kbps = MAX(m_bandwidth_target_kbps, m_bandwidth_known_good_kbps);

	m_bandwidth_adjust_timestamp = network_time_get();
	m_bandwidth_flood_backoff_timestamp = network_time_get();
	m_bandwidth_clear_check_count = 0;
	m_bandwidth_flood_check_count = 0;
	m_allocated_packet_rate_limiting = false;
	m_allocated_observer_count = 0;
	m_allocated_bandwidth_bps = 0;
	m_allocated_rate_authority = 0.0f;
	m_allocated_rate_client = 0.0f;
	m_stream_expansion_timestamp = NONE;
	m_stream_congestion_offender_timestamp = NONE;
	m_stream_period_start_timestamp = NONE;
	m_stream_period_restart_flag = true;
	m_stream_reset_timestamp = network_time_get();

	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none)
		{
			if (observer->stream.active)
			{
				stream_dispose(observer_index);
			}

			memset(observer->bandwidth_event_counters, 0, sizeof(observer->bandwidth_event_counters));
		}
	}
}

bool c_network_observer::get_bandwidth_results(
	long *bandwidth_successful_bps,
	real *bandwidth_satiation_fraction,
	long *bandwidth_unsafe_bps) const
{
	bool results_available = false;

	match_assert(THIS_FILE, 363, bandwidth_successful_bps);
	match_assert(THIS_FILE, 364, bandwidth_satiation_fraction);
	match_assert(THIS_FILE, 365, bandwidth_unsafe_bps);

	if (m_bandwidth_maximum_throughput_bps != NONE &&
		m_bandwidth_congestion_bps != NONE &&
		m_bandwidth_satiation_count[0] + m_bandwidth_satiation_count[1] > 0)
	{
		real satiation_fraction = ((real)m_bandwidth_satiation_count[1]) / (real)(m_bandwidth_satiation_count[0] + m_bandwidth_satiation_count[1]);
		*bandwidth_successful_bps = m_bandwidth_maximum_throughput_bps;
		*bandwidth_satiation_fraction = satiation_fraction;
		*bandwidth_unsafe_bps = m_bandwidth_congestion_bps;
		results_available = true;
	}

	NETWORK_EVENT(_network_event_level_message, (
		"networking:observer:bandwidth: %s bandwidth results: throughput %dbps congestion %dbps recorded satiation %d/%d",
		results_available ? "REPORTING" : "NOT REPORTING",
		m_bandwidth_maximum_throughput_bps,
		m_bandwidth_congestion_bps,
		m_bandwidth_satiation_count[0],
		m_bandwidth_satiation_count[1]));

	return results_available;
}

long c_network_observer::observer_channel_request(
	e_network_observer_owner owner_type,
	s_transport_secure_address const *remote_secure_address)
{
	match_assert(THIS_FILE, 392, owner_type>=0 && owner_type<k_network_observer_owner_count);
	return allocate_observer(owner_type, remote_secure_address);
}

void c_network_observer::observer_channel_get_secure_address(
	e_network_observer_owner owner_type,
	long observer_index,
	s_transport_secure_address *secure_address) const
{
	s_channel_observer const *observer = get_observer(owner_type, observer_index);
	match_assert(THIS_FILE, 405, secure_address);
	*secure_address = observer->remote_secure_address;
}

long c_network_observer::observer_channel_get_network_channel(
	e_network_observer_owner owner_type,
	long observer_index) const
{
	s_channel_observer const *observer = get_observer(owner_type, observer_index);
	return observer->network_channel_index;
}

void c_network_observer::observer_channel_get_bandwidth_events(
	e_network_observer_owner owner_type,
	long observer_index,
	long bandwidth_event_type_count,
	long *bandwidth_event_counters) const
{
	s_channel_observer const *observer = get_observer(owner_type, observer_index);

	match_assert(THIS_FILE, 430, bandwidth_event_type_count==NUMBEROF(observer->bandwidth_event_counters));
	match_assert(THIS_FILE, 431, bandwidth_event_counters);

	memcpy(bandwidth_event_counters, observer->bandwidth_event_counters, sizeof(observer->bandwidth_event_counters));
}

long c_network_observer::observer_channel_find_by_network_channel(
	e_network_observer_owner owner_type,
	long channel_index) const
{
	long test_observer_index = NONE;

	match_assert(THIS_FILE, 446, owner_type>=0 && owner_type<k_network_observer_owner_count);
	match_assert(THIS_FILE, 447, channel_index!=NONE);

	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		s_channel_observer const *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none &&
			observer->network_channel_index == channel_index &&
			TEST_BIT(observer->owner_flags, owner_type))
		{
			test_observer_index = observer_index;
			break;
		}
	}

	return test_observer_index;
}

long c_network_observer::observer_channel_find_by_machine_identifier(
	e_network_observer_owner owner_type,
	s_transport_unique_identifier const *remote_identifier) const
{
	long test_observer_index = NONE;

	match_assert(THIS_FILE, 474, owner_type>=0 && owner_type<k_network_observer_owner_count);
	match_assert(THIS_FILE, 475, remote_identifier);

	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		s_channel_observer const *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none && TEST_BIT(observer->owner_flags, owner_type))
		{
			s_transport_unique_identifier observer_identifier;
			transport_secure_address_extract_identifier(&observer->remote_secure_address, &observer_identifier);
			if (memcmp(remote_identifier, &observer_identifier, sizeof(observer_identifier)) == 0)
			{
				test_observer_index = observer_index;
				break;
			}
		}
	}

	return test_observer_index;
}

bool c_network_observer::owns_network_channel(
	long channel_index) const
{
	long observer_index = find_observer_by_channel(channel_index);
	return observer_index != NONE;
}

void c_network_observer::observer_channel_release(
	e_network_observer_owner owner_type,
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 516, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 517, owner_type>=0 && owner_type<k_network_observer_owner_count);
	match_assert(THIS_FILE, 520, TEST_BIT(observer->owner_flags, owner_type));

	SET_BIT(observer->owner_flags, owner_type, false);
}

void c_network_observer::monitor()
{
	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		if (update_observer_existence(observer_index))
		{
			update_observer_secure_state(observer_index);
			update_observer_connection_state(observer_index);
			update_observer_connection_initiation(observer_index);
			update_observer_timeout(observer_index);
			update_observer_qos(observer_index);
		}
	}

	adjust_bandwidth();
	stream_update();
	update_voice_repeater_use();
}

long c_network_observer::observer_channel_iterate(
	e_network_observer_owner owner_type,
	long observer_index) const
{
	long result_index = NONE;

	long test_observer_index = (observer_index == NONE ? 0 : observer_index + 1);
	while (test_observer_index < k_network_maximum_observers)
	{
		if (m_channel_observers[test_observer_index].state != _observer_state_none && TEST_BIT(m_channel_observers[test_observer_index].owner_flags, owner_type))
		{
			result_index = test_observer_index;
			break;
		}
		test_observer_index++;
	}

	return result_index;
}

void c_network_observer::observer_channel_reset(
	e_network_observer_owner owner_type,
	long observer_index)
{
	s_channel_observer *observer = get_observer(owner_type, observer_index);

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (!channel->closed())
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:connect: closing channel '%s' due to observer reset",
				channel->get_name()));
			channel->close(_network_channel_reason_observer_reset);
		}
	}
}

void c_network_observer::observer_channel_send_message(
	e_network_observer_owner owner_type,
	long observer_index,
	bool out_of_band,
	long message_type,
	long message_size,
	void const *message_payload)
{
	s_channel_observer *observer = get_observer(owner_type, observer_index);

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);

		if (out_of_band)
		{
			transport_address remote_address;
			bool remote_address_valid = false;
			long key_slot;
			s_transport_secure_identifier key_identifier;
			s_transport_secure_key key;

			if (transport_address_valid(&observer->secure_connection_address))
			{
				remote_address = observer->secure_connection_address;
				remote_address_valid = true;
			}
			else
			{
				remote_address_valid = build_secure_connection(
					owner_type,
					&observer->remote_secure_address,
					&key_slot,
					&key_identifier,
					&key,
					&remote_address);
			}

			if (remote_address_valid)
			{
				m_message_gateway->send_message_directed(&remote_address, message_type, message_size, message_payload);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"networking:observer: discarding %s message '%s' out-of-band to '%s', unable to build remote address",
					get_owner_type_string(owner_type),
					m_message_types->get_message_type_name(message_type),
					channel->get_name()));
			}
		}
		else if (!channel->closed())
		{
			unsigned __int64 const message_mask = FLAG_64(message_type);
			if (observer->message_backlog_mask & message_mask)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:observer:backlog: backlog cleared for %s message '%s' over channel '%s'",
					get_owner_type_string(owner_type),
					m_message_types->get_message_type_name(message_type),
					channel->get_name()));
				observer->message_backlog_mask &= ~message_mask;
			}

			channel->send_message(message_type, message_size, message_payload);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:observer: discarding %s message '%s' over closed channel '%s'",
				get_owner_type_string(owner_type),
				m_message_types->get_message_type_name(message_type),
				channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:observer: discarding %s message '%s' due to no channel to '%s'",
			get_owner_type_string(owner_type),
			m_message_types->get_message_type_name(message_type),
			transport_secure_address_get_string(&observer->remote_secure_address)));
	}
}

void c_network_observer::observer_channel_set_remote_host_name(
	e_network_observer_owner owner_type,
	long observer_index,
	char const *remote_host_name)
{
	s_channel_observer *observer = get_observer(owner_type, observer_index);
	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		channel->set_remote_host_name(remote_host_name);
	}
}

bool c_network_observer::channel_should_send_packet(
	long channel_index,
	bool immediate_data_available,
	bool delay_safe_data_available,
	bool data_requires_acknowledgement,
	bool *out_send_sequenced_packet,
	bool *out_force_fill_packet,
	long *out_game_data_size_bytes,
	long *out_voice_data_size_bytes,
	long voice_data_buffer_size,
	void *voice_data_buffer)
{
	long observer_index = find_observer_by_channel(channel_index);
	bool send_packet = false;

	match_assert(THIS_FILE, 720, out_send_sequenced_packet);
	match_assert(THIS_FILE, 721, out_force_fill_packet);
	match_assert(THIS_FILE, 722, out_game_data_size_bytes);
	match_assert(THIS_FILE, 723, out_voice_data_size_bytes);

	if (observer_index != NONE)
	{
		s_channel_observer *observer;
		c_network_channel *channel = network_channel_get(channel_index);
		bool force_fill_packet = false;
		long desired_packet_size = NONE;
		long desired_packet_data_size = NONE;
		bool require_heartbeat = false;

		match_assert(THIS_FILE, 736, observer_index>=0 && observer_index<k_network_maximum_observers);
		observer = &m_channel_observers[observer_index];

		if (observer_desires_heartbeat(observer_index))
		{
			delay_safe_data_available = true;
			data_requires_acknowledgement = true;
			require_heartbeat = true;
		}

		long voice_available_bytes;
		bool voice_available = voice_data_available(observer_index, false, &voice_available_bytes);

		{
			unsigned long current_timestamp = network_time_get();
			__int64 current_absolute_time = network_absolute_time_get();
			long slot_duration = NONE;

			long time_rate_per_second;
			bool streaming_data_available = (channel->simulation_attached() || voice_available) && !require_heartbeat;
			bool saturate_stream = false;
			long overhead_bytes = transport_get_packet_overhead(_transport_type_vdp);
			real packet_rate = k_network_observer_unlimited_packet_rate;
			long packet_window_size_bytes = NONE;
			long bandwidth_stream_bps = NONE;

			if (observer->stream.active && !require_heartbeat)
			{
				if (observer->stream.is_load_bearing && observer->stream.expansion_state == _observer_stream_expansion_state_growing)
				{
					saturate_stream = true;
					streaming_data_available = true;
				}
				else if (observer->stream.is_simulation)
				{
					saturate_stream = true;
				}
			}

			if (require_heartbeat)
			{
			}
			else if (streaming_data_available)
			{
				if (network_globals.packet_rate_unlimited)
				{
				}
				else if (channel->simulation_is_authority() && (real)network_globals.packet_rate_authority > 0.0f)
				{
					packet_rate = (real)network_globals.packet_rate_authority;
				}
				else if (!channel->simulation_is_authority() && (real)network_globals.packet_rate_client > 0.0f)
				{
					packet_rate = (real)network_globals.packet_rate_client;
				}
				else if (observer->stream.active)
				{
					packet_rate = observer->stream.current_packet_rate;
				}
				else if (channel->simulation_attached())
				{
					packet_rate = observer->target_packet_rate;
				}
				else if (voice_available)
				{
					packet_rate = g_network_configuration.observer.voice_maximum_packet_rate;
				}
				else
				{
					match_unreachable(THIS_FILE, 830);
				}
			}
			else if (immediate_data_available)
			{
			}
			else if (delay_safe_data_available)
			{
				packet_rate = 4.0f;
			}
			else
			{
				packet_rate = 0.0f;
			}

			if (channel->connected() && !require_heartbeat)
			{
				long safety_range = channel->get_connection_safe_sequence_range();
				long safety_range_remaining = channel->get_connection_safe_sequence_range_remaining();
				match_assert(THIS_FILE, 861, safety_range>0);

				real safety_amount = (real)safety_range_remaining / ((real)safety_range * m_configuration->safety_window_threshold);
				if (safety_amount < 1.0f)
				{
					real safe_packet_interval = m_configuration->safety_packet_interval +
						(1.0f - safety_amount) * (m_configuration->safety_packet_maximum_interval - m_configuration->safety_packet_interval);
					match_assert(THIS_FILE, 871, safe_packet_interval>0.0f);

					if (packet_rate > 0.0f && packet_rate < 1.0f / safe_packet_interval)
					{
					}
					else
					{
						packet_rate = 1.0f / safe_packet_interval;
					}
				}
			}

			if (streaming_data_available)
			{
				match_assert(THIS_FILE, 894, !require_heartbeat);
				if (network_globals.bandwidth_unlimited)
				{
				}
				else if (network_globals.bandwidth_allocation_per_channel > 0)
				{
					bandwidth_stream_bps = network_globals.bandwidth_allocation_per_channel * 1024;
				}
				else if (observer->stream.active)
				{
					bandwidth_stream_bps = observer->stream.current_bandwidth_bps;
				}
				else
				{
					bandwidth_stream_bps = observer->target_bandwidth_bps;
				}
			}

			if (streaming_data_available)
			{
				match_assert(THIS_FILE, 929, !require_heartbeat);
				if (network_globals.packet_window_unlimited)
				{
				}
				else if (network_globals.packet_window_size_bytes > 0)
				{
					packet_window_size_bytes = network_globals.packet_window_size_bytes;
				}
				else if (observer->stream.active)
				{
					packet_window_size_bytes = observer->stream.current_window_size_bytes;
				}
				else
				{
					packet_window_size_bytes = observer->target_packet_window_bytes;
				}
			}

			if (streaming_data_available)
			{
				data_requires_acknowledgement = true;
			}

			long time_since_last_slot;
			if (network_globals.disable_absolute_time)
			{
				time_since_last_slot = network_time_difference_msec(observer->last_packet_slot_timestamp, current_timestamp);
				time_rate_per_second = 1000;
			}
			else
			{
				time_since_last_slot = (long)(current_absolute_time - observer->last_packet_slot_absolute_time);
				time_rate_per_second = network_absolute_time_get_rate();
			}

			if (time_since_last_slot < 0)
			{
				observer->last_packet_slot_absolute_time = current_absolute_time;
				observer->last_packet_slot_timestamp = current_timestamp;
				time_since_last_slot = 0;
			}

			bool time_to_send_packet;
			if (packet_rate > 0.0f)
			{
				slot_duration = observer_round((real)time_rate_per_second / packet_rate);
				time_to_send_packet = (time_since_last_slot >= slot_duration);
			}
			else if (packet_rate == 0.0f)
			{
				time_to_send_packet = false;
			}
			else
			{
				time_to_send_packet = true;
			}

			if (time_to_send_packet && bandwidth_stream_bps >= 0)
			{
				match_assert(THIS_FILE, 1015, !require_heartbeat);
				long bits_available = (bandwidth_stream_bps * time_since_last_slot) / time_rate_per_second;
				desired_packet_size = bits_available / 8;
				desired_packet_data_size = desired_packet_size - overhead_bytes;
				if (desired_packet_data_size < k_network_channel_minimum_payload_bytes)
				{
					time_to_send_packet = false;
				}
			}

			if (time_to_send_packet && slot_duration >= 0)
			{
				match_assert(THIS_FILE, 1043, !require_heartbeat);
				observer->last_packet_slot_timestamp = current_timestamp;
				observer->last_packet_slot_absolute_time += slot_duration;
				if (observer->last_packet_slot_absolute_time + slot_duration > current_absolute_time)
				{
				}
				else
				{
					observer->last_packet_slot_absolute_time = current_absolute_time;
				}
			}

			if (time_to_send_packet)
			{
				send_packet = true;
				if (saturate_stream)
				{
					force_fill_packet = true;
				}

				if (packet_window_size_bytes >= 0 && desired_packet_size >= 0)
				{
					long current_window_bytes = channel->get_connection_window_size_bytes();
					long current_window_packets = channel->get_connection_window_size_packets();
					if (current_window_packets > 0 && current_window_bytes + desired_packet_size > packet_window_size_bytes)
					{
						long allowed_packet_size = packet_window_size_bytes - current_window_bytes;
						long allowed_packet_data_size = allowed_packet_size - overhead_bytes;
						long average_size_bytes = current_window_bytes / current_window_packets;
						match_assert(THIS_FILE, 1096, average_size_bytes>0);

						if (allowed_packet_size < average_size_bytes)
						{
							send_packet = false;
						}
						else if (allowed_packet_data_size < k_network_channel_minimum_payload_bytes)
						{
							send_packet = false;
						}
						else
						{
							desired_packet_size = allowed_packet_size;
							desired_packet_data_size = allowed_packet_data_size;
						}

						if (observer->stream.active)
						{
							stream_packet_window_restricted(observer_index);
						}
					}
				}
			}
		}

		match_assert(THIS_FILE, 1130, !require_heartbeat || send_packet);

		if (send_packet)
		{
			long voice_data_bytes;
			if (voice_available)
			{
				long voice_packet_bytes;
				real voice_fraction = 1.0f;
				if (immediate_data_available)
				{
					if (channel->simulation_attached())
					{
						if (channel->simulation_is_authority())
						{
							voice_fraction = m_configuration->voice_fraction_authority;
						}
						else
						{
							voice_fraction = m_configuration->voice_fraction_client;
						}
					}
					else
					{
						voice_fraction = m_configuration->voice_fraction_non_simulation;
					}
				}

				if (desired_packet_data_size >= 0)
				{
					voice_packet_bytes = observer_round((real)desired_packet_data_size * voice_fraction);
				}
				else
				{
					voice_packet_bytes = k_network_link_maximum_voice_data_size;
				}
				voice_packet_bytes = MIN(voice_packet_bytes, voice_data_buffer_size);

				if (observer->stream.active && voice_packet_bytes < voice_available_bytes)
				{
					stream_packet_bandwidth_restricted(observer_index);
				}

				match_assert(THIS_FILE, 1199, voice_data_buffer);
				voice_data_bytes = voice_data_build(observer_index, voice_packet_bytes, voice_data_buffer);
				match_assert(THIS_FILE, 1201, voice_data_bytes<=voice_packet_bytes);
			}
			else
			{
				voice_data_bytes = 0;
			}

			long game_data_bytes;
			if (desired_packet_data_size >= 0)
			{
				game_data_bytes = desired_packet_data_size - voice_data_bytes;
				game_data_bytes = MAX(game_data_bytes, k_network_channel_minimum_payload_bytes);
			}
			else
			{
				game_data_bytes = k_network_link_maximum_game_data_size;
			}

			if (m_link->adjust_packet_size(false, voice_data_bytes, &game_data_bytes))
			{
				*out_game_data_size_bytes = game_data_bytes;
				*out_voice_data_size_bytes = voice_data_bytes;
				*out_send_sequenced_packet = data_requires_acknowledgement;
				*out_force_fill_packet = force_fill_packet;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:channel: [%s] unable to find a packet size to send (too much voice?) [%d] bytes voice, [%d] bytes game",
					channel->get_name(),
					voice_data_bytes,
					game_data_bytes));
				send_packet = false;
			}
		}
	}

	return send_packet;
}

bool c_network_observer::voice_data_available(
	long observer_index,
	bool potentially_available,
	long *voice_bytes_available) const
{
	bool data_available = false;
	s_channel_observer const *observer = NULL;
	c_network_session *active_voice_session = NULL;

	match_assert(THIS_FILE, 1257, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 1258, potentially_available || voice_bytes_available);

	observer = &m_channel_observers[observer_index];
	if (voice_get_active_session(&active_voice_session))
	{
		long peer_index = active_voice_session->get_peer_index(observer_index);
		if (peer_index != NONE)
		{
			if (potentially_available)
			{
				data_available = network_voice_data_potentially_available(peer_index);
			}
			else if (network_voice_data_available(peer_index))
			{
				data_available = true;
				match_assert(THIS_FILE, 1278, voice_bytes_available);
				*voice_bytes_available = network_voice_get_data_size(peer_index);
			}
		}
	}

	return data_available;
}

long c_network_observer::voice_data_build(
	long observer_index,
	long max_size,
	void *voice_data_buffer) const
{
	long voice_data_size = 0;
	s_channel_observer const *observer = NULL;
	c_network_session *active_voice_session = NULL;

	match_assert(THIS_FILE, 1297, observer_index>=0 && observer_index<k_network_maximum_observers);

	observer = &m_channel_observers[observer_index];
	if (voice_get_active_session(&active_voice_session))
	{
		long peer_index = active_voice_session->get_peer_index(observer_index);
		if (peer_index != NONE)
		{
			voice_data_size = network_voice_data_get(peer_index, voice_data_buffer, max_size);
		}
	}

	return voice_data_size;
}

void c_network_observer::notify_channel_packet_received(
	long channel_index,
	long bytes_on_wire)
{
	long observer_index = find_observer_by_channel(channel_index);
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 1322, observer_index>=0 && observer_index<k_network_maximum_observers);
	observer->received_bytes_statistics.add_event(bytes_on_wire);
}

void c_network_observer::notify_channel_packet_sent(
	long channel_index,
	long bytes_on_wire,
	bool desired_more_bandwidth)
{
	long observer_index = find_observer_by_channel(channel_index);
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 1344, observer_index>=0 && observer_index<k_network_maximum_observers);
	observer->transmitted_bytes_statistics.add_event(bytes_on_wire);
	m_bandwidth_statistics.add_event(bytes_on_wire);

	if (observer->stream.active)
	{
		stream_packet_sent(observer_index, bytes_on_wire);
		if (desired_more_bandwidth)
		{
			stream_packet_bandwidth_restricted(observer_index);
		}
	}
}

void c_network_observer::notify_channel_packet_acknowledged(
	long channel_index,
	long bytes_on_wire,
	long round_trip_msec)
{
	long observer_index = find_observer_by_channel(channel_index);
	s_channel_observer *observer = &m_channel_observers[observer_index];
	c_network_channel *channel = network_channel_get(observer->network_channel_index);

	match_assert(THIS_FILE, 1384, observer_index>=0 && observer_index<k_network_maximum_observers);
	observer->packet_round_trip_statistics.add_event(round_trip_msec);
	observer->acknowledged_bytes_statistics.add_event(bytes_on_wire);

	if (observer->stream.active)
	{
		stream_packet_acknowledged(observer_index, bytes_on_wire, round_trip_msec, channel->get_connection_latency_average());
	}
}

void c_network_observer::notify_channel_packet_delivered(
	long channel_index,
	bool delivered,
	bool warning)
{
	long observer_index = find_observer_by_channel(channel_index);
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 1410, observer_index>=0 && observer_index<k_network_maximum_observers);
	observer->packet_loss_statistics.add_event(delivered ? 0 : 1);
	observer->packet_warning_statistics.add_event(warning);

	if (observer->stream.active)
	{
		stream_packet_retired(observer_index, delivered);
	}
}

void c_network_observer::output_channel_state(
	long channel_index)
{
	long observer_index = find_observer_by_channel(channel_index);
	if (observer_index != NONE)
	{
		char status_string[1024];
		if (format_observer_status(observer_index, status_string, sizeof(status_string)))
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:status: observer #%d %s",
				observer_index,
				status_string));
		}
	}
}

bool c_network_observer::observer_channel_backlogged(
	e_network_observer_owner owner_type,
	long observer_index,
	long message_type) const
{
	s_channel_observer const *observer = get_observer(owner_type, observer_index);
	bool backlogged = false;

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (channel->connected())
		{
			if (!TEST_BIT_64(observer->message_backlog_mask, message_type))
			{
				backlogged = channel->get_message_space_available() * 4 < channel->get_message_space_maximum_size_bytes();
			}
			else
			{
				backlogged = channel->get_message_space_available() * 4 < channel->get_message_space_maximum_size_bytes() * 3;
			}
		}
	}

	return backlogged;
}

void c_network_observer::observer_channel_set_waiting_on_backlog(
	e_network_observer_owner owner_type,
	long observer_index,
	long message_type)
{
	s_channel_observer *observer = get_observer(owner_type, observer_index);

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (channel->connected())
		{
			unsigned __int64 const message_mask = FLAG_64(message_type);
			if (!(observer->message_backlog_mask & message_mask))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:observer:backlog: backlog reported for %s message '%s' over channel '%s', message summary follows",
					get_owner_type_string(owner_type),
					m_message_types->get_message_type_name(message_type),
					get_name(observer_index)));

				observer->message_backlog_mask |= message_mask;
				channel->generate_outgoing_message_summary();
			}
		}
	}
}

bool c_network_observer::observer_channel_get_waiting_on_backlog(
	e_network_observer_owner owner_type,
	long observer_index,
	long message_type)
{
	bool waiting_on_backlog = false;
	s_channel_observer *observer = get_observer(owner_type, observer_index);

	if (observer->network_channel_index != NONE)
	{
		waiting_on_backlog = TEST_BIT_64(observer->message_backlog_mask, message_type);
	}

	return waiting_on_backlog;
}

bool c_network_observer::observer_channel_currently_alive(
	e_network_observer_owner owner_type,
	long observer_index) const
{
	s_channel_observer const *observer = get_observer(owner_type, observer_index);
	bool channel_alive = false;

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (channel->connected())
		{
			long time_since_sequenced_activity = network_time_since(channel->last_activity_time(_network_channel_activity_send_sequenced, NULL));
			long time_since_acknowledgement = network_time_since(channel->last_activity_time(_network_channel_activity_receive_acknowledgement, NULL));
			if (time_since_sequenced_activity < m_configuration->connection_alive_send_timeout &&
				time_since_acknowledgement >= m_configuration->connection_alive_receive_timeout)
			{
				channel_alive = false;
			}
			else
			{
				channel_alive = true;
			}
		}
	}

	return channel_alive;
}

bool c_network_observer::observer_channel_get_last_receive_activity(
	e_network_observer_owner owner_type,
	long observer_index,
	unsigned long *last_receive_activity) const
{
	s_channel_observer const *observer = get_observer(owner_type, observer_index);
	bool found_activity = false;

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (!channel->closed())
		{
			if (last_receive_activity != NULL)
			{
				*last_receive_activity = channel->last_activity_time(_network_channel_activity_receive, NULL);
			}
			found_activity = true;
		}
	}

	return found_activity;
}

void c_network_observer::observer_channel_initiate_connection(
	e_network_observer_owner owner_type,
	long observer_index)
{
	s_channel_observer *observer = get_observer(owner_type, observer_index);

	if (observer->network_channel_index != NONE)
	{
		if (observer->state == _observer_state_dead)
		{
			change_observer_state(observer_index, _observer_state_idle);
			observer->connection_attempts = 0;
		}

		SET_BIT(observer->flags, _observer_initiate_connection_bit, true);
		update_observer_secure_state(observer_index);
		update_observer_connection_state(observer_index);
		update_observer_connection_initiation(observer_index);
	}
}

long c_network_observer::allocate_observer(
	e_network_observer_owner owner_type,
	s_transport_secure_address const *remote_secure_address)
{
	long observer_channel_index = NONE;

	match_assert(THIS_FILE, 1623, owner_type>=0 && owner_type<k_network_observer_owner_count);
	match_assert(THIS_FILE, 1624, m_owners[owner_type].owner!=NULL);

	for (long test_observer_index = 0; test_observer_index < k_network_maximum_observers; test_observer_index++)
	{
		s_channel_observer *observer = &m_channel_observers[test_observer_index];
		if (observer->state != _observer_state_none && transport_secure_address_compare(remote_secure_address, &observer->remote_secure_address))
		{
			match_assert(THIS_FILE, 1639, !TEST_BIT(observer->owner_flags, owner_type));
			observer_channel_index = test_observer_index;
			break;
		}
	}

	if (observer_channel_index == NONE)
	{
		bool free_observer = false;
		long observer_index = NONE;

		for (long test_observer_index = 0; test_observer_index < k_network_maximum_observers; test_observer_index++)
		{
			s_channel_observer *observer = &m_channel_observers[test_observer_index];
			if (observer->state == _observer_state_none)
			{
				observer_index = test_observer_index;
				break;
			}
		}

		if (observer_index == NONE)
		{
			for (long test_observer_index = 0; test_observer_index < k_network_maximum_observers; test_observer_index++)
			{
				s_channel_observer *observer = &m_channel_observers[test_observer_index];
				if (observer->state != _observer_state_none && observer->owner_flags == 0)
				{
					observer_index = test_observer_index;
					release_observer(observer_index);
					match_assert(THIS_FILE, 1678, observer->state==_observer_state_none);
					break;
				}
			}
		}

		if (observer_index != NONE)
		{
			s_channel_observer *observer = &m_channel_observers[observer_index];
			match_assert(THIS_FILE, 1688, observer->state==_observer_state_none);

			unsigned long const channel_flags = FLAG(_network_channel_delivery_notification_bit) | FLAG(_network_channel_reliable_messages_bit) | FLAG(_network_channel_simulation_bit);
			char remote_address_string[256];
			transport_secure_address_to_string(remote_secure_address, remote_address_string, sizeof(remote_address_string), false, true);
			long network_channel_index = network_channel_new(remote_address_string, channel_flags);
			if (network_channel_index != NONE)
			{
				c_network_channel *network_channel = network_channel_get(network_channel_index);
				match_assert(THIS_FILE, 1703, observer->flags==0);
				match_assert(THIS_FILE, 1704, observer->owner_flags==0);
				match_assert(THIS_FILE, 1705, observer->qos_attempt_index==NONE);

				observer->network_channel_index = network_channel_index;
				network_channel->attach_observer(this);
				match_assert(THIS_FILE, 1710, network_channel->observer_attached());

				observer->state = _observer_state_idle;
				observer->state_entry_timestamp = network_time_get();
				observer->owner_connection_identifier = NONE;
				observer->remote_secure_address = *remote_secure_address;
				observer->last_inactive_timestamp = network_time_get();
				observer->undesired_connection_timestamp = 0;
				observer->undesired_connection_empty_timestamp = 0;
				observer->received_bytes_statistics.initialize(m_configuration->bandwidth_interval);
				observer->packet_round_trip_statistics.initialize(m_configuration->loss_detection_window_size);
				observer->transmitted_bytes_statistics.initialize(m_configuration->bandwidth_interval);
				observer->acknowledged_bytes_statistics.initialize(m_configuration->bandwidth_interval);
				observer->packet_loss_statistics.initialize(m_configuration->loss_detection_window_size);
				observer->packet_warning_statistics.initialize(m_configuration->loss_detection_window_size);
				observer->connection_attempts = 0;
				observer->secure_connection_discarded_owner_mask = 0;
				observer->secure_connection_owner = NONE;
				discard_secure_connection(observer_index, false, _network_channel_reason_none);
				observer_channel_index = observer_index;
			}
			free_observer = true;
		}

		if (observer_channel_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:observer: unable to allocate %s for new connection to [%s]",
				free_observer ? "network channel" : "observer channel",
				transport_secure_address_get_string(remote_secure_address)));
		}
	}

	if (observer_channel_index != NONE)
	{
		s_channel_observer *observer = &m_channel_observers[observer_channel_index];
		SET_BIT(observer->owner_flags, owner_type, true);
		if (TEST_BIT(observer->flags, _observer_owners_connected_bit))
		{
			m_owners[owner_type].owner->notify_channel_connection(observer_channel_index, observer->owner_connection_identifier, true);
		}
	}

	return observer_channel_index;
}

void c_network_observer::clear_observer(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	match_assert(THIS_FILE, 1773, observer_index>=0 && observer_index<k_network_maximum_observers);

	memset(observer, 0, sizeof(s_channel_observer));
	observer->network_channel_index = NONE;
	observer->qos_attempt_index = NONE;
}

void c_network_observer::release_observer(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	match_assert(THIS_FILE, 1787, observer->state!=_observer_state_none);

	discard_secure_connection(observer_index, false, _network_channel_reason_observer_owners_released);
	if (observer->network_channel_index != NONE)
	{
		network_channel_delete(observer->network_channel_index);
		observer->network_channel_index = NONE;
	}
	if (observer->qos_attempt_index != NONE)
	{
		transport_qos_delete(observer->qos_attempt_index);
		observer->qos_attempt_index = NONE;
	}
	clear_observer(observer_index);
}

long c_network_observer::find_observer_by_channel(
	long channel_index) const
{
	long test_observer_index = NONE;
	match_assert(THIS_FILE, 1819, channel_index!=NONE);

	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		s_channel_observer const *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none && observer->network_channel_index == channel_index)
		{
			test_observer_index = observer_index;
			break;
		}
	}

	return test_observer_index;
}

bool c_network_observer::update_observer_existence(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	if (observer->state != _observer_state_none && observer->owner_flags == 0)
	{
		if (update_undesired_connection_timers(observer_index, _network_channel_reason_observer_owners_released))
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer: releasing observer '%s' after undesirable times %dmsec/%dmsec",
				get_name(observer_index),
				observer->undesired_connection_empty_timestamp != 0 ? network_time_since(observer->undesired_connection_empty_timestamp) : NONE,
				observer->undesired_connection_timestamp != 0 ? network_time_since(observer->undesired_connection_timestamp) : NONE));
			release_observer(observer_index);
		}
	}

	return observer->state != _observer_state_none;
}

void c_network_observer::update_observer_secure_state(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	if (observer->state != _observer_state_none)
	{
		switch (observer->state)
		{
		case _observer_state_dead:
		case _observer_state_idle:
			match_assert(THIS_FILE, 1875, !transport_address_valid(&observer->secure_connection_address));
			break;
		case _observer_state_securing:
			{
				long secure_status = get_secure_connection_status(observer_index);
				if (secure_status == _transport_secure_connection_established)
				{
					change_observer_state(observer_index, _observer_state_waiting);
				}
				else if (secure_status == _transport_secure_connection_connecting)
				{
				}
				else
				{
					discard_secure_connection(observer_index, true, _network_channel_reason_none);
					change_observer_state(observer_index, _observer_state_idle);
					observer->connection_attempts += 1;
				}
			}
			break;
		default:
			if (get_secure_connection_status(observer_index) == _transport_secure_connection_established)
			{
			}
			else
			{
				if (transport_address_valid(&observer->secure_connection_address))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:observer: secure connection '%s' lost to key slot #%d [%s]",
						transport_address_get_string(&observer->secure_connection_address),
						observer->secure_connection_key_slot,
						transport_secure_identifier_get_string(&observer->secure_connection_identifier)));
				}
				discard_secure_connection(observer_index, true, _network_channel_reason_observer_security_lost);
				change_observer_state(observer_index, _observer_state_idle);
				observer->connection_attempts = 0;
			}
			break;
		}
	}
}

void c_network_observer::update_observer_connection_state(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	if (observer->state != _observer_state_none)
	{
		c_network_channel *channel = NULL;
		if (observer->network_channel_index != NONE)
		{
			channel = network_channel_get(observer->network_channel_index);

			switch (observer->state)
			{
			case _observer_state_dead:
			case _observer_state_idle:
			case _observer_state_securing:
			case _observer_state_waiting:
			case _observer_state_connect_ready:
			case _observer_state_disconnected:
				match_assert(THIS_FILE, 1960, channel->closed());
				break;
			case _observer_state_connecting:
			case _observer_state_reconnecting:
				if (channel->connected())
				{
					change_observer_state(observer_index, _observer_state_connected);
				}
				else if (channel->closed())
				{
					bool fatal_failure = false;
					switch (channel->closure_reason())
					{
					case _network_channel_reason_link_destroyed:
					case _network_channel_reason_link_refused_listening:
					case _network_channel_reason_connect_refuse:
						fatal_failure = true;
						break;
					case _network_channel_reason_destination_unreachable:
						discard_secure_connection(observer_index, true, _network_channel_reason_none);
						change_observer_state(observer_index, _observer_state_idle);
						observer->connection_attempts = 0;
						break;
					}

					if (fatal_failure)
					{
						discard_secure_connection(observer_index, true, _network_channel_reason_observer_fatal_refusal);
						change_observer_state(observer_index, _observer_state_dead);
					}
					else if (observer->state == _observer_state_connecting)
					{
						change_observer_state(observer_index, _observer_state_connect_ready);
						observer->connection_attempts += 1;
					}
					else
					{
						change_observer_state(observer_index, _observer_state_disconnected);
						observer->connection_attempts += 1;
					}
				}
				break;
			case _observer_state_connected:
				if (!channel->connected())
				{
					if (!channel->closed())
					{
						change_observer_state(observer_index, _observer_state_reconnecting);
					}
					else
					{
						change_observer_state(observer_index, _observer_state_disconnected);
						observer->connection_attempts = 0;
					}
				}
				break;
			default:
				match_unreachable(THIS_FILE, 2032);
			}
		}
		else
		{
			discard_secure_connection(observer_index, true, _network_channel_reason_none);
			change_observer_state(observer_index, _observer_state_dead);
		}

		match_assert(THIS_FILE, 2043, (observer->state==_observer_state_connected)==(channel && channel->connected()));

		if (TEST_BIT(observer->flags, _observer_owners_connected_bit))
		{
			match_assert(THIS_FILE, 2051, observer->owner_connection_identifier!=NONE);
			if (channel == NULL || !channel->connected() || channel->get_identifier() != observer->owner_connection_identifier)
			{
				for (long owner_index = 0; owner_index < k_network_observer_owner_count; owner_index++)
				{
					if (TEST_BIT(observer->owner_flags, owner_index))
					{
						c_network_channel_owner *owner = m_owners[owner_index].owner;
						match_assert(THIS_FILE, 2065, owner!=NULL);
						owner->notify_channel_connection(observer_index, observer->owner_connection_identifier, false);
					}
				}

				SET_BIT(observer->flags, _observer_owners_connected_bit, false);
				observer->owner_connection_identifier = NONE;
			}
		}

		if (!TEST_BIT(observer->flags, _observer_owners_connected_bit) && observer->state == _observer_state_connected)
		{
			match_assert(THIS_FILE, 2081, channel);
			match_assert(THIS_FILE, 2082, channel->connected());

			observer->last_inactive_timestamp = network_time_get();
			observer->received_bytes_statistics.reset();
			observer->packet_round_trip_statistics.reset();
			observer->transmitted_bytes_statistics.reset();
			observer->acknowledged_bytes_statistics.reset();
			observer->packet_loss_statistics.reset();
			observer->packet_warning_statistics.reset();
			observer->target_bandwidth_bps = NONE;
			observer->target_packet_rate = k_network_observer_unlimited_packet_rate;
			observer->target_packet_window_bytes = NONE;
			observer->last_packet_slot_timestamp = network_time_get() - 1000;
			observer->last_packet_slot_absolute_time = network_absolute_time_get() - network_absolute_time_get_rate();

			SET_BIT(observer->flags, _observer_ever_connected_bit, true);
			SET_BIT(observer->flags, _observer_owners_connected_bit, true);
			observer->owner_connection_identifier = channel->get_identifier();

			for (long owner_type = 0; owner_type < k_network_observer_owner_count; owner_type++)
			{
				if (TEST_BIT(observer->owner_flags, owner_type))
				{
					c_network_channel_owner *owner = m_owners[owner_type].owner;
					match_assert(THIS_FILE, 2120, owner!=NULL);
					owner->notify_channel_connection(observer_index, observer->owner_connection_identifier, true);
				}
			}
		}

		match_assert(THIS_FILE, 2128, TEST_BIT(observer->flags, _observer_owners_connected_bit)==(observer->state==_observer_state_connected));
		match_assert(THIS_FILE, 2129, TEST_BIT(observer->flags, _observer_owners_connected_bit)==(observer->owner_connection_identifier!=NONE));
	}
}

void c_network_observer::change_observer_state(
	long observer_index,
	long new_state)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 2142, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 2143, observer->state!=_observer_state_none);
	match_assert(THIS_FILE, 2144, new_state!=_observer_state_none);

	if (observer->state != new_state)
	{
		observer->state = new_state;
		observer->state_entry_timestamp = network_time_get();

		if (observer->state < _observer_state_securing)
		{
			match_assert(THIS_FILE, 2156, !transport_address_valid(&observer->secure_connection_address));
		}

		if (observer->state == _observer_state_dead)
		{
			for (long owner_type = 0; owner_type < k_network_observer_owner_count; owner_type++)
			{
				if (TEST_BIT(observer->owner_flags, owner_type))
				{
					c_network_channel_owner *owner = m_owners[owner_type].owner;
					match_assert(THIS_FILE, 2172, owner!=NULL);
					owner->notify_channel_died(observer_index);
				}
			}
		}
	}
}

void c_network_observer::update_observer_timeout(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	if (observer->state != _observer_state_none)
	{
		bool active = false;

		if (observer->network_channel_index != NONE)
		{
			c_network_channel *channel = network_channel_get(observer->network_channel_index);
			if (channel->connected())
			{
				long time_since_activity = network_time_since(channel->last_activity_time(_network_channel_activity_send, NULL));
				if (time_since_activity < m_configuration->connection_active_send_timeout)
				{
					active = true;
					if (!network_globals.disable_timeout)
					{
						long time_since_inactivity = network_time_since(observer->last_inactive_timestamp);
						long time_since_receive = network_time_since(channel->last_activity_time(_network_channel_activity_receive, NULL));
						long time_since_out_of_band_receive = network_time_since(m_message_gateway->get_last_receive_time());
						if (time_since_inactivity >= m_configuration->connection_drop_minimum_active_time &&
							time_since_receive >= m_configuration->connection_drop_receive_timeout &&
							time_since_out_of_band_receive >= m_configuration->connection_drop_receive_timeout)
						{
							NETWORK_EVENT(_network_event_level_message, (
								"networking:observer:connect: closing channel (local %d) due to timeout (time since activity %d<%d, time since inactivity (channel) %d>%d, time since receive  (channel) %d>%d) time since receive  (out of band) %d>%d)",
								channel->get_identifier(),
								time_since_activity,
								m_configuration->connection_active_send_timeout,
								time_since_inactivity,
								m_configuration->connection_drop_minimum_active_time,
								time_since_receive,
								m_configuration->connection_drop_receive_timeout,
								time_since_out_of_band_receive,
								m_configuration->connection_drop_receive_timeout));
							channel->close(_network_channel_reason_observer_timeout);
						}
					}
				}
			}
		}

		if (!active)
		{
			observer->last_inactive_timestamp = network_time_get();
		}
	}
}

void c_network_observer::update_observer_qos(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	if (observer->state != _observer_state_none)
	{
		if (observer->qos_attempt_index == NONE && !TEST_BIT(observer->flags, _observer_qos_complete_bit))
		{
			bool security_association_valid = false;
			s_transport_qos_target target;

			for (long owner_index = 0; owner_index < k_network_observer_owner_count; owner_index++)
			{
				if (TEST_BIT(observer->owner_flags, owner_index))
				{
					match_assert(THIS_FILE, 2271, m_owners[owner_index].owner!=NULL);
					if (m_owners[owner_index].secure_key_slot != NONE)
					{
						target.id = m_owners[owner_index].key_id;
						target.key = m_owners[owner_index].key;
						target.address = observer->remote_secure_address;
						security_association_valid = true;
						break;
					}
				}
			}

			if (security_association_valid)
			{
				observer->qos_attempt_index = transport_qos_target_new(_transport_qos_type_default, 1, &target, NONE);
			}
		}
	}

	if (observer->qos_attempt_index != NONE && transport_qos_is_complete(observer->qos_attempt_index))
	{
		bool qos_succeeded = transport_qos_get_result(observer->qos_attempt_index, 0, &observer->qos_result);
		if (qos_succeeded)
		{
			SET_BIT(observer->flags, _observer_qos_successful_bit, true);
			observer->qos_result.data_block = NULL;
			observer->qos_result.data_block_size = 0;
		}

		transport_qos_delete(observer->qos_attempt_index);
		observer->qos_attempt_index = NONE;
		SET_BIT(observer->flags, _observer_qos_complete_bit, true);

		char remote_addressbuf[512];
		transport_secure_address_to_string(&observer->remote_secure_address, remote_addressbuf, sizeof(remote_addressbuf), true, true);

		s_transport_secure_address local_secure_address;
		transport_address local_address;
		char local_addressbuf[512];
		if (transport_secure_address_get(&local_secure_address, &local_address))
		{
			transport_address_to_string(&local_address, &local_secure_address, local_addressbuf, sizeof(local_addressbuf), false, true);
		}
		else
		{
			csstrnzcpy(local_addressbuf, "local-address-unresolved", sizeof(local_addressbuf));
		}

		char qosbuf[512];
		if (qos_succeeded)
		{
			csnzprintf(
				qosbuf,
				sizeof(qosbuf),
				"probes %d/%d ping min/med %d/%dms bw %.1f/%.1fkbps",
				observer->qos_result.probes_sent,
				observer->qos_result.probes_received,
				observer->qos_result.ping_msec_minimum,
				observer->qos_result.ping_msec_median,
				((real)observer->qos_result.bandwidth_downstream_bps) / 1024.0f,
				((real)observer->qos_result.bandwidth_upstream_bps) / 1024.0f);
		}
		else
		{
			csstrnzcpy(qosbuf, "no info", sizeof(qosbuf));
		}

		NETWORK_EVENT(_network_event_level_message, (
			"networking:observer:qos: %s (%s) from %s to %s",
			qos_succeeded ? "succeeded" : "failed",
			qosbuf,
			local_addressbuf,
			remote_addressbuf));
	}
}

bool c_network_observer::update_undesired_connection_timers(
	long observer_index,
	long channel_closure_reason)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	match_assert(THIS_FILE, 2367, observer->state!=_observer_state_none);

	bool channel_is_empty = true;
	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (channel->connected())
		{
			if (channel->get_message_space_available() < channel->get_message_space_maximum_size_bytes())
			{
				channel_is_empty = false;
			}
			else
			{
				channel->close(channel_closure_reason);
			}
		}
	}

	if (observer->undesired_connection_timestamp == 0)
	{
		observer->undesired_connection_timestamp = network_time_get();
	}
	long undesireable_time_msec = network_time_since(observer->undesired_connection_timestamp);
	bool timers_expired = (undesireable_time_msec > g_network_configuration.observer.maximum_undesired_connection_timeout_msec);

	if (channel_is_empty)
	{
		if (observer->undesired_connection_empty_timestamp == 0)
		{
			observer->undesired_connection_empty_timestamp = network_time_get();
		}
		long undesriable_empty_time_msec = network_time_since(observer->undesired_connection_empty_timestamp);
		timers_expired = (timers_expired || undesriable_empty_time_msec > g_network_configuration.observer.minimum_undesired_connection_timeout_msec);
	}
	else
	{
		observer->undesired_connection_empty_timestamp = 0;
	}

	timers_expired = timers_expired || !transport_address_valid(&observer->secure_connection_address);

	return timers_expired;
}

void c_network_observer::clear_undesired_connection_timers(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	match_assert(THIS_FILE, 2453, observer->state!=_observer_state_none);

	observer->undesired_connection_timestamp = 0;
	observer->undesired_connection_empty_timestamp = 0;
}

void c_network_observer::update_observer_connection_initiation(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	if (observer->state != _observer_state_none && observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);

		if (observer->state == _observer_state_dead)
		{
			if (network_time_since(observer->state_entry_timestamp) >= m_configuration->death_recovery_time)
			{
				change_observer_state(observer_index, _observer_state_idle);
				observer->connection_attempts = 0;
				observer->secure_connection_discarded_owner_mask = 0;
				observer->secure_connection_owner = NONE;
				discard_secure_connection(observer_index, false, _network_channel_reason_none);
				update_observer_secure_state(observer_index);
				update_observer_connection_state(observer_index);
				update_observer_connection_initiation(observer_index);
			}
		}

		if (observer->state == _observer_state_waiting && TEST_BIT(observer->flags, _observer_initiate_connection_bit))
		{
			change_observer_state(observer_index, _observer_state_connect_ready);
			observer->connection_attempts = 0;
		}

		if (observer->state == _observer_state_idle ||
			observer->state == _observer_state_connect_ready ||
			observer->state == _observer_state_disconnected)
		{
			bool desire_connection = false;
			bool try_to_connect = false;
			long maximum_attempts;
			long const *attempt_times;

			if (observer->state == _observer_state_idle)
			{
				maximum_attempts = m_configuration->secure_connect_attempts;
				attempt_times = m_configuration->secure_connect_intervals;
			}
			else if (!TEST_BIT(observer->flags, _observer_ever_connected_bit))
			{
				maximum_attempts = m_configuration->connect_attempts;
				attempt_times = m_configuration->connect_intervals;
			}
			else
			{
				maximum_attempts = m_configuration->non_simulation_reconnect_attempts;
				attempt_times = m_configuration->non_simulation_reconnect_intervals;
			}

			bool first_connection = false;
			if (observer->connection_attempts == 0 && !TEST_BIT(observer->flags, _observer_ever_connected_bit))
			{
				first_connection = true;
			}
			for (long owner_type = 0; owner_type < k_network_observer_owner_count; owner_type++)
			{
				if (TEST_BIT(observer->owner_flags, owner_type))
				{
					c_network_channel_owner *owner = m_owners[owner_type].owner;
					match_assert(THIS_FILE, 2543, owner!=NULL);
					if (first_connection)
					{
						if (owner->attempt_channel_connection(observer_index))
						{
							desire_connection = true;
						}
					}
					else if (owner->attempt_channel_reconnection(observer_index, TEST_BIT(observer->flags, _observer_ever_connected_bit)))
					{
						desire_connection = true;
					}
				}
			}

			if (!desire_connection)
			{
				if (update_undesired_connection_timers(observer_index, _network_channel_reason_none))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:observer: killing observer '%s' after undesirable times %dmsec/%dmsec",
						get_name(observer_index),
						observer->undesired_connection_empty_timestamp != 0 ? network_time_since(observer->undesired_connection_empty_timestamp) : 0,
						observer->undesired_connection_timestamp != 0 ? network_time_since(observer->undesired_connection_timestamp) : 0));
					discard_secure_connection(observer_index, false, _network_channel_reason_none);
					change_observer_state(observer_index, _observer_state_dead);
				}
			}
			else
			{
				clear_undesired_connection_timers(observer_index);

				if (network_globals.disable_timeout && TEST_BIT(observer->flags, _observer_ever_connected_bit))
				{
					observer->connection_attempts = MIN(observer->connection_attempts, maximum_attempts - 1);
				}

				if (observer->connection_attempts >= 0 && observer->connection_attempts < maximum_attempts)
				{
					long connection_interval = attempt_times[observer->connection_attempts];
					try_to_connect = network_time_since(observer->state_entry_timestamp) >= connection_interval;
				}
				else
				{
					discard_secure_connection(observer_index, false, _network_channel_reason_none);
					change_observer_state(observer_index, _observer_state_dead);
				}
			}

			if (try_to_connect)
			{
				if (observer->state == _observer_state_idle)
				{
					if (acquire_secure_connection(observer_index))
					{
						change_observer_state(observer_index, _observer_state_securing);
					}
					else
					{
						change_observer_state(observer_index, _observer_state_dead);
					}
				}
				else
				{
					channel->open(&observer->secure_connection_address, &observer->secure_connection_identifier, true);
					if (observer->state == _observer_state_connect_ready)
					{
						change_observer_state(observer_index, _observer_state_connecting);
					}
					else
					{
						change_observer_state(observer_index, _observer_state_reconnecting);
					}
				}
			}
		}
	}
}

bool c_network_observer::observer_channel_secure_connection_established(
	e_network_observer_owner owner_type,
	long observer_index) const
{
	long secure_status = get_secure_connection_status(observer_index);
	return secure_status == _transport_secure_connection_established;
}

bool c_network_observer::observer_desires_heartbeat(
	long observer_index) const
{
	bool send_heartbeat = false;

	match_assert(THIS_FILE, 2647, observer_index>=0 && observer_index<k_network_maximum_observers);
	s_channel_observer const *observer = &m_channel_observers[observer_index];

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (channel->established())
		{
			long time_since_last_activity = network_time_since(channel->last_activity_time(_network_channel_activity_send_sequenced, NULL));
			if (time_since_last_activity >= m_configuration->heartbeat_send_timeout)
			{
				for (long owner_index = 0; owner_index < k_network_observer_owner_count; owner_index++)
				{
					if (TEST_BIT(observer->owner_flags, owner_index))
					{
						c_network_channel_owner *owner = m_owners[owner_index].owner;
						match_assert(THIS_FILE, 2672, owner!=NULL);
						if (owner->desire_channel_heartbeat(observer_index))
						{
							send_heartbeat = true;
							NETWORK_EVENT(_network_event_level_verbose, (
								"networking:observer:heartbeat: observer %s desires heartbeat [%dmsec>=%dmsec]",
								get_name(observer_index),
								time_since_last_activity,
								m_configuration->heartbeat_send_timeout));
							break;
						}
					}
				}
			}
		}
	}

	return send_heartbeat;
}

void c_network_observer::adjust_bandwidth()
{
	if (network_time_since(m_bandwidth_adjust_timestamp) >= m_configuration->bandwidth_adjust_interval)
	{
		bool enable_adjustment = m_online_network_environment;
		bool congested = false;

		if (network_globals.disable_flood_detection)
		{
			enable_adjustment = false;
		}

		if (enable_adjustment)
		{
			long observer_index;
			long sampled_observer_count = 0;
			long warning_count = 0;

			for (observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
			{
				s_channel_observer *observer = &m_channel_observers[observer_index];
				if (observer->state == _observer_state_connected &&
					observer->packet_warning_statistics.window_aperture_msec() <= m_configuration->flood_max_aperture_msec)
				{
					sampled_observer_count++;
					if (observer->packet_warning_statistics.average_values_in_window() >= m_configuration->flood_packet_fraction)
					{
						warning_count++;
					}
				}
			}

			if (sampled_observer_count > 0)
			{
				real warning_fraction = (real)warning_count / (real)sampled_observer_count;
				congested = (warning_fraction >= m_configuration->bandwidth_flood_channel_fraction);
			}
		}

		if (congested)
		{
			m_bandwidth_clear_check_count = 0;
			m_bandwidth_flood_check_count = MIN(m_bandwidth_flood_check_count + 1, m_configuration->bandwidth_check_threshold_maximum);
		}
		else
		{
			m_bandwidth_flood_check_count = 0;
			m_bandwidth_clear_check_count = MIN(m_bandwidth_clear_check_count + 1, m_configuration->bandwidth_check_threshold_maximum);
		}

		if (m_online_network_environment)
		{
			long current_kbps = observer_round((m_bandwidth_statistics.average_values_per_second() * 8.0f) / 1024.0f);

			if (m_bandwidth_flood_check_count >= m_configuration->bandwidth_flood_check_threshold)
			{
				if (network_time_since(m_bandwidth_flood_backoff_timestamp) >= m_configuration->bandwidth_flood_backoff_repeat_interval)
				{
					long new_target = m_bandwidth_known_good_kbps;
					new_target = MIN(new_target, current_kbps - m_configuration->bandwidth_flood_backoff_kbps);
					new_target = MAX(new_target, m_configuration->bandwidth_known_good_minimum_kbps);

					NETWORK_EVENT(_network_event_level_message, (
						"networking:observer:bandwidth: flooding at %dkbps (target %dkbps, good/bad %d/%dkbps), backing off to new good target %dkbps",
						current_kbps,
						m_bandwidth_target_kbps,
						m_bandwidth_known_good_kbps,
						m_bandwidth_known_bad_kbps,
						new_target));

					m_bandwidth_known_good_kbps = new_target;
					m_bandwidth_target_kbps = new_target;
					m_bandwidth_known_bad_kbps = MIN(m_bandwidth_known_bad_kbps, current_kbps);
					m_bandwidth_flood_backoff_timestamp = network_time_get();
				}
			}
			else if (m_bandwidth_clear_check_count >= m_configuration->bandwidth_clear_check_threshold)
			{
				if (current_kbps > m_bandwidth_known_good_kbps)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:observer:bandwidth: connection clear, known good bandwidth %d -> %d kbps",
						m_bandwidth_known_good_kbps,
						current_kbps));
					m_bandwidth_known_good_kbps = current_kbps;
				}

				long new_target;
				if (m_allocated_packet_rate_limiting)
				{
					new_target = m_bandwidth_target_kbps + m_configuration->bandwidth_increment_kbps;
				}
				else
				{
					new_target = current_kbps + m_configuration->bandwidth_increment_kbps;
				}

				if (new_target > m_bandwidth_target_kbps &&
					new_target + m_configuration->bandwidth_increment_known_bad_threshold_kbps < m_bandwidth_known_bad_kbps)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:observer:bandwidth: connection clear at %dkbps%s (known-bad %dkbps), incrementing target %d -> %dkbps",
						current_kbps,
						m_allocated_packet_rate_limiting ? " (limiting)" : "",
						m_bandwidth_known_bad_kbps,
						m_bandwidth_target_kbps,
						new_target));
					m_bandwidth_target_kbps = new_target;
					m_bandwidth_clear_check_count = 0;
				}
			}
		}

		{
			long sharing_observer_indices[k_network_maximum_observers];
			long observer_index;
			long sharing_observer_count = 0;

			for (observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
			{
				s_channel_observer *observer = &m_channel_observers[observer_index];
				observer->target_bandwidth_bps = NONE;
				observer->target_packet_rate = k_network_observer_unlimited_packet_rate;
				observer->target_packet_window_bytes = NONE;

				if (observer->state == _observer_state_connected && observer->network_channel_index != NONE)
				{
					c_network_channel *channel = network_channel_get(observer->network_channel_index);
					if (channel->simulation_attached())
					{
						match_assert(THIS_FILE, 2855, sharing_observer_count<NUMBEROF(sharing_observer_indices));
						sharing_observer_indices[sharing_observer_count++] = observer_index;
					}
				}
			}

			if (sharing_observer_count > 0)
			{
				m_allocated_observer_count = sharing_observer_count;

				if (m_online_network_environment)
				{
					m_allocated_bandwidth_bps = (m_bandwidth_target_kbps * 1024) / sharing_observer_count;
					m_allocated_rate_authority = packet_rate_get_maximum_given_bandwidth_bps(m_allocated_bandwidth_bps, true, false);
					m_allocated_rate_client = packet_rate_get_maximum_given_bandwidth_bps(m_allocated_bandwidth_bps, true, true);
					m_allocated_packet_rate_limiting = packet_rate_is_limiting(m_allocated_rate_authority, true, true, false);
				}
				else
				{
					m_allocated_bandwidth_bps = NONE;
					m_allocated_rate_authority = k_network_observer_unlimited_packet_rate;
					m_allocated_rate_client = k_network_observer_unlimited_packet_rate;
					m_allocated_packet_rate_limiting = false;
				}
			}

			for (long sharing_index = 0; sharing_index < sharing_observer_count; sharing_index++)
			{
				s_channel_observer *observer = &m_channel_observers[sharing_observer_indices[sharing_index]];
				c_network_channel *channel = network_channel_get(observer->network_channel_index);

				observer->target_bandwidth_bps = m_allocated_bandwidth_bps;
				observer->target_packet_rate = channel->simulation_is_authority() ? m_allocated_rate_authority : m_allocated_rate_client;

				if (observer->target_bandwidth_bps >= 0)
				{
					long latency = channel->get_connection_latency_average() + channel->get_connection_latency_deviation() * 2;
					long window_bytes = (observer->target_bandwidth_bps * latency) / 8000;
					observer->target_packet_window_bytes = MAX(window_bytes, m_configuration->packet_window_minimum_bytes);
				}
				else
				{
					observer->target_packet_window_bytes = NONE;
				}
			}
		}

		m_bandwidth_adjust_timestamp = network_time_get();
	}
}

void c_network_observer::record_throughput_bandwidth(
	long throughput_bps,
	long stream_count,
	long satiated_stream_count,
	long period_duration_msec,
	char const *stream_description)
{
	if (stream_count > 0)
	{
		bool satiated = ((real)satiated_stream_count > (real)stream_count * m_configuration->stream_throughput_satiated_stream_fraction);

		if (m_bandwidth_satiation_timestamp == NONE || m_bandwidth_satiation_setting != satiated)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:bandwidth: change to %s (%d/%d streams [%s]) after %dms as %s",
				satiated ? "SATIATED" : "UNSATISFIED",
				satiated_stream_count,
				stream_count,
				stream_description,
				m_bandwidth_satiation_timestamp == NONE ? 0 : network_time_since(m_bandwidth_satiation_timestamp),
				m_bandwidth_satiation_timestamp == NONE ? "UNKNOWN" : (m_bandwidth_satiation_setting ? "SATIATED" : "UNSATISFIED")));

			m_bandwidth_satiation_setting = satiated;
			m_bandwidth_satiation_timestamp = network_time_get();
		}

		if (network_time_since(m_bandwidth_satiation_timestamp) >= m_configuration->stream_satiation_timeout_msec)
		{
			m_bandwidth_satiation_count[m_bandwidth_satiation_setting]++;

			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:bandwidth: record %s (%d, now %d/%d) after %dms",
				m_bandwidth_satiation_setting ? "SATIATED" : "UNSATISFIED",
				m_bandwidth_satiation_setting,
				m_bandwidth_satiation_count[0],
				m_bandwidth_satiation_count[1],
				network_time_since(m_bandwidth_satiation_timestamp)));

			m_bandwidth_satiation_timestamp = network_time_get();
		}
	}

	if (throughput_bps > m_bandwidth_maximum_throughput_bps)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:observer:bandwidth: throughput %d -> %dbps (%d streams, %dmsec)",
			m_bandwidth_maximum_throughput_bps,
			throughput_bps,
			stream_count,
			period_duration_msec));
		m_bandwidth_maximum_throughput_bps = throughput_bps;
	}

	if (m_bandwidth_congestion_bps != NONE && throughput_bps > m_bandwidth_congestion_bps)
	{
		record_congestion_bandwidth(throughput_bps, false);
	}
}

void c_network_observer::record_congestion_bandwidth(
	long bandwidth_bps,
	bool congested)
{
	long previous_bps = m_bandwidth_congestion_bps;

	if (m_bandwidth_congestion_bps == NONE)
	{
		if (congested)
		{
			m_bandwidth_congestion_bps = bandwidth_bps;
		}
	}
	else
	{
		long congestion_error = bandwidth_bps - m_bandwidth_congestion_bps;
		m_bandwidth_congestion_bps += congestion_error >> m_configuration->stream_congestion_bandwidth_average_gain_bits;
	}

	NETWORK_EVENT(_network_event_level_message, (
		"networking:observer:bandwidth: %s at %d, congestion %d -> %dbps",
		congested ? "congested" : "throughput-clear",
		bandwidth_bps,
		previous_bps,
		m_bandwidth_congestion_bps));
}

real c_network_observer::packet_rate_get_maximum_given_bandwidth_bps(
	long bandwidth_bps,
	bool is_simulation,
	bool is_client) const
{
	real theoretical_rate;
	real maximum_packet_rate = packet_rate_maximum();
	real target_rate = 0.0f;

	{
		long overhead_bytes = transport_get_packet_overhead(_transport_type_vdp);
		long desired_payload_bytes = is_simulation ? m_configuration->desired_payload_bytes_simulation : m_configuration->desired_payload_bytes_out_of_game;
		long desired_packet_size = overhead_bytes + desired_payload_bytes;

		match_assert(THIS_FILE, 3045, desired_packet_size>0);

		theoretical_rate = (real)bandwidth_bps / (real)(desired_packet_size * 8);
		long packet_rate_steps = m_configuration->packet_rate_multiplier_count;

		for (long packet_rate_index = 0; packet_rate_index < packet_rate_steps - 1; packet_rate_index++)
		{
			real possible_rate = maximum_packet_rate * m_configuration->packet_rate_multipliers[packet_rate_index];
			if (theoretical_rate >= possible_rate)
			{
				target_rate = possible_rate;
				break;
			}
		}

		if (target_rate == 0.0f)
		{
			target_rate = maximum_packet_rate * m_configuration->packet_rate_multipliers[packet_rate_steps - 1];
		}
	}

	return target_rate;
}

long c_network_observer::packet_rate_get_required_bandwidth_bps(
	real packet_rate,
	bool is_simulation) const
{
	long overhead_bytes = transport_get_packet_overhead(_transport_type_vdp);
	long desired_payload_bytes = is_simulation ? m_configuration->desired_payload_bytes_simulation : m_configuration->desired_payload_bytes_out_of_game;
	long desired_packet_size = overhead_bytes + desired_payload_bytes;
	long required_bandwidth_bps = observer_round((real)(desired_packet_size * 8) * packet_rate);
	return required_bandwidth_bps;
}

real c_network_observer::packet_rate_maximum() const
{
	return 60.0f;
}

bool c_network_observer::packet_rate_is_limiting(
	real packet_rate,
	bool is_load_bearing,
	bool is_simulation,
	bool is_client) const
{
	real maximum_packet_rate = packet_rate_maximum();
	real minimum_packet_rate = maximum_packet_rate * m_configuration->desired_minimum_packet_rate_multiplier;
	bool rate_is_limiting = false;

	if (is_load_bearing && packet_rate + 0.0001f < minimum_packet_rate)
	{
		rate_is_limiting = true;
	}

	if (is_simulation)
	{
		if (packet_rate + 0.0001f < maximum_packet_rate)
		{
			rate_is_limiting = true;
		}
	}

	return rate_is_limiting;
}

real c_network_observer::packet_rate_increase(
	real packet_rate,
	bool is_client) const
{
	real maximum_packet_rate = packet_rate_maximum();
	real new_packet_rate = k_real_max;
	long packet_rate_steps = m_configuration->packet_rate_multiplier_count;

	for (long packet_rate_index = packet_rate_steps - 1; packet_rate_index >= 0; packet_rate_index--)
	{
		real possible_rate = maximum_packet_rate * m_configuration->packet_rate_multipliers[packet_rate_index];
		if (possible_rate > packet_rate && possible_rate < new_packet_rate)
		{
			new_packet_rate = possible_rate;
		}
	}

	if (new_packet_rate == k_real_max)
	{
		new_packet_rate = packet_rate;
	}

	return new_packet_rate;
}

long c_network_observer::packet_window_get_ideal_size(
	long rtt_msec,
	long bandwidth_bps,
	real packet_rate,
	long *out_packet_count,
	long *out_packet_size) const
{
	match_assert(THIS_FILE, 3178, bandwidth_bps>0);
	match_assert(THIS_FILE, 3179, packet_rate>0.0f);

	long packet_count = real_to_long_chop((real)rtt_msec * packet_rate / 1000.0f) + 1;
	long packet_size = (bandwidth_bps * rtt_msec) / (packet_count * 8000);
	long window_size = MAX((packet_count + 1) * packet_size, m_configuration->packet_window_minimum_bytes);

	if (out_packet_count != NULL)
	{
		*out_packet_count = packet_count;
	}

	if (out_packet_size != NULL)
	{
		*out_packet_size = packet_size;
	}

	return window_size;
}

bool c_network_observer::acquire_secure_connection(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	bool success = false;

	match_assert(THIS_FILE, 3203, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 3204, observer->state>_observer_state_none && observer->state<k_observer_state_count);

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		match_assert(THIS_FILE, 3214, channel->closed());
	}

	switch (get_secure_connection_status(observer_index))
	{
	case _transport_secure_connection_connecting:
	case _transport_secure_connection_established:
		success = true;
		break;
	default:
		discard_secure_connection(observer_index, false, _network_channel_reason_none);
		break;
	}

	if (!success)
	{
		for (long current_owner_index = 0; current_owner_index < k_network_observer_owner_count; current_owner_index++)
		{
			if (TEST_BIT(observer->owner_flags, current_owner_index) &&
				!TEST_BIT(observer->secure_connection_discarded_owner_mask, current_owner_index))
			{
				if (build_secure_connection(
					(e_network_observer_owner)current_owner_index,
					&observer->remote_secure_address,
					&observer->secure_connection_key_slot,
					&observer->secure_connection_identifier,
					&observer->secure_connection_key,
					&observer->secure_connection_address))
				{
					observer->secure_connection_owner = current_owner_index;
					success = true;
					break;
				}
			}
		}
	}

	return success;
}

bool c_network_observer::build_secure_connection(
	e_network_observer_owner owner_type,
	s_transport_secure_address const *remote_secure_address,
	long *secure_connection_key_slot,
	s_transport_secure_identifier *secure_connection_identifier,
	s_transport_secure_key *secure_connection_key,
	transport_address *secure_connection_address) const
{
	bool use_new_security_key = false;

	match_assert(THIS_FILE, 3276, owner_type>=0 && owner_type<k_network_observer_owner_count);
	match_assert(THIS_FILE, 3277, secure_connection_key_slot);
	match_assert(THIS_FILE, 3278, secure_connection_identifier);
	match_assert(THIS_FILE, 3279, secure_connection_key);
	match_assert(THIS_FILE, 3280, secure_connection_address);

	if (m_owners[owner_type].owner != NULL && m_owners[owner_type].secure_key_slot != NONE)
	{
		transport_address remote_usable_address;
		if (transport_secure_address_decode(
			m_owners[owner_type].secure_key_slot,
			m_owners[owner_type].address_platform,
			remote_secure_address,
			g_network_port_channel,
			&remote_usable_address))
		{
			match_assert(THIS_FILE, 3296, transport_address_valid(&remote_usable_address));

			if (transport_secure_connection_initiate(&remote_usable_address))
			{
				*secure_connection_address = remote_usable_address;
				*secure_connection_key_slot = m_owners[owner_type].secure_key_slot;
				*secure_connection_identifier = m_owners[owner_type].key_id;
				*secure_connection_key = m_owners[owner_type].key;
				use_new_security_key = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:observer: unable to initiate secure connection to [%s] over [%s] for owner %d with slot %d platform %d",
					transport_secure_address_get_string(remote_secure_address),
					transport_address_get_string(&remote_usable_address),
					owner_type,
					m_owners[owner_type].secure_key_slot,
					m_owners[owner_type].address_platform));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:observer: unable to decode address [%s] for owner %d with slot %d platform %d",
				transport_secure_address_get_string(remote_secure_address),
				owner_type,
				m_owners[owner_type].secure_key_slot,
				m_owners[owner_type].address_platform));
		}
	}

	if (use_new_security_key)
	{
		match_assert(THIS_FILE, 3323, transport_address_valid(secure_connection_address));
	}
	else
	{
		memset(secure_connection_address, 0, sizeof(transport_address));
	}

	return use_new_security_key;
}

void c_network_observer::discard_secure_connection(
	long observer_index,
	bool connection_failed,
	long channel_closure_reason)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 3341, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 3342, observer->state>_observer_state_none && observer->state<k_observer_state_count);

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (!channel->closed())
		{
			match_assert(THIS_FILE, 3353, channel_closure_reason!=_network_channel_reason_none);
			channel->close(channel_closure_reason);
		}
	}

	if (transport_address_valid(&observer->secure_connection_address))
	{
		m_message_gateway->send_pending_messages_to_address(&observer->secure_connection_address);

		if (connection_failed &&
			observer->secure_connection_owner >= 0 &&
			observer->secure_connection_owner < k_network_observer_owner_count)
		{
			SET_BIT(observer->secure_connection_discarded_owner_mask, observer->secure_connection_owner, true);
		}

		transport_secure_connection_terminate(&observer->secure_connection_address);
		memset(&observer->secure_connection_address, 0, sizeof(observer->secure_connection_address));
	}
}

long c_network_observer::get_secure_connection_status(
	long observer_index) const
{
	s_channel_observer const *observer = &m_channel_observers[observer_index];
	long secure_connection_status = _transport_secure_connection_none;

	match_assert(THIS_FILE, 3387, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 3388, observer->state!=_observer_state_none);

	if (transport_address_valid(&observer->secure_connection_address))
	{
		secure_connection_status = transport_secure_connection_status(&observer->secure_connection_address);
	}

	return secure_connection_status;
}

void c_network_observer::handle_connect_request(
	transport_address const *incoming_address,
	s_network_message_connect_request const *message)
{
	long refuse_reason = _network_connect_refuse_reason_none;

	if (transport_secure_connection_status(incoming_address) != _transport_secure_connection_established)
	{
		match_assert(THIS_FILE, 3412, transport_secure_connection_status(incoming_address)==_transport_secure_connection_lost);
		refuse_reason = _network_connect_refuse_reason_security_failed;
	}

	if (refuse_reason == _network_connect_refuse_reason_none)
	{
		if (transport_address_is_loopback(incoming_address) ||
			TEST_BIT(message->requested_channel_flags, _network_channel_loopback_client_bit) ||
			TEST_BIT(message->requested_channel_flags, _network_channel_loopback_server_bit))
		{
			refuse_reason = _network_connect_refuse_reason_invalid_channel_flags;
		}
	}

	unsigned long new_channel_flags;
	if (refuse_reason == _network_connect_refuse_reason_none)
	{
		new_channel_flags = 0;

		/* what the other side only transmits, this side only receives */
		SET_BIT(new_channel_flags, _network_channel_transmit_only_bit, TEST_BIT(message->requested_channel_flags, _network_channel_receive_only_bit));
		SET_BIT(new_channel_flags, _network_channel_receive_only_bit, TEST_BIT(message->requested_channel_flags, _network_channel_transmit_only_bit));
		SET_BIT(new_channel_flags, _network_channel_voice_only_bit, TEST_BIT(message->requested_channel_flags, _network_channel_voice_only_bit));
		SET_BIT(new_channel_flags, _network_channel_delivery_notification_bit, TEST_BIT(message->requested_channel_flags, _network_channel_delivery_notification_bit));
		SET_BIT(new_channel_flags, _network_channel_reliable_messages_bit, TEST_BIT(message->requested_channel_flags, _network_channel_reliable_messages_bit));
		SET_BIT(new_channel_flags, _network_channel_simulation_bit, TEST_BIT(message->requested_channel_flags, _network_channel_simulation_bit));

		if (!c_network_channel::valid_channel_flags(new_channel_flags))
		{
			refuse_reason = _network_connect_refuse_reason_invalid_channel_flags;
		}
	}

	if (refuse_reason == _network_connect_refuse_reason_none)
	{
#ifdef _XBOX
		long address_platform = _transport_platform_xbox;
#else
		long address_platform = _transport_platform_pc;
#endif
		bool found = false;
		s_transport_secure_address incoming_secure_address;
		s_transport_secure_key incoming_secure_key;
		s_transport_secure_identifier incoming_secure_identifier = message->session_id;
		long incoming_secure_key_slot;

		if (transport_secure_address_retrieve(
			incoming_address,
			address_platform,
			&incoming_secure_key_slot,
			&incoming_secure_identifier,
			&incoming_secure_key,
			&incoming_secure_address))
		{
			for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
			{
				s_channel_observer *observer = &m_channel_observers[observer_index];
				if (observer->state != _observer_state_none &&
					transport_secure_address_compare(&incoming_secure_address, &observer->remote_secure_address) &&
					observer->owner_flags != 0)
				{
					c_network_channel *channel = network_channel_get(observer->network_channel_index);
					transport_address existing_channel_address;
					bool existing_channel_address_valid = channel->get_remote_address(&existing_channel_address);
					unsigned long existing_remote_identifier = channel->get_remote_identifier();
					unsigned long identifier_delta = message->channel_identifier - existing_remote_identifier;

					if (channel->closed())
					{
					}
					else
					{
						match_assert(THIS_FILE, 3488, existing_channel_address_valid);

						if (!transport_address_equivalent(&existing_channel_address, incoming_address, false))
						{
							s_transport_secure_address existing_secure_address;
							s_transport_secure_identifier existing_secure_identifier;
							long existing_secure_key_slot;   /* not set for the events below when the address is not found */

							if (transport_secure_address_retrieve(
								&existing_channel_address,
								address_platform,
								&existing_secure_key_slot,
								&existing_secure_identifier,
								NULL,
								&existing_secure_address))
							{
								match_assert(THIS_FILE, 3500, transport_secure_address_compare(&existing_secure_address, &incoming_secure_address));
							}

							if (transport_secure_connection_status(&existing_channel_address) == _transport_secure_connection_established)
							{
								NETWORK_EVENT(_network_event_level_warning, (
									"networking:channel:connect: new secure connection with existing ESTABLISHED secure connection (current '%s'/%d key %d [%s]) for '%s'/%d key %d [%s]",
									transport_address_get_string(&existing_channel_address),
									existing_remote_identifier,
									existing_secure_key_slot,
									transport_secure_identifier_get_string(&existing_secure_identifier),
									transport_address_get_string(incoming_address),
									message->channel_identifier,
									incoming_secure_key_slot,
									transport_secure_identifier_get_string(&incoming_secure_identifier)));
							}

							NETWORK_EVENT(_network_event_level_message, (
								"networking:channel:connect: new secure connection on incoming channel (current '%s'/%d key %d [%s]) for '%s'/%d key %d [%s]",
								transport_address_get_string(&existing_channel_address),
								existing_remote_identifier,
								existing_secure_key_slot,
								transport_secure_identifier_get_string(&existing_secure_identifier),
								transport_address_get_string(incoming_address),
								message->channel_identifier,
								incoming_secure_key_slot,
								transport_secure_identifier_get_string(&incoming_secure_identifier)));
							channel->close(_network_channel_reason_connect_reinitiated);
						}
						else if (existing_remote_identifier == NONE)
						{
							NETWORK_EVENT(_network_event_level_message, (
								"networking:channel:connect: establishing currently-open channel (current '%s'/%d, incoming '%s'/%d)",
								transport_address_get_string(&existing_channel_address),
								existing_remote_identifier,
								transport_address_get_string(incoming_address),
								message->channel_identifier));
						}
						else if (identifier_delta > 0)
						{
							NETWORK_EVENT(_network_event_level_message, (
								"networking:channel:connect: closing and reopening incoming channel (current '%s'/%d, incoming '%s'/%d)",
								transport_address_get_string(&existing_channel_address),
								existing_remote_identifier,
								transport_address_get_string(incoming_address),
								message->channel_identifier));
							channel->close(_network_channel_reason_connect_reinitiated);
						}
						/* never true: the difference is unsigned, so old channels are reopened as well */
						else if (identifier_delta < 0)
						{
							NETWORK_EVENT(_network_event_level_warning, (
								"channel:connect: ignoring old incoming channel (current '%s'/%d, incoming '%s'/%d)",
								transport_address_get_string(&existing_channel_address),
								existing_remote_identifier,
								transport_address_get_string(incoming_address),
								message->channel_identifier));
							refuse_reason = _network_connect_refuse_reason_old_identifier;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_message, (
								"networking:channel:connect: duplicate incoming channel (current '%s'/%d, incoming '%s'/%d)",
								transport_address_get_string(&existing_channel_address),
								existing_remote_identifier,
								transport_address_get_string(incoming_address),
								message->channel_identifier));
						}
					}

					if (refuse_reason == _network_connect_refuse_reason_none)
					{
						if (channel->closed())
						{
							transport_secure_connection_initiate(incoming_address);
							observer->secure_connection_address = *incoming_address;
							observer->secure_connection_key_slot = incoming_secure_key_slot;
							observer->secure_connection_identifier = incoming_secure_identifier;
							observer->secure_connection_key = incoming_secure_key;
							observer->secure_connection_owner = NONE;

							channel->open(incoming_address, &incoming_secure_identifier, false);

							match_assert(THIS_FILE, 3580, !TEST_BIT(new_channel_flags, _network_channel_transmit_only_bit) && !channel->is_transmit_only());
							match_assert(THIS_FILE, 3581, !TEST_BIT(new_channel_flags, _network_channel_receive_only_bit) && !channel->is_receive_only());
							match_assert(THIS_FILE, 3582, !TEST_BIT(new_channel_flags, _network_channel_voice_only_bit) && !channel->is_voice_only());
							match_assert(THIS_FILE, 3584, TEST_BIT(new_channel_flags, _network_channel_reliable_messages_bit) && channel->has_reliable_messaging());
							match_assert(THIS_FILE, 3585, TEST_BIT(new_channel_flags, _network_channel_delivery_notification_bit) && channel->has_delivery_notification());
							match_assert(THIS_FILE, 3586, TEST_BIT(new_channel_flags, _network_channel_simulation_bit) && channel->simulation_can_be_established());

							change_observer_state(observer_index, _observer_state_connecting);
							observer->connection_attempts = 0;
							update_observer_connection_state(observer_index);
						}

						unsigned long channel_remote_identifier = channel->get_remote_identifier();
						transport_address channel_address;
						bool channel_address_valid = channel->get_remote_address(&channel_address);

						match_assert(THIS_FILE, 3606, channel_address_valid);
						match_assert(THIS_FILE, 3607, transport_address_equivalent(&channel_address, incoming_address, false));
						match_assert(THIS_FILE, 3608, transport_address_equivalent(&observer->secure_connection_address, incoming_address, false));
						match_assert(THIS_FILE, 3609, channel_remote_identifier==NONE || channel_remote_identifier==message->channel_identifier);

						NETWORK_EVENT(_network_event_level_message, (
							"channel:connect: incoming connection established (local %d) to '%s'/%d",
							channel->get_identifier(),
							transport_address_get_string(incoming_address),
							message->channel_identifier));

						channel->establish(message->channel_identifier);
						update_observer_secure_state(observer_index);
						update_observer_connection_state(observer_index);
					}

					found = true;
					break;
				}
			}
		}

		if (!found)
		{
			refuse_reason = _network_connect_refuse_reason_unknown_stranger;
		}
	}

	if (refuse_reason != _network_connect_refuse_reason_none)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:channel:connect: incoming connection refused (%s) to '%s'",
			network_message_connect_refuse_get_reason_string(refuse_reason),
			transport_address_get_string(incoming_address)));

		s_network_message_connect_refuse refuse_message;
		refuse_message.remote_channel_identifier = message->channel_identifier;
		refuse_message.connect_refuse_reason = (e_network_connect_refuse_reason)refuse_reason;
		m_message_gateway->send_message_directed(incoming_address, _network_message_connect_refuse, sizeof(refuse_message), &refuse_message);
	}
}

void c_network_observer::destroy_channels()
{
	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none)
		{
			c_network_channel *channel = network_channel_get(observer->network_channel_index);
			if (!channel->closed())
			{
				channel->close(_network_channel_reason_channel_deleted);
				update_observer_connection_state(observer_index);
			}
			network_channel_delete(observer->network_channel_index);
			observer->network_channel_index = NONE;
		}
	}
}

void c_network_observer::recreate_channels()
{
	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none)
		{
			unsigned long const channel_flags = FLAG(_network_channel_delivery_notification_bit) | FLAG(_network_channel_reliable_messages_bit) | FLAG(_network_channel_simulation_bit);
			match_assert(THIS_FILE, 3700, observer->network_channel_index==NONE);

			char remote_address_string[256];
			transport_secure_address_to_string(&observer->remote_secure_address, remote_address_string, sizeof(remote_address_string), false, false);
			observer->network_channel_index = network_channel_new(remote_address_string, channel_flags);

			if (observer->network_channel_index != NONE)
			{
				c_network_channel *network_channel = network_channel_get(observer->network_channel_index);
				network_channel->attach_observer(this);
				match_assert(THIS_FILE, 3712, network_channel->observer_attached());
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:observer: unable to allocate network channel to recreate connection to [%s]",
					transport_secure_address_get_string(&observer->remote_secure_address)));
			}

			update_observer_secure_state(observer_index);
			update_observer_connection_state(observer_index);
			update_observer_connection_initiation(observer_index);
		}
	}
}

bool c_network_observer::get_simple_status(
	long observer_index,
	long *current_rtt_msec,
	real *current_packet_rate,
	long *current_throughput_bps,
	long *current_packet_loss_percentage)
{
	bool observer_valid = false;

	match_assert(THIS_FILE, 3742, current_rtt_msec);
	match_assert(THIS_FILE, 3743, current_packet_rate);
	match_assert(THIS_FILE, 3744, current_throughput_bps);
	match_assert(THIS_FILE, 3745, current_packet_loss_percentage);

	if (observer_index >= 0 && observer_index < k_network_maximum_observers)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none && observer->stream.active)
		{
			*current_rtt_msec = observer->stream.current_rtt;
			*current_packet_rate = observer->stream.current_packet_rate;
			*current_throughput_bps = observer->stream.recent_period_throughput_bps;
			*current_packet_loss_percentage = (long)(observer->packet_loss_statistics.average_values_in_window() * 100.0f);
			observer_valid = true;
		}
	}

	return observer_valid;
}

char const *c_network_observer::get_owner_type_string(
	e_network_observer_owner owner_type)
{
	char const *type_string = "<unknown>";
	if (owner_type >= 0 && owner_type < k_network_observer_owner_count)
	{
		type_string = g_owner_type_strings[owner_type];
	}
	return type_string;
}

char const *c_network_observer::get_expansion_state_string(
	long expansion_state)
{
	char const *state_string = "<unknown>";
	if (expansion_state >= 0 && expansion_state < k_observer_stream_expansion_state_count)
	{
		state_string = g_expansion_state_strings[expansion_state];
	}
	return state_string;
}

bool c_network_observer::get_global_status(
	long *estimated_bps,
	bool *estimated_bandwidth_reliable,
	long *maximum_throughput_bps,
	long *congestion_bps,
	real *transmission_rate,
	long *transmission_bps)
{
	match_assert(THIS_FILE, 3800, estimated_bps);
	match_assert(THIS_FILE, 3801, maximum_throughput_bps);
	match_assert(THIS_FILE, 3802, congestion_bps);
	match_assert(THIS_FILE, 3803, transmission_rate);
	match_assert(THIS_FILE, 3804, transmission_bps);

	*estimated_bps = m_bandwidth_estimated_bps;
	*estimated_bandwidth_reliable = m_bandwidth_estimate_reliable;
	*maximum_throughput_bps = m_bandwidth_maximum_throughput_bps;
	*congestion_bps = m_bandwidth_congestion_bps;
	*transmission_rate = m_bandwidth_statistics.average_events_per_second();
	*transmission_bps = (long)(m_bandwidth_statistics.average_values_per_second() * 8.0f);

	return true;
}

bool c_network_observer::get_observer_status(
	long observer_index,
	char const **channel_name,
	char const **state_string,
	char const **brief_state_string,
	real *target_packet_rate,
	long *target_bandwidth_bps,
	long *target_packet_window_bytes,
	real *packets_received_per_second,
	real *incoming_bandwidth_bps,
	real *packets_transmitted_per_second,
	real *outgoing_bandwidth_bps,
	long *outgoing_window_size_packets,
	long *outgoing_window_size_bytes,
	long *flood_window_size,
	real *flood_window_aperture_seconds,
	real *flood_window_loss_percentage,
	real *flood_window_latency_average_msec,
	real *flood_window_warning_fraction,
	char const **expansion_state_string,
	long *known_good_rtt,
	long *known_good_rtt_blocking_events,
	long *current_rtt,
	long *current_transmission_bps,
	long *current_throughput_bps,
	bool *throttled,
	long *throttle_restore_bps,
	long *throttle_restore_window_size,
	real *throttle_restore_packet_rate,
	long *throttle_cookie_count,
	bool *growing,
	bool *growth_baseline_valid,
	long *growth_baseline_bps,
	long *growth_baseline_window_size,
	real *growth_baseline_packet_rate,
	long *growth_baseline_rtt,
	long *growth_baseline_throughput_bps)
{
	bool observer_valid = false;

	match_assert(THIS_FILE, 3856, channel_name);
	match_assert(THIS_FILE, 3857, state_string);
	match_assert(THIS_FILE, 3858, brief_state_string);
	match_assert(THIS_FILE, 3859, target_packet_rate);
	match_assert(THIS_FILE, 3860, target_bandwidth_bps);
	match_assert(THIS_FILE, 3861, target_packet_window_bytes);
	match_assert(THIS_FILE, 3862, packets_received_per_second);
	match_assert(THIS_FILE, 3863, incoming_bandwidth_bps);
	match_assert(THIS_FILE, 3864, packets_transmitted_per_second);
	match_assert(THIS_FILE, 3865, outgoing_bandwidth_bps);
	match_assert(THIS_FILE, 3866, outgoing_window_size_packets);
	match_assert(THIS_FILE, 3867, outgoing_window_size_bytes);
	match_assert(THIS_FILE, 3868, flood_window_size);
	match_assert(THIS_FILE, 3869, flood_window_aperture_seconds);
	match_assert(THIS_FILE, 3870, flood_window_loss_percentage);
	match_assert(THIS_FILE, 3871, flood_window_latency_average_msec);
	match_assert(THIS_FILE, 3872, flood_window_warning_fraction);
	match_assert(THIS_FILE, 3873, expansion_state_string);
	match_assert(THIS_FILE, 3874, known_good_rtt);
	match_assert(THIS_FILE, 3875, known_good_rtt_blocking_events);
	match_assert(THIS_FILE, 3876, current_rtt);
	match_assert(THIS_FILE, 3877, current_transmission_bps);
	match_assert(THIS_FILE, 3878, current_throughput_bps);
	match_assert(THIS_FILE, 3879, throttled);
	match_assert(THIS_FILE, 3880, throttle_restore_bps);
	match_assert(THIS_FILE, 3881, throttle_restore_window_size);
	match_assert(THIS_FILE, 3882, throttle_restore_packet_rate);
	match_assert(THIS_FILE, 3883, throttle_cookie_count);
	match_assert(THIS_FILE, 3884, growing);
	match_assert(THIS_FILE, 3885, growth_baseline_valid);
	match_assert(THIS_FILE, 3886, growth_baseline_bps);
	match_assert(THIS_FILE, 3887, growth_baseline_window_size);
	match_assert(THIS_FILE, 3888, growth_baseline_packet_rate);
	match_assert(THIS_FILE, 3889, growth_baseline_rtt);
	match_assert(THIS_FILE, 3890, growth_baseline_throughput_bps);

	if (observer_index >= 0 && observer_index < k_network_maximum_observers)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none)
		{
			c_network_channel *channel = network_channel_get(observer->network_channel_index);
			match_assert(THIS_FILE, 3900, observer->state>=0 && observer->state<k_observer_state_count);

			*channel_name = channel->get_name();
			*state_string = g_observer_state_strings[observer->state];
			*brief_state_string = g_observer_brief_state_strings[observer->state];

			if (observer->stream.active)
			{
				*target_packet_rate = observer->stream.current_packet_rate;
				*target_bandwidth_bps = observer->stream.current_bandwidth_bps;
				*target_packet_window_bytes = observer->stream.current_window_size_bytes;
			}
			else
			{
				*target_packet_rate = observer->target_packet_rate;
				*target_bandwidth_bps = observer->target_bandwidth_bps;
				*target_packet_window_bytes = observer->target_packet_window_bytes;
			}

			*packets_transmitted_per_second = observer->transmitted_bytes_statistics.average_events_per_second();
			*outgoing_bandwidth_bps = observer->transmitted_bytes_statistics.average_values_per_second() * 8.0f;
			*outgoing_window_size_packets = channel->get_connection_window_size_packets();
			*outgoing_window_size_bytes = channel->get_connection_window_size_bytes();

			*packets_received_per_second = observer->received_bytes_statistics.average_events_per_second();
			*incoming_bandwidth_bps = observer->received_bytes_statistics.average_values_per_second() * 8.0f;

			*flood_window_size = observer->packet_loss_statistics.window_size();
			*flood_window_aperture_seconds = (real)observer->packet_loss_statistics.window_aperture_msec() / 1000.0f;
			*flood_window_loss_percentage = observer->packet_loss_statistics.average_values_in_window() * 100.0f;
			*flood_window_latency_average_msec = observer->packet_round_trip_statistics.average_values_in_window();
			*flood_window_warning_fraction = observer->packet_warning_statistics.average_values_in_window();

			*expansion_state_string = "";
			*known_good_rtt = 0;
			*known_good_rtt_blocking_events = 0;
			*current_rtt = 0;
			*current_throughput_bps = 0;
			*current_transmission_bps = 0;
			*throttled = false;
			*throttle_restore_bps = 0;
			*throttle_cookie_count = 0;
			*growing = false;
			*growth_baseline_valid = false;
			*growth_baseline_bps = 0;
			*growth_baseline_rtt = 0;
			*growth_baseline_throughput_bps = 0;

			if (observer->stream.active)
			{
				match_assert(THIS_FILE, 3949, observer->stream.expansion_state>=0 && observer->stream.expansion_state<k_observer_stream_expansion_state_count);

				*expansion_state_string = g_observer_brief_expansion_state_strings[observer->stream.expansion_state];
				*known_good_rtt = observer->stream.known_good_rtt;
				*known_good_rtt_blocking_events = observer->stream.known_good_rtt_blocking_events;
				*current_rtt = observer->stream.current_rtt;
				*current_transmission_bps = stream_get_current_transmission_bps(observer_index);
				*current_throughput_bps = stream_get_current_throughput_bps(observer_index);

				if (observer->stream.throttled)
				{
					*throttled = true;
					*throttle_restore_bps = observer->stream.throttle_restore_bps;
					*throttle_restore_window_size = observer->stream.throttle_restore_window_size;
					*throttle_restore_packet_rate = observer->stream.throttle_restore_packet_rate;
				}
				*throttle_cookie_count = observer->stream.throttle_cookie_count;

				if (observer->stream.expansion_state == _observer_stream_expansion_state_growing ||
					observer->stream.expansion_state == _observer_stream_expansion_state_accepted)
				{
					*growing = true;
				}

				if (observer->stream.growth_baseline_valid)
				{
					*growth_baseline_valid = true;
					*growth_baseline_bps = observer->stream.growth_baseline_bps;
					*growth_baseline_window_size = observer->stream.growth_baseline_window_size;
					*growth_baseline_packet_rate = observer->stream.growth_baseline_packet_rate;
					*growth_baseline_rtt = observer->stream.growth_baseline_rtt;
					*growth_baseline_throughput_bps = observer->stream.growth_baseline_throughput_bps;
				}
			}

			observer_valid = true;
		}
	}

	return observer_valid;
}

bool c_network_observer::format_observer_status(
	long observer_index,
	char *buffer,
	long buffer_size)
{
	bool observer_status_formatted = false;
	csstrnzcpy(buffer, "", buffer_size);

	char const *channel_name;
	char const *state_string;
	char const *brief_state_string;
	real target_packet_rate;
	long target_bandwidth_bps;
	long target_packet_window_bytes;
	real packets_received_per_second;
	real incoming_bandwidth_bps;
	real packets_transmitted_per_second;
	real outgoing_bandwidth_bps;
	long outgoing_window_size_packets;
	long outgoing_window_size_bytes;
	long packet_window_size;
	real packet_window_aperture_seconds;
	real packet_window_loss_percentage;
	real packet_window_latency_average_msec;
	real packet_window_warning_fraction;
	char const *expansion_state_string;
	long known_good_rtt_msec;
	long known_good_rtt_blocking_events;
	long current_rtt_msec;
	long current_transmission_bps;
	long current_throughput_bps;
	bool throttled;
	long throttle_restore_bps;
	long throttle_restore_window_size;
	real throttle_restore_packet_rate;
	long throttle_cookie_count;
	bool growing;
	bool growth_baseline_valid;
	long growth_baseline_bps;
	long growth_baseline_window_size;
	real growth_baseline_packet_rate;
	long growth_baseline_rtt;
	long growth_baseline_throughput_bps;

	if (get_observer_status(
		observer_index,
		&channel_name,
		&state_string,
		&brief_state_string,
		&target_packet_rate,
		&target_bandwidth_bps,
		&target_packet_window_bytes,
		&packets_received_per_second,
		&incoming_bandwidth_bps,
		&packets_transmitted_per_second,
		&outgoing_bandwidth_bps,
		&outgoing_window_size_packets,
		&outgoing_window_size_bytes,
		&packet_window_size,
		&packet_window_aperture_seconds,
		&packet_window_loss_percentage,
		&packet_window_latency_average_msec,
		&packet_window_warning_fraction,
		&expansion_state_string,
		&known_good_rtt_msec,
		&known_good_rtt_blocking_events,
		&current_rtt_msec,
		&current_transmission_bps,
		&current_throughput_bps,
		&throttled,
		&throttle_restore_bps,
		&throttle_restore_window_size,
		&throttle_restore_packet_rate,
		&throttle_cookie_count,
		&growing,
		&growth_baseline_valid,
		&growth_baseline_bps,
		&growth_baseline_window_size,
		&growth_baseline_packet_rate,
		&growth_baseline_rtt,
		&growth_baseline_throughput_bps))
	{
		csnzappendf(
			buffer,
			buffer_size,
			"%s %s: %.0fms/%.1f%% rx%.1f/%.1fkb tx%.1f/%.1fkb/%d",
			brief_state_string,
			channel_name,
			packet_window_latency_average_msec,
			packet_window_loss_percentage,
			packets_received_per_second,
			incoming_bandwidth_bps / 1024.0f,
			packets_transmitted_per_second,
			outgoing_bandwidth_bps / 1024.0f,
			outgoing_window_size_bytes);

		if (target_packet_rate >= 0.0f || target_bandwidth_bps != NONE || target_packet_window_bytes != NONE)
		{
			csnzappendf(
				buffer,
				buffer_size,
				" d%.1f/%.0fkb/%d",
				target_packet_rate,
				(real)target_bandwidth_bps / 1024.0f,
				target_packet_window_bytes);
		}

		if (expansion_state_string != NULL && expansion_state_string[0] != '\0')
		{
			csnzappendf(
				buffer,
				buffer_size,
				" %s/rtt%d[%d/%d]/tp%.1f/c%d",
				expansion_state_string,
				current_rtt_msec,
				known_good_rtt_msec,
				known_good_rtt_blocking_events,
				(real)current_throughput_bps / 1024.0f,
				throttle_cookie_count);

			if (throttled)
			{
				csnzappendf(
					buffer,
					buffer_size,
					" thr%.1f/%.1fkb/%dw",
					throttle_restore_packet_rate,
					(real)throttle_restore_bps / 1024.0f,
					throttle_restore_window_size);
			}

			if (growing || growth_baseline_valid)
			{
				csnzappendf(
					buffer,
					buffer_size,
					" %c-%.1f/%.1fkb/%dw/rtt%3d/tp%4.1f",
					growing ? 'G' : 'B',
					growth_baseline_packet_rate,
					(real)growth_baseline_bps / 1024.0f,
					growth_baseline_window_size,
					growth_baseline_rtt,
					(real)growth_baseline_throughput_bps / 1024.0f);
			}
		}

		observer_status_formatted = true;
	}

	return observer_status_formatted;
}

char const *c_network_observer::get_name(
	long observer_index) const
{
	s_channel_observer const *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 4082, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4083, observer->state!=_observer_state_none);

	c_network_channel *channel = network_channel_get(observer->network_channel_index);
	return channel->get_name();
}

bool stream_expansion_compare_candidates(
	long candidate1_index,
	long candidate2_index,
	void const *context)
{
	real const *candidate_desires = (real const *)context;

	match_assert(THIS_FILE, 4098, candidate_desires);
	match_assert(THIS_FILE, 4099, candidate1_index>=0 && candidate1_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4100, candidate2_index>=0 && candidate2_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4101, candidate1_index!=candidate2_index);

	return candidate_desires[candidate1_index] < candidate_desires[candidate2_index];
}

void c_network_observer::stream_update()
{
	bool use_stream_control = m_online_network_environment;
	if (network_globals.disable_stream_control)
	{
		use_stream_control = false;
	}

	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none)
		{
			c_network_channel *channel = network_channel_get(observer->network_channel_index);

			if (observer->stream.active)
			{
				if (!use_stream_control ||
					!channel->connected() ||
					channel->simulation_attached() != observer->stream.is_simulation ||
					channel->simulation_is_authority() != observer->stream.is_simulation_authority)
				{
					stream_dispose(observer_index);
					stream_end_current_period(false, false);
				}
			}

			if (channel->connected() && use_stream_control && !observer->stream.active)
			{
				stream_initialize(observer_index);
				stream_end_current_period(false, false);
			}

			match_assert(THIS_FILE, 4153, observer->stream.active==(use_stream_control && channel->connected()));

			if (observer->stream.active)
			{
				bool is_load_bearing = false;

				for (long owner_index = 0; owner_index < k_network_observer_owner_count; owner_index++)
				{
					if (TEST_BIT(observer->owner_flags, owner_index))
					{
						c_network_channel_owner *owner = m_owners[owner_index].owner;
						match_assert(THIS_FILE, 4168, owner!=NULL);
						if (owner->channel_is_load_bearing(observer_index))
						{
							is_load_bearing = true;
							break;
						}
					}
				}

				if (voice_data_available(observer_index, true, NULL))
				{
					is_load_bearing = true;
				}

				if (is_load_bearing != observer->stream.is_load_bearing)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:observer:stream: '%s' become %s",
						get_name(observer_index),
						is_load_bearing ? "LOAD-BEARING" : "UNLOADED"));
					observer->stream.is_load_bearing = is_load_bearing;
				}
			}
		}
	}

	for (long observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none && observer->stream.active)
		{
			stream_monitor(observer_index);
		}
	}

	if (network_time_since(m_stream_expansion_timestamp) >= m_configuration->observer_stream_expansion_interval_msec)
	{
		long sorted_stream_indices[k_network_maximum_observers];
		long stream_candidate_count = 0;
		real stream_candidate_desires[k_network_maximum_observers];
		long observer_index;
		long stream_index;

		memset(stream_candidate_desires, 0, sizeof(stream_candidate_desires));
		m_stream_period_growth_initiated_count = 0;

		for (observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
		{
			s_channel_observer *observer = &m_channel_observers[observer_index];
			if (observer->state != _observer_state_none && observer->stream.active)
			{
				match_assert(THIS_FILE, 4240, stream_candidate_count<k_network_maximum_observers);
				sorted_stream_indices[stream_candidate_count++] = observer_index;
				stream_candidate_desires[observer_index] = stream_expansion_calculate_desire(observer_index);
			}
		}

		m_stream_period_growth_maximum_count = observer_round(m_configuration->stream_growth_maximum_fraction * (real)stream_candidate_count);
		m_stream_period_growth_maximum_count = PIN(m_stream_period_growth_maximum_count, 1, m_configuration->stream_growth_maximum_count);

		qsort_4byte(sorted_stream_indices, stream_candidate_count, stream_expansion_compare_candidates, stream_candidate_desires);

		for (stream_index = 0; stream_index < stream_candidate_count; stream_index++)
		{
			long local_observer_index = sorted_stream_indices[stream_index];
			s_channel_observer *observer = &m_channel_observers[local_observer_index];

			match_assert(THIS_FILE, 4259, local_observer_index>=0 && local_observer_index<k_network_maximum_observers);
			match_assert(THIS_FILE, 4260, observer->state!=_observer_state_none);
			match_assert(THIS_FILE, 4261, observer->stream.active);

			stream_expansion_decide_state(local_observer_index);
		}

		stream_update_period();

		for (observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
		{
			s_channel_observer *observer = &m_channel_observers[observer_index];
			if (observer->state != _observer_state_none && observer->stream.active)
			{
				stream_expansion_finalize_state(observer_index);
			}
		}

		m_stream_expansion_timestamp = network_time_get();
	}

	stream_update_period();
}

void c_network_observer::stream_initialize(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	long packet_count;
	long existing_stream_bandwidth_bps = 0;
	long current_stream_count = 0;

	match_assert(THIS_FILE, 4313, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4314, !observer->stream.active);

	c_network_channel *channel = network_channel_get(observer->network_channel_index);
	match_assert(THIS_FILE, 4317, channel);

	for (long other_observer_index = 0; other_observer_index < k_network_maximum_observers; other_observer_index++)
	{
		s_channel_observer *other_observer = &m_channel_observers[other_observer_index];
		if (other_observer->state != _observer_state_none && other_observer->stream.active)
		{
			match_assert(THIS_FILE, 4330, other_observer->stream.current_bandwidth_bps>0);
			current_stream_count++;
			existing_stream_bandwidth_bps += other_observer->stream.current_bandwidth_bps;
		}
	}

	long initial_bps = m_configuration->stream_initial_bps;
	long new_total_bandwidth_bps = existing_stream_bandwidth_bps + initial_bps;
	long total_bandwidth_cap_bps;

	if (is_dedicated_server())
	{
		total_bandwidth_cap_bps = m_configuration->stream_initial_total_bps_dedicated;
	}
	else if (m_bandwidth_estimate_reliable)
	{
		total_bandwidth_cap_bps = MIN((m_bandwidth_estimated_bps * 3) / 4, m_configuration->stream_initial_total_bps_reliable);
	}
	else
	{
		total_bandwidth_cap_bps = MIN(m_bandwidth_estimated_bps / 2, m_configuration->stream_initial_total_bps_unreliable);
	}

	if (network_time_since(m_stream_reset_timestamp) <= m_configuration->stream_initial_startup_msec)
	{
		long initial_cap_bps = m_configuration->stream_initial_minimum_bps_per_stream * (current_stream_count + 1);
		total_bandwidth_cap_bps = MAX(total_bandwidth_cap_bps, initial_cap_bps);
	}

	if (new_total_bandwidth_bps > total_bandwidth_cap_bps)
	{
		new_total_bandwidth_bps = MAX(existing_stream_bandwidth_bps, total_bandwidth_cap_bps);
		initial_bps = new_total_bandwidth_bps / (current_stream_count + 1);
		initial_bps = MAX(initial_bps, m_configuration->stream_minimum_bps);

		if (current_stream_count > 0 && (real)existing_stream_bandwidth_bps > 0.0f)
		{
			real bandwidth_scale_factor = (real)(new_total_bandwidth_bps - initial_bps) / (real)existing_stream_bandwidth_bps;
			long other_observer_index;
			for (other_observer_index = 0; other_observer_index < k_network_maximum_observers; other_observer_index++)
			{
				s_channel_observer *other_observer = &m_channel_observers[other_observer_index];
				if (other_observer->state != _observer_state_none && other_observer->stream.active)
				{
					long new_bandwidth_bps = observer_round((real)other_observer->stream.current_bandwidth_bps * bandwidth_scale_factor);
					long new_window_size = observer_round((real)other_observer->stream.current_window_size_bytes * bandwidth_scale_factor);
					new_bandwidth_bps = MAX(new_bandwidth_bps, m_configuration->stream_minimum_bps);
					new_window_size = MAX(new_window_size, m_configuration->packet_window_minimum_bytes);
					/* an original bug: these are the flags of the new stream, which are set only below, so the other streams can get a wrong packet rate */
					real packet_rate = packet_rate_get_maximum_given_bandwidth_bps(new_bandwidth_bps, observer->stream.is_simulation, observer->stream.is_simulation_client);
					stream_set_parameters(other_observer_index, new_bandwidth_bps, new_window_size, packet_rate);
				}
			}
		}
	}

	memset(&observer->stream, 0, sizeof(observer->stream));
	observer->stream.active = true;
	observer->stream.is_load_bearing = false;
	observer->stream.is_simulation = channel->simulation_attached();
	observer->stream.is_simulation_authority = channel->simulation_is_authority();
	observer->stream.is_simulation_client = channel->simulation_attached() && !channel->simulation_is_authority();
	observer->stream.expansion_state = _observer_stream_expansion_state_cautious;
	observer->stream.cautious_timestamp = NONE;
	observer->stream.last_acknowledgement_timestamp = NONE;
	observer->stream.last_growth_attempt_timestamp = NONE;

	if (observer->stream.is_simulation)
	{
		stream_bandwidth_events_initialize(observer_index);
	}

	observer->stream.known_good_rtt = channel->get_connection_latency_average();
	observer->stream.known_good_rtt = MAX(observer->stream.known_good_rtt, m_configuration->stream_minimum_rtt_msec);
	observer->stream.known_good_rtt_blocking_events = 0;
	observer->stream.current_rtt = observer->stream.known_good_rtt;
	observer->stream.current_rtt_interval = 0;

	real initial_packet_rate = packet_rate_get_maximum_given_bandwidth_bps(
		initial_bps,
		observer->stream.is_simulation,
		observer->stream.is_simulation_client);
	long window_packet_size_bytes;
	long initial_window_size_bytes = packet_window_get_ideal_size(
		observer->stream.known_good_rtt,
		initial_bps,
		initial_packet_rate,
		&packet_count,
		&window_packet_size_bytes);

	if (m_configuration->generate_stream_events)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:observer:stream: '%s' created (count %d, bw %.1fkb, est/cap %.1f/%.1fkb) at %.1f/%.1fkb rtt%d window %dx%d= %d",
			get_name(observer_index),
			current_stream_count,
			(real)existing_stream_bandwidth_bps / 1024.0f,
			(real)m_bandwidth_estimated_bps / 1024.0f,
			(real)total_bandwidth_cap_bps / 1024.0f,
			initial_packet_rate,
			(real)initial_bps / 1024.0f,
			observer->stream.known_good_rtt,
			packet_count,
			window_packet_size_bytes,
			initial_window_size_bytes));
	}

	stream_set_parameters(observer_index, initial_bps, initial_window_size_bytes, initial_packet_rate);
}

void c_network_observer::stream_dispose(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 4462, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4463, observer->stream.active);

	if (observer->stream.is_simulation)
	{
		stream_bandwidth_events_record_disconnection(observer_index);
	}

	observer->stream.active = false;

	if (m_configuration->generate_stream_events)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:observer:stream: '%s' destroyed",
			get_name(observer_index)));
	}
}

void c_network_observer::stream_update_period()
{
	long period_time = network_time_since(m_stream_period_start_timestamp);

	if (m_stream_period_restart_flag || period_time >= m_configuration->stream_period_maximum_msec)
	{
		if (m_stream_period_restart_abort_expansion_flag)
		{
			long observer_index;
			for (observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
			{
				s_channel_observer *observer = &m_channel_observers[observer_index];
				if (observer->state != _observer_state_none && observer->stream.active)
				{
					if (observer->stream.expansion_state == _observer_stream_expansion_state_growing ||
						observer->stream.expansion_state == _observer_stream_expansion_state_accepted)
					{
						stream_expansion_abort_growth(observer_index);
					}
				}
			}
		}
		else if (period_time >= m_configuration->stream_throughput_recording_period_minimum_msec)
		{
			char const *throughput_reason = NULL;
			char throughput_reason_buffer[1024];
			char monitor_buffer[1024];
			long stream_count = 0;
			long satiated_stream_count = 0;
			long throttled_stream_count = 0;
			long total_throughput_bps = 0;

			csstrnzcpy(throughput_reason_buffer, "", sizeof(throughput_reason_buffer));
			throughput_reason = throughput_reason_buffer;
			csstrnzcpy(monitor_buffer, "", sizeof(monitor_buffer));

			long observer_index;
			for (observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
			{
				s_channel_observer *observer = &m_channel_observers[observer_index];
				if (observer->state != _observer_state_none && observer->stream.active)
				{
					long transmission_bps = stream_get_current_transmission_bps(observer_index);
					long period_throughput_bps = stream_get_current_throughput_bps(observer_index);
					bool bandwidth_is_satiated = !observer->stream.period_bandwidth_restricted || period_throughput_bps >= m_configuration->stream_throughput_satiated_bandwidth_bps;
					bool packet_rate_is_satiated = !observer->stream.current_packet_rate_limiting;

					stream_count++;
					throttled_stream_count += observer->stream.throttle_cookie_count > 0;
					if (bandwidth_is_satiated && packet_rate_is_satiated)
					{
						satiated_stream_count++;
					}

					observer->stream.recent_period_transmission_bps = transmission_bps;
					observer->stream.recent_period_throughput_bps = period_throughput_bps;
					total_throughput_bps += period_throughput_bps;

					if (observer->stream.is_simulation)
					{
						stream_bandwidth_events_record_period(observer_index, transmission_bps, period_throughput_bps);
					}

					if (stream_count > 1)
					{
						csnzappendf(throughput_reason_buffer, sizeof(throughput_reason_buffer), " ");
					}

					csnzappendf(
						throughput_reason_buffer,
						sizeof(throughput_reason_buffer),
						"%s: %.1fkb/%.1f/%d tp%.1fkb%s%s%s%s%s",
						get_name(observer_index),
						(real)observer->stream.current_bandwidth_bps / 1024.0f,
						observer->stream.current_packet_rate,
						observer->stream.current_window_size_bytes,
						(real)period_throughput_bps / 1024.0f,
						observer->stream.period_bandwidth_restricted ? " BW-REST" : " BW-OK",
						observer->stream.current_packet_rate_limiting ? " R-LIM" : " R-OK",
						observer->stream.period_window_restricted ? " W-REST" : " W-OK",
						bandwidth_is_satiated ? " TP-SAT" : " TP-UNSAT",
						packet_rate_is_satiated ? " R-SAT" : " R-UNSAT");

					if (stream_count > 1)
					{
						csnzappendf(monitor_buffer, sizeof(monitor_buffer), " ");
					}

					csnzappendf(
						monitor_buffer,
						sizeof(monitor_buffer),
						"%s: tx%.1fkb tp%.1fkb",
						get_name(observer_index),
						(real)transmission_bps / 1024.0f,
						(real)period_throughput_bps / 1024.0f);
				}
			}

			if (stream_count > 0)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"networking:observer:bandwidth:monitor: [%d streams, %dms, %s]",
					stream_count,
					period_time,
					monitor_buffer));
			}

			if (throttled_stream_count == 0)
			{
				record_throughput_bandwidth(total_throughput_bps, stream_count, satiated_stream_count, period_time, throughput_reason);
			}
		}

		if (m_stream_period_restart_record_congestion_flag)
		{
			long stream_count = 0;
			long total_transmission_bps = 0;

			long observer_index;
			for (observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
			{
				s_channel_observer *observer = &m_channel_observers[observer_index];
				if (observer->state != _observer_state_none && observer->stream.active)
				{
					stream_count++;
					total_transmission_bps += stream_get_current_transmission_bps(observer_index);
				}
			}

			if (stream_count > 0)
			{
				record_congestion_bandwidth(total_transmission_bps, true);
			}
		}

		stream_begin_new_period();
	}

	m_stream_period_restart_flag = false;
	m_stream_period_restart_abort_expansion_flag = false;
	m_stream_period_restart_record_congestion_flag = false;
}

void c_network_observer::stream_begin_new_period()
{
	unsigned long timestamp = network_time_get();
	long period_length = network_time_since(m_stream_period_start_timestamp);

	long observer_index;
	for (observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none && observer->stream.active)
		{
			long period_transmission_bytes = observer->stream.period_transmission_bytes;
			long period_transmission_bps = stream_get_current_transmission_bps(observer_index);
			long period_throughput_bytes = observer->stream.period_throughput_bytes;
			long period_throughput_bps = stream_get_current_throughput_bps(observer_index);
			long current_rtt = observer->stream.current_rtt;

			if (period_transmission_bps > 0)
			{
				observer->stream.ever_bandwidth_restricted |= observer->stream.period_bandwidth_restricted;
				observer->stream.ever_packet_rate_limiting |= observer->stream.current_packet_rate_limiting;
				observer->stream.ever_window_restricted |= observer->stream.period_window_restricted;
			}

			if (observer->stream.ever_bandwidth_restricted ||
				observer->stream.ever_packet_rate_limiting ||
				observer->stream.ever_window_restricted)
			{
				observer->stream.limited_period_count++;
				observer->stream.unlimited_period_count = 0;
			}
			else
			{
				observer->stream.unlimited_period_count++;
				observer->stream.limited_period_count = 0;
			}

			if (current_rtt < observer->stream.known_good_rtt)
			{
				if (m_configuration->generate_stream_events)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:observer:stream: '%s' known good rtt %d -> %dms",
						get_name(observer_index),
						observer->stream.known_good_rtt,
						current_rtt));
				}
				observer->stream.known_good_rtt = current_rtt;
				observer->stream.known_good_rtt_blocking_events = 0;
			}

			if (m_configuration->generate_stream_events)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"networking:observer:stream: '%s' %s(period %dms) rtt%d tx%db/%.1fkb tp%db/%.1fkb%s%s%s",
					get_name(observer_index),
					observer->stream.limited_period_count > 0 ? "LIMIT" : "EMPTY",
					period_length,
					current_rtt,
					period_transmission_bytes,
					(real)period_transmission_bps / 1024.0f,
					period_throughput_bytes,
					(real)period_throughput_bps / 1024.0f,
					observer->stream.ever_bandwidth_restricted ? " BW-REST" : " BW-OK",
					observer->stream.ever_packet_rate_limiting ? " R-LIM" : " R-OK",
					observer->stream.ever_window_restricted ? " W-REST" : " W-OK"));
			}

			observer->stream.period_throughput_bytes = 0;
			observer->stream.period_transmission_bytes = 0;
			observer->stream.period_bandwidth_restricted = false;
			observer->stream.period_window_restricted = false;
		}
	}

	m_stream_period_start_timestamp = timestamp;
}

void c_network_observer::stream_end_current_period(
	bool abort_growth,
	bool congested)
{
	m_stream_period_restart_flag = true;
	if (abort_growth)
	{
		m_stream_period_restart_abort_expansion_flag = true;
	}
	if (congested)
	{
		m_stream_period_restart_record_congestion_flag = true;
	}
}

long c_network_observer::stream_get_current_throughput_bps(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	long period_throughput_bps = 0;

	match_assert(THIS_FILE, 4769, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4770, observer->stream.active);

	long period_msec = network_time_since(m_stream_period_start_timestamp);
	if (period_msec > 0)
	{
		period_throughput_bps = (observer->stream.period_throughput_bytes * 8 * 1000) / period_msec;
	}

	return period_throughput_bps;
}

long c_network_observer::stream_get_current_transmission_bps(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	long period_transmission_bps = 0;

	match_assert(THIS_FILE, 4789, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4790, observer->stream.active);

	long period_msec = network_time_since(m_stream_period_start_timestamp);
	if (period_msec > 0)
	{
		period_transmission_bps = (observer->stream.period_transmission_bytes * 8 * 1000) / period_msec;
	}

	return period_transmission_bps;
}

long c_network_observer::stream_get_current_latency_threshold(
	long observer_index,
	bool growing)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 4809, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4810, observer->stream.active);

	long latency_threshold_msec;
	if (!observer->stream.is_simulation)
	{
		latency_threshold_msec = m_configuration->stream_growth_out_of_game_maximum_rtt_increase_msec;
	}
	else if (growing)
	{
		latency_threshold_msec = m_configuration->stream_growth_simulation_maximum_rtt_increase_msec;
	}
	else
	{
		latency_threshold_msec = m_configuration->stream_non_growth_simulation_maximum_rtt_increase_msec;
	}
	return latency_threshold_msec;
}

void c_network_observer::stream_set_parameters(
	long observer_index,
	long bandwidth_bps,
	long window_size_bytes,
	real packet_rate)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 4842, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4843, observer->stream.active);
	match_assert(THIS_FILE, 4845, bandwidth_bps>=m_configuration->stream_minimum_bps);
	match_assert(THIS_FILE, 4846, window_size_bytes>=m_configuration->packet_window_minimum_bytes);

	bool packet_rate_limiting = packet_rate_is_limiting(
		packet_rate,
		observer->stream.is_load_bearing,
		observer->stream.is_simulation,
		observer->stream.is_simulation_client);

	observer->stream.current_bandwidth_bps = bandwidth_bps;
	observer->stream.current_packet_rate = packet_rate;
	observer->stream.current_packet_rate_limiting = packet_rate_limiting;
	observer->stream.current_window_size_bytes = window_size_bytes;
}

void c_network_observer::stream_packet_bandwidth_restricted(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 4868, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4869, observer->stream.active);

	observer->stream.period_bandwidth_restricted = true;
}

void c_network_observer::stream_packet_window_restricted(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 4882, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4883, observer->stream.active);

	observer->stream.period_window_restricted = true;
}

void c_network_observer::stream_packet_sent(
	long observer_index,
	long bytes_on_wire)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 4897, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4898, observer->stream.active);

	observer->stream.period_transmission_bytes += bytes_on_wire;
}

void c_network_observer::stream_packet_acknowledged(
	long observer_index,
	long bytes_on_wire,
	long round_trip_msec,
	long latency_average_msec)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	long ack_time_interval = 0;

	match_assert(THIS_FILE, 4915, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4916, observer->stream.active);

	observer->stream.period_throughput_bytes += bytes_on_wire;
	observer->stream.latency_average_msec = latency_average_msec;

	if (observer->stream.last_acknowledgement_timestamp != NONE)
	{
		ack_time_interval = network_time_since(observer->stream.last_acknowledgement_timestamp);
	}
	observer->stream.last_acknowledgement_timestamp = network_time_get();

	long delta_rtt = round_trip_msec - observer->stream.current_rtt;
	long delta_interval = ack_time_interval - observer->stream.current_rtt_interval;

	observer->stream.current_rtt += delta_rtt >> m_configuration->stream_rtt_average_gain_bits;
	observer->stream.current_rtt_interval += delta_interval >> m_configuration->stream_rtt_average_gain_bits;

	if (observer->stream.throttled)
	{
		long maximum_rtt = MAX(observer->stream.current_rtt, observer->stream.throttle_rtt);
		long throttle_elapsed_msec = network_time_since(observer->stream.throttle_timestamp);

		if (throttle_elapsed_msec >= m_configuration->stream_throttle_rtt_multiplier * maximum_rtt)
		{
			if (m_configuration->generate_stream_events)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:observer:stream: '%s' throttle-release %.1f/%.1fkb/%dw -> %.1f/%.1fkb/%dw (%d>%dx%d/%dms)",
					get_name(observer_index),
					observer->stream.current_packet_rate,
					(real)observer->stream.current_bandwidth_bps / 1024.0f,
					observer->stream.current_window_size_bytes,
					observer->stream.throttle_restore_packet_rate,
					(real)observer->stream.throttle_restore_bps / 1024.0f,
					observer->stream.throttle_restore_window_size,
					throttle_elapsed_msec,
					m_configuration->stream_throttle_rtt_multiplier,
					observer->stream.current_rtt,
					observer->stream.throttle_rtt));
			}

			stream_set_parameters(
				observer_index,
				observer->stream.throttle_restore_bps,
				observer->stream.throttle_restore_window_size,
				observer->stream.throttle_restore_packet_rate);
			observer->stream.throttled = false;
		}
	}
	else if (observer->stream.throttle_cookie_count > 0)
	{
		observer->stream.throttle_cookie_count--;
	}
}

void c_network_observer::stream_packet_retired(
	long observer_index,
	bool delivered)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 4982, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4983, observer->stream.active);

	unsigned long oldest_packet_mask = 1 << (m_configuration->stream_loss_window_size - 1);
	if ((observer->stream.packet_loss_history & oldest_packet_mask) != 0)
	{
		match_assert(THIS_FILE, 4991, observer->stream.packet_loss_count>0);
		observer->stream.packet_loss_count--;
	}

	observer->stream.packet_loss_history = (observer->stream.packet_loss_history & ~oldest_packet_mask) << 1;

	if (!delivered)
	{
		observer->stream.packet_loss_history |= 1;
		observer->stream.packet_loss_count++;

		if ((real)observer->stream.packet_loss_count >= (real)m_configuration->stream_loss_window_size * m_configuration->stream_loss_throttle_fraction)
		{
			if (m_configuration->generate_stream_events)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:observer:stream: '%s' throttle-from-loss (%d>%.2fx%d)",
					get_name(observer_index),
					observer->stream.packet_loss_count,
					m_configuration->stream_loss_throttle_fraction,
					m_configuration->stream_loss_window_size));
			}

			stream_throttle(observer_index);
			observer->stream.packet_loss_count = 0;
			observer->stream.packet_loss_history = 0;
		}
	}
}

void c_network_observer::stream_throttle(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 5033, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5034, observer->stream.active);

	observer->stream.throttled = true;
	observer->stream.throttle_restore_bps = observer->stream.current_bandwidth_bps;
	observer->stream.throttle_restore_window_size = observer->stream.current_window_size_bytes;
	observer->stream.throttle_restore_packet_rate = observer->stream.current_packet_rate;
	observer->stream.throttle_rtt = observer->stream.current_rtt;
	observer->stream.throttle_timestamp = network_time_get();
	observer->stream.cautious_timestamp = observer->stream.throttle_timestamp;

	if (observer->stream.expansion_state == _observer_stream_expansion_state_growing ||
		observer->stream.expansion_state == _observer_stream_expansion_state_accepted)
	{
		stream_expansion_abort_growth(observer_index);
	}

	long throttle_bps = observer_round((real)observer->stream.current_bandwidth_bps * m_configuration->stream_throttle_reduce_multiplier);
	long throttle_window = observer_round((real)observer->stream.current_window_size_bytes * m_configuration->stream_throttle_reduce_multiplier);
	throttle_bps = MAX(throttle_bps, m_configuration->stream_minimum_bps);
	throttle_window = MAX(throttle_window, m_configuration->packet_window_minimum_bytes);

	real throttle_packet_rate = packet_rate_get_maximum_given_bandwidth_bps(
		throttle_bps,
		observer->stream.is_simulation,
		observer->stream.is_simulation_client);
	long ideal_packet_window_size = packet_window_get_ideal_size(
		observer->stream.known_good_rtt,
		throttle_bps,
		throttle_packet_rate,
		NULL,
		NULL);
	throttle_window = MIN(throttle_window, ideal_packet_window_size);

	stream_set_parameters(observer_index, throttle_bps, throttle_window, throttle_packet_rate);
	observer->stream.throttle_cookie_count += m_configuration->stream_throttle_cookie_event_count;

	if (m_configuration->generate_stream_events)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:observer:stream: '%s' throttle (%.1f/%.1fkb/%dw -> %.1f/%.1fkb/%dw rtt %d cookies %d)",
			get_name(observer_index),
			observer->stream.throttle_restore_packet_rate,
			(real)observer->stream.throttle_restore_bps / 1024.0f,
			observer->stream.throttle_restore_window_size,
			observer->stream.current_packet_rate,
			(real)observer->stream.current_bandwidth_bps / 1024.0f,
			observer->stream.current_window_size_bytes,
			observer->stream.throttle_rtt,
			observer->stream.throttle_cookie_count));
	}

	if (observer->stream.throttle_cookie_count >= m_configuration->stream_throttle_cookie_backoff_threshold)
	{
		stream_backoff(observer_index, false);
		observer->stream.throttle_cookie_count = 0;
	}
}

void c_network_observer::stream_congestion(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	long time_since_last_penalty_msec = NONE;

	match_assert(THIS_FILE, 5114, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5115, observer->stream.active);

	if (m_stream_congestion_offender_timestamp != NONE)
	{
		time_since_last_penalty_msec = network_time_since(m_stream_congestion_offender_timestamp);
	}

	if (time_since_last_penalty_msec == NONE || time_since_last_penalty_msec >= m_configuration->stream_congestion_offender_timeout_msec)
	{
		long our_throughput_bps = observer->stream.recent_period_throughput_bps;
		long our_transmission_bps = observer->stream.recent_period_transmission_bps;
		long highest_observer_index = NONE;
		bool highest_is_simulation = observer->stream.is_simulation;
		long highest_throughput_bps = our_throughput_bps;
		long highest_transmission_bps = our_transmission_bps;
		long highest_usage_bps = MAX(our_throughput_bps, our_transmission_bps) + m_configuration->stream_congestion_offender_bandwidth_increment_bps;

		for (long other_index = 0; other_index < k_network_maximum_observers; other_index++)
		{
			s_channel_observer *other_observer = &m_channel_observers[other_index];
			if (other_observer->state != _observer_state_none && other_observer->stream.active)
			{
				long other_throughput_bps = other_observer->stream.recent_period_throughput_bps;
				long other_transmission_bps = other_observer->stream.recent_period_transmission_bps;
				long other_bps = MAX(other_throughput_bps, other_transmission_bps);

				if (other_bps > highest_usage_bps)
				{
					highest_observer_index = other_index;
					highest_is_simulation = other_observer->stream.is_simulation;
					highest_throughput_bps = other_throughput_bps;
					highest_transmission_bps = other_transmission_bps;
					highest_usage_bps = other_bps;
				}
			}
		}

		if (highest_observer_index != NONE)
		{
			if (highest_is_simulation && !observer->stream.is_simulation)
			{
				if (m_configuration->generate_stream_events)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:observer:stream: '%s' congestion highest-consumer '%s' [%.1f/%.1f] is simulation, not backing off",
						get_name(observer_index),
						get_name(highest_observer_index),
						(real)highest_throughput_bps / 1024.0f,
						(real)highest_transmission_bps / 1024.0f));
				}
			}
			else
			{
				if (m_configuration->generate_stream_events)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:observer:stream: '%s' congestion highest-consumer '%s' [%.1f/%.1f > our %.1f/%.1f] being backed off",
						get_name(observer_index),
						get_name(highest_observer_index),
						(real)highest_throughput_bps / 1024.0f,
						(real)highest_transmission_bps / 1024.0f,
						(real)our_throughput_bps / 1024.0f,
						(real)our_transmission_bps / 1024.0f));
				}

				stream_backoff(highest_observer_index, false);
				m_stream_congestion_offender_timestamp = network_time_get();
			}
		}
		else if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:stream: '%s' congestion highest-consumer is us [%.1f/%.1f], no one else to back off",
				get_name(observer_index),
				(real)highest_throughput_bps / 1024.0f,
				(real)highest_transmission_bps / 1024.0f));
		}
	}
	else if (m_configuration->generate_stream_events)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:observer:stream: '%s' congestion ignored (%d<%dmsec since last penalty)",
			get_name(observer_index),
			time_since_last_penalty_msec,
			m_configuration->stream_congestion_offender_timeout_msec));
	}
}

void c_network_observer::stream_backoff(
	long observer_index,
	bool cause_congestion)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 5232, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5233, observer->stream.active);

	if (cause_congestion)
	{
		stream_congestion(observer_index);
	}

	if (observer->stream.growth_baseline_valid)
	{
		stream_expansion_abort_growth(observer_index);
	}

	observer->stream.known_good_rtt_blocking_events = 0;

	long backoff_source_bps;
	long backoff_source_window;
	real backoff_source_rate;
	if (observer->stream.throttled)
	{
		backoff_source_bps = observer->stream.throttle_restore_bps;
		backoff_source_window = observer->stream.throttle_restore_window_size;
		backoff_source_rate = observer->stream.throttle_restore_packet_rate;
	}
	else
	{
		backoff_source_bps = observer->stream.current_bandwidth_bps;
		backoff_source_window = observer->stream.current_window_size_bytes;
		backoff_source_rate = observer->stream.current_packet_rate;
	}

	long desired_reduction_bps = observer_round(m_configuration->stream_bandwidth_backoff_max_fraction * (real)backoff_source_bps);
	long bandwidth_decrease_bps = MIN(desired_reduction_bps, m_configuration->stream_bandwidth_backoff_bps);
	long backoff_new_bps = MAX(backoff_source_bps - bandwidth_decrease_bps, m_configuration->stream_minimum_bps);

	match_assert(THIS_FILE, 5277, backoff_source_bps>0);
	long backoff_new_window = (backoff_new_bps * backoff_source_window) / backoff_source_bps;
	backoff_new_window = MAX(backoff_new_window, m_configuration->packet_window_minimum_bytes);
	real backoff_new_rate = packet_rate_get_maximum_given_bandwidth_bps(
		backoff_new_bps,
		observer->stream.is_simulation,
		observer->stream.is_simulation_client);

	if (m_configuration->generate_stream_events)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:observer:stream: '%s' backoff (%s-BW %.1f/%.1fkb/%dw -> %.1f/%.1fkb/%dw)",
			get_name(observer_index),
			observer->stream.throttled ? "THROTTLED" : "CURRENT",
			backoff_source_rate,
			(real)backoff_source_bps / 1024.0f,
			backoff_source_window,
			backoff_new_rate,
			(real)backoff_new_bps / 1024.0f,
			backoff_new_window));
	}

	if (observer->stream.throttled)
	{
		long throttled_bps = MIN(observer->stream.current_bandwidth_bps, backoff_new_bps);
		long throttled_window = MIN(observer->stream.current_window_size_bytes, backoff_new_window);
		long throttled_rate = (long)MIN(observer->stream.current_packet_rate, backoff_new_rate);
		stream_set_parameters(observer_index, throttled_bps, throttled_window, (real)throttled_rate);

		observer->stream.throttle_restore_bps = backoff_new_bps;
		observer->stream.throttle_restore_window_size = backoff_new_window;
		observer->stream.throttle_restore_packet_rate = backoff_new_rate;
	}
	else
	{
		stream_set_parameters(observer_index, backoff_new_bps, backoff_new_window, backoff_new_rate);
	}

	stream_end_current_period(true, cause_congestion);
	stream_expansion_become_cautious(observer_index);
}

void c_network_observer::stream_monitor(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 5331, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5332, observer->stream.active);

	if (observer->stream.growth_baseline_valid)
	{
		long latency_tolerance = stream_get_current_latency_threshold(observer_index, false);
		if (observer->stream.current_rtt - observer->stream.current_rtt_interval > observer->stream.growth_baseline_rtt + latency_tolerance)
		{
			if (m_configuration->generate_stream_events)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:observer:stream: '%s' monitor-state-congested (rtt %d[%d] tol %d int %d -> %d)",
					get_name(observer_index),
					observer->stream.growth_baseline_rtt,
					observer->stream.known_good_rtt,
					latency_tolerance,
					observer->stream.current_rtt_interval,
					observer->stream.current_rtt));
			}

			stream_backoff(observer_index, true);
		}
	}
}

void c_network_observer::stream_expansion_become_cautious(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 5363, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5364, observer->stream.active);
	match_assert(THIS_FILE, 5365, observer->stream.expansion_state>=0 && observer->stream.expansion_state<k_observer_stream_expansion_state_count);

	if (observer->stream.expansion_state != _observer_stream_expansion_state_cautious)
	{
		if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:stream: '%s' become-cautious",
				get_name(observer_index)));
		}

		observer->stream.expansion_state = _observer_stream_expansion_state_cautious;
		observer->stream.cautious_timestamp = network_time_get();
	}
}

void c_network_observer::stream_expansion_exit_cautious(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 5387, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5388, observer->stream.active);
	match_assert(THIS_FILE, 5389, observer->stream.expansion_state==_observer_stream_expansion_state_cautious);

	observer->stream.expansion_state = _observer_stream_expansion_state_open;

	if (m_configuration->generate_stream_events)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:observer:stream: '%s' exit-cautious to open",
			get_name(observer_index)));
	}

	stream_end_current_period(false, false);
}

bool c_network_observer::stream_expansion_initiate_growth(
	long observer_index,
	bool *out_maximum_growth)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	bool at_maximum_parameters = false;
	bool growth_initiated = false;

	match_assert(THIS_FILE, 5422, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5423, observer->stream.active);
	match_assert(THIS_FILE, 5424, observer->stream.expansion_state==_observer_stream_expansion_state_open);
	match_assert(THIS_FILE, 5425, !observer->stream.throttled);
	match_assert(THIS_FILE, 5426, observer->stream.throttle_cookie_count==0);

	long bandwidth_increment = observer_round(m_configuration->stream_bandwidth_step_max_fraction * (real)observer->stream.current_bandwidth_bps);
	long maximum_bandwidth_increment = MIN(bandwidth_increment, m_configuration->stream_bandwidth_step_bps);
	long growth_bandwidth_bps = observer->stream.current_bandwidth_bps + maximum_bandwidth_increment;
	growth_bandwidth_bps = MIN(growth_bandwidth_bps, m_configuration->stream_maximum_bps);
	bool can_grow_bandwidth = growth_bandwidth_bps > observer->stream.current_bandwidth_bps;

	long current_packet_size_bytes = (long)(observer->stream.current_packet_rate > 0.0f
		? (real)observer->stream.current_bandwidth_bps / (8.0f * observer->stream.current_packet_rate)
		: 0.0f);
	long growth_window_size_bytes = observer->stream.current_window_size_bytes + current_packet_size_bytes;
	bool grow_window_size = growth_window_size_bytes > observer->stream.current_window_size_bytes;

	real growth_packet_rate = packet_rate_increase(observer->stream.current_packet_rate, observer->stream.is_simulation_client);
	bool can_grow_packet_rate = (growth_packet_rate - observer->stream.current_packet_rate) > 0.0001f;

	long period_msec = network_time_since(m_stream_period_start_timestamp);

	if (!can_grow_bandwidth && !grow_window_size && !can_grow_packet_rate)
	{
		if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:stream: '%s' growth failed (at max: bw %.1f->%.1fkb wnd %d->%d rate %.1f->%.1f)",
				get_name(observer_index),
				(real)observer->stream.current_bandwidth_bps / 1024.0f,
				(real)growth_bandwidth_bps / 1024.0f,
				observer->stream.current_window_size_bytes,
				growth_window_size_bytes,
				observer->stream.current_packet_rate,
				growth_packet_rate));
		}
		at_maximum_parameters = true;
	}
	else if (period_msec < m_configuration->stream_growth_period_minimum_msec)
	{
		if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"networking:observer:stream: '%s' growth failed (period %d<%dms)",
				get_name(observer_index),
				period_msec,
				m_configuration->stream_growth_period_minimum_msec));
		}
	}
	else if (m_stream_period_growth_initiated_count >= m_stream_period_growth_maximum_count)
	{
		if (m_configuration->generate_stream_events)
		{
			long current_transmission_bps = stream_get_current_transmission_bps(observer_index);
			long current_throughput_bps = stream_get_current_throughput_bps(observer_index);

			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:stream: '%s' defer-growth (rtt %d[%d/%d] tx %db/%.1fkb tp %db/%.1fkb%s%s%s: stay %.1f/%.1fkb/%dw - %d streams grew already)",
				get_name(observer_index),
				observer->stream.current_rtt,
				observer->stream.known_good_rtt,
				observer->stream.known_good_rtt_blocking_events,
				observer->stream.period_transmission_bytes,
				(real)current_transmission_bps / 1024.0f,
				observer->stream.period_throughput_bytes,
				(real)current_throughput_bps / 1024.0f,
				observer->stream.period_bandwidth_restricted ? " BW-REST" : " BW-UNUSED",
				observer->stream.period_window_restricted ? " WND-FULL" : " WND-EMPTY",
				observer->stream.current_packet_rate_limiting ? " R-LIMIT" : " R-MAX",
				observer->stream.current_packet_rate,
				(real)observer->stream.current_bandwidth_bps / 1024.0f,
				observer->stream.current_window_size_bytes,
				m_stream_period_growth_maximum_count));
		}
	}
	else
	{
		long new_bandwidth_bps = observer->stream.current_bandwidth_bps;
		long new_window_size_bytes = observer->stream.current_window_size_bytes;
		real new_packet_rate = observer->stream.current_packet_rate;

		if (grow_window_size && observer->stream.period_window_restricted)
		{
			new_window_size_bytes = growth_window_size_bytes;
			growth_initiated = true;
		}
		else if (can_grow_bandwidth && observer->stream.period_bandwidth_restricted)
		{
			new_bandwidth_bps = growth_bandwidth_bps;
			growth_initiated = true;
		}
		else if (can_grow_packet_rate && observer->stream.current_packet_rate_limiting)
		{
			new_packet_rate = growth_packet_rate;
			growth_initiated = true;
		}

		if (new_packet_rate > observer->stream.current_packet_rate)
		{
			real required_bps = (real)packet_rate_get_required_bandwidth_bps(new_packet_rate, observer->stream.is_simulation);
			new_bandwidth_bps = (long)MAX((real)new_bandwidth_bps, required_bps);
		}

		if (new_bandwidth_bps > observer->stream.current_bandwidth_bps)
		{
			match_assert(THIS_FILE, 5545, observer->stream.current_bandwidth_bps>0);
			long scaled_window = (observer->stream.current_window_size_bytes * new_bandwidth_bps) / observer->stream.current_bandwidth_bps;
			new_window_size_bytes = MAX(new_window_size_bytes, scaled_window);
		}

		if (growth_initiated)
		{
			long current_transmission_bps = stream_get_current_transmission_bps(observer_index);
			long current_throughput_bps = stream_get_current_throughput_bps(observer_index);

			observer->stream.growth_baseline_valid = true;
			observer->stream.growth_baseline_bps = observer->stream.current_bandwidth_bps;
			observer->stream.growth_baseline_window_size = observer->stream.current_window_size_bytes;
			observer->stream.growth_baseline_packet_rate = observer->stream.current_packet_rate;
			observer->stream.growth_baseline_rtt = observer->stream.current_rtt;
			observer->stream.growth_baseline_throughput_bps = current_throughput_bps;
			observer->stream.ever_bandwidth_restricted = false;
			observer->stream.ever_packet_rate_limiting = false;
			observer->stream.ever_window_restricted = false;

			if (m_configuration->generate_stream_events)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:observer:stream: '%s' initiate-growth (rtt %d[%d/%d] tx %db/%.1fkb tp %db/%.1fkb%s%s%s: grow %.1f/%.1fkb/%dw -> %.1f/%.1fkb/%dw)",
					get_name(observer_index),
					observer->stream.growth_baseline_rtt,
					observer->stream.known_good_rtt,
					observer->stream.known_good_rtt_blocking_events,
					observer->stream.period_transmission_bytes,
					(real)current_transmission_bps / 1024.0f,
					observer->stream.period_throughput_bytes,
					(real)current_throughput_bps / 1024.0f,
					observer->stream.period_bandwidth_restricted ? " BW-REST" : " BW-UNUSED",
					observer->stream.period_window_restricted ? " WND-FULL" : " WND-EMPTY",
					observer->stream.current_packet_rate_limiting ? " R-LIMIT" : " R-MAX",
					observer->stream.growth_baseline_packet_rate,
					(real)observer->stream.growth_baseline_bps / 1024.0f,
					observer->stream.growth_baseline_window_size,
					new_packet_rate,
					(real)new_bandwidth_bps / 1024.0f,
					new_window_size_bytes));
			}

			stream_set_parameters(observer_index, new_bandwidth_bps, new_window_size_bytes, new_packet_rate);
			observer->stream.expansion_state = _observer_stream_expansion_state_growing;
			stream_end_current_period(false, false);
			m_stream_period_growth_initiated_count++;
		}
		else if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"networking:observer:stream: '%s' growth not needed (bw %.1f->%.1fkb%s wnd %d->%d%s rate %.1f->%.1f%s)",
				get_name(observer_index),
				(real)observer->stream.current_bandwidth_bps / 1024.0f,
				(real)growth_bandwidth_bps / 1024.0f,
				observer->stream.period_bandwidth_restricted ? " BW-REST" : " BW-UNUSED",
				observer->stream.current_window_size_bytes,
				growth_window_size_bytes,
				observer->stream.period_window_restricted ? " WND-FULL" : " WND-EMPTY",
				observer->stream.current_packet_rate,
				growth_packet_rate,
				observer->stream.current_packet_rate_limiting ? " R-LIMIT" : " R-MAX"));
		}

		observer->stream.last_growth_attempt_timestamp = network_time_get();
	}

	match_assert(THIS_FILE, 5612, out_maximum_growth);
	*out_maximum_growth = at_maximum_parameters;

	return growth_initiated;
}

void c_network_observer::stream_expansion_abort_growth(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 5624, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5625, observer->stream.active);

	if (observer->stream.growth_baseline_valid)
	{
		if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:networking:observer:stream: '%s' abort-growth [%s] (%.1f/%.1fkb/%dw -> %.1f/%.1fkb/%dw)",
				get_name(observer_index),
				observer->stream.expansion_state == _observer_stream_expansion_state_growing ? "growing" :
					(observer->stream.expansion_state == _observer_stream_expansion_state_accepted ? "accepted" : "past"),
				observer->stream.current_packet_rate,
				(real)observer->stream.current_bandwidth_bps / 1024.0f,
				observer->stream.current_window_size_bytes,
				observer->stream.growth_baseline_packet_rate,
				(real)observer->stream.growth_baseline_bps / 1024.0f,
				observer->stream.growth_baseline_window_size));
		}

		stream_set_parameters(
			observer_index,
			observer->stream.growth_baseline_bps,
			observer->stream.growth_baseline_window_size,
			observer->stream.growth_baseline_packet_rate);
		observer->stream.growth_baseline_valid = false;
		observer->stream.expansion_state = _observer_stream_expansion_state_open;
	}
	else if (m_configuration->generate_stream_events)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:observer:stream: '%s' abort-growth but already aborted",
			get_name(observer_index)));
	}
}

void c_network_observer::stream_expansion_blocked_by_rtt(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 5666, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5667, observer->stream.active);

	observer->stream.known_good_rtt_blocking_events++;

	if (observer->stream.known_good_rtt_blocking_events >= m_configuration->stream_growth_incremental_rtt_event_threshold)
	{
		if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"networking:observer:stream: '%s' increase-rtt SUCCESS (%d events, %d -> %dms)",
				get_name(observer_index),
				observer->stream.known_good_rtt_blocking_events,
				observer->stream.known_good_rtt,
				observer->stream.known_good_rtt + m_configuration->stream_growth_incremental_rtt_increase_msec));
		}

		observer->stream.known_good_rtt += m_configuration->stream_growth_incremental_rtt_increase_msec;
	}
	else
	{
		if (observer->stream.known_good_rtt_blocking_events % m_configuration->stream_growth_backoff_rtt_event_threshold == 0)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:stream: '%s' backoff due to rtt (%d events, %dms)",
				get_name(observer_index),
				observer->stream.known_good_rtt_blocking_events,
				observer->stream.known_good_rtt));

			stream_backoff(observer_index, false);
		}

		if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"networking:observer:stream: '%s' increase-rtt ATTEMPT (%d events, %dms)",
				get_name(observer_index),
				observer->stream.known_good_rtt_blocking_events,
				observer->stream.known_good_rtt));
		}
	}
}

long c_network_observer::stream_expansion_evaluate_growth(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	long period_msec = network_time_since(m_stream_period_start_timestamp);

	match_assert(THIS_FILE, 5714, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5715, observer->stream.active);
	match_assert(THIS_FILE, 5716, observer->stream.expansion_state==_observer_stream_expansion_state_growing);
	match_assert(THIS_FILE, 5717, observer->stream.growth_baseline_valid);
	match_assert(THIS_FILE, 5718, !observer->stream.throttled);
	match_assert(THIS_FILE, 5719, observer->stream.throttle_cookie_count==0);

	long growth_result;
	if (period_msec >= m_configuration->stream_growth_period_minimum_msec)
	{
		long current_throughput_bps = stream_get_current_throughput_bps(observer_index);
		long latency_tolerance = stream_get_current_latency_threshold(observer_index, true);

		bool throughput_increased = current_throughput_bps > observer->stream.growth_baseline_throughput_bps;
		bool latency_steady = observer->stream.current_rtt <= observer->stream.growth_baseline_rtt + latency_tolerance;
		bool rtt_accepted = (observer->stream.current_rtt - observer->stream.current_rtt_interval) <= (observer->stream.known_good_rtt + latency_tolerance);

		if (!latency_steady)
		{
			growth_result = _stream_growth_result_congested;
		}
		else if (throughput_increased && rtt_accepted)
		{
			growth_result = _stream_growth_result_success;
		}
		else
		{
			growth_result = _stream_growth_result_failed;
		}

		if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:stream: '%s' accept-growth %s (rtt-%s/%s %d[%d] -> %d tp-%s %.1fkb -> %db/%.1fkb)",
				get_name(observer_index),
				(growth_result == _stream_growth_result_success) ? "SUCCESS" : (growth_result == _stream_growth_result_congested ? "CONGEST" : "FAILED"),
				latency_steady ? "STEADY" : "INCREASE",
				rtt_accepted ? "ACCEPT" : "FAIL",
				observer->stream.growth_baseline_rtt,
				observer->stream.known_good_rtt,
				observer->stream.current_rtt,
				throughput_increased ? "ACCEPT" : "FAIL",
				(real)observer->stream.growth_baseline_throughput_bps / 1024.0f,
				observer->stream.period_throughput_bytes,
				(real)current_throughput_bps / 1024.0f));
		}

		if (growth_result == _stream_growth_result_failed && !rtt_accepted)
		{
			stream_expansion_blocked_by_rtt(observer_index);
		}
	}
	else
	{
		if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:stream: '%s' accept-growth period too short (%d<%dms)",
				get_name(observer_index),
				period_msec,
				m_configuration->stream_growth_period_minimum_msec));
		}
		growth_result = _stream_growth_result_failed;
	}

	return growth_result;
}

void c_network_observer::stream_expansion_accept_growth(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 5796, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5797, observer->stream.active);
	match_assert(THIS_FILE, 5798, observer->stream.expansion_state==_observer_stream_expansion_state_accepted);
	match_assert(THIS_FILE, 5799, !observer->stream.throttled);
	match_assert(THIS_FILE, 5800, observer->stream.throttle_cookie_count==0);

	observer->stream.expansion_state = _observer_stream_expansion_state_open;
	observer->stream.known_good_rtt_blocking_events = 0;
}

real c_network_observer::stream_expansion_calculate_desire(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	real desire = 0.0f;

	match_assert(THIS_FILE, 5818, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5819, observer->stream.active);

	if (observer->stream.expansion_state == _observer_stream_expansion_state_open)
	{
		if (observer->stream.last_growth_attempt_timestamp != NONE)
		{
			desire = (real)(network_time_since(observer->stream.last_growth_attempt_timestamp) * m_configuration->stream_growth_desire_delay_multiplier);
			desire = MIN(desire, m_configuration->stream_growth_desire_maximum);
		}
		else
		{
			desire = m_configuration->stream_growth_desire_maximum;
		}

		desire -= (real)observer->stream.current_bandwidth_bps * m_configuration->stream_growth_desire_penalty_bandwidth_multiplier;
	}

	return desire;
}

void c_network_observer::stream_expansion_decide_state(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 5851, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5852, observer->stream.active);

	if (observer->stream.expansion_state == _observer_stream_expansion_state_cautious)
	{
		long cautious_elapsed = (observer->stream.cautious_timestamp == NONE) ? 0 : network_time_since(observer->stream.cautious_timestamp);

		if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"networking:observer:stream: '%s' state cautious (limited/unused %d/%d unstable %dms)",
				get_name(observer_index),
				observer->stream.limited_period_count,
				observer->stream.unlimited_period_count,
				cautious_elapsed));
		}

		if ((observer->stream.cautious_timestamp == NONE || cautious_elapsed >= m_configuration->stream_cautious_expansion_instability_timeout_msec) &&
			observer->stream.limited_period_count >= m_configuration->stream_cautious_expansion_limited_periods_count)
		{
			stream_expansion_exit_cautious(observer_index);
		}
	}
	else if (observer->stream.unlimited_period_count > 0)
	{
		if (m_configuration->generate_stream_events)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"networking:observer:stream: '%s' state-%s empty (limited/unused %d/%d)",
				get_name(observer_index),
				get_expansion_state_string(observer->stream.expansion_state),
				observer->stream.limited_period_count,
				observer->stream.unlimited_period_count));
		}

		stream_expansion_become_cautious(observer_index);
	}
	else if (observer->stream.expansion_state == _observer_stream_expansion_state_growing)
	{
		match_assert(THIS_FILE, 5907, !observer->stream.throttled);
		match_assert(THIS_FILE, 5908, observer->stream.throttle_cookie_count==0);

		long eval_result = stream_expansion_evaluate_growth(observer_index);
		switch (eval_result)
		{
		case _stream_growth_result_success:
			observer->stream.expansion_state = _observer_stream_expansion_state_accepted;
			break;
		case _stream_growth_result_failed:
			stream_expansion_abort_growth(observer_index);
			break;
		case _stream_growth_result_congested:
			stream_backoff(observer_index, true);
			break;
		default:
			match_unreachable(THIS_FILE, 5936);
			break;
		}
	}
	else if (observer->stream.expansion_state == _observer_stream_expansion_state_open)
	{
		long latency_tolerance = stream_get_current_latency_threshold(observer_index, true);
		bool maximum_growth = false;

		if (observer->stream.throttled || observer->stream.throttle_cookie_count > 0)
		{
			if (m_configuration->generate_stream_events)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"networking:observer:stream: '%s' open throttled (%s, cookies %d)",
					get_name(observer_index),
					observer->stream.throttled ? "CURRENT" : "PAST",
					observer->stream.throttle_cookie_count));
			}
		}
		else if (observer->stream.current_rtt - observer->stream.current_rtt_interval > observer->stream.known_good_rtt + latency_tolerance)
		{
			if (m_configuration->generate_stream_events)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"networking:observer:stream: '%s' open congested (current %d - interval %d > good %d + tolerance %d)",
					get_name(observer_index),
					observer->stream.current_rtt,
					observer->stream.current_rtt_interval,
					observer->stream.known_good_rtt,
					latency_tolerance));
			}

			stream_expansion_blocked_by_rtt(observer_index);
		}
		else if (stream_expansion_initiate_growth(observer_index, &maximum_growth))
		{
		}
		else if (maximum_growth)
		{
			stream_expansion_become_cautious(observer_index);
		}
	}
	else
	{
		match_unreachable(THIS_FILE, 5981);
	}
}

void c_network_observer::stream_expansion_finalize_state(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 5995, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 5996, observer->stream.active);

	if (observer->stream.expansion_state == _observer_stream_expansion_state_accepted)
	{
		stream_expansion_accept_growth(observer_index);
	}
}

void c_network_observer::update_voice_repeater_use()
{
	bool found_throttled_stream = false;
	bool found_authority_stream = false;
	bool found_restricted_bandwidth_stream = false;
	long observer_index = 0;
	e_voice_repeater_usage voice_repeater_usage = _voice_repeater_usage_none;

	for (observer_index = 0; observer_index < k_network_maximum_observers; observer_index++)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none && observer->stream.active)
		{
			found_throttled_stream |= observer->stream.throttled;
			found_authority_stream |= observer->stream.is_simulation && observer->stream.is_simulation_authority;
			found_restricted_bandwidth_stream |= observer->stream.is_simulation &&
				(observer->stream.ever_bandwidth_restricted || observer->stream.ever_window_restricted);
		}
	}

	if (found_authority_stream)
	{
		if (found_throttled_stream)
		{
			voice_repeater_usage = _voice_repeater_usage_forced;
		}
		else
		{
			voice_repeater_usage = _voice_repeater_usage_preferred;
		}
	}
	else if (g_network_configuration.voice.clients_can_be_preferred_consumers_of_voice_repeater &&
		(found_throttled_stream || found_restricted_bandwidth_stream))
	{
		voice_repeater_usage = _voice_repeater_usage_preferred;
	}

	voice_set_repeater_use(voice_repeater_usage);
}

void c_network_observer::update_voice_channel_count()
{
	long in_game_channel_count = 0;
	long out_of_game_channel_count = 0;
	long outgoing_channel_count = 0;
	bool found_out_of_game_count = false;
	bool found_in_game_count = false;

	for (outgoing_channel_count = k_network_maximum_machines_per_session; outgoing_channel_count > 0; outgoing_channel_count--)
	{
		if (!found_in_game_count &&
			m_bandwidth_estimated_bps >= g_network_configuration.bandwidth.in_game_voice_channel_bandwidth_bps[outgoing_channel_count])
		{
			in_game_channel_count = outgoing_channel_count;
			found_in_game_count = true;
		}
		if (!found_out_of_game_count &&
			m_bandwidth_estimated_bps >= g_network_configuration.bandwidth.out_of_game_voice_channel_bandwidth_bps[outgoing_channel_count])
		{
			out_of_game_channel_count = outgoing_channel_count;
			found_out_of_game_count = true;
		}
	}

	voice_set_outgoing_channel_count(in_game_channel_count, out_of_game_channel_count);
}

void c_network_observer::stream_bandwidth_events_initialize(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 6102, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 6103, observer->state!=_observer_state_none);

	observer->bandwidth_event_period_count = 0;
	observer->bandwidth_event_sample_count = 0;
	observer->bandwidth_event_minimum_bps = k_network_observer_unlimited_bandwidth_bps;
	observer->bandwidth_event_maximum_bps = 0;
	observer->bandwidth_event_previous_maximum_bps = 0;
}

void c_network_observer::stream_bandwidth_events_record_disconnection(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 6121, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 6122, observer->state!=_observer_state_none);

	observer->bandwidth_event_counters[_observer_bandwidth_event_disconnection]++;

	NETWORK_EVENT(_network_event_level_message, (
		"networking:observer:bandwidth: '%s' disconnection event, now n/d/i/c/l %d/%d/%d/%d/%d",
		get_name(observer_index),
		observer->bandwidth_event_counters[_observer_bandwidth_event_none],
		observer->bandwidth_event_counters[_observer_bandwidth_event_disconnection],
		observer->bandwidth_event_counters[_observer_bandwidth_event_interruption],
		observer->bandwidth_event_counters[_observer_bandwidth_event_constriction],
		observer->bandwidth_event_counters[_observer_bandwidth_event_limitation]));

	observer->bandwidth_event_period_count = 0;
	observer->bandwidth_event_sample_count = 0;
	observer->bandwidth_event_minimum_bps = k_network_observer_unlimited_bandwidth_bps;
	observer->bandwidth_event_maximum_bps = 0;
	observer->bandwidth_event_previous_maximum_bps = 0;
}

void c_network_observer::stream_bandwidth_events_record_period(
	long observer_index,
	long transmission_bps,
	long throughput_bps)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 6149, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 6150, observer->state!=_observer_state_none);

	observer->bandwidth_event_minimum_bps = MIN(observer->bandwidth_event_minimum_bps, throughput_bps);
	observer->bandwidth_event_maximum_bps = MAX(observer->bandwidth_event_maximum_bps, throughput_bps);
	observer->bandwidth_event_sample_count++;

	if (observer->bandwidth_event_sample_count >= m_configuration->stream_bandwidth_event_sample_count)
	{
		long maximum_bps = MAX(observer->bandwidth_event_maximum_bps, observer->bandwidth_event_previous_maximum_bps);

		if (observer->bandwidth_event_period_count != 0)
		{
			if (observer->bandwidth_event_minimum_bps == 0)
			{
				observer->bandwidth_event_counters[_observer_bandwidth_event_interruption]++;

				NETWORK_EVENT(_network_event_level_message, (
					"networking:observer:bandwidth: '%s' interruption event (min/max %.1f/%.1f kbps), now n/d/i/c/l %d/%d/%d/%d/%d",
					get_name(observer_index),
					(real)observer->bandwidth_event_minimum_bps / 1024.0f,
					(real)maximum_bps / 1024.0f,
					observer->bandwidth_event_counters[_observer_bandwidth_event_none],
					observer->bandwidth_event_counters[_observer_bandwidth_event_disconnection],
					observer->bandwidth_event_counters[_observer_bandwidth_event_interruption],
					observer->bandwidth_event_counters[_observer_bandwidth_event_constriction],
					observer->bandwidth_event_counters[_observer_bandwidth_event_limitation]));
			}
			else if (maximum_bps <= m_configuration->stream_bandwidth_event_limitation_bps)
			{
				observer->bandwidth_event_counters[_observer_bandwidth_event_limitation]++;

				NETWORK_EVENT(_network_event_level_message, (
					"networking:observer:bandwidth: '%s' limitation event (min/max %.1f/%.1f kbps), now n/d/i/c/l %d/%d/%d/%d/%d",
					get_name(observer_index),
					(real)observer->bandwidth_event_minimum_bps / 1024.0f,
					(real)maximum_bps / 1024.0f,
					observer->bandwidth_event_counters[_observer_bandwidth_event_none],
					observer->bandwidth_event_counters[_observer_bandwidth_event_disconnection],
					observer->bandwidth_event_counters[_observer_bandwidth_event_interruption],
					observer->bandwidth_event_counters[_observer_bandwidth_event_constriction],
					observer->bandwidth_event_counters[_observer_bandwidth_event_limitation]));
			}
			else if ((real)observer->bandwidth_event_minimum_bps < (real)maximum_bps * m_configuration->stream_bandwidth_event_constriction_fraction)
			{
				observer->bandwidth_event_counters[_observer_bandwidth_event_constriction]++;

				NETWORK_EVENT(_network_event_level_message, (
					"networking:observer:bandwidth: '%s' constriction event (min/max %.1f/%.1f kbps), now n/d/i/c/l %d/%d/%d/%d/%d",
					get_name(observer_index),
					(real)observer->bandwidth_event_minimum_bps / 1024.0f,
					(real)maximum_bps / 1024.0f,
					observer->bandwidth_event_counters[_observer_bandwidth_event_none],
					observer->bandwidth_event_counters[_observer_bandwidth_event_disconnection],
					observer->bandwidth_event_counters[_observer_bandwidth_event_interruption],
					observer->bandwidth_event_counters[_observer_bandwidth_event_constriction],
					observer->bandwidth_event_counters[_observer_bandwidth_event_limitation]));
			}
			else
			{
				observer->bandwidth_event_counters[_observer_bandwidth_event_none]++;
			}
		}

		observer->bandwidth_event_previous_maximum_bps = observer->bandwidth_event_maximum_bps;
		observer->bandwidth_event_period_count++;
		observer->bandwidth_event_sample_count = 0;
		observer->bandwidth_event_minimum_bps = k_network_observer_unlimited_bandwidth_bps;
		observer->bandwidth_event_maximum_bps = 0;
	}
}
