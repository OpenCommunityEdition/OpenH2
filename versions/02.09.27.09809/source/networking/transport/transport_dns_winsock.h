#ifndef __TRANSPORT_DNS_WINSOCK_H__
#define __TRANSPORT_DNS_WINSOCK_H__
#pragma once

/* ---------- headers */

#include "networking/transport/transport.h"

/* ---------- constants */

enum
{
	k_maximum_dns_addresses = 8,
	k_maximum_dns_name_length = 256
};

/* ---------- types */

struct dns_result
{
	transport_address addresses[k_maximum_dns_addresses];
	char name[k_maximum_dns_name_length];
};

/* ---------- prototypes */

bool transport_dns_name_to_address(dns_result *result);
bool transport_dns_address_to_name(dns_result *result);

#endif // __TRANSPORT_DNS_WINSOCK_H__
