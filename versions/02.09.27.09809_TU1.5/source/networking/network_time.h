#ifndef __NETWORK_TIME_H__
#define __NETWORK_TIME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_network_session_manager;
struct s_transport_secure_identifier;

/* ---------- prototypes */

unsigned long network_time_get(void);
long network_time_since(unsigned long timestamp);
__int64 network_absolute_time_get(void);
long network_time_difference_msec(unsigned long timestamp1, unsigned long timestamp2);
void network_time_lock(bool locked);
unsigned long network_time_get_exact(void);
bool network_session_time_exists(s_transport_secure_identifier const *session_id);
unsigned long network_session_time_get_time(s_transport_secure_identifier const *session_id);
bool network_session_time_get_id_and_time(long session_index, s_transport_secure_identifier *session_id, unsigned long *timestamp);
void network_session_time_register_session_manager(c_network_session_manager *session_manager);
void network_session_time_deregister_session_manager(void);
long network_absolute_time_get_rate(void);

#endif // __NETWORK_TIME_H__
