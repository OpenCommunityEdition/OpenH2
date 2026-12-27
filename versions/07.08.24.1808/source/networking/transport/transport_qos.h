#ifndef __TRANSPORT_QOS_H__
#define __TRANSPORT_QOS_H__
#pragma once

/* ---------- headers */

#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_transport_qos_maximum_target_count = 64
};

enum e_transport_qos_type
{
	_transport_qos_type_default = 0,
	_transport_qos_type_probe_only,
	k_transport_qos_type_count
};

enum e_transport_qos_target_status
{
	_transport_qos_target_status_pending = 0,
	_transport_qos_target_status_in_progress_wait,
	_transport_qos_target_status_in_progress_partial,
	_transport_qos_target_status_unreachable,
	_transport_qos_target_status_refused,
	_transport_qos_target_status_succeeded,
	k_transport_qos_target_status_count
};

/* ---------- types */

struct s_transport_qos_target
{
	s_transport_secure_identifier id;
	s_transport_secure_key key;
	s_transport_secure_address address;
};

struct s_transport_qos_result
{
	long probes_sent;
	long probes_received;
	long ping_msec_minimum;
	long ping_msec_median;
	long bandwidth_upstream_bps;
	long bandwidth_downstream_bps;
	long data_block_size;
	void *data_block;
};

/* ---------- prototypes */

void transport_qos_initialize(void);
void transport_qos_startup(void);
void transport_qos_shutdown(void);
void transport_qos_dispose(void);
long transport_qos_target_new(long qos_type, long target_count, s_transport_qos_target const *targets, long qos_bps);
long transport_qos_service_new(void);
void transport_qos_delete(long qos_index);
bool transport_qos_is_complete(long qos_index);
long transport_qos_get_target_count(long qos_index);
long transport_qos_get_target_status(long qos_index, long target_index);
bool transport_qos_get_result(long qos_index, long target_index, s_transport_qos_result *out_result);
bool transport_qos_listener_initiate(s_transport_secure_identifier const *secure_id);
void transport_qos_listener_set_reply_block(s_transport_secure_identifier const *secure_id, bool enabled, long reply_block_size, void const *reply_block);
void transport_qos_listener_set_bandwidth_limit(s_transport_secure_identifier const *secure_id, bool enabled, long outgoing_bps);
void transport_qos_listener_terminate(s_transport_secure_identifier const *secure_id);

#endif // __TRANSPORT_QOS_H__
