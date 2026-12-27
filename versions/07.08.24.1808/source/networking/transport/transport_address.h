#ifndef __TRANSPORT_ADDRESS_H__
#define __TRANSPORT_ADDRESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_transport_secure_address;
struct transport_address;

/* ---------- prototypes */

bool transport_address_valid(transport_address const *address);
bool transport_address_equivalent(transport_address const *a, transport_address const *b, bool include_port);
char *transport_address_to_string(transport_address const *address, s_transport_secure_address const *secure_address, char *string, short maximum_string_length, bool include_port, bool include_authentication_info);
char const *transport_address_get_string(transport_address const *addr);
bool transport_address_is_loopback(transport_address const *address);
void transport_get_listen_address(transport_address *address, unsigned short port);
void transport_get_loopback_address(transport_address *address, unsigned short port);
void transport_get_broadcast_address(transport_address *address, unsigned short port);
void transport_address_ipv4_build(transport_address *address, unsigned long ipv4_address, unsigned short port);
unsigned long transport_address_ipv4_extract(transport_address const *address);

#endif // __TRANSPORT_ADDRESS_H__
