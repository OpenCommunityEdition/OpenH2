/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/debug_memory.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/online/online_error.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "networking/transport/winsockx.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\transport\\transport_qos.cpp"

#ifdef _XBOX

/* ---------- types */

struct s_transport_qos_attempt
{
	word identifier;
	word is_complete;
	XNQOS *qos;
};

struct s_transport_qos_globals
{
	bool started;
	s_data_array *qos_attempt_data;
};

/* ---------- globals */

static long const k_transport_qos_probe_count[k_transport_qos_type_count] = { 8, 0 };
static long const k_transport_qos_probe_bps[k_transport_qos_type_count] = { 16384, 4096 };
static s_transport_qos_globals transport_qos_globals;

/* ---------- public code */

void transport_qos_initialize(void)
{
	csmemset(&transport_qos_globals, 0, sizeof(transport_qos_globals));
	transport_qos_globals.qos_attempt_data = data_new("transport qos attempts", 32, sizeof(s_transport_qos_attempt), 0, THIS_FILE, 69, g_normal_allocation);
	match_assert(THIS_FILE, 70, transport_qos_globals.qos_attempt_data);
}

void transport_qos_startup(void)
{
	if (!transport_qos_globals.started)
	{
		match_assert(THIS_FILE, 80, transport_qos_globals.qos_attempt_data);
		data_make_valid(transport_qos_globals.qos_attempt_data);
		transport_qos_globals.started = true;
	}
}

void transport_qos_shutdown(void)
{
	if (transport_qos_globals.started)
	{
		c_data_iterator<s_transport_qos_attempt> iterator;
		iterator.begin(transport_qos_globals.qos_attempt_data);
		while (iterator.next())
		{
			transport_qos_delete(iterator.get_index());
		}
		data_make_invalid(transport_qos_globals.qos_attempt_data);
		transport_qos_globals.started = false;
	}
}

void transport_qos_dispose(void)
{
	transport_qos_shutdown();
	if (transport_qos_globals.qos_attempt_data)
	{
		data_dispose(transport_qos_globals.qos_attempt_data, THIS_FILE, 120);
		transport_qos_globals.qos_attempt_data = NULL;
	}
}

