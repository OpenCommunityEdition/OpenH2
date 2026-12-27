#ifndef __TRANSPORT_ENDPOINT_SET_WINSOCK_H__
#define __TRANSPORT_ENDPOINT_SET_WINSOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct transport_endpoint;
struct transport_endpoint_set;

/* ---------- prototypes */

transport_endpoint_set *transport_endpoint_set_create(short maximum_endpoints);
void transport_endpoint_set_delete(transport_endpoint_set *set);
bool transport_endpoint_set_poll(transport_endpoint_set *set, unsigned short milliseconds_timeout);
bool transport_endpoint_set_add_endpoint(transport_endpoint_set *set, transport_endpoint *endpoint);
bool transport_endpoint_set_remove_endpoint(transport_endpoint_set *set, transport_endpoint *endpoint);
void transport_endpoint_set_rewind(transport_endpoint_set *set);
transport_endpoint *transport_endpoint_set_get_next_endpoint(transport_endpoint_set *set);
short transport_endpoint_set_count_endpoints(transport_endpoint_set *set);
char const *winsock_error_to_string(int err);

#endif // __TRANSPORT_ENDPOINT_SET_WINSOCK_H__