long transport_qos_target_new(long qos_type, long target_count, s_transport_qos_target const *targets, long qos_bps)
{
	long datum_index = NONE;
	int result;

	match_assert(THIS_FILE, 135, qos_type>=0 && qos_type<k_transport_qos_type_count);
	match_assert(THIS_FILE, 136, target_count>0 && target_count<=k_transport_qos_maximum_target_count);

	if (transport_qos_globals.started)
	{
		long probe_count = k_transport_qos_probe_count[qos_type];
		long target_bps = qos_bps;
		if (target_bps == NONE)
		{
			target_bps = k_transport_qos_probe_bps[qos_type];
		}

		target_count = MIN(target_count, k_transport_qos_maximum_target_count);

		XNADDR const *addresses[k_transport_qos_maximum_target_count];
		XNKID const *ids[k_transport_qos_maximum_target_count];
		XNKEY const *keys[k_transport_qos_maximum_target_count];
		for (long target_index = 0; target_index < target_count; target_index++)
		{
			ids[target_index] = (XNKID const *)&targets[target_index].id;
			keys[target_index] = (XNKEY const *)&targets[target_index].key;
			addresses[target_index] = (XNADDR const *)&targets[target_index].address;
		}

		XNQOS *qos;
		DEBUG_XBOX_MEMORY_CONSUMER("XNetQosLookup", 182);
		result = XNetQosLookup(
			target_count,
			addresses,
			ids,
			keys,
			0,
			NULL,
			NULL,
			probe_count,
			target_bps,
			0,
			NULL,
			&qos);
		xbox_memory_consumer_end();

		if (result == 0)
		{
			match_assert(THIS_FILE, 190, qos);
			match_assert(THIS_FILE, 191, (long)qos->cxnqos==target_count);

			datum_index = datum_new(transport_qos_globals.qos_attempt_data);
			if (datum_index != NONE)
			{
				s_transport_qos_attempt *attempt = DATUM_GET(transport_qos_globals.qos_attempt_data, datum_index, s_transport_qos_attempt);
				attempt->is_complete = 1;
				attempt->qos = qos;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("transport:qos: failed to allocate new target qos attempt datum"));
				DEBUG_XBOX_MEMORY_CONSUMER("XNetQosRelease", 218);
				XNetQosRelease(qos);
				xbox_memory_consumer_end();
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:qos: failed to initiate XNetQosLookup ([%d] targets, result %s)", target_count, online_error_get_string(result)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("transport:qos: target qos unavailable, transport is not started up"));
	}

	return datum_index;
}

long transport_qos_service_new(void)
{
	long datum_index = NONE;
	int result;

	if (transport_qos_globals.started)
	{
		XNQOS *qos;
		DEBUG_XBOX_MEMORY_CONSUMER("XNetQosServiceLookup", 248);
		result = XNetQosServiceLookup(0, NULL, &qos);
		xbox_memory_consumer_end();

		if (result == 0)
		{
			match_assert(THIS_FILE, 247, qos);
			match_assert(THIS_FILE, 248, qos->cxnqos==1);

			datum_index = datum_new(transport_qos_globals.qos_attempt_data);
			if (datum_index != NONE)
			{
				s_transport_qos_attempt *attempt = DATUM_GET(transport_qos_globals.qos_attempt_data, datum_index, s_transport_qos_attempt);
				attempt->is_complete = 1;
				attempt->qos = qos;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("transport:qos: failed to allocate new service qos attempt datum"));
				DEBUG_XBOX_MEMORY_CONSUMER("XNetQosRelease", 275);
				XNetQosRelease(qos);
				xbox_memory_consumer_end();
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:qos: failed to initiate XNetQosServiceLookup (result %s)", online_error_get_string(result)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("transport:qos: service qos unavailable, transport is not started up"));
	}

	return datum_index;
}

void transport_qos_delete(long qos_index)
{
	if (transport_qos_globals.started)
	{
		s_transport_qos_attempt *attempt = (s_transport_qos_attempt *)datum_try_and_get(transport_qos_globals.qos_attempt_data, qos_index);
		if (attempt)
		{
			match_assert(THIS_FILE, 294, attempt->qos);
			DEBUG_XBOX_MEMORY_CONSUMER("XNetQosRelease", 306);
			int result = XNetQosRelease(attempt->qos);
			xbox_memory_consumer_end();

			if (result == 0)
			{
				attempt->qos = NULL;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("transport:qos: failed to release qos data (result %s)", online_error_get_string(result)));
			}

			datum_delete(transport_qos_globals.qos_attempt_data, qos_index);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:qos: failed to release qos data, already released"));
		}
	}
}

bool transport_qos_is_complete(long qos_index)
{
	bool complete = true;

	if (transport_qos_globals.started)
	{
		s_transport_qos_attempt *attempt = (s_transport_qos_attempt *)datum_try_and_get(transport_qos_globals.qos_attempt_data, qos_index);
		if (attempt)
		{
			match_assert(THIS_FILE, 337, attempt->qos);
			complete = attempt->qos->cxnqosPending == 0;
		}
	}

	return complete;
}

long transport_qos_get_target_count(long qos_index)
{
	long target_count = 0;

	if (transport_qos_globals.started)
	{
		s_transport_qos_attempt *attempt = (s_transport_qos_attempt *)datum_try_and_get(transport_qos_globals.qos_attempt_data, qos_index);
		if (attempt)
		{
			match_assert(THIS_FILE, 356, attempt->qos);
			target_count = attempt->qos->cxnqos;
		}
	}

	return target_count;
}

long transport_qos_get_target_status(long qos_index, long target_index)
{
	long status = _transport_qos_target_status_unreachable;

	if (transport_qos_globals.started)
	{
		s_transport_qos_attempt *attempt = (s_transport_qos_attempt *)datum_try_and_get(transport_qos_globals.qos_attempt_data, qos_index);
		if (attempt)
		{
			match_assert(THIS_FILE, 382, attempt->qos);
			match_assert(THIS_FILE, 383, target_index>=0 && target_index<attempt->qos->cxnqos);
			XNQOSINFO *target_info = &attempt->qos->axnqosinfo[target_index];

			if (target_info->bFlags & XNET_QOS_STATUS_COMPLETE)
			{
				if (target_info->bFlags & XNET_QOS_STATUS_TARGET_DISABLED)
				{
					status = _transport_qos_target_status_refused;
				}
				else if (!(target_info->bFlags & XNET_QOS_STATUS_TARGET_CONTACTED))
				{
					status = _transport_qos_target_status_unreachable;
				}
				else
				{
					status = _transport_qos_target_status_succeeded;
				}
			}
			else if (target_info->bFlags & XNET_QOS_STATUS_PARTIAL_COMPLETE)
			{
				status = _transport_qos_target_status_in_progress_partial;
			}
			else if (target_info->cProbesXmit > 0)
			{
				status = _transport_qos_target_status_in_progress_wait;
			}
			else
			{
				status = _transport_qos_target_status_pending;
			}
		}
	}

	return status;
}

bool transport_qos_get_result(long qos_index, long target_index, s_transport_qos_result *out_result)
{
	bool valid = false;

	match_assert(THIS_FILE, 433, out_result);

	if (transport_qos_globals.started)
	{
		s_transport_qos_attempt *attempt = (s_transport_qos_attempt *)datum_try_and_get(transport_qos_globals.qos_attempt_data, qos_index);
		if (attempt)
		{
			match_assert(THIS_FILE, 443, attempt->qos);
			match_assert(THIS_FILE, 444, target_index>=0 && target_index<attempt->qos->cxnqos);
			XNQOSINFO *target_info = &attempt->qos->axnqosinfo[target_index];

			if ((target_info->bFlags & XNET_QOS_STATUS_TARGET_CONTACTED) &&
				((target_info->bFlags & XNET_QOS_STATUS_PARTIAL_COMPLETE) ||
				 (target_info->bFlags & XNET_QOS_STATUS_COMPLETE)))
			{
				csmemset(out_result, 0, sizeof(s_transport_qos_result));
				out_result->probes_sent = target_info->cProbesXmit;
				out_result->probes_received = target_info->cProbesRecv;
				out_result->ping_msec_minimum = target_info->wRttMinInMsecs;
				out_result->ping_msec_median = target_info->wRttMedInMsecs;
				out_result->bandwidth_upstream_bps = target_info->dwUpBitsPerSec;
				out_result->bandwidth_downstream_bps = target_info->dwDnBitsPerSec;

				if (target_info->bFlags & XNET_QOS_STATUS_DATA_RECEIVED)
				{
					match_assert(THIS_FILE, 461, target_info->cbData>0);
					match_assert(THIS_FILE, 462, target_info->pbData!=NULL);
					out_result->data_block_size = target_info->cbData;
					out_result->data_block = target_info->pbData;
				}

				valid = true;
			}
		}
	}

	return valid;
}

bool transport_qos_listener_initiate(s_transport_secure_identifier const *secure_id)
{
	bool success = false;

	match_assert(THIS_FILE, 480, secure_id);

	if (transport_qos_globals.started)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XNetQosListen", 497);
		int result = XNetQosListen((XNKID const *)secure_id, NULL, 0, 0, XNET_QOS_LISTEN_ENABLE);
		xbox_memory_consumer_end();

		if (result == 0)
		{
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:qos: failed to initiate XNetQosListen (result %s)", online_error_get_string(result)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("transport:qos: qos listener unavailable, transport is not started up"));
	}

	return success;
}

void transport_qos_listener_set_reply_block(s_transport_secure_identifier const *secure_id, long reply_block_size, void const *reply_block)
{
	match_assert(THIS_FILE, 519, secure_id);
	match_assert(THIS_FILE, 520, reply_block_size>=0);

	if (transport_qos_globals.started)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XNetQosListen", 536);
		int result = XNetQosListen(
			(XNKID const *)secure_id,
			reply_block_size > 0 ? (byte const *)reply_block : NULL,
			reply_block_size,
			0,
			XNET_QOS_LISTEN_ENABLE | XNET_QOS_LISTEN_SET_DATA);
		xbox_memory_consumer_end();

		if (result == 0)
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:qos: failed to set reply block [%d] bytes with XNetQosListen (result %s)", reply_block_size, online_error_get_string(result)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("transport:qos: qos listener unavailable, transport is not started up"));
	}
}

void transport_qos_listener_set_bandwidth_limit(s_transport_secure_identifier const *secure_id, long outgoing_bps)
{
	match_assert(THIS_FILE, 558, secure_id);
	match_assert(THIS_FILE, 559, outgoing_bps>0);

	if (transport_qos_globals.started)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XNetQosListen", 574);
		int result = XNetQosListen(
			(XNKID const *)secure_id,
			NULL,
			0,
			outgoing_bps,
			XNET_QOS_LISTEN_ENABLE | XNET_QOS_LISTEN_SET_BPS);
		xbox_memory_consumer_end();

		if (result == 0)
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:qos: failed to set bandwidth limit [%d] bps with XNetQosListen (result %s)", outgoing_bps, online_error_get_string(result)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("transport:qos: qos listener unavailable, transport is not started up"));
	}
}

void transport_qos_listener_terminate(s_transport_secure_identifier const *secure_id)
{
	match_assert(THIS_FILE, 595, secure_id);

	if (transport_qos_globals.started)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XNetQosListen", 610);
		int result = XNetQosListen((XNKID const *)secure_id, NULL, 0, 0, XNET_QOS_LISTEN_RELEASE);
		xbox_memory_consumer_end();
	}
}

#else

/* ---------- public code */

void transport_qos_initialize(void)
{
}

void transport_qos_startup(void)
{
}

void transport_qos_shutdown(void)
{
}

void transport_qos_dispose(void)
{
}

long transport_qos_target_new(long qos_type, long target_count, s_transport_qos_target const *targets, long qos_bps)
{
	return NONE;
}

long transport_qos_service_new(void)
{
	return NONE;
}

void transport_qos_delete(long qos_index)
{
}

bool transport_qos_is_complete(long qos_index)
{
	return true;
}

long transport_qos_get_target_count(long qos_index)
{
	return 0;
}

long transport_qos_get_target_status(long qos_index, long target_index)
{
	return _transport_qos_target_status_pending;
}

bool transport_qos_get_result(long qos_index, long target_index, s_transport_qos_result *out_result)
{
	return false;
}

bool transport_qos_listener_initiate(s_transport_secure_identifier const *secure_id)
{
	return false;
}

void transport_qos_listener_set_reply_block(s_transport_secure_identifier const *secure_id, long reply_block_size, void const *reply_block)
{
}

void transport_qos_listener_set_bandwidth_limit(s_transport_secure_identifier const *secure_id, long outgoing_bps)
{
}

void transport_qos_listener_terminate(s_transport_secure_identifier const *secure_id)
{
}

#endif // _XBOX
